//  SPDX-License-Identifier: MIT

#include "guis/GuiFirmware.h"

#include "Log.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSettings.h"
#include "rapidjson/document.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#include <cstdio>
#include <future>

namespace
{
    const std::string worker {"/app/bin/aerocore-firmware"};

    struct Result {
        bool ready {false};
        std::string files;
        std::string path;
        std::string error;
    };

    enum class Action { Status, Import, Download };

    Result runWorker(const std::string& backend, Action action)
    {
        Result result;
        result.error = "protocol";
        // Only fixed backend identifiers reach the shell, never a game or firmware path.
        const std::string command {worker + (action == Action::Download ? " download " :
                                             action == Action::Import ? " import " : " status ") +
                                   backend};
        FILE* pipe {popen(command.c_str(), "r")};
        if (!pipe)
            return result;
        char line[8192];
        const bool read {fgets(line, sizeof(line), pipe) != nullptr};
        const int status {pclose(pipe)};
        rapidjson::Document doc;
        if (!read || doc.Parse(line).HasParseError() || !doc.IsObject())
            return result;
        if (doc.HasMember("error") && doc["error"].IsString()) {
            result.error = doc["error"].GetString();
            return result;
        }
        if (status != 0 || !doc.HasMember("state") || !doc["state"].IsString())
            return result;
        const std::string state {doc["state"].GetString()};
        if (state == "ready") {
            result.ready = true;
        }
        else if (action == Action::Status && state == "missing" && doc.HasMember("path") && doc["path"].IsString() &&
                 doc.HasMember("files") && doc["files"].IsArray() && !doc["files"].Empty()) {
            result.path = doc["path"].GetString();
            for (const auto& file : doc["files"].GetArray()) {
                if (!file.IsString())
                    return result;
                if (!result.files.empty())
                    result.files += "  /  ";
                result.files += file.GetString();
            }
        }
        else {
            return result;
        }
        result.error.clear();
        return result;
    }

    void showError(const std::string& error)
    {
        LOG(LogError) << "Firmware check/import failed: " << error;
        std::string message {_("COULD NOT VERIFY FIRMWARE. CHECK THE EMULATOR SETTINGS.")};
        if (error == "missing_package" || error == "invalid_package")
            message = _("MISSING OR INVALID UPDATE FILE. CHECK THE FILE NAME AND CONTENTS.");
        else if (error == "installer" || error == "incomplete")
            message = _("FIRMWARE INSTALLATION WAS NOT COMPLETED.");
        else if (error == "busy")
            message = _("ANOTHER FIRMWARE IMPORT IS RUNNING.");
        else if (error == "download")
            message = _("FIRMWARE DOWNLOAD FAILED. CHECK YOUR CONNECTION OR IMPORT A LOCAL FILE.");
        else if (error == "checksum")
            message = _("FIRMWARE VERIFICATION FAILED. NOTHING WAS INSTALLED.");
        else if (error == "storage")
            message = _("Check that internal storage is writable and retry.");
        Window::getInstance()->pushGui(new GuiMsgBox(message, _("BACK")));
    }

    class FirmwareImport : public GuiMsgBox
    {
    public:
        FirmwareImport(const std::string& backend, Action action, FileData* game,
                       const std::shared_ptr<TextComponent>& status)
            : GuiMsgBox(game ? _("COMPLETE THE INSTALLATION IN THE EMULATOR, THEN CLOSE IT.") :
                               _("COMPLETE THE INSTALLATION AND CLOSE THE EMULATOR TO REFRESH."),
                        action == Action::Download ? _("DOWNLOADING AND INSTALLING") :
                                                     _("INSTALLING FIRMWARE"))
            , mGame {game}
            , mStatus {status}
            , mTask {std::async(std::launch::async, runWorker, backend, action)}
        {
        }

        bool input(InputConfig*, Input) override { return true; }

        void update(int deltaTime) override
        {
            GuiMsgBox::update(deltaTime);
            if (mTask.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            const Result result {mTask.get()};
            FileData* game {mGame};
            if (result.ready && mStatus)
                mStatus->setText(_("DETECTED"));
            delete this;
            if (!result.ready)
                showError(result.error);
            else if (game)
                ViewController::getInstance()->triggerGameLaunch(game);
        }

    private:
        FileData* mGame;
        std::shared_ptr<TextComponent> mStatus;
        std::future<Result> mTask;
    };

    std::string statusText(const Result& result)
    {
        if (!result.error.empty())
            return _("UNKNOWN");
        return result.ready ? _("DETECTED") : _("NOT DETECTED");
    }

    void showOptions(const std::string& backend, const Result& result, FileData* game,
                     const std::shared_ptr<TextComponent>& status)
    {
        if (!result.error.empty()) {
            showError(result.error);
            return;
        }
        const std::string title {backend == "rpcs3" ? "PlayStation 3 / RPCS3" : "PS Vita / Vita3K"};
        if (result.ready) {
            Window::getInstance()->pushGui(new GuiMsgBox(title + "\n" + _("DETECTED"), _("BACK")));
            return;
        }
        const std::string message {title + "\n" + _("FIRMWARE REQUIRED") + "\n\n" + result.files +
                                   "\n" + _("DOWNLOAD ONLINE OR IMPORT YOUR UPDATE FILES FROM:") +
                                   "\n" + result.path};
        const auto start = [backend, game, status](Action action) {
            Window::getInstance()->pushGui(new FirmwareImport(backend, action, game, status));
        };
        Window::getInstance()->pushGui(new GuiMsgBox(
            message, _("DOWNLOAD AND INSTALL"), [start] { start(Action::Download); },
            _("LOCAL IMPORT"), [start] { start(Action::Import); }, _("NOT NOW")));
    }

    class FirmwareSettings : public GuiSettings
    {
    public:
        explicit FirmwareSettings(bool firstRun)
            : GuiSettings(firstRun ? _("OPTIONAL FIRMWARE") : _("BIOS AND FIRMWARE"))
        {
            if (firstRun) {
                ComponentListRow skip;
                skip.addElement(std::make_shared<TextComponent>(
                    _("CONTINUE TO GAME LIBRARY"), Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary), true);
                skip.addElement(getMenu().makeArrow(), false);
                skip.makeAcceptInputHandler([this] { delete this; });
                addRow(skip, true);
            }
            addBackend("rpcs3", "PlayStation 3 / RPCS3");
            addBackend("vita3k", "PS Vita / Vita3K");
        }

    private:
        void addBackend(const std::string& backend, const std::string& title)
        {
            ComponentListRow row;
            row.addElement(std::make_shared<TextComponent>(
                title, Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary), true);
            auto status = std::make_shared<TextComponent>(statusText(runWorker(backend, Action::Status)),
                Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary, ALIGN_RIGHT);
            row.addElement(status, false);
            row.addElement(getMenu().makeArrow(), false);
            row.makeAcceptInputHandler([backend, status] {
                const Result result {runWorker(backend, Action::Status)};
                status->setText(statusText(result));
                showOptions(backend, result, nullptr, status);
            });
            addRow(row);
        }
    };
} // namespace

void openFirmwareSettings(bool firstRun)
{
    Window::getInstance()->pushGui(new FirmwareSettings(firstRun));
}

std::string firmwareOverview()
{
    const auto describe = [](const std::string& backend) {
        const Result result {runWorker(backend, Action::Status)};
        if (!result.error.empty())
            LOG(LogError) << "Firmware status failed for " << backend << ": " << result.error;
        return statusText(result) + (result.files.empty() ? "" : "\n" + result.files);
    };
    return "PlayStation 3 / RPCS3\n" + describe("rpcs3") + "\n\nPS Vita / Vita3K\n" +
           describe("vita3k");
}

bool promptForFirmware(const std::string& command, FileData* game)
{
    const auto uses = [&command](const std::string& component) {
        const std::string path {"/app/retrodeck/components/" + component + "/component_launcher.sh"};
        return command.find(path + " ") == 0 || command.find("\"" + path + "\" ") == 0;
    };
    std::string backend;
    if (uses("rpcs3"))
        backend = "rpcs3";
    else if (uses("vita3k"))
        backend = "vita3k";
    else
        return false;
    if (!Utils::FileSystem::isRegularFile(worker))
        return false;

    const Result result {runWorker(backend, Action::Status)};
    if (result.ready)
        return false;
    showOptions(backend, result, game, nullptr);
    return true;
}

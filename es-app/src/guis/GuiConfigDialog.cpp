//  SPDX-License-Identifier: MIT

#include "guis/GuiConfigDialog.h"

#include "AeroCoreMenu.h"
#include "Log.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSettings.h"
#include "rapidjson/document.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
    using Strings = std::vector<std::string>;
    using Reply = std::function<void(bool, const std::string&)>;

    std::string translated(const std::string& text)
    {
        if (text == "Yes")
            return _("YES");
        if (text == "No")
            return _("NO");
        if (text == "Unknown")
            return _("UNKNOWN");
        return text.empty() ? "" : _(text.c_str());
    }

    std::string plain(std::string text)
    {
        static const std::regex markup {"</?(b|i|span)( [^>]*)?>"};
        text = std::regex_replace(text, markup, "");
        text = Utils::String::replace(text, "\\n", "\n");
        return Utils::String::trim(text);
    }

    std::string message(const std::string& text)
    {
        const auto starts = [&text](const std::string& prefix) { return text.rfind(prefix, 0) == 0; };
        if (starts("Welcome to RetroDECKs first-time setup!"))
            return _("Choose where to create the retrodeck folder for games, saves, BIOS and media.");
        if (starts("Would you like to install the RetroDECK Steam Controller Templates"))
            return _("Install Steam Input controller templates and add the application to Steam?");
        if (starts("Warning: You do not appear to currently have Internet access"))
            return _("An internet connection is required. Please try again when online.");
        if (starts("This tool will download the firmware required by"))
            return _("The firmware will download and the emulator will start. Close it after installation.");
        if (starts("Enable Steam synchronization?"))
            return _("Add favorites to Steam? Restart Steam to see changes.");
        if (starts("Would you like to install the RPCS3 firmware") ||
            starts("Would you like to install the Vita3K firmware"))
            return std::string {starts("Would you like to install the RPCS3") ? "RPCS3" : "Vita3K"} +
                   "\n" + _("Download and install firmware? Internet required. Close the emulator after installation.");
        if (starts("RetroDECK is now going to install the required files."))
            return _("Setup will now install the required files. Keep the application open.");
        if (starts("RetroDECK initial setup is Complete!")) {
            static const std::regex paths {R"(\n(/[^\n]+/roms)\n[\s\S]*\n(/[^\n]+/bios)\n)"};
            std::smatch match;
            if (std::regex_search(text, match, paths)) {
                const auto hostPath = [](const std::string& path) {
                    const char* home = std::getenv("HOME");
                    const char* app = std::getenv("FLATPAK_ID");
                    if (home && app && path.rfind(std::string(home) + "/retrodeck/", 0) == 0)
                        return std::string(home) + "/.var/app/" + app + path.substr(std::strlen(home));
                    return path;
                };
                return _("Setup complete. Continue to the library or cancel to exit.") + "\n" +
                       hostPath(match[1].str()) + "\n" + hostPath(match[2].str());
            }
        }
        if (starts("Your RetroDECK main data folder location will be:\n"))
            return _("Use this location?") + "\n" +
                   Utils::String::trim(text.substr(text.find('\n'), text.rfind('\n') - text.find('\n')));
        if (starts("Choose a location for the retrodeck data folder.") ||
            starts("One or more external storage devices have been detected."))
            return _("Select the parent directory for the new location.");
        if (starts("No external drives were detected."))
            return _("No external drives detected. Select the SD card location manually.");
        if (starts("SD card detected, but it cannot be written to."))
            return _("Cannot write to the SD card. Check the drive and its permissions.");
        if (starts("No location was selected.") || starts("Do you want to quit?"))
            return _("Exit without selecting a location?");
        if (starts("Steam synchronization is Currently: Disabled"))
            return _("Enable Steam sync? Favorites will be added to Steam now and updated on exit. Restart Steam to see changes. Some special characters in titles can prevent syncing.");
        if (starts("Steam syncronization is Currently: Enabled"))
            return _("Disable Steam sync and remove synced favorites on the next Steam restart?");
        if (starts("Warning: Are you sure you want to remove all Steam changes"))
            return _("Remove all RetroDECK shortcuts and synced favorites from Steam?");
        if (starts("This tool will compress one or more RetroDECK userdata folders"))
            return _("Creating a backup may take several minutes. Destination:") + "\n" +
                   text.substr(text.rfind('\n') + 1);
        if (starts("Please choose a backup method"))
            return _("Core includes saves, states and game lists. Custom lets you choose folders. Complete includes games and media and may require a lot of space.");
        if (starts("Before removing any identified empty system folders"))
            return _("Back up your game library before removing empty folders.");
        if (starts("Would you like to delete the original files after they are compressed?"))
            return _("Delete originals after compression? Back up your games first. Keeping both copies may cause duplicate entries.");
        if (starts("Select the parent folder where you would like to store"))
            return _("Select the parent directory for the new location.");
        const std::string destination {"Please choose a destination for the "};
        const std::string reset {"Reset selected components? "};
        if (starts(destination))
            return _("SELECT DIRECTORY") + "\n" + text.substr(destination.size());
        if (starts(reset))
            return _("Reset selected components?") + "\n" + text.substr(reset.size());
        if (starts("Backup ") && text.find(" completed successfully") != std::string::npos)
            return _("BACKUP COMPLETE") + "\n" +
                   text.substr(7, text.find(" completed successfully") - 7);
        if (starts("No directory selected.") || starts("No file selected."))
            return _("Exit without selecting a location?");
        if ((starts("Directory ") || starts("File ")) && text.find(" selected.\n") != std::string::npos)
            return _("Use this location?") + "\n" +
                   text.substr(text.find(' ') + 1, text.find(" selected.\n") - text.find(' ') - 1);
        return translated(text);
    }

    void prompt(const std::string& text, bool question, Reply reply)
    {
        // Keep long upstream warnings readable; only the final page can authorize the action.
        size_t end = 0;
        int lines = 1, width = 0;
        while (end < text.size() && lines <= 7) {
            const auto ch = Utils::String::chars2Unicode(text, end);
            width += ch < 128 ? 1 : 2;
            if (ch == '\n' || width >= 42) {
                ++lines;
                width = 0;
            }
        }
        const auto cancel = [reply] { reply(false, ""); };
        const auto next = [text, end, question, reply] {
            if (end < text.size())
                prompt(text.substr(end), question, reply);
            else
                reply(true, "");
        };
        if (question)
            Window::getInstance()->pushGui(new GuiMsgBox(text.substr(0, end), _("CANCEL"), cancel,
                end < text.size() ? _("NEXT PAGE") : _("CONTINUE"), next, "", nullptr, "", nullptr, cancel));
        else
            Window::getInstance()->pushGui(new GuiMsgBox(text.substr(0, end),
                end < text.size() ? _("NEXT PAGE") : _("OK"), next, "", nullptr, "", nullptr, "", nullptr, cancel));
    }

    struct Request {
        std::string type, title, text, filename, button, separator {"|"};
        Strings columns, cells, extras, fields;
        std::vector<size_t> output;
        bool check {false}, radio {false}, directory {false}, all {false};

        bool parse(const std::string& line)
        {
            rapidjson::Document doc;
            if (doc.Parse(line.c_str()).HasParseError() || !doc.IsArray())
                return false;
            Strings args;
            for (const auto& arg : doc.GetArray()) {
                if (!arg.IsString())
                    return false;
                args.emplace_back(arg.GetString());
            }
            for (size_t i = 0; i < args.size(); ++i) {
                const auto& arg = args[i];
                if (arg.rfind("--", 0) != 0 || !cells.empty()) {
                    cells.push_back(arg);
                    continue;
                }
                const auto eq = arg.find('=');
                const std::string key {arg.substr(2, eq - 2)};
                if (key == "list" || key == "info" || key == "question" || key == "error" ||
                    key == "warning" || key == "text-info" || key == "file-selection" || key == "forms")
                    type = key;
                else if (key == "checklist")
                    check = true;
                else if (key == "radiolist")
                    radio = true;
                else if (key == "directory")
                    directory = true;
                else if (key == "no-wrap" || key == "hide-header" || key == "no-markup" ||
                         key == "html" || key == "auto-scroll")
                    continue;
                else {
                    if (eq == std::string::npos && ++i == args.size())
                        return false;
                    const std::string& value = eq == std::string::npos ? args[i] : arg.substr(eq + 1);
                    if (key == "title")
                        title = value;
                    else if (key == "text")
                        text = plain(value);
                    else if (key == "filename")
                        filename = value;
                    else if (key == "column")
                        columns.push_back(value);
                    else if (key == "extra-button")
                        extras.push_back(value);
                    else if (key == "ok-label")
                        button = value;
                    else if (key == "separator")
                        separator = value;
                    else if (key == "add-entry" || key == "add-password")
                        fields.push_back(value);
                    else if (key == "print-column") {
                        if (value == "ALL") {
                            all = true;
                            continue;
                        }
                        for (const auto& col : Utils::String::delimitedStringToVector(value, ",")) {
                            if (col.size() != 1 || col[0] < '1' || col[0] > '9')
                                return false;
                            output.push_back(col[0] - '1');
                        }
                    }
                    else if (key != "height" && key != "width" && key != "hide-column" &&
                             key != "window-icon" && key != "icon-name" && key != "cancel-label")
                        return false;
                }
            }
            if (type == "list") {
                if (all)
                    for (size_t i = 0; i < columns.size(); ++i)
                        output.push_back(i);
                if (output.empty())
                    output.push_back(0);
                return !columns.empty() && cells.size() % columns.size() == 0 &&
                       (!check || columns.size() >= 3) && (!radio || columns.size() >= 2) &&
                       *std::max_element(output.begin(), output.end()) < columns.size();
            }
            return !type.empty();
        }
    };

    // Each page replies once, including when the standard Back button destroys it.
    class DialogPage : public GuiSettings
    {
    public:
        DialogPage(const std::string& title, Reply reply)
            : GuiSettings(title)
            , mReply {std::move(reply)}
        {
        }

        ~DialogPage() override
        {
            if (mReply)
                mReply(false, "");
        }

        void finish(bool ok, const std::string& value)
        {
            auto reply = std::move(mReply);
            mReply = nullptr;
            reply(ok, value);
            delete this;
        }

        void row(const std::string& text, std::function<void()> action, bool current = false)
        {
            ComponentListRow item;
            item.addElement(std::make_shared<TextComponent>(
                text, Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary), true);
            item.addElement(getMenu().makeArrow(), false);
            item.makeAcceptInputHandler(action);
            addRow(item, current);
        }

        void confirm(const std::string& text, bool ok, const std::string& result)
        {
            mWindow->pushGui(new GuiMsgBox(text, _("CANCEL"), nullptr, _("CONTINUE"),
                                           [this, ok, result] { finish(ok, result); }));
        }

        void extra(const std::string& label)
        {
            row(translated(label), [this, label] {
                // Zenity extra buttons return their original label and a nonzero status.
                if (label == "Remove All" || label == "Compress All" ||
                    label == "Enable All" || label == "Disable All")
                    confirm(translated(label) + "?", false, label);
                else
                    finish(false, label);
            });
        }

        void list(const Request& req)
        {
            const size_t width {req.columns.size()};
            const bool actions {req.columns.back() == "command"};
            if (req.check)
                row(req.button.empty() ? _("APPLY") : translated(req.button),
                    [this, separator = req.separator, button = req.button] {
                        std::string result;
                        for (const auto& item : mChecked) {
                            if (!item.second)
                                continue;
                            if (!result.empty())
                                result += separator;
                            result += item.first;
                        }
                        if (result.empty())
                            mWindow->pushGui(new GuiMsgBox(_("SELECT AT LEAST ONE ITEM.")));
                        else if (button == "Remove Selected")
                            confirm(_("Remove Selected") + "?", true, result);
                        else
                            finish(true, result);
                    });
            for (size_t i = 0; i < req.cells.size(); i += width) {
                std::string result;
                for (size_t col : req.output) {
                    if (!result.empty())
                        result += req.separator;
                    result += req.cells[i + col];
                }
                if ((actions && (result == "configurator_portmaster_toggle_dialog" ||
                                 result == "configurator_change_rd_logging_level_dialog" ||
                                 result == "configurator_update_notify_dialog" ||
                                 result == "update_rpcs3_firmware" || result == "update_vita3k_firmware")) ||
                    (req.check && result == "portmaster"))
                    continue;
                const auto& first = req.cells[i];
                if (req.check && width >= 3) {
                    const std::string label {req.columns[0] == "Reset" ? req.cells[i + 2] :
                                              translated(req.cells[i + 1])};
                    const auto index = mChecked.size();
                    mChecked.emplace_back(result, Utils::String::toLower(first) == "true");
                    auto mark = std::make_shared<TextComponent>(
                        mChecked.back().second ? ViewController::TICKMARK_CHAR : "-",
                        Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary);
                    ComponentListRow item;
                    item.addElement(std::make_shared<TextComponent>(
                        label, Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary), true);
                    item.addElement(mark, false);
                    item.makeAcceptInputHandler([this, index, mark] {
                        auto& enabled = mChecked[index].second;
                        enabled = !enabled;
                        mark->setText(enabled ? ViewController::TICKMARK_CHAR : "-");
                    });
                    addRow(item);
                }
                else if (req.radio && width >= 2) {
                    const bool active {Utils::String::toLower(first) == "true"};
                    row((active ? ViewController::TICKMARK_CHAR + " " : "") +
                            translated(req.cells[i + 1].empty() ? result : req.cells[i + 1]),
                        [this, result] { finish(true, result); }, active);
                }
                else if (req.columns[0] == "BIOS File Name") {
                    std::string info;
                    for (size_t col = 0; col < width; ++col) {
                        const auto& value = req.cells[i + col];
                        info += translated(req.columns[col]) + ": " +
                                (col >= 2 && col <= 4 ? translated(value) : value) + "\n";
                    }
                    row(first, [info] { prompt(info, false, [](bool, const std::string&) {}); });
                }
                else {
                    const std::string label {req.columns[0] == "Status" && width >= 3 ?
                        translated(first) + "  " + req.cells[i + 1] + "  " + req.cells[i + 2] :
                        translated(first)};
                    row(label, [this, result, label, actions] {
                        if (actions && (result == "configurator_add_retrodeck_to_steam_dialog" ||
                                        result == "configurator_manual_steam_sync_dialog" ||
                                        result == "configurator_rebuild_esde_systems" ||
                                        result == "configurator_repair_paths_dialog" ||
                                        result == "configurator_install_retrodeck_controller_profile_dialog"))
                            confirm(label + "?", true, result);
                        else
                            finish(true, result);
                    });
                }
            }
            for (const auto& label : req.extras)
                extra(label);
            if (req.cells.empty() && !req.check && req.extras.empty())
                row(_("NO ITEMS AVAILABLE"), [this] { finish(false, ""); });
        }

        void form(const Request& req)
        {
            for (const auto& field : req.fields) {
                auto value = std::make_shared<TextComponent>(
                    "", Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary, ALIGN_RIGHT);
                mFields.push_back(value);
                addEditableTextComponent(translated(field), value, "", "", field == "Password");
            }
            row(_("CONTINUE"), [this, req] {
                std::string result;
                for (size_t i = 0; i < mFields.size(); ++i) {
                    const std::string value {req.fields[i] == "Password" ?
                        mFields[i]->getHiddenValue() : mFields[i]->getValue()};
                    if (value.empty() || value.find_first_of(req.separator + "\n\r") != std::string::npos) {
                        mWindow->pushGui(new GuiMsgBox(_("CHECK THE INPUT FIELDS.")));
                        return;
                    }
                    if (i)
                        result += req.separator;
                    result += value;
                }
                finish(true, result);
            });
        }

        void browse(const std::string& path, bool directory)
        {
            const auto change = [this, directory](const std::string& next) {
                auto* page = new DialogPage(directory ? _("SELECT DIRECTORY") : _("SELECT FILE"),
                                            std::move(mReply));
                mReply = nullptr;
                page->browse(next, directory);
                mWindow->pushGui(page);
                delete this;
            };
            row(path, [path] { prompt(path, false, [](bool, const std::string&) {}); });
            if (directory)
                row(_("USE THIS DIRECTORY"), [this, path] { finish(true, path); });
            if (path != "/")
                row("..", [change, path] {
                    const auto parent = Utils::FileSystem::getParent(path);
                    change(parent.empty() ? "/" : parent);
                });
            auto entries = Utils::FileSystem::getDirContent(path);
            entries.sort();
            for (const auto& entry : entries) {
                const auto name = Utils::FileSystem::getFileName(entry);
                if (Utils::FileSystem::isDirectory(entry))
                    row(name + "/", [change, entry] { change(entry); });
                else if (!directory && Utils::FileSystem::isRegularFile(entry))
                    row(name, [this, entry] { finish(true, entry); });
            }
        }

    private:
        Reply mReply;
        std::vector<std::pair<std::string, bool>> mChecked;
        std::vector<std::shared_ptr<TextComponent>> mFields;
    };

    void show(const Request& req, const std::string& section, Reply reply)
    {
        const std::string title {req.title == "RetroDECK Configurator - Moving RetroDECK data directory" ||
                                 req.title == "RetroDECK Configurator - USB Migration Tool" ?
                                 _("SELECT DIRECTORY") : translated(Utils::String::replace(req.title,
                                 "RetroDECK Configurator - ", ""))};
        if (req.type == "question" || ((req.type == "info" || req.type == "warning" ||
                                       req.type == "error") && req.extras.empty())) {
            prompt(message(req.text), req.type == "question", reply);
            return;
        }
        auto* page = new DialogPage(req.type == "file-selection" ?
            (req.directory ? _("SELECT DIRECTORY") : _("SELECT FILE")) :
            title.empty() || title.size() > 46 ? section : title, reply);
        if (req.type == "list")
            page->list(req);
        else if (req.type == "forms")
            page->form(req);
        else if (req.type == "file-selection")
            page->browse(std::getenv("HOME") ? std::getenv("HOME") : "/", req.directory);
        else if (req.type == "text-info") {
            std::ifstream stream {req.filename};
            std::string line;
            if (!stream)
                page->row(_("COULD NOT READ CONFIGURATION DATA."), [page] { page->finish(false, ""); });
            while (std::getline(stream, line))
                if (!line.empty())
                    page->row(line, [line] { prompt(line, false, [](bool, const std::string&) {}); });
        }
        else if (!req.extras.empty()) {
            for (const auto& label : req.extras)
                page->extra(label);
            page->row(_("DETAILS"), [req] {
                prompt(message(req.text), false, [](bool, const std::string&) {});
            });
        }
        Window::getInstance()->pushGui(page);
    }

    class Session : public GuiMsgBox
    {
    public:
        Session(const std::string& title, int socket, pid_t child, std::function<void(int)> onExit)
            : GuiMsgBox(title, _("PROCESSING"))
            , mTitle {title}
            , mSocket {socket}
            , mChild {child}
            , mOnExit {std::move(onExit)}
        {
            AeroCoreMenu::apply(*this);
        }

        ~Session() override { close(mSocket); }
        bool input(InputConfig*, Input) override { return true; }

        void update(int deltaTime) override
        {
            GuiMsgBox::update(deltaTime);
            int status {};
            const auto pid = waitpid(mChild, &status, WNOHANG);
            if (pid == mChild || (pid < 0 && errno != EINTR)) {
                const int result {mFailed || pid < 0 || !WIFEXITED(status) ? -1 : WEXITSTATUS(status)};
                auto onExit = std::move(mOnExit);
                delete this;
                if (onExit)
                    onExit(result);
                else if (result != 0)
                    Window::getInstance()->pushGui(new GuiMsgBox(_("ACTION FAILED. CHECK THE RETRODECK LOG.")));
                return;
            }
            mElapsed += deltaTime;
            if (mElapsed >= 500) {
                mElapsed = 0;
                mDots = mDots % 3 + 1;
                changeText(mTitle + std::string(mDots, '.'));
            }
            if (!mResponse.empty()) {
                const auto sent = send(mSocket, mResponse.data(), mResponse.size(),
                                       MSG_NOSIGNAL | MSG_DONTWAIT);
                if (sent > 0)
                    mResponse.erase(0, sent);
                else if (errno != EAGAIN && errno != EINTR) {
                    LOG(LogError) << "Configurator channel write failed: " << errno;
                    mFailed = true;
                    shutdown(mSocket, SHUT_RDWR);
                }
                return;
            }
            char buffer[16384];
            const auto size = recv(mSocket, buffer, sizeof(buffer), MSG_DONTWAIT);
            if (size < 0 && errno != EINTR && errno != EAGAIN) {
                LOG(LogError) << "Configurator channel read failed: " << errno;
                mFailed = true;
                shutdown(mSocket, SHUT_RDWR);
            }
            if (size <= 0)
                return;
            mBuffer.append(buffer, size);
            if (mBuffer.back() != '\n')
                return;
            Request request;
            const bool valid = request.parse(mBuffer);
            mBuffer.clear();
            if (!valid) {
                LOG(LogError) << "Unsupported Configurator dialog";
                mFailed = true;
                shutdown(mSocket, SHUT_RDWR);
                return;
            }
            show(request, mTitle, [this](bool ok, const std::string& result) {
                mResponse = (ok ? "0" : "1") + result + '\0';
            });
        }

    private:
        std::string mTitle, mBuffer, mResponse;
        int mSocket;
        pid_t mChild;
        std::function<void(int)> mOnExit;
        int mElapsed {0}, mDots {0};
        bool mFailed {false};
    };
} // namespace

void openStartupWarning(const std::string& request, std::function<void(bool)> done)
{
    Request warning;
    if (!warning.parse(request) || warning.type != "info" || warning.extras.empty()) {
        LOG(LogError) << "Invalid startup warning";
        done(false);
        return;
    }
    const bool desktop {warning.title == "RetroDECK - Warning: Desktop Mode"};
    const auto proceed = [done] { done(true); };
    const auto extra = [done](const std::string& value) {
        if (dprintf(3, "%s\n", value.c_str()) < 0) {
            LOG(LogError) << "Could not return startup warning choice";
        }
        done(false);
    };
    const auto dismiss = [extra, warning] { extra(warning.extras.back()); };
    if (desktop) {
        const auto cancel = [extra, warning] { extra(warning.extras.front()); };
        Window::getInstance()->pushGui(new GuiMsgBox(
            _("Some features may not work in Desktop Mode. Game Mode is recommended. Continue?"),
            _("YES"), proceed, _("NO"), cancel, _("NEVER SHOW AGAIN"), dismiss, "", nullptr, cancel));
    }
    else {
        Window::getInstance()->pushGui(new GuiMsgBox(
            _("The main drive is over 90% full. Free space or move folders to prevent data loss."),
            _("OK"), proceed, _("NEVER SHOW AGAIN"), dismiss, "", nullptr, "", nullptr, proceed));
    }
}

void openConfigDialog(const std::string& section, const std::string& title,
                      std::function<void(int)> onExit)
{
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) == 0) {
        posix_spawn_file_actions_t actions;
        int error = posix_spawn_file_actions_init(&actions);
        if (!error) {
            error = posix_spawn_file_actions_adddup2(&actions, sockets[1], 7);
            pid_t child {};
            std::string worker {section == "--confirmed" ? "/app/bin/aerocore-setup" :
                                                         "/app/bin/aerocore-classic"};
            std::string argument {section};
            char* argv[] = {worker.data(), argument.data(), nullptr};
            if (!error)
                error = posix_spawn(&child, worker.c_str(), &actions, nullptr, argv, environ);
            posix_spawn_file_actions_destroy(&actions);
            if (!error) {
                close(sockets[1]);
                Window::getInstance()->pushGui(new Session(title, sockets[0], child, std::move(onExit)));
                return;
            }
        }
        close(sockets[0]);
        close(sockets[1]);
    }
    LOG(LogError) << "Could not start Configurator dialog session";
    if (onExit) {
        onExit(-1);
        return;
    }
    Window::getInstance()->pushGui(new GuiMsgBox(_("ACTION FAILED. CHECK THE RETRODECK LOG.")));
}

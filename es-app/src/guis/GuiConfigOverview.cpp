//  SPDX-License-Identifier: MIT

#include "guis/GuiConfigOverview.h"

#include "ApplicationVersion.h"
#include "Log.h"
#include "Window.h"
#include "guis/GuiAlternativeEmulators.h"
#include "guis/GuiConfigDialog.h"
#include "guis/GuiFirmware.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSettings.h"
#include "rapidjson/document.h"
#include "utils/PlatformUtil.h"
#include "views/GamelistView.h"

#include <cstdio>
#include <map>
#include <memory>

namespace
{
    void details(const std::string& message)
    {
        Window::getInstance()->pushGui(new GuiMsgBox(message, _("BACK")));
    }

    class Overview : public GuiSettings
    {
    public:
        explicit Overview(const std::string& title)
            : GuiSettings(title)
        {
        }

        void entry(const std::string& name, const std::function<void()>& action,
                   const std::string& value = "", bool selected = false)
        {
            ComponentListRow row;
            row.addElement(std::make_shared<TextComponent>(
                name, Font::get(FONT_SIZE_MEDIUM), mMenuColorPrimary), true);
            if (!value.empty()) {
                auto text = std::make_shared<TextComponent>(
                    value, Font::get(FONT_SIZE_SMALL), mMenuColorSecondary, ALIGN_RIGHT);
                text->setSize(getMenu().getSize().x * 0.45f, text->getSize().y);
                row.addElement(text, false);
            }
            row.addElement(getMenu().makeArrow(), false);
            row.makeAcceptInputHandler(action);
            addRow(row, selected);
        }
    };

    bool load(rapidjson::Document& doc, const char* command, bool options = false)
    {
        FILE* pipe {popen(command, "r")};
        if (pipe) {
            char buffer[4096];
            std::string output;
            while (fgets(buffer, sizeof(buffer), pipe))
                output += buffer;
            const bool readError {ferror(pipe) != 0};
            const int status {pclose(pipe)};
            if (!readError && status == 0 && !doc.Parse(output.c_str()).HasParseError() &&
                (options ? doc.IsObject() : doc.IsArray() && !doc.Empty()))
                return true;
        }
        LOG(LogError) << "Could not load configuration overview: " << command;
        details(_("COULD NOT READ CONFIGURATION DATA."));
        return false;
    }

    bool runAction(const std::string& command)
    {
        const int result {Utils::Platform::launchGameUnix(command, "/app/bin", false)};
        if (result == 0)
            return true;
        LOG(LogError) << "Configuration action failed (" << result << "): " << command;
        details(_("ACTION FAILED. CHECK THE RETRODECK LOG."));
        return false;
    }

    void showInventory(bool storage, bool launch = false)
    {
        rapidjson::Document data;
        if (!load(data, storage ? "/app/bin/aerocore-overview storage" :
                                  "/app/bin/aerocore-overview components"))
            return;
        const std::map<std::string, std::string> paths {
            {"rd_home_path", _("DATA DIRECTORY")}, {"roms_path", _("GAME FILES")},
            {"bios_path", "BIOS"}, {"saves_path", _("GAME SAVES")},
            {"states_path", _("SAVE STATES")}, {"storage_path", _("EMULATOR DATA")},
            {"downloaded_media_path", _("MEDIA")}, {"backups_path", _("BACKUPS")}};
        auto page = std::make_unique<Overview>(launch ? _("OPEN COMPONENT") :
                                               storage ? _("STORAGE LOCATIONS") :
                                                        _("INSTALLED COMPONENTS"));
        bool hasLauncher {false};
        for (const auto& item : data.GetArray()) {
            const auto field = [&item](const char* key) -> std::string {
                if (item.IsObject() && item.HasMember(key) && item[key].IsString())
                    return item[key].GetString();
                return {};
            };
            const std::string id {field("id")};
            const auto path {paths.find(id)};
            if (id.empty() || (storage && (path == paths.end() || field("path").empty())) ||
                (!storage && (field("name").empty() || field("source").empty()))) {
                LOG(LogError) << "Invalid configuration overview entry: " << id;
                details(_("COULD NOT READ CONFIGURATION DATA."));
                return;
            }
            if (storage) {
                const std::string message {path->second + "\n\n" + field("path")};
                page->entry(path->second, [message] { details(message); });
                continue;
            }
            if (launch) {
                if (id == "framework" || id == "es-de" || id == "portmaster" ||
                    id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos ||
                    !Utils::FileSystem::isRegularFile("/app/retrodeck/components/" + id +
                                                      "/component_launcher.sh"))
                    continue;
                page->entry(field("name"), [id] { runAction("/app/bin/aerocore-config open " + id); });
                hasLauncher = true;
                continue;
            }
            std::string version {field("version")};
            if (id == "es-de")
                version = PROGRAM_VERSION_STRING " (r" + std::to_string(PROGRAM_RELEASE_NUMBER) + ")";
            else if (version.empty())
                version = _("UNKNOWN");
            else if (field("source") == "recipe")
                version = _("RECIPE VERSION") + std::string(": ") + version;
            const bool build {version.rfind("build-", 0) == 0 ||
                              (version.size() == 64 &&
                               version.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos)};
            const std::string message {field("name") + "\n\n" +
                                       (build ? _("BUILD ID") + "\n" : "") + version};
            const std::string brief {build ? version.substr(0, 12) + "..." : version};
            page->entry(field("name"), [message] { details(message); }, brief);
        }
        if (launch && !hasLauncher) {
            details(_("COULD NOT READ CONFIGURATION DATA."));
            return;
        }
        Window::getInstance()->pushGui(page.release());
    }

    bool readOption(const char* key, std::string& value)
    {
        rapidjson::Document options;
        if (!load(options, "/app/bin/aerocore-config options", true))
            return false;
        if (!options.HasMember(key) || !options[key].IsString()) {
            LOG(LogError) << "Invalid configuration option: " << key;
            details(_("COULD NOT READ CONFIGURATION DATA."));
            return false;
        }
        value = options[key].GetString();
        return true;
    }

    void openComponents()
    {
        std::string warning;
        if (!readOption("power_user_warning", warning))
            return;
        const auto open = [] { showInventory(false, true); };
        if (warning == "false") {
            open();
            return;
        }
        Window::getInstance()->pushGui(new GuiMsgBox(
            _("Manual changes can break a component or be overwritten by updates and presets. Continue?"),
            _("CANCEL"), nullptr, _("CONTINUE"), open, _("NEVER SHOW AGAIN"), [open] {
                if (runAction("/app/bin/aerocore-config set power_user_warning false"))
                    open();
            }));
    }

    void chooseOption(const std::string& title, const std::string& key,
                      const std::vector<std::pair<std::string, std::string>>& choices)
    {
        std::string current;
        if (!readOption(key.c_str(), current))
            return;
        auto* page = new Overview(title);
        for (const auto& choice : choices) {
            const bool active {current == choice.first};
            page->entry(choice.second, [page, key, choice, active] {
                if (active || runAction("/app/bin/aerocore-config set " + key + " " + choice.first))
                    delete page;
            }, active ? ViewController::TICKMARK_CHAR : "", active);
        }
        Window::getInstance()->pushGui(page);
    }

    void configurationTools()
    {
        std::string developer;
        if (!readOption("developer_options", developer))
            return;
        auto* page = new Overview(_("PRESETS AND TOOLS"));
        const auto section = [page](const std::string& name, const std::string& id) {
            page->entry(name, [id, name] { openConfigDialog(id, name); });
        };
        section(_("PRESETS AND SETTINGS"), "settings");
        section(_("DATA MANAGEMENT"), "data");
        section(_("RESET COMPONENTS"), "reset");
        section(_("STEAM TOOLS"), "steam");
        section(_("MORE TOOLS"), "tools");
        section(_("ABOUT RETRODECK"), "about");
        if (developer == "true")
            section(_("DEVELOPER OPTIONS"), "developer");
        Window::getInstance()->pushGui(page);
    }

    void addLauncher(Overview& page, SystemData* system, FileData* game)
    {
        const auto& commands {system->getSystemEnvData()->mLaunchCommands};
        if (commands.empty())
            return;
        std::string label {game ? game->getGameEmulator() : ""};
        if (label.empty())
            label = system->getAlternativeEmulator();
        std::string command {label.empty() ? "" : system->getLaunchCommandFromLabel(label)};
        const bool invalid {!label.empty() && command.empty()};
        if (label.empty() || invalid) {
            command = commands.front().first;
            label = commands.front().second;
            if (system->getName() == "ps3" &&
                command == "%ENABLESHORTCUTS% %EMULATOR_OS-SHELL% %ROM%") {
                if (!game)
                    label = _("BY FILE TYPE");
                else if (const auto launcher = game->getPS3Launcher(); !launcher.empty()) {
                    label = launcher;
                    command = system->getLaunchCommandFromLabel(label);
                    if (command.empty())
                        label += " / " + _("INVALID ENTRY");
                }
            }
        }
        if (label.empty())
            label = _("DEFAULT");
        std::string message {(game ? game->getName() : system->getFullName()) + "\n\n" + label};
        const auto core {command.find("%CORE_RETROARCH%/")};
        if (core != std::string::npos) {
            const auto start {command.find('/', core) + 1};
            message += "\nRetroArch / " + command.substr(start, command.find_first_of(" \"", start) - start);
        }
        if (invalid)
            message += "\n" + _("INVALID EMULATOR SELECTION. USING THE DEFAULT.");
        page.entry(game ? _("SELECTED GAME") : system->getFullName(),
                   [message] { details(message); },
                   invalid ? ViewController::EXCLAMATION_CHAR + " " + label : label);
    }

    void showLaunchers()
    {
        auto page = std::make_unique<Overview>(_("PLATFORM EMULATORS"));
        auto* controller = ViewController::getInstance();
        const auto& state {controller->getState()};
        if (state.viewing == ViewController::ViewMode::GAMELIST) {
            FileData* game {controller->getGamelistView(state.getSystem())->getCursor()};
            if (game && game->getType() == GAME)
                addLauncher(*page, game->getSourceFileData()->getSystem(), game);
        }
        bool found {false};
        for (auto* system : SystemData::sSystemVector) {
            if (system->isCollection() || !system->isGameSystem() ||
                system->getSystemEnvData()->mLaunchCommands.empty())
                continue;
            addLauncher(*page, system, nullptr);
            found = true;
        }
        if (found)
            Window::getInstance()->pushGui(page.release());
        else
            details(_("NO GAMES FOUND"));
    }
} // namespace

void openConfigOverview()
{
    auto* page = new Overview(_("CONFIGURATION OVERVIEW"));
    page->entry(_("STORAGE LOCATIONS"), [] { showInventory(true); });
    page->entry(_("INSTALLED COMPONENTS"), [] { showInventory(false); });
    page->entry(_("PLATFORM EMULATORS"), showLaunchers);
    page->entry(_("FIRMWARE STATUS"), [] { details(firmwareOverview()); });
    Window::getInstance()->pushGui(page);
}

void openConfigCenter()
{
    auto* page = new Overview(_("EMULATOR SETTINGS"));
    page->entry(_("CONFIGURATION OVERVIEW"), openConfigOverview);
    if (ViewController::getInstance()->getState().viewing != ViewController::ViewMode::NOTHING)
        page->entry(_("ALTERNATIVE EMULATORS"), [] {
            Window::getInstance()->pushGui(new GuiAlternativeEmulators);
        });
    page->entry(_("OPEN COMPONENT"), openComponents);
    page->entry(_("BIOS AND FIRMWARE"), [] { openFirmwareSettings(); });
    page->entry(_("LOGGING LEVEL"), [] {
        chooseOption(_("LOGGING LEVEL"), "rd_logging_level",
                     {{"info", _("INFORMATION")}, {"warn", _("WARNINGS")},
                      {"error", _("ERRORS")}, {"debug", _("DEBUG MODE")}});
    });
    page->entry(_("UPDATE NOTIFICATIONS"), [] {
        chooseOption(_("UPDATE NOTIFICATIONS"), "update_check",
                     {{"false", _("DISABLED")}, {"true", _("ENABLED")}});
    });
    page->entry(_("PRESETS AND TOOLS"), configurationTools);
    Window::getInstance()->pushGui(page);
}

//  SPDX-License-Identifier: MIT

#include "guis/GuiAeroCoreSetup.h"

#include "Log.h"
#include "Window.h"
#include "guis/GuiFirmware.h"
#include "rapidjson/document.h"
#include "utils/FileSystemUtil.h"
#include "utils/LocalizationUtil.h"

#include <SDL2/SDL_events.h>
#include <cstdio>
#include <cstdlib>

namespace
{
    void closeSetup()
    {
        SDL_Event event {};
        event.type = SDL_QUIT;
        SDL_PushEvent(&event);
    }

    std::string stageName(const std::string& stage)
    {
        if (stage == "storage")
            return _("Checking storage");
        if (stage == "directories")
            return _("Creating directories");
        if (stage == "components")
            return _("Preparing components");
        if (stage == "presets")
            return _("Applying presets");
        return _("Checking the installation");
    }

    std::string errorMessage(const std::string& error)
    {
        if (error == "low_space")
            return _("Free at least 1 GiB of internal storage and retry.");
        if (error == "storage_unavailable")
            return _("Check that internal storage is writable and retry.");
        if (error == "busy")
            return _("Another setup is running. Wait for it to finish and retry.");
        if (error == "component_failed" || error == "missing_component" ||
            error == "invalid_manifest")
            return _("Component setup failed. Check the installation files and retry.");
        if (error == "launch" || error == "protocol" || error == "incomplete")
            return _("The setup process stopped unexpectedly. Retry to continue.");
        if (error == "recovery" || error == "upgrade")
            return _(
                "Existing data found. Check the library path and configuration before retrying.");
        return _("Check the setup log and retry. If the issue persists, check the installation.");
    }
} // namespace

GuiAeroCoreSetup::GuiAeroCoreSetup()
{
    const float w {Renderer::getScreenWidth()};
    const float h {Renderer::getScreenHeight()};
    mLogo.setMaxSize(h * 0.15f, h * 0.15f);
    mLogo.setImage(Utils::FileSystem::getExePath() + "/themes/aerocore-es-de/logo.svg");
    mLogo.setOrigin(0.5f, 0.5f);
    mLogo.setPosition(w * 0.5f, h * 0.22f);
    addChild(&mLogo);

    auto label = [this, w, h](TextComponent& text, float y, float size, unsigned int color,
                              const std::string& value) {
        text.setFont(Font::get(h * size));
        text.setColor(color);
        text.setHorizontalAlignment(ALIGN_CENTER);
        text.setAutoCalcExtent({0, 1});
        text.setSize(w * 0.84f, 0.0f);
        text.setOrigin(0.5f, 0.5f);
        text.setPosition(w * 0.5f, h * y);
        text.setText(value);
        addChild(&text);
    };
    label(mTitle, 0.38f, 0.051f, 0xFFFFFFFF, _("Welcome to AeroCore Emu"));
    label(mDescription, 0.53f, 0.032f, 0xC8E8F3FF,
          _("Setup will create game and save folders and apply emulator and controller "
            "defaults.\nStorage: Internal"));
    label(mAction, 0.72f, 0.036f, 0x062934FF, _("Start setup"));
    label(mHint, 0.87f, 0.026f, 0xA6CAD9FF, _("A  Confirm      B  Exit"));
    const char* missing {std::getenv("AEROCORE_MISSING_MEDIA")};
    if (missing && *missing) {
        mMissingMedia = true;
        mTitle.setText(_("Storage unavailable"));
        mDescription.setText(_("Reconnect the drive and restart. Check write access to:") +
                             "\n" + missing);
        mAction.setText(_("QUIT"));
    }
}

bool GuiAeroCoreSetup::input(InputConfig* config, Input input)
{
    if (config->isMappedTo("a", input)) {
        const bool pressed {input.value != 0 && !mConfirmHeld};
        mConfirmHeld = input.value != 0;
        if (pressed && !mTask.valid() && !mCompleted) {
            if (mMissingMedia) {
                closeSetup();
                return true;
            }
            mTitle.setText(_("Setting up AeroCore Emu"));
            mHint.setText(_("Keep the application open until setup is complete."));
            mAction.setText("");
            mStage = "storage";
            mComponent.clear();
            mTask = std::async(std::launch::async, &GuiAeroCoreSetup::runSetup, this);
        }
    }
    else if (config->isMappedTo("b", input) && input.value && !mTask.valid()) {
        closeSetup();
    }
    return true;
}

std::string GuiAeroCoreSetup::runSetup()
{
    FILE* pipe {popen("/app/bin/aerocore-setup --confirmed", "r")};
    if (!pipe)
        return "launch";
    char line[4096];
    bool ready {false};
    std::string error;
    while (fgets(line, sizeof(line), pipe)) {
        rapidjson::Document message;
        if (message.Parse(line).HasParseError() || !message.IsObject()) {
            error = "protocol";
            continue;
        }
        auto field = [&message](const char* key) -> std::string {
            if (message.HasMember(key) && message[key].IsString())
                return message[key].GetString();
            return {};
        };
        ready = field("state") == "ready";
        if (!field("error").empty())
            error = field("error");
        if (!field("stage").empty()) {
            std::lock_guard<std::mutex> lock {mMutex};
            mStage = field("stage");
            mComponent = field("component");
        }
    }
    const bool readError {ferror(pipe) != 0};
    const int status {pclose(pipe)};
    if (!error.empty())
        return error;
    return !readError && status == 0 && ready ? "" : "incomplete";
}

void GuiAeroCoreSetup::update(int deltaTime)
{
    if (mCompleted && !mConfirmHeld && mWindow->peekGui() == this) {
        if (!mFirmwareShown) {
            mFirmwareShown = true;
            openFirmwareSettings(true);
        }
        else {
            closeSetup();
        }
        return;
    }
    if (!mTask.valid())
        return;
    mElapsed = (mElapsed + deltaTime) % 1600;
    const bool finished {mTask.wait_for(std::chrono::seconds(0)) == std::future_status::ready};
    std::lock_guard<std::mutex> lock {mMutex};
    std::string stage {stageName(mStage)};
    if (!mComponent.empty())
        stage += "  /  " + mComponent;
    if (!finished) {
        if (mDescription.getValue() != stage)
            mDescription.setText(stage);
        return;
    }
    const std::string error {mTask.get()};
    if (error.empty()) {
        mCompleted = true;
        mDescription.setText(_("OPTIONAL FIRMWARE"));
        mHint.setText("");
        return;
    }
    LOG(LogError) << "AeroCore setup failed: " << error << " (" << stage << ")";
    mTitle.setText(_("Setup failed"));
    mDescription.setText(stage + "\n" + errorMessage(error));
    mAction.setText(_("RETRY"));
    mHint.setText(_("A  Confirm      B  Exit"));
}

void GuiAeroCoreSetup::render(const glm::mat4& parentTrans)
{
    Renderer* renderer {Renderer::getInstance()};
    const float w {renderer->getScreenWidth()};
    const float h {renderer->getScreenHeight()};
    renderer->setMatrix(parentTrans);
    renderer->drawRect(0, 0, w, h, 0x103949FF, 0x071826FF);
    if (mTask.valid()) {
        renderer->drawRect(w * 0.32f, h * 0.71f, w * 0.36f, h * 0.009f, 0x305867FF, 0x305867FF);
        const float offset {std::abs(mElapsed - 800) / 800.0f};
        renderer->drawRect(w * (0.32f + 0.28f * offset), h * 0.71f, w * 0.08f, h * 0.009f,
                           0x65E6D9FF, 0x65E6D9FF);
    }
    else if (!mCompleted) {
        renderer->drawRect(w * 0.34f, h * 0.67f, w * 0.32f, h * 0.1f, 0x7EF3DFFF, 0x5ED6E9FF, true);
    }
    renderChildren(parentTrans);
}

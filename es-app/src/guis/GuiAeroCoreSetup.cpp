//  SPDX-License-Identifier: MIT

#include "guis/GuiAeroCoreSetup.h"

#include "Log.h"
#include "Window.h"
#include "guis/GuiConfigDialog.h"
#include "utils/FileSystemUtil.h"
#include "utils/LocalizationUtil.h"

#include <SDL2/SDL_events.h>
#include <cstdlib>

namespace
{
    void closeSetup()
    {
        SDL_Event event {};
        event.type = SDL_QUIT;
        SDL_PushEvent(&event);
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
          _("Choose where to create the retrodeck folder for games, saves, BIOS and media."));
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
        if (pressed && !mCompleted) {
            if (mMissingMedia) {
                closeSetup();
                return true;
            }
            openConfigDialog("--confirmed", _("Setting up AeroCore Emu"), [this](int result) {
                if (result == 0 || result == 2) {
                    mCompleted = result == 0;
                    closeSetup();
                    return;
                }
                LOG(LogError) << "RetroDECK setup failed: " << result;
                mConfirmHeld = false;
                mTitle.setText(_("Setup failed"));
                mDescription.setText(_("Check the setup log and retry. If the issue persists, check the installation."));
                mAction.setText(_("RETRY"));
            });
        }
    }
    else if (config->isMappedTo("b", input) && input.value) {
        closeSetup();
    }
    return true;
}

void GuiAeroCoreSetup::render(const glm::mat4& parentTrans)
{
    Renderer* renderer {Renderer::getInstance()};
    const float w {renderer->getScreenWidth()};
    const float h {renderer->getScreenHeight()};
    renderer->setMatrix(parentTrans);
    renderer->drawRect(0, 0, w, h, 0x103949FF, 0x071826FF);
    renderer->drawRect(w * 0.34f, h * 0.67f, w * 0.32f, h * 0.1f, 0x7EF3DFFF, 0x5ED6E9FF, true);
    renderChildren(parentTrans);
}

//  SPDX-License-Identifier: MIT

#include "guis/GuiAeroCoreSetup.h"

#include "AeroCoreStyle.h"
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
    const AeroCoreStyle::SetupLayout& layout {AeroCoreStyle::setupLayout()};
    const std::string themeDir {AeroCoreStyle::themeDirectory()};

    mBackground.setLinearInterpolation(true);
    mBackground.setResize(w, h);
    mBackground.setImage(themeDir + "/sky.svg");

    mLogo.setLinearInterpolation(true);
    mLogo.setMaxSize(h * layout.logoSize, h * layout.logoSize);
    mLogo.setImage(themeDir + "/logo.svg");
    mLogo.setOrigin(0.5f, 0.5f);
    mLogo.setPosition(w * 0.5f, h * layout.logoY);
    addChild(&mLogo);

    auto label = [this, w, h](TextComponent& text, const AeroCoreStyle::SetupLabel& style,
                              const std::string& value) {
        text.setFont(Font::get(h * style.fontSize));
        text.setColor(style.color);
        text.setHorizontalAlignment(ALIGN_CENTER);
        text.setAutoCalcExtent({0, 1});
        text.setSize(w * 0.84f, 0.0f);
        text.setOrigin(0.5f, 0.5f);
        text.setPosition(w * 0.5f, h * style.y);
        text.setText(value);
        addChild(&text);
    };
    label(mTitle, layout.title, _("Welcome to AeroCore Emu"));
    label(mDescription, layout.body,
          _("Choose where to create the retrodeck folder for games, saves, BIOS and media."));
    label(mAction, layout.action, _("Start setup"));
    label(mHint, layout.hint, _("A  Confirm      B  Exit"));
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
    const AeroCoreStyle::SetupLayout& layout {AeroCoreStyle::setupLayout()};
    renderer->setMatrix(parentTrans);
    renderer->drawRect(0, 0, w, h, layout.backgroundColor, layout.backgroundColor);
    mBackground.render(parentTrans);
    renderer->setMatrix(parentTrans);
    const float buttonWidth {w * layout.buttonWidth};
    const float buttonHeight {h * layout.buttonHeight};
    renderer->drawRect((w - buttonWidth) / 2.0f, h * layout.action.y - buttonHeight / 2.0f,
                       buttonWidth, buttonHeight, layout.buttonStartColor, layout.buttonEndColor,
                       true);
    renderChildren(parentTrans);
}

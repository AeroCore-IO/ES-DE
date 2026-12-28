//  SPDX-License-Identifier: MIT

#ifndef ES_APP_GUIS_GUI_AEROCORE_SETUP_H
#define ES_APP_GUIS_GUI_AEROCORE_SETUP_H

#include "components/ImageComponent.h"
#include "components/TextComponent.h"

class GuiAeroCoreSetup : public GuiComponent
{
public:
    GuiAeroCoreSetup();
    bool input(InputConfig* config, Input input) override;
    void render(const glm::mat4& parentTrans) override;
    bool completed() const { return mCompleted; }

private:
    ImageComponent mBackground {false, false};
    ImageComponent mLogo {false, false};
    TextComponent mTitle;
    TextComponent mDescription;
    TextComponent mAction;
    TextComponent mHint;
    bool mCompleted {false};
    bool mMissingMedia {false};
    bool mConfirmHeld {false};
};

#endif

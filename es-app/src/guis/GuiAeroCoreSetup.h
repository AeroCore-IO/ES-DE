//  SPDX-License-Identifier: MIT

#ifndef ES_APP_GUIS_GUI_AEROCORE_SETUP_H
#define ES_APP_GUIS_GUI_AEROCORE_SETUP_H

#include "components/ImageComponent.h"
#include "components/TextComponent.h"

#include <future>
#include <mutex>

class GuiAeroCoreSetup : public GuiComponent
{
public:
    GuiAeroCoreSetup();
    bool input(InputConfig* config, Input input) override;
    void update(int deltaTime) override;
    void render(const glm::mat4& parentTrans) override;
    bool completed() const { return mCompleted; }

private:
    std::string runSetup();
    ImageComponent mLogo {false, false};
    TextComponent mTitle;
    TextComponent mDescription;
    TextComponent mAction;
    TextComponent mHint;
    bool mCompleted {false};
    bool mMissingMedia {false};
    bool mFirmwareShown {false};
    bool mConfirmHeld {false};
    int mElapsed {0};
    std::mutex mMutex;
    std::string mStage;
    std::string mComponent;
    // Destroy the future before the state used by its worker.
    std::future<std::string> mTask;
};

#endif

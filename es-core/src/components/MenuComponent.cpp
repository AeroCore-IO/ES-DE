//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  MenuComponent.cpp
//
//  Basic component for building a menu.
//

#include "components/MenuComponent.h"

#include "AeroCoreStyle.h"
#include "Settings.h"
#include "components/ButtonComponent.h"

#define BUTTON_GRID_VERT_PADDING Font::get(FONT_SIZE_MEDIUM)->getLetterHeight() * 0.915f
#define BUTTON_GRID_HORIZ_PADDING Font::get(FONT_SIZE_MEDIUM)->getLetterHeight() * 0.283f

#define TITLE_HEIGHT                                                                               \
    (mTitle->getFont()->getLetterHeight() + (Renderer::getIsVerticalOrientation() ?                \
                                                 Renderer::getScreenWidth() * 0.0637f :            \
                                                 Renderer::getScreenHeight() * 0.0637f))

MenuComponent::MenuComponent(std::string title, const std::shared_ptr<Font>& titleFont)
    : mRenderer {Renderer::getInstance()}
    , mGrid {glm::ivec2 {2, 4}}
    , mNeedsSaving {false}
{
    addChild(&mBackground);
    addChild(&mGrid);

    // Set up title.
    mTitle = std::make_shared<TextComponent>();
    mTitle->setAutoCalcExtent(glm::ivec2 {0, 0});
    mTitle->setHorizontalAlignment(ALIGN_CENTER);
    mTitle->setColor(mMenuColorTitle);
    setTitle(title, titleFont);
    mGrid.setEntry(mTitle, glm::ivec2 {0, 0}, false, true, glm::ivec2 {2, 2});

    // Set up list which will never change (externally, anyway).
    mList = std::make_shared<ComponentList>();
#if defined(RETRODECK)
    if (AeroCoreStyle::menuActive()) {
        const AeroCoreStyle::MenuMetrics& metrics {AeroCoreStyle::menuMetrics()};
        mList->setRowHeight(std::round(mList->getRowHeight() * metrics.rowHeightScale));
        mList->setHorizontalPadding(
            std::round(mRenderer->getScreenHeight() * metrics.horizontalPadding));
    }
#endif
    mGrid.setEntry(mList, glm::ivec2 {0, 2}, true, true, glm::ivec2 {2, 1});

    // Set up scroll indicators.
    mScrollUp = std::make_shared<ImageComponent>();
    mScrollDown = std::make_shared<ImageComponent>();

    mScrollUp->setResize(0.0f, mTitle->getFont()->getLetterHeight() / 2.0f);
    mScrollUp->setOrigin(0.0f, -0.35f);

    mScrollDown->setResize(0.0f, mTitle->getFont()->getLetterHeight() / 2.0f);
    mScrollDown->setOrigin(0.0f, 0.35f);

    mScrollIndicator = std::make_shared<ScrollIndicatorComponent>(mList, mScrollUp, mScrollDown);

    mGrid.setEntry(mScrollUp, glm::ivec2 {1, 0}, false, false, glm::ivec2 {1, 1});
    mGrid.setEntry(mScrollDown, glm::ivec2 {1, 1}, false, false, glm::ivec2 {1, 1});

    updateGrid();
    updateSize();

    mGrid.resetCursor();
}

MenuComponent::~MenuComponent()
{
    // Save when destroyed.
    save();
}

void MenuComponent::save()
{
    if (!mSaveFuncs.size())
        return;

    for (auto it = mSaveFuncs.cbegin(); it != mSaveFuncs.cend(); ++it)
        (*it)();

    if (mNeedsSaving) {
        Settings::getInstance()->saveFile();
        mNeedsSaving = false;
    }
}

void MenuComponent::setTitle(std::string title, const std::shared_ptr<Font>& font)
{
    mTitle->setText(title);
    mTitle->setFont(font);
}

#if defined(RETRODECK)
void MenuComponent::applyMainMenuStyle()
{
    if (!AeroCoreStyle::menuActive())
        return;

    mMainMenuStyle = true;
    const float h {mRenderer->getScreenHeight()};
    const AeroCoreStyle::MainMenuLayout& style {AeroCoreStyle::mainMenuLayout()};
    mTitle->setFont(Font::get(h * AeroCoreStyle::mainMenuFonts().title));
    mList->setRowHeight(std::round(h * style.rowHeight));
    mList->setHorizontalPadding(std::round(h * style.horizontalPadding));
    mList->setSeparatorInset(std::round(h * style.separatorInset), true);
    mLayout.width = h * style.width;
    mLayout.titleHeight = std::round(h * style.titleHeight);
    mLayout.footerHeight = std::round(h * style.footerHeight);
    mLayout.headerHeight = std::round(h * style.headerHeight);
    mLayout.headerColor = style.headerColor;
    updateSize();
    onSizeChanged();
}
#endif

void MenuComponent::render(const glm::mat4& parentTrans)
{
    if (mLayout.headerHeight <= 0.0f || !isVisible()) {
        GuiComponent::render(parentTrans);
        return;
    }

    glm::mat4 trans {parentTrans * getTransform()};
    mBackground.render(trans);
    mRenderer->setMatrix(trans);
    const float radius {30.0f * mRenderer->getScreenResolutionModifier()};
    mRenderer->drawRect(0.0f, 0.0f, mSize.x, mLayout.headerHeight, mLayout.headerColor,
                        mLayout.headerColor, false, mOpacity, 1.0f,
                        Renderer::BlendFactor::SRC_ALPHA,
                        Renderer::BlendFactor::ONE_MINUS_SRC_ALPHA, radius);
    // Square off the bottom corners of the header.
    mRenderer->drawRect(0.0f, mLayout.headerHeight - radius, mSize.x, radius, mLayout.headerColor,
                        mLayout.headerColor, false, mOpacity);
    mGrid.render(trans);
}

float MenuComponent::getTitleHeight() const
{
    return mLayout.titleHeight > 0.0f ? mLayout.titleHeight : TITLE_HEIGHT;
}

float MenuComponent::getButtonGridHeight() const
{
    if (!mButtonGrid && mLayout.footerHeight > 0.0f)
        return mLayout.footerHeight;
    return (mButtonGrid ? mButtonGrid->getSize().y :
                          Font::get(FONT_SIZE_MEDIUM)->getSize() * 1.5f + BUTTON_GRID_VERT_PADDING);
}

void MenuComponent::updateSize()
{
    const float maxHeight {mRenderer->getScreenHeight() *
                           (mRenderer->getIsVerticalOrientation() ? 0.70f : 0.80f)};
    float height {getTitleHeight() + mList->getTotalRowHeight() + getButtonGridHeight() +
                  (2.0f * mRenderer->getScreenResolutionModifier())};
    if (height > maxHeight) {
        height = getTitleHeight() + getButtonGridHeight();
        int i {0};
        while (i < mList->size()) {
            // Add the separator height to the row height so that it also gets properly rendered.
            float rowHeight {mList->getRowHeight() + mRenderer->getScreenResolutionModifier()};
            if (height + rowHeight < maxHeight)
                height += rowHeight;
            else
                break;
            ++i;
        }
    }

    float width {std::min(mLayout.width > 0.0f ? mLayout.width :
                                                 mRenderer->getScreenHeight() * 1.05f,
                          mRenderer->getScreenWidth() *
                              (mRenderer->getIsVerticalOrientation() ? 0.94f : 0.90f))};

    setSize(width, height);
}

void MenuComponent::onSizeChanged()
{
    mBackground.fitTo(mSize);

    // Update grid row/column sizes.
    mGrid.setRowHeightPerc(0, getTitleHeight() / mSize.y / 2.0f);
    mGrid.setRowHeightPerc(1, getTitleHeight() / mSize.y / 2.0f);
    mGrid.setRowHeightPerc(3, getButtonGridHeight() / mSize.y);

    mGrid.setColWidthPerc(1, 0.055f);

    mGrid.setSize(mSize);

    // Limit the title size to reserve space for the scroll indicators.
    float indicatorsSize {mSize.x * 0.09f};

    glm::vec2 titleSize {mTitle->getSize()};
    mTitle->setSize(titleSize.x - indicatorsSize, titleSize.y);

    glm::vec3 titlePos {mTitle->getPosition()};
    mTitle->setPosition(titlePos.x + indicatorsSize / 2.0f, titlePos.y, titlePos.z);
    if (mLayout.headerHeight > 0.0f)
        mTitle->setSize(mTitle->getSize().x, mLayout.headerHeight);
}

void MenuComponent::addButton(const std::string& name,
                              const std::string& helpText,
                              const std::function<void()>& callback)
{
    mButtons.push_back(std::make_shared<ButtonComponent>(name, helpText, callback));
    updateGrid();
    updateSize();
}

void MenuComponent::updateGrid()
{
    if (mButtonGrid)
        mGrid.removeEntry(mButtonGrid);

    mButtonGrid.reset();

    if (mButtons.size()) {
        mButtonGrid = makeButtonGrid(mButtons);
        mGrid.setEntry(mButtonGrid, glm::ivec2 {0, 3}, true, false, glm::ivec2 {2, 1});
    }
}

std::shared_ptr<ComponentGrid> MenuComponent::makeButtonGrid(
    const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
    std::shared_ptr<ComponentGrid> buttonGrid {
        std::make_shared<ComponentGrid>(glm::ivec2 {static_cast<int>(buttons.size()), 2})};

    // Initialize to padding.
    float buttonGridWidth {BUTTON_GRID_HORIZ_PADDING * buttons.size()};

    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        buttonGrid->setEntry(buttons.at(i), glm::ivec2 {i, 0}, true, false);
        buttonGridWidth += buttons.at(i)->getSize().x;
    }
    for (unsigned int i = 0; i < buttons.size(); ++i)
        buttonGrid->setColWidthPerc(i, (buttons.at(i)->getSize().x + BUTTON_GRID_HORIZ_PADDING) /
                                           buttonGridWidth);

    buttonGrid->setSize(buttonGridWidth,
                        buttons.at(0)->getSize().y + BUTTON_GRID_VERT_PADDING + 2.0f);
    // Spacer row to deal with dropshadow to make buttons look centered.
    buttonGrid->setRowHeightPerc(1, 2.0f / buttonGrid->getSize().y);

    return buttonGrid;
}

std::shared_ptr<ImageComponent> MenuComponent::makeArrow()
{
    auto bracket = std::make_shared<ImageComponent>();
    bracket->setLinearInterpolation(true);
    bracket->setResize(0, Font::get(FONT_SIZE_MEDIUM)->getLetterHeight());
    bracket->setImage(":/graphics/arrow.svg");
    bracket->setColorShift(mMenuColorPrimary);
#if defined(RETRODECK)
    if (mMainMenuStyle) {
        const AeroCoreStyle::MainMenuLayout& style {AeroCoreStyle::mainMenuLayout()};
        bracket->setResize(0, mRenderer->getScreenHeight() * style.arrowHeight);
        bracket->setColorShift(style.arrowColor);
    }
#endif
    return bracket;
}

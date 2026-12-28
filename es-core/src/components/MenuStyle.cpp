//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  MenuStyle.cpp
//
//  Optional sizing and layout overrides for menus and dialogs.
//

#include "components/MenuStyle.h"

#include "components/MenuComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "components/TextEditComponent.h"

#include <algorithm>

namespace
{
    std::vector<const MenuStyleContext*> sActiveStyles;
} // namespace

const MenuStyle* MenuStyle::active()
{
    return sActiveStyles.empty() ? nullptr : sActiveStyles.back()->get();
}

float MenuStyle::fontScale() const
{
    return fontSize / FONT_SIZE_MEDIUM;
}

std::shared_ptr<Font> MenuStyle::font() const
{
    return Font::get(fontSize);
}

std::shared_ptr<Font> MenuStyle::titleFont() const
{
    return Font::get(titleFontSize);
}

float MenuStyle::panelWidth() const
{
    return std::min(width, Renderer::getScreenWidth() *
                               (Renderer::getIsVerticalOrientation() ? 0.94f : 0.90f));
}

float MenuStyle::scaledWidth(float upstreamWidth) const
{
    const float defaultWidth {Renderer::getScreenHeight() * 1.05f};
    return std::max(panelWidth(), upstreamWidth * std::min(1.0f, width / defaultWidth));
}

float MenuStyle::maxHeight() const
{
    return Renderer::getScreenHeight() * 0.9f - top;
}

float MenuStyle::topPosition(float height) const
{
    const float h {Renderer::getScreenHeight()};
    return std::round(std::min(top, std::max(h * 0.05f, h * 0.9f - height)));
}

float MenuStyle::footer(float contentHeight) const
{
    return std::max(footerHeight, contentHeight);
}

void MenuStyle::apply(GuiComponent& control) const
{
    if (auto* text = dynamic_cast<TextComponent*>(&control)) {
        text->scaleFont(fontScale());
    }
    else if (auto* arrow = dynamic_cast<MenuArrow*>(&control)) {
        applyArrow(*arrow);
    }
    else if (auto* image = dynamic_cast<ImageComponent*>(&control)) {
        if (image->getTexture())
            image->setResize(0.0f, image->getSize().y * fontScale());
    }
    else if (auto* button = dynamic_cast<ButtonComponent*>(&control)) {
        button->setFontSize(fontSize);
    }
    else if (auto* toggle = dynamic_cast<SwitchComponent*>(&control)) {
        toggle->setFontSize(fontSize);
    }
    else if (auto* slider = dynamic_cast<SliderComponent*>(&control)) {
        slider->setFontSize(fontSize);
    }
    else if (auto* edit = dynamic_cast<TextEditComponent*>(&control)) {
        edit->setFontSize(fontSize);
    }
    else if (auto* target = dynamic_cast<MenuStyleTarget*>(&control)) {
        target->setMenuStyle(*this);
    }
}

void MenuStyle::apply(const std::vector<std::shared_ptr<ButtonComponent>>& buttons) const
{
    for (auto& button : buttons)
        button->setFontSize(fontSize);
}

void MenuStyle::applyTexts(GuiComponent& root) const
{
    if (auto* text = dynamic_cast<TextComponent*>(&root)) {
        text->scaleFont(fontScale());
        return;
    }
    for (unsigned int i {0}; i < root.getChildCount(); ++i)
        applyTexts(*root.getChild(i));
}

void MenuStyle::applyTitle(TextComponent& title, BackgroundComponent& background) const
{
    title.setFixedFont(titleFont());
    background.setHeader(headerHeight, headerColor);
}

void MenuStyle::applyArrow(ImageComponent& arrow) const
{
    arrow.setResize(0.0f, arrowHeight);
    arrow.setColorShift(arrowColor);
}

MenuStyleContext::~MenuStyleContext()
{
    if (mStyle)
        sActiveStyles.erase(std::find(sActiveStyles.begin(), sActiveStyles.end(), this));
}

void MenuStyleContext::set(const MenuStyle& style)
{
    if (!mStyle)
        sActiveStyles.push_back(this);
    mStyle = style;
}

void MenuStyleContext::inherit()
{
    if (const MenuStyle* style {MenuStyle::active()})
        set(*style);
}

void MenuStyleContext::alignTitle(TextComponent& title) const
{
    if (mStyle)
        title.setSize(title.getSize().x, mStyle->headerHeight);
}

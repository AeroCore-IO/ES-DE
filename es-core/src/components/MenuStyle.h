//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  MenuStyle.h
//
//  Optional sizing and layout overrides for menus and dialogs.
//

#ifndef ES_CORE_COMPONENTS_MENU_STYLE_H
#define ES_CORE_COMPONENTS_MENU_STYLE_H

#include <memory>
#include <optional>
#include <vector>

class BackgroundComponent;
class ButtonComponent;
class Font;
class GuiComponent;
class ImageComponent;
class TextComponent;

// All sizes are in pixels.
struct MenuStyle {
    float titleFontSize {0.0f};
    float fontSize {0.0f}; // Replaces FONT_SIZE_MEDIUM; other sizes scale proportionally.
    float width {0.0f};
    float top {0.0f};
    float titleHeight {0.0f};
    float headerHeight {0.0f};
    float rowHeight {0.0f};
    float horizontalPadding {0.0f};
    float separatorInset {0.0f};
    float footerHeight {0.0f};
    float arrowHeight {0.0f};
    unsigned int headerColor {0};
    unsigned int arrowColor {0};

    // Style of the most recently opened styled menu, if any.
    static const MenuStyle* active();

    float fontScale() const;
    std::shared_ptr<Font> font() const;
    std::shared_ptr<Font> titleFont() const;

    float panelWidth() const;
    // Scales the width of a wide dialog in proportion to the menu panel width.
    float scaledWidth(float upstreamWidth) const;
    float maxHeight() const;
    float topPosition(float height) const;
    float footer(float contentHeight) const;

    void apply(GuiComponent& control) const;
    void apply(const std::vector<std::shared_ptr<ButtonComponent>>& buttons) const;
    // Rescales every TextComponent below root.
    void applyTexts(GuiComponent& root) const;
    void applyTitle(TextComponent& title, BackgroundComponent& background) const;
    void applyArrow(ImageComponent& arrow) const;
};

// Interface for controls whose concrete type is not known to MenuStyle.
class MenuStyleTarget
{
public:
    virtual ~MenuStyleTarget() = default;
    virtual void setMenuStyle(const MenuStyle& style) = 0;
};

// Holds the optional style of a screen and makes it available to dialogs opened above it.
class MenuStyleContext
{
public:
    MenuStyleContext() = default;
    ~MenuStyleContext();
    MenuStyleContext(const MenuStyleContext&) = delete;
    MenuStyleContext& operator=(const MenuStyleContext&) = delete;

    void set(const MenuStyle& style);
    void inherit();

    explicit operator bool() const { return mStyle.has_value(); }
    const MenuStyle* operator->() const { return &*mStyle; }
    const MenuStyle& operator*() const { return *mStyle; }
    const MenuStyle* get() const { return mStyle ? &*mStyle : nullptr; }

    float titleHeight(float fallback) const { return mStyle ? mStyle->titleHeight : fallback; }
    float footerHeight(float contentHeight) const
    {
        return mStyle ? mStyle->footer(contentHeight) : contentHeight;
    }
    float width(float fallback) const { return mStyle ? mStyle->panelWidth() : fallback; }
    float scaledWidth(float width) const { return mStyle ? mStyle->scaledWidth(width) : width; }
    float top(float fallback, float height) const
    {
        return mStyle ? mStyle->topPosition(height) : fallback;
    }
    float fontScale() const { return mStyle ? mStyle->fontScale() : 1.0f; }
    // Centers the title inside the header band.
    void alignTitle(TextComponent& title) const;

private:
    std::optional<MenuStyle> mStyle;
};

#endif // ES_CORE_COMPONENTS_MENU_STYLE_H

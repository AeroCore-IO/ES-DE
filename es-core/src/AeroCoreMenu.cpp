//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  AeroCoreMenu.cpp
//
//  Builds the menu style for the AeroCore theme.
//

#include "AeroCoreMenu.h"

#if defined(RETRODECK)
#include "AeroCoreStyle.h"
#include "components/MenuComponent.h"
#include "guis/GuiMsgBox.h"
#endif

namespace AeroCoreMenu
{
#if defined(RETRODECK)
    namespace
    {
        std::optional<MenuStyle> menuStyle()
        {
            if (!AeroCoreStyle::menuActive())
                return std::nullopt;

            const float h {Renderer::getScreenHeight()};
            const AeroCoreStyle::MenuLayout& layout {AeroCoreStyle::menuLayout()};
            const AeroCoreStyle::MenuFonts& fonts {AeroCoreStyle::menuFonts()};

            MenuStyle style;
            style.titleFontSize = h * fonts.title;
            style.fontSize = h * fonts.row;
            style.width = h * layout.width;
            style.top = h * layout.top;
            style.titleHeight = std::round(h * layout.titleHeight);
            style.headerHeight = std::round(h * layout.headerHeight);
            style.rowHeight = std::round(h * layout.rowHeight);
            style.horizontalPadding = std::round(h * layout.horizontalPadding);
            style.separatorInset = std::round(h * layout.separatorInset);
            style.footerHeight = std::round(h * layout.footerHeight);
            style.arrowHeight = h * layout.arrowHeight;
            style.headerColor = layout.headerColor;
            style.arrowColor = layout.arrowColor;
            return style;
        }
    } // namespace

    void apply(MenuComponent& menu)
    {
        if (const auto style {menuStyle()})
            menu.setMenuStyle(*style);
    }

    void apply(GuiMsgBox& msgBox)
    {
        if (const auto style {menuStyle()})
            msgBox.setMenuStyle(*style);
    }
#else
    void apply(MenuComponent&)
    {
    }

    void apply(GuiMsgBox&)
    {
    }
#endif
} // namespace AeroCoreMenu

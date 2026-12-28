//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  AeroCoreStyle.h
//
//  Color and layout constants for the AeroCore theme.
//

#ifndef ES_CORE_AEROCORE_STYLE_H
#define ES_CORE_AEROCORE_STYLE_H

#if defined(RETRODECK)

#include <string>

namespace AeroCoreStyle
{
    // Same condition as ViewController::setMenuColors().
    bool menuActive();

    // Directory of the aerocore-es-de theme, honoring user theme overrides.
    std::string themeDirectory();

    struct MenuColors {
        unsigned int frame;
        unsigned int title;
        unsigned int primary;
        unsigned int secondary;
        unsigned int tertiary;
        unsigned int selector;
        unsigned int separators;
        unsigned int scroll;
        unsigned int buttonFocused;
        unsigned int buttonTextFocused;
        unsigned int buttonTextUnfocused;
    };
    const MenuColors& menuColors();

    // Values are fractions of the screen height.
    struct MenuMetrics {
        float rowHeightScale;
        float horizontalPadding;
    };
    const MenuMetrics& menuMetrics();

    struct MenuBackground {
        unsigned int blurPasses;
        float blurStrength;
        float dimming;
    };
    const MenuBackground& menuBackground();

    // Shared by the main menu and its submenus. Values are fractions of the screen height.
    struct MenuLayout {
        float width;
        float top;
        float titleHeight;
        float headerHeight;
        float rowHeight;
        float horizontalPadding;
        float separatorInset;
        float footerHeight;
        float arrowHeight;
        unsigned int headerColor;
        unsigned int arrowColor;
    };
    const MenuLayout& menuLayout();

    struct MenuFonts {
        float title;
        float row;
        float version;
    };
    const MenuFonts& menuFonts();

    struct SetupLabel {
        float y;
        float fontSize;
        unsigned int color;
    };

    struct SetupLayout {
        float logoY;
        float logoSize;
        SetupLabel title;
        SetupLabel body;
        SetupLabel action;
        SetupLabel hint;
        float buttonWidth; // Fraction of the screen width.
        float buttonHeight;
        unsigned int backgroundColor;
        unsigned int buttonStartColor;
        unsigned int buttonEndColor;
    };
    const SetupLayout& setupLayout();

    // Splash screen positions as fractions of the screen height. The logo uses
    // SetupLayout::logoSize.
    struct SplashLayout {
        float logoY; // Center of the logo.
        float textY; // Top of the status text.
    };
    const SplashLayout& splashLayout();
} // namespace AeroCoreStyle

#endif // RETRODECK

#endif // ES_CORE_AEROCORE_STYLE_H

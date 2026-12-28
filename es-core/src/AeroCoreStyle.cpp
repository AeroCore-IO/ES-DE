//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  AeroCoreStyle.cpp
//
//  Color and layout constants for the AeroCore theme.
//

#include "AeroCoreStyle.h"

#if defined(RETRODECK)

#include "Settings.h"
#include "ThemeData.h"
#include "utils/FileSystemUtil.h"

namespace AeroCoreStyle
{
    namespace
    {
        const std::string sThemeName {"aerocore-es-de"};

        constexpr unsigned int PAPER {0xF3FDFFFF};
        constexpr unsigned int ACCENT {0x5CF0D9FF};
        constexpr unsigned int BRAND {0x0C6D81FF};
    } // namespace

    bool menuActive()
    {
        Settings* settings {Settings::getInstance()};
        return settings->getString("MenuColorScheme") == "dark" &&
               settings->getString("Theme") == sThemeName;
    }

    std::string themeDirectory()
    {
        if (ThemeData::getThemes().empty())
            ThemeData::populateThemes();
        const auto& themes {ThemeData::getThemes()};
        const auto it {themes.find(sThemeName)};
        if (it != themes.cend())
            return it->second.path;
        return Utils::FileSystem::getProgramDataPath() + "/themes/" + sThemeName;
    }

    const MenuColors& menuColors()
    {
        static const MenuColors colors {0x0A202CFF, ACCENT,     PAPER,      0xB4D5DBFF,
                                        0x9FBDBEFF, BRAND,      0x18323EFF, ACCENT,
                                        BRAND,      PAPER,      0xB4D5DBFF};
        return colors;
    }

    const MenuMetrics& menuMetrics()
    {
        static const MenuMetrics metrics {1.24f, 0.065f};
        return metrics;
    }

    const MenuBackground& menuBackground()
    {
        static const MenuBackground background {4, 2.4f, 0.65f};
        return background;
    }

    const MenuLayout& menuLayout()
    {
        static const MenuLayout layout {0.92f,      0.16f,      0.118f, 0.106f,
                                            0.082f,     0.108f,     0.032f, 0.102f,
                                            0.022f,     0x0D2936FF, 0xB4D5DBFF};
        return layout;
    }

    const MenuFonts& menuFonts()
    {
        static const MenuFonts fonts {0.046f, 0.035f, 0.024f};
        return fonts;
    }

    const SetupLayout& setupLayout()
    {
        static const SetupLayout layout {0.22f,
                                         0.15f,
                                         {0.375f, 0.05f, 0xF4FBFFFF},
                                         {0.53f, 0.03f, 0xD6E5EDFF},
                                         {0.72f, 0.034f, 0x102B3AFF},
                                         {0.868f, 0.023f, 0xB3C8D2FF},
                                         0.32f,
                                         0.1f,
                                         0x03222AFF,
                                         0x7BF3E0FF,
                                         0x5BD4E9FF};
        return layout;
    }

    const SplashLayout& splashLayout()
    {
        static const SplashLayout layout {0.42f, 0.54f};
        return layout;
    }
} // namespace AeroCoreStyle

#endif // RETRODECK

//  SPDX-License-Identifier: MIT
//
//  ES-DE Frontend
//  AeroCoreMenu.h
//
//  Builds the menu style for the AeroCore theme.
//

#ifndef ES_CORE_AEROCORE_MENU_H
#define ES_CORE_AEROCORE_MENU_H

class GuiMsgBox;
class MenuComponent;

namespace AeroCoreMenu
{
    // Applies the AeroCore menu style when that theme is active.
    void apply(MenuComponent& menu);
    void apply(GuiMsgBox& msgBox);
} // namespace AeroCoreMenu

#endif // ES_CORE_AEROCORE_MENU_H

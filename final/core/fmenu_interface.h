/***********************************************************************
* fmenu_interface.h - Interfaces for FMenu and FMenuBar                *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2026 Markus Gans                                           *
*                                                                      *
* FINAL CUT is free software; you can redistribute it and/or modify    *
* it under the terms of the GNU Lesser General Public License as       *
* published by the Free Software Foundation; either version 3 of       *
* the License, or (at your option) any later version.                  *
*                                                                      *
* FINAL CUT is distributed in the hope that it will be useful, but     *
* WITHOUT ANY WARRANTY; without even the implied warranty of           *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the        *
* GNU Lesser General Public License for more details.                  *
*                                                                      *
* You should have received a copy of the GNU Lesser General Public     *
* License along with this program.  If not, see                        *
* <http://www.gnu.org/licenses/>.                                      *
***********************************************************************/

/*       Base class             Base class
 *       ══════════             ══════════
 *
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏   ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ FMenuBarInterface ▏   ▕ FMenuInterface ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏   ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *
 */

#ifndef FMENU_INTERFACE_H
#define FMENU_INTERFACE_H

#include "final/util/fpoint.h"

namespace finalcut
{

// class forward declaration
class FKeyEvent;
class FMouseEvent;
class FWidget;


//----------------------------------------------------------------------
// class FPopupMenuCloseResult
//----------------------------------------------------------------------

struct FPopupMenuCloseResult
{
  bool click_in_menu_structure{false};
  bool is_dialog_menu{false};
};


//----------------------------------------------------------------------
// class FMenuBarInterface
//----------------------------------------------------------------------

class FMenuBarInterface
{
  public:
    virtual ~FMenuBarInterface();

    virtual auto hasActiveItem() const -> bool = 0;
    virtual void resetMenu() = 0;
    virtual auto hotkeyMenu (FKeyEvent*&) -> bool = 0;
    virtual auto asWidget() -> FWidget* = 0;
    virtual auto asWidget() const -> const FWidget* = 0;
};


//----------------------------------------------------------------------
// class FMenuInterface
//----------------------------------------------------------------------

class FMenuInterface
{
  public:
    virtual ~FMenuInterface();

    virtual auto closePopupMenu (const FPoint&) -> FPopupMenuCloseResult = 0;
    virtual void attachToSuperMenu (FWidget*) = 0;
    virtual void selectItemAndFocus (bool) = 0;
    virtual void unselectMenuItem() = 0;
    virtual void passMouseMoveEvent (const FMouseEvent&) = 0;
    virtual auto asWidget() -> FWidget* = 0;
    virtual auto asWidget() const -> const FWidget* = 0;
};

}  // namespace finalcut

#endif  // FMENU_INTERFACE_H

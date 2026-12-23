/***********************************************************************
* fmenubutton.h - Widget FMenuButton (opens an FMenu window)           *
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

/*  Inheritance diagram
 *  ═══════════════════
 *
 * ▕▔▔▔▔▔▔▔▔▔▏ ▕▔▔▔▔▔▔▔▔▔▏
 * ▕ FVTerm  ▏ ▕ FObject ▏
 * ▕▁▁▁▁▁▁▁▁▁▏ ▕▁▁▁▁▁▁▁▁▁▏
 *      ▲           ▲
 *      │           │
 *      └─────┬─────┘
 *            │
 *       ▕▔▔▔▔▔▔▔▔▔▏
 *       ▕ FWidget ▏
 *       ▕▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *       ▕▔▔▔▔▔▔▔▔▔▏
 *       ▕ FButton ▏
 *       ▕▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *     ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *     ▕ FMenuButton ▏
 *     ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

#ifndef FMENUBUTTON_H
#define FMENUBUTTON_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <memory>
#include <utility>

#include "final/core/fmenu_interface.h"
#include "final/widget/fbutton.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FMenuButton
//----------------------------------------------------------------------

class FMenuButton : public FButton
{
  public:
    // Constructor
    explicit FMenuButton (FWidget* = nullptr);

    // Destructor
    ~FMenuButton() override;

    // Accessor
    auto getClassName() const -> FString override;

    // Mutators
    void setMenu (FMenuInterface*) noexcept;
    void setText (const FString&) override;

    // Event handler
    void onMouseDown (FMouseEvent*) override;
    void onMouseUp (FMouseEvent*) override;
    void onMouseMove (FMouseEvent*) override;
    void onKeyPress (FKeyEvent*) override;
    void onAccel (FAccelEvent*) override;

  protected:
    // Method
    void initLayout() override;
    void adjustSize() override;

  private:
    // Methods
    auto needFlipping() const -> bool;
    void selectMenuItem() const;
    void setMenuPos() const;
    void passEventToMenu (const FMouseEvent& ev) const;
    void draw() override;
    void leaveMenu();
    void openMenu();

    // Data members
    FMenuInterface* menu{nullptr};
};


// FMenuButton inline functions
//----------------------------------------------------------------------
inline auto FMenuButton::getClassName() const -> FString
{ return "FMenuButton"; }

}  // namespace finalcut

#endif  // FMENUBUTTON_H


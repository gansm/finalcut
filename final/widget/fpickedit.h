/***********************************************************************
* fpickedit.h - Widget FPickEdit (a text field with a pick button)     *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                     *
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
 *      ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *      ▕ FPickEdit   ▏
 *      ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

#ifndef FPICKEDIT_H
#define FPICKEDIT_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <string>
#include <vector>

#include "final/core/fwidget.h"

namespace finalcut
{

class FLabel;

//----------------------------------------------------------------------
// class FPickEdit
//----------------------------------------------------------------------

class FPickEdit : public FWidget
{
  public:
    // A choice: the value goes in the field, the display_name is shown in the list
    struct Choice
    {
      std::string value;
      std::string display_name;
    };

    // Constructor
    explicit FPickEdit (FWidget* = nullptr);

    // Destructor
    ~FPickEdit() noexcept override;

    // Accessors
    auto getClassName() const -> FString override;
    auto getText() const -> FString;
    auto getLabelObject() const -> FLabel*;

    // Mutators
    void setText (const FString&);
    void setLabelText (const FString&);  // the label goes left of the field
    void setGeometry (const FPoint&, const FSize&, bool = true) override;
    void setChoices (const std::vector<Choice>&);
    void setPickColours (FColor, FColor);  // colours of the " ..." dots

  protected:
    void draw() override;
    void onKeyPress (FKeyEvent*) override;
    void onMouseDown (FMouseEvent*) override;
    void onMouseUp (FMouseEvent*) override;
    void onFocusIn (FFocusEvent*) override;
    void onFocusOut (FFocusEvent*) override;
    void resetColors() override;

  private:
    // Constants: the " .. " dots take the last BUTTON_WIDTH columns
    static constexpr int BUTTON_WIDTH = 4;

    // Methods
    auto textWidth() const -> int;  // columns left of the dots
    void adjustOffset();
    void adjustLabel();
    void drawPickButton();
    void cb_pick();

    // Data members
    FString             text{};
    std::size_t         cursor_pos{0};  // index in text
    std::size_t         offset{0};      // first text index shown
    FString             label_text{};
    FLabel*             label{};
    std::vector<Choice> choices{};
    FColor              pick_fg{FColor::Default};  // Default: the FButton colours
    FColor              pick_bg{FColor::Default};
    bool                pick_focus{false};  // the " .." button has the focus (Tab)
};


// FPickEdit inline functions
//----------------------------------------------------------------------
inline auto FPickEdit::getClassName() const -> FString
{ return "FPickEdit"; }

//----------------------------------------------------------------------
inline auto FPickEdit::getText() const -> FString
{ return text; }

//----------------------------------------------------------------------
inline auto FPickEdit::getLabelObject() const -> FLabel*
{ return label; }

}  // namespace finalcut

#endif  // FPICKEDIT_H

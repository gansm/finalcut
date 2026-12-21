/***********************************************************************
* fwidgetcolors.h - Set widget color theme                             *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2018-2026 Markus Gans                                      *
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

/*  Standalone class
 *  ════════════════
 *
 * ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 * ▕ FWidgetColors ▏
 * ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

#ifndef FWIDGETCOLORS_H
#define FWIDGETCOLORS_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include "final/core/fc.h"
#include "final/util/fstring.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FWidgetColors
//----------------------------------------------------------------------

class FWidgetColors
{
  public:
    // Constructor
    FWidgetColors() = default;

    // Destructor
    virtual ~FWidgetColors() noexcept;

    // Method
    virtual auto getClassName() const -> FString;
    virtual void setColorTheme() = 0;

    struct NonContextualColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
    };

    struct DialogColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor resize_fg{FColor::Default};
      FColor emphasis_fg{FColor::Default};
    };

    struct TextColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor selected_fg{FColor::Default};
      FColor selected_bg{FColor::Default};
      FColor selected_focus_fg{FColor::Default};
      FColor selected_focus_bg{FColor::Default};
    };

    struct ErrorBoxColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor emphasis_fg{FColor::Default};
    };

    struct CurrentElementColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor inc_search_fg{FColor::Default};
      FColor selected_fg{FColor::Default};
      FColor selected_bg{FColor::Default};
      FColor selected_focus_fg{FColor::Default};
      FColor selected_focus_bg{FColor::Default};
    };

    struct ListColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor selected_fg{FColor::Default};
      FColor selected_bg{FColor::Default};
    };

    struct LabelColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
      FColor hotkey_fg{FColor::Default};
      FColor hotkey_bg{FColor::Default};
      FColor emphasis_fg{FColor::Default};
      FColor ellipsis_fg{FColor::Default};
    };

    struct InputFieldColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
    };

    struct ToggleButtonColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
    };

    struct ButtonColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
      FColor hotkey_fg{FColor::Default};
    };

    struct TitleBarColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
      FColor button_fg{FColor::Default};
      FColor button_bg{FColor::Default};
      FColor button_focus_fg{FColor::Default};
      FColor button_focus_bg{FColor::Default};
    };

    struct MenuColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor inactive_fg{FColor::Default};
      FColor inactive_bg{FColor::Default};
      FColor hotkey_fg{FColor::Default};
      FColor hotkey_bg{FColor::Default};
    };

    struct StatusBarColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor focus_fg{FColor::Default};
      FColor focus_bg{FColor::Default};
      FColor separator_fg{FColor::Default};
      FColor hotkey_fg{FColor::Default};
      FColor hotkey_bg{FColor::Default};
      FColor focus_hotkey_fg{FColor::Default};
      FColor focus_hotkey_bg{FColor::Default};
    };

    struct ScrollBarColors
    {
      FColor fg{FColor::Default};
      FColor bg{FColor::Default};
      FColor button_fg{FColor::Default};
      FColor button_bg{FColor::Default};
      FColor button_inactive_fg{FColor::Default};
      FColor button_inactive_bg{FColor::Default};
    };

    // Data members
    NonContextualColors  term{};
    DialogColors         dialog{};
    TextColors           text{};
    ErrorBoxColors       error_box{};
    NonContextualColors  tooltip{};
    NonContextualColors  shadow{};
    CurrentElementColors current_element{};
    ListColors           list{};
    LabelColors          label{};
    InputFieldColors     input_field{};
    ToggleButtonColors   toggle_button{};
    ButtonColors         button{};
    TitleBarColors       title_bar{};
    MenuColors           menu{};
    StatusBarColors      status_bar{};
    ScrollBarColors      scroll_bar{};
    NonContextualColors  progress_bar{};
};

// FWidgetColors inline functions
//----------------------------------------------------------------------
inline auto FWidgetColors::getClassName() const -> FString
{ return "FWidgetColors"; }


/*  Inheritance diagram
 *  ═══════════════════
 *
 *    ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *    ▕ FWidgetColors ▏
 *    ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ FDefaultColorTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */


//----------------------------------------------------------------------
// class FDefaultColorTheme
//----------------------------------------------------------------------

class FDefaultColorTheme : public FWidgetColors
{
  public:
    // Destructor
    ~FDefaultColorTheme() noexcept override;

    // Method
    void setColorTheme() override;

  protected:
    virtual void setTermColors() = 0;
    virtual void setDialogColors() = 0;
    virtual void setTextColors() = 0;
    virtual void setErrorBoxColors() = 0;
    virtual void setTooltipColors() = 0;
    virtual void setShadowColors() = 0;
    virtual void setCurrentElementColors() = 0;
    virtual void setListColors() = 0;
    virtual void setLabelColors() = 0;
    virtual void setInputFieldColors() = 0;
    virtual void setToggleButtonColors() = 0;
    virtual void setButtonColors() = 0;
    virtual void setTitleBarColors() = 0;
    virtual void setMenuColors() = 0;
    virtual void setStatusBarColors() = 0;
    virtual void setScrollBarColors() = 0;
    virtual void setProgressBarColors() = 0;
};


/*  Inheritance diagram
 *  ═══════════════════
 *
 *    ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *    ▕ FWidgetColors ▏
 *    ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ FDefaultColorTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ default8ColorTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */


//----------------------------------------------------------------------
// class default8ColorTheme
//----------------------------------------------------------------------

class default8ColorTheme final : public FDefaultColorTheme
{
  public:
    // Constructor
    default8ColorTheme();

    // Destructor
    ~default8ColorTheme() noexcept override;

    // Method
    auto getClassName() const -> FString override;

  private:
    void setTermColors() override;
    void setDialogColors() override;
    void setTextColors() override;
    void setErrorBoxColors() override;
    void setTooltipColors() override;
    void setShadowColors() override;
    void setCurrentElementColors() override;
    void setListColors() override;
    void setLabelColors() override;
    void setInputFieldColors() override;
    void setToggleButtonColors() override;
    void setButtonColors() override;
    void setTitleBarColors() override;
    void setMenuColors() override;
    void setStatusBarColors() override;
    void setScrollBarColors() override;
    void setProgressBarColors() override;
};

// default8ColorTheme inline functions
//----------------------------------------------------------------------
inline auto default8ColorTheme::getClassName() const -> FString
{ return "default8ColorTheme"; }


/*  Inheritance diagram
 *  ═══════════════════
 *
 *     ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *     ▕ FWidgetColors ▏
 *     ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *             ▲
 *             │
 *   ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *   ▕ FDefaultColorTheme ▏
 *   ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *             ▲
 *             │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ default16ColorTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */


//----------------------------------------------------------------------
// class default16ColorTheme
//----------------------------------------------------------------------

class default16ColorTheme final : public FDefaultColorTheme
{
  public:
    // Constructor
    default16ColorTheme();

    // Destructor
    ~default16ColorTheme() noexcept override;

    // Method
    auto getClassName() const -> FString override;
    void setColorTheme() override;

  private:
    void setTermColors() override;
    void setDialogColors() override;
    void setTextColors() override;
    void setErrorBoxColors() override;
    void setTooltipColors() override;
    void setShadowColors() override;
    void setCurrentElementColors() override;
    void setListColors() override;
    void setLabelColors() override;
    void setInputFieldColors() override;
    void setToggleButtonColors() override;
    void setButtonColors() override;
    void setTitleBarColors() override;
    void setMenuColors() override;
    void setStatusBarColors() override;
    void setScrollBarColors() override;
    void setProgressBarColors() override;
};

// default16ColorTheme inline functions
//----------------------------------------------------------------------
inline auto default16ColorTheme::getClassName() const -> FString
{ return "default16ColorTheme"; }


/*  Inheritance diagram
 *  ═══════════════════
 *
 *      ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *      ▕ FWidgetColors ▏
 *      ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *              ▲
 *              │
 *    ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *    ▕ FDefaultColorTheme ▏
 *    ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *              ▲
 *              │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ default8ColorDarkTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

//----------------------------------------------------------------------
// class default8ColorDarkTheme
//----------------------------------------------------------------------

class default8ColorDarkTheme final : public FDefaultColorTheme
{
  public:
    // Constructor
    default8ColorDarkTheme();

    // Destructor
    ~default8ColorDarkTheme() noexcept override;

    // Method
    auto getClassName() const -> FString override;

  private:
    void setTermColors() override;
    void setDialogColors() override;
    void setTextColors() override;
    void setErrorBoxColors() override;
    void setTooltipColors() override;
    void setShadowColors() override;
    void setCurrentElementColors() override;
    void setListColors() override;
    void setLabelColors() override;
    void setInputFieldColors() override;
    void setToggleButtonColors() override;
    void setButtonColors() override;
    void setTitleBarColors() override;
    void setMenuColors() override;
    void setStatusBarColors() override;
    void setScrollBarColors() override;
    void setProgressBarColors() override;
};

// default8ColorDarkTheme inline functions
//----------------------------------------------------------------------
inline auto default8ColorDarkTheme::getClassName() const -> FString
{ return "default8ColorDarkTheme"; }


/*  Inheritance diagram
 *  ═══════════════════
 *
 *       ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *       ▕ FWidgetColors ▏
 *       ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *               ▲
 *               │
 *     ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *     ▕ FDefaultColorTheme ▏
 *     ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 *               ▲
 *               │
 *  ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *  ▕ default16ColorDarkTheme ▏
 *  ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

//----------------------------------------------------------------------
// class default16ColorDarkTheme
//----------------------------------------------------------------------

class default16ColorDarkTheme final : public FDefaultColorTheme
{
  public:
    // Constructor
    default16ColorDarkTheme();

    // Destructor
    ~default16ColorDarkTheme() noexcept override;

    // Method
    auto getClassName() const -> FString override;

  private:
    void setTermColors() override;
    void setDialogColors() override;
    void setTextColors() override;
    void setErrorBoxColors() override;
    void setTooltipColors() override;
    void setShadowColors() override;
    void setCurrentElementColors() override;
    void setListColors() override;
    void setLabelColors() override;
    void setInputFieldColors() override;
    void setToggleButtonColors() override;
    void setButtonColors() override;
    void setTitleBarColors() override;
    void setMenuColors() override;
    void setStatusBarColors() override;
    void setScrollBarColors() override;
    void setProgressBarColors() override;
};

// default16ColorDarkTheme inline functions
//----------------------------------------------------------------------
inline auto default16ColorDarkTheme::getClassName() const -> FString
{ return "default16ColorDarkTheme"; }

}  // namespace finalcut

#endif  // FWIDGETCOLORS_H

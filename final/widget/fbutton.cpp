/***********************************************************************
* fbutton.cpp - Widget FButton                                         *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2012-2026 Markus Gans                                      *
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

#include <utility>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/vterm/fcolorpair.h"
#include "final/widget/fbutton.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FButton
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FButton::FButton(FWidget* parent)
  : FWidget{parent}
{
  init();
}

//----------------------------------------------------------------------
FButton::FButton (FString&& txt, FWidget* parent)
  : FWidget{parent}
  , text{std::move(txt)}
{
  init();
}

//----------------------------------------------------------------------
FButton::~FButton()  // destructor
{
  FButton::delAccelerator(this);
  delOwnTimers();
}

// FButton operator
//----------------------------------------------------------------------
auto FButton::operator = (const FString& s) -> FButton&
{
  setText(s);
  return *this;
}

// public methods of FButton
//----------------------------------------------------------------------
void FButton::setForegroundColor (FColor color)
{
  FWidget::setForegroundColor(color);
  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::setBackgroundColor (FColor color)
{
  FWidget::setBackgroundColor(color);
  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::setHotkeyForegroundColor (FColor color)
{
  // valid colors -1..254
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    button_hotkey_fg = color;
}

//----------------------------------------------------------------------
void FButton::setFocusForegroundColor (FColor color)
{
  // valid colors -1..254
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    button_focus_fg = color;

  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::setFocusBackgroundColor (FColor color)
{
  // valid colors -1..254
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    button_focus_bg = color;

  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::setInactiveForegroundColor (FColor color)
{
  // valid colors -1..254
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    button_inactive_fg = color;

  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::setInactiveBackgroundColor (FColor color)
{
  // valid colors -1..254
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    button_inactive_bg = color;

  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::resetColors()
{
  const auto& wc_button = getColorTheme()->button;
  FButton::setForegroundColor (wc_button.fg);
  FButton::setBackgroundColor (wc_button.bg);
  FButton::setHotkeyForegroundColor (wc_button.hotkey_fg);
  FButton::setFocusForegroundColor (wc_button.focus_fg);
  FButton::setFocusBackgroundColor (wc_button.focus_bg);
  FButton::setInactiveForegroundColor (wc_button.inactive_fg);
  FButton::setInactiveBackgroundColor (wc_button.inactive_bg);
  FWidget::resetColors();
}

//----------------------------------------------------------------------
void FButton::setNoUnderline (bool state)
{
  setFlags().feature.no_underline = state;
}

//----------------------------------------------------------------------
void FButton::unsetNoUnderline()
{
  setNoUnderline(false);
}

//----------------------------------------------------------------------
void FButton::setEnable (bool state)
{
  FWidget::setEnable(state);

  if ( state )
    setHotkeyAccelerator();
  else
    delAccelerator();

  updateButtonColor();
}

//----------------------------------------------------------------------
void FButton::unsetEnable()
{
  setEnable(false);
}

//----------------------------------------------------------------------
void FButton::setDisable()
{
  setEnable(false);
}

//----------------------------------------------------------------------
void FButton::setFlat (bool state)
{
  setFlags().feature.flat = state;
}

//----------------------------------------------------------------------
void FButton::unsetFlat()
{
  setFlat(false);
}

//----------------------------------------------------------------------
void FButton::setShadow (bool state)
{
  setWidgetShadow(this, state);
}

//----------------------------------------------------------------------
void FButton::unsetShadow()
{
  setShadow(false);
}

//----------------------------------------------------------------------
void FButton::setDown (bool state)
{
  if ( button_down == state )
    return;

  button_down = state;
  redraw();
}

//----------------------------------------------------------------------
void FButton::setUp()
{
  setDown(false);
}

//----------------------------------------------------------------------
void FButton::setClickAnimation(bool state)
{
  click_animation = state;
}

//----------------------------------------------------------------------
void FButton::unsetClickAnimation()
{
  setClickAnimation(false);
}

//----------------------------------------------------------------------
void FButton::setText (const FString& txt)
{
  text.setString(txt);
  detectHotkey();
}

//----------------------------------------------------------------------
void FButton::hide()
{
  const auto& parent_widget = getParentWidget();
  FWidget::hide();

  if ( parent_widget )
  {
    FColor fg = parent_widget->getForegroundColor();
    FColor bg = parent_widget->getBackgroundColor();
    setColor (fg, bg);
  }
  else
  {
    const auto& wc_dialog = getColorTheme()->dialog;
    FColor fg = wc_dialog.fg;
    FColor bg = wc_dialog.bg;
    setColor (fg, bg);
  }

  const std::size_t s = hasShadow() ? 1 : 0;
  const std::size_t f = isFlat() ? 1 : 0;
  const std::size_t size = getWidth() + s + (f << 1u);
  const std::size_t height = getHeight() + s + (f << 1u);

  if ( size == 0 || height <= 0 )
    return;

  const FString spaces{size, L' '};

  for (std::size_t y{0}; y < height; y++)
  {
    print() << FPoint{1 - int(f), 1 + int(y) - int(f)} << spaces;
  }
}

//----------------------------------------------------------------------
void FButton::onKeyPress (FKeyEvent* ev)
{
  if ( ! isEnabled() )
    return;

  const FKey key = ev->key();

  if ( isEnterKey(key) || key == FKey::Space )
  {
    if ( click_animation )
    {
      setDown();
      addTimer(click_time);
    }

    processClick();
    ev->accept();
  }
}

//----------------------------------------------------------------------
void FButton::onMouseDown (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
  {
    setUp();
    return;
  }

  setWidgetFocus(this);
  const FPoint tPos{ev->getTermPos()};

  if ( getTermGeometry().contains(tPos) )
    setDown();
}

//----------------------------------------------------------------------
void FButton::onMouseUp (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
    return;

  if ( button_down )
  {
    setUp();

    if ( getTermGeometry().contains(ev->getTermPos()) )
      processClick();
  }
}

//----------------------------------------------------------------------
void FButton::onMouseMove (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
    return;

  const FPoint tPos{ev->getTermPos()};

  if ( click_animation )
  {
    if ( getTermGeometry().contains(tPos) )
      setDown();
    else
      setUp();
  }
}

//----------------------------------------------------------------------
void FButton::onWheel (FWheelEvent*)
{
  setUp();
}

//----------------------------------------------------------------------
void FButton::onTimer (FTimerEvent* ev)
{
  delTimer(ev->getTimerId());
  setUp();
}

//----------------------------------------------------------------------
void FButton::onAccel (FAccelEvent* ev)
{
  if ( ! isEnabled() )
    return;

  if ( ! hasFocus() )
  {
    auto focused_widget = ev->focusedWidget();

    if ( focused_widget && focused_widget->isWidget() )
    {
      setFocus();
      focused_widget->redraw();

      if ( click_animation )
        setDown();
      else
        redraw();

      drawStatusBarMessage();
    }
  }
  else if ( click_animation )
    setDown();

  if ( click_animation )
    addTimer(click_time);

  processClick();
  ev->accept();
}

//----------------------------------------------------------------------
void FButton::onFocusIn (FFocusEvent* in_ev)
{
  updateButtonColor();
  FWidget::onFocusIn(in_ev);
}

//----------------------------------------------------------------------
void FButton::onFocusOut (FFocusEvent* out_ev)
{
  updateButtonColor();
  FWidget::onFocusOut(out_ev);
}

// protected methods of FButton
//----------------------------------------------------------------------
void FButton::draw()
{
  initializeDrawing();

  // Click animation preprocessing
  indent = clickAnimationIndent (getParentWidget());

  // Clear right margin after animation
  clearRightMargin (getParentWidget());

  // Disable reverse text mode for an active or focused button
  handleMonochromeBackground();

  // Draw a flat border with the newfont
  drawFlatBorder();

  FString button_text{};
  hotkeypos = finalcut::getHotkeyPos(text, button_text);

  if ( hotkeypos != NOT_SET )
    column_width--;

  vcenter_offset = getHeight() >= 2 ? (getHeight() - 1) / 2 : 0;

  // Print left margin
  drawMarginLeft();

  // Print button text line
  drawButtonTextLine(button_text);

  // Print right margin
  drawMarginRight();

  // Print top and bottom button background
  drawTopBottomBackground();

  // Draw button shadow
  drawShadow();

  finalizingDrawing();
  updateStatusBar (this);
}

// private methods of FButton
//----------------------------------------------------------------------
void FButton::init()
{
  const auto& wc_button = getColorTheme()->button;
  button_fg = wc_button.fg;
  button_bg = wc_button.bg;
  FButton::resetColors();
  setShadow();

  if ( ! text.isEmpty() )
    detectHotkey();
}

//----------------------------------------------------------------------
void FButton::setHotkeyAccelerator()
{
  setHotkeyViaString (this, text);
}

//----------------------------------------------------------------------
inline void FButton::detectHotkey()
{
  if ( isEnabled() )
  {
    FButton::delAccelerator(this);
    setHotkeyAccelerator();
  }
}

//----------------------------------------------------------------------
inline auto FButton::clickAnimationIndent (const FWidget* parent_widget) -> std::size_t
{
  if ( ! button_down || ! click_animation )
    return 0;

  // noshadow + indent one character to the right
  if ( getFlags().feature.flat )
    clearFlatBorder(this);
  else if ( hasShadow() )
    clearBlockShadow(this);

  if ( parent_widget )
    setColor ( parent_widget->getForegroundColor()
             , parent_widget->getBackgroundColor() );

  for (auto y{1}; y <= int(getHeight()); y++)
  {
    print() << FPoint{1, y} << ' ';  // clear one left █
  }

  return 1;
}

//----------------------------------------------------------------------
inline void FButton::clearRightMargin (const FWidget* parent_widget)
{
  if ( button_down || FVTerm::getFOutput()->isNewFont() )
    return;

  // Restore the right background after button down
  if ( parent_widget )
    setColor ( parent_widget->getForegroundColor()
             , parent_widget->getBackgroundColor() );

  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  for (auto y{1}; y <= int(getHeight()); y++)
  {
    if ( is_monochrome )
      setReverse(true);  // Light background

    print() << FPoint{1 + int(getWidth()), y} << ' ';  // clear right

    if ( getFlags().feature.active && is_monochrome )
      setReverse(false);  // Dark background
  }
}

//----------------------------------------------------------------------
inline void FButton::drawMarginLeft()
{
  // Print left margin

  setColor (getForegroundColor(), button_bg);

  for (std::size_t y{0}; y < getHeight(); y++)
  {
    print() << FPoint{1 + int(indent), 1 + int(y)};

    if ( FVTerm::getFOutput()->isMonochrome()
      && active_focus && y == vcenter_offset )
      print (UniChar::BlackRightPointingPointer);  // ►
    else
      print (space_char);  // full block █
  }
}

//----------------------------------------------------------------------
inline void FButton::drawMarginRight()
{
  // Print right margin

  for (std::size_t y{0}; y < getHeight(); y++)
  {
    print() << FPoint{int(getWidth() + indent), 1 + int(y)};

    if ( FVTerm::getFOutput()->isMonochrome()
      && active_focus && y == vcenter_offset )
      print (UniChar::BlackLeftPointingPointer);   // ◄
    else
      print (space_char);  // full block █
  }
}

//----------------------------------------------------------------------
inline void FButton::drawTopBottomBackground()
{
  // Print top and bottom button background

  if ( getHeight() < 2 )
    return;

  for (std::size_t y{0}; y < vcenter_offset; y++)
  {
    print() << FPoint{2 + int(indent), 1 + int(y)};

    for (std::size_t x{1}; x < getWidth() - 1; x++)
      print (space_char);  // █
  }

  for (std::size_t y{vcenter_offset + 1}; y < getHeight(); y++)
  {
    print() << FPoint{2 + int(indent), 1 + int(y)};

    for (std::size_t x{1}; x < getWidth() - 1; x++)
      print (space_char);  // █
  }
}

//----------------------------------------------------------------------
inline void FButton::printLeadingSpaces (std::size_t& pos)
{
  if ( getWidth() < column_width + 1 )  // Calculate center offset
    center_offset = 0;
  else
    center_offset = (getWidth() - column_width - 1) / 2;

  for (pos = 0; pos < center_offset; pos++)  // Print leading spaces
    print (space_char);  // █
}

//----------------------------------------------------------------------
void FButton::setCursorPositionOnButton()
{
  if ( hotkeypos == NOT_SET )  // Set cursor position
    setCursorPos ({ 2 + int(center_offset)
                  , 1 + int(vcenter_offset) });  // first character
  else
    setCursorPos ({ 2 + int(center_offset + hotkeypos)
                  , 1 + int(vcenter_offset) });  // hotkey
}

//----------------------------------------------------------------------
inline void FButton::modifyStyle() const
{
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( ! getFlags().feature.active && is_monochrome )
    setReverse(true);  // Light background

  if ( active_focus
    && (is_monochrome || FVTerm::getFOutput()->getMaxColor() < 16) )
  {
    setBold();
  }
}

//----------------------------------------------------------------------
inline void FButton::printButtonText ( const FString& button_text
                                     , std::size_t& pos )
{
  std::size_t idx{0};
  std::size_t columns{0};

  while ( hasMoreCharacter(pos, columns) )
  {
    if ( idx == hotkeypos && getFlags().feature.active )
    {
      setHotkeyStyle();
      print (button_text[idx]);  // Print hotkey character
      resetHotkeyStyle();
    }
    else
    {
      print (button_text[idx]);  // Print button character
    }

    const auto char_width = getColumnWidth(button_text[idx]);
    columns += char_width;
    pos += char_width;
    idx++;
  }
}

//----------------------------------------------------------------------
inline auto FButton::hasMoreCharacter (std::size_t pos, std::size_t columns) const -> bool
{
  return pos < center_offset + column_width
      && columns + 2 < getWidth();
}

//----------------------------------------------------------------------
inline void FButton::setHotkeyStyle() const
{
  // Modify colors and style on the hotkey position
  setColor (button_hotkey_fg, button_bg);

  if ( ! active_focus && FVTerm::getFOutput()->getMaxColor() < 16 )
    setBold();

  if ( ! getFlags().feature.no_underline )
    setUnderline();
}

//----------------------------------------------------------------------
inline void FButton::resetHotkeyStyle() const
{
  // Reset style and color after the hotkey position
  if ( ! active_focus && FVTerm::getFOutput()->getMaxColor() < 16 )
    unsetBold();

  if ( ! getFlags().feature.no_underline )
    unsetUnderline();

  setColor (button_fg, button_bg);
}

//----------------------------------------------------------------------
inline void FButton::printEllipsis()
{
  if ( column_width + 1 >= getWidth() )
    print() << FPoint{int(getWidth() + indent) - 2, 1} << "..";
}

//----------------------------------------------------------------------
inline void FButton::resetStyle() const
{
  if ( active_focus && (FVTerm::getFOutput()->isMonochrome()
                     || FVTerm::getFOutput()->getMaxColor() < 16) )
    unsetBold();
}

//----------------------------------------------------------------------
inline void FButton::printTrailingSpaces()
{
  const auto start = center_offset + column_width;

  for (std::size_t pos = start; pos < getWidth() - 2; pos++)
    print (space_char);  // █
}

//----------------------------------------------------------------------
inline void FButton::drawButtonTextLine (const FString& button_text)
{
  std::size_t pos{};

  // Set initial cursor position and text color
  print() << FPoint{2 + int(indent), 1 + int(vcenter_offset)}
          << FColorPair{button_fg, button_bg};

  printLeadingSpaces (pos);
  setCursorPositionOnButton();
  modifyStyle();  // Modify style for monochrome or low color terminal
  printButtonText (button_text, pos);
  printEllipsis();  // Print ellipsis if necessary
  resetStyle();  // Reset style for monochrome or low color terminal
  printTrailingSpaces();
}

//----------------------------------------------------------------------
inline void FButton::initializeDrawing()
{
  column_width = getColumnWidth(text);
  space_char = getSpaceChar();
  active_focus = getFlags().feature.active && getFlags().focus.focus;

  if ( FVTerm::getFOutput()->isMonochrome() )
    setReverse(true);  // Light background
}

//----------------------------------------------------------------------
inline void FButton::finalizingDrawing() const
{
  if ( FVTerm::getFOutput()->isMonochrome() )
    setReverse(false);  // Dark background
}

//----------------------------------------------------------------------
inline auto FButton::getSpaceChar() const -> wchar_t
{
  if ( FVTerm::getFOutput()->isMonochrome()
    && ! getFlags().feature.active )
    return wchar_t(UniChar::MediumShade);  // ▒ simulates greyed out at monochrome

  return L' ';
}

//----------------------------------------------------------------------
inline void FButton::handleMonochromeBackground() const
{
  if ( FVTerm::getFOutput()->isMonochrome()
    && (getFlags().feature.active || getFlags().focus.focus) )
    setReverse(false);  // Dark background
}

//----------------------------------------------------------------------
inline void FButton::drawFlatBorder()
{
  if ( getFlags().feature.flat && ! button_down )
    finalcut::drawFlatBorder(this);
}

//----------------------------------------------------------------------
inline void FButton::drawShadow()
{
  if ( getFlags().shadow.shadow
    && ! getFlags().feature.flat
    && ! button_down )
  {
    finalcut::drawShadow(this);
  }
}

//----------------------------------------------------------------------
void FButton::updateButtonColor()
{
  if ( ! isEnabled() )  // inactive
  {
    button_fg = button_inactive_fg;
    button_bg = button_inactive_bg;
  }
  else if ( hasFocus() )
  {
    button_fg = button_focus_fg;
    button_bg = button_focus_bg;
  }
  else  // active
  {
    button_fg = getForegroundColor();
    button_bg = getBackgroundColor();
  }
}

//----------------------------------------------------------------------
void FButton::processClick() const
{
  emitCallback("clicked");
}

}  // namespace finalcut

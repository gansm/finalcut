/***********************************************************************
* fdialog_draw.cpp - Title bar, border, and shadow drawing             *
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

#include "final/core/fwidgetcolors.h"
#include "final/dialog/fdialog.h"
#include "final/widget/fstatusbar.h"
#include "final/widget/ftooltip.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDialog
//----------------------------------------------------------------------

// protected methods of FDialog
//----------------------------------------------------------------------
void FDialog::draw()
{
  if ( ! getMoveResizeWindow() )
  {
    delete tooltip;
    tooltip = nullptr;
  }

  // Fill the isMonochrome
  setColor();
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(true);

  clearRegion();
  drawBorder();
  drawTitleBar();
  setCursorPos({2, int(getHeight()) - 1});

  if ( getFlags().shadow.shadow )
    drawDialogShadow();

  if ( is_monochrome )
    setReverse(false);
}

//----------------------------------------------------------------------
void FDialog::drawDialogShadow()
{
  if ( ! isMinimized() )
    drawWindowShadow();
}


// private methods of FDialog
//----------------------------------------------------------------------
void FDialog::drawBorder()
{
  if ( ! hasBorder() )
    return;

  if ( (getMoveResizeWindow() == this || ! position_data.resize_click_pos.isOrigin())
    && ! isZoomed() )
  {
    const auto& wc_dialog = getColorTheme()->dialog;
    setColor (wc_dialog.resize_fg, getBackgroundColor());
  }
  else
    setColor();

  FRect box{{1, 2}, getSize()};
  box.scaleBy(0, -1);

  if ( FVTerm::getFOutput()->isNewFont() )
    drawWindowNewFontUShapedBorder(box);  // Draw a newfont U-shaped frame
  else
    drawWindowBorder(box);
}

//----------------------------------------------------------------------
void FDialog::drawTitleBar()
{
  print() << FPoint{1, 1};
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
  {
    if ( isWindowActive() )
      setReverse(false);
    else
      setReverse(true);
  }

  if ( title_bar.buttons )
  {
    drawBarButton();       // Draw the title button
    drawTextBar();         // Print the text bar
    drawMinimizeButton();  // Draw the minimize button
    drawZoomButton();      // Draw the zoom/unzoom button
    drawCloseButton();     // Draw the window close button
  }
  else
    drawTextBar();         // Print the text bar

  if ( is_monochrome )
    setReverse(false);

#if DEBUG
  if ( PRINT_WIN_NUMBER )
  {
    // Print the number of window in stack
    print() << FPoint{int(getWidth()) - 2, 1};
    printf ("(%d)", getWindowLayer(this));
  }
#endif  // DEBUG
}

//----------------------------------------------------------------------
void FDialog::drawBarButton()
{
  // Print the title button
  const auto& wc_title_bar = getColorTheme()->title_bar;

  if ( dialog_menu.menu && dialog_menu.menu->isShown() )
    setColor (wc_title_bar.button_focus_fg, wc_title_bar.button_focus_bg);
  else
    setColor (wc_title_bar.button_fg, wc_title_bar.button_bg);

  if ( FVTerm::getFOutput()->isNewFont() )
  {
    print (finalcut::NF_menu_button);
  }
  else if ( FVTerm::getFOutput()->isMonochrome() )
  {
    print ('[');

    if ( dialog_menu.menuitem )
      print (dialog_menu.menuitem->getText());
    else
      print ('-');

    print (']');
  }
  else
  {
    print (' ');

    if ( dialog_menu.menuitem )
      print (dialog_menu.menuitem->getText());
    else
      print ('-');

    print (' ');
  }
}

//----------------------------------------------------------------------
void FDialog::drawZoomButton()
{
  // Draw the zoom/unzoom button

  if ( ! isResizable() )
    return;

  const auto& wc_title_bar = getColorTheme()->title_bar;

  if ( title_bar.zoom_button_pressed )
    setColor (wc_title_bar.button_focus_fg, wc_title_bar.button_focus_bg);
  else
    setColor (wc_title_bar.button_fg, wc_title_bar.button_bg);

  if ( isZoomed() )
    printRestoreSizeButton();
  else
    printZoomedButton();
}

//----------------------------------------------------------------------
void FDialog::drawMinimizeButton()
{
  // Draw the minimize/unminimize button

  if ( ! isMinimizable() )
    return;

  const auto& wc_title_bar = getColorTheme()->title_bar;

  if ( title_bar.minimize_button_pressed )
    setColor (wc_title_bar.button_focus_fg, wc_title_bar.button_focus_bg);
  else
    setColor (wc_title_bar.button_fg, wc_title_bar.button_bg);

  printMinimizeButton();
}

//----------------------------------------------------------------------
void FDialog::drawCloseButton()
{
  // Draw the window close button

  if ( ! title_bar.show_close_button )
    return;

  const auto& wc_title_bar = getColorTheme()->title_bar;

  if ( title_bar.close_button_pressed )
    setColor (wc_title_bar.button_focus_fg, wc_title_bar.button_focus_bg);
  else
    setColor (wc_title_bar.button_fg, wc_title_bar.button_bg);

  printCloseButton();
}

//----------------------------------------------------------------------
inline void FDialog::printRestoreSizeButton()
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    print (finalcut::NF_button_down);
  }
  else
  {
    if ( FVTerm::getFOutput()->isMonochrome() )
    {
      print ('[');
      print (UniChar::BlackDiamondSuit);  // ◆
      print (']');
    }
    else
    {
      print (' ');
      print (UniChar::BlackDiamondSuit);  // ◆
      print (' ');
    }
  }
}

//----------------------------------------------------------------------
inline void FDialog::printZoomedButton()
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    print (finalcut::NF_button_up);
  }
  else
  {
    if ( FVTerm::getFOutput()->isMonochrome() )
    {
      print ('[');
      print (UniChar::BlackUpPointingTriangle);  // ▲
      print (']');
    }
    else
    {
      print (' ');
      print (UniChar::BlackUpPointingTriangle);  // ▲
      print (' ');
    }
  }
}

//----------------------------------------------------------------------
inline void FDialog::printMinimizeButton()
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    print (finalcut::NF_button_down);
  }
  else
  {
    if ( FVTerm::getFOutput()->isMonochrome() )
    {
      print ('[');
      print (UniChar::BlackDownPointingTriangle);  // ▼
      print (']');
    }
    else
    {
      print (' ');
      print (UniChar::BlackDownPointingTriangle);  // ▼
      print (' ');
    }
  }
}

//----------------------------------------------------------------------
inline void FDialog::printCloseButton()
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    print (finalcut::NF_button_close);
  }
  else
  {
    if ( FVTerm::getFOutput()->isMonochrome() )
    {
      print ('[');
      print (UniChar::Times);  // ×
      print (']');
    }
    else
    {
      print (' ');
      print (UniChar::Times);  // ×
      print (' ');
    }
  }
}

//----------------------------------------------------------------------
void FDialog::drawTextBar()
{
  // Fill with spaces (left of the title)

  const auto width = getWidth();
  const auto menu_btn = getMenuButtonWidth();
  const auto zoom_btn = getZoomButtonWidth();
  const auto minimize_btn = getMinimizeButtonWidth();
  const auto close_btn = getCloseButtonWidth();
  const auto tb_width = width - menu_btn - minimize_btn
                      - zoom_btn - close_btn;
  auto text_width = getColumnWidth(tb_text);
  const auto non_space_width = text_width + menu_btn + minimize_btn
                             + zoom_btn + close_btn;
  const std::size_t leading_space = width > non_space_width
                                  ? (tb_width - text_width) / 2
                                  : 0;

  if ( FVTerm::getFOutput()->getMaxColor() < 16 )
    setBold();

  setTextBarColors();
  printSpace(leading_space);  // Print leading whitespace
  printTitleBarText (text_width, tb_width);  // Print title bar text
  const std::size_t trailing_space = width - leading_space - text_width
                                   - menu_btn - minimize_btn - zoom_btn
                                   - close_btn;
  printSpace(trailing_space);  // Print trailing whitespace

  if ( FVTerm::getFOutput()->getMaxColor() < 16 )
    unsetBold();
}

//----------------------------------------------------------------------
inline void FDialog::setTextBarColors() const
{
  const auto& wc_title_bar = getColorTheme()->title_bar;

  if ( isWindowActive() || (dialog_menu.menu && dialog_menu.menu->isShown()) )
    setColor (wc_title_bar.fg, wc_title_bar.bg);
  else
    setColor (wc_title_bar.inactive_fg, wc_title_bar.inactive_bg);
}

//----------------------------------------------------------------------
inline void FDialog::printSpace (std::size_t leading_space)
{
  if ( leading_space > 0 )
    print (FString(leading_space, L' '));
}

//----------------------------------------------------------------------
void FDialog::printTitleBarText ( std::size_t& text_width
                                , std::size_t tb_width )
{
  if ( tb_text.isEmpty() )
    return;

  if ( text_width <= tb_width )
    print (tb_text);
  else
  {
    // Print ellipsis
    const auto len = getLengthFromColumnWidth (tb_text, tb_width - 2);
    print (tb_text.left(len));
    print ("..");
    text_width = len + 2;
  }
}

//----------------------------------------------------------------------
void FDialog::clearStatusBar() const
{
  if ( auto* sbar = getStatusBar() )
  {
    sbar->clearMessage();
    sbar->drawMessage();
  }
}

//----------------------------------------------------------------------
void FDialog::redrawStatusBarMessage() const
{
  if ( auto* sbar = getStatusBar() )
    sbar->drawMessage();
}

//----------------------------------------------------------------------
void FDialog::restoreNonCoveredTerminalRegions (const scaleGeometry& geo) const
{
  // Restore the right region
  if ( geo.dw > 0 )
    restoreVTerm ( { geo.x + int(geo.new_width)
                   , geo.y
                   , std::size_t(geo.dw)
                   , geo.old_height } );

  // Restore the bottom region
  if ( geo.dh > 0 )
    restoreVTerm ( { geo.x
                   , geo.y + int(geo.new_height)
                   , geo.old_width
                   , std::size_t(geo.dh) } );
}

//----------------------------------------------------------------------
auto FDialog::getMenuButtonWidth() const -> std::size_t
{
  return title_bar.buttons ? 3 : 0;
}

//----------------------------------------------------------------------
auto FDialog::getZoomButtonWidth() const -> std::size_t
{
  if ( title_bar.buttons && isResizable() )
    return FVTerm::getFOutput()->isNewFont() ? 2 : 3;

  return 0;
}

//----------------------------------------------------------------------
auto FDialog::getMinimizeButtonWidth() const -> std::size_t
{
  if ( title_bar.buttons && isMinimizable() )
    return FVTerm::getFOutput()->isNewFont() ? 2 : 3;

  return 0;
}

//----------------------------------------------------------------------
auto FDialog::getCloseButtonWidth() const -> std::size_t
{
  if ( title_bar.buttons && title_bar.show_close_button )
    return FVTerm::getFOutput()->isNewFont() ? 2 : 3;

  return 0;
}

}  // namespace finalcut

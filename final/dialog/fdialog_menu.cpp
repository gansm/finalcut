/***********************************************************************
* fdialog_menu.cpp - Dialog menu and title bar buttons                 *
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

#include "final/dialog/fdialog.h"
#include "final/util/flog.h"
#include "final/widget/fcombobox.h"  // for closeOpenComboBox

namespace finalcut
{

//----------------------------------------------------------------------
// class FDialog
//----------------------------------------------------------------------

namespace
{

auto addDialogMenuItem ( FMenuItem*& item
                       , FMenu* parent
                       , std::function<void()>  callback ) -> bool
{
  try
  {
    item = new FMenuItem (parent);
  }
  catch (const std::bad_alloc&)
  {
    badAllocOutput ("FMenuItem");
    return false;
  }

  item->addCallback ("clicked", std::move(callback));
  return true;
}

}  // namespace

// private methods of FDialog
//----------------------------------------------------------------------
void FDialog::initDialogMenu()
{
  // Create the dialog Menu (access via Shift-F10 or Ctrl-^)

  try
  {
    dialog_menu.menu = new FMenu ("-", this);
  }
  catch (const std::bad_alloc&)
  {
    badAllocOutput ("FMenu");
    return;
  }

  FPoint p{getPos()};
  p.y_ref()++;
  dialog_menu.menu->setPos(p);
  dialog_menu.menuitem = dialog_menu.menu->getItem();
  dialog_menu.menuitem->ignorePadding();
  dialog_menu.menuitem->unsetFocusable();
  initMoveSizeMenuItem (dialog_menu.menu);  // Add the move/size menu item
  initZoomMenuItem (dialog_menu.menu);      // Add the zoom menu item
  initMinimizeMenuItem (dialog_menu.menu);  // Add the minimize menu item
  initCloseMenuItem (dialog_menu.menu);     // Add the close menu item
}

//----------------------------------------------------------------------
void FDialog::initMoveSizeMenuItem (FMenu* menu)
{
  auto result = addDialogMenuItem ( dialog_menu.move_size_item
                                  , menu
                                  , [this] () { cb_move(); } );

  if ( result )
    setMoveSizeItem();
}

//----------------------------------------------------------------------
void FDialog::initZoomMenuItem (FMenu* menu)
{
  auto result = addDialogMenuItem ( dialog_menu.zoom_item
                                  , menu
                                  , [this] () { cb_zoom(); } );

  if ( result )
  {
    setZoomItem();
    dialog_menu.zoom_item->setDisable();
  }
}

//----------------------------------------------------------------------
void FDialog::initMinimizeMenuItem (FMenu* menu)
{
  auto result = addDialogMenuItem ( dialog_menu.minimize_item
                                  , menu
                                  , [this] () { cb_minimize(); } );

  if ( result )
  {
    setMinimizeItem();
    dialog_menu.minimize_item->setDisable();
  }
}

//----------------------------------------------------------------------
void FDialog::initCloseMenuItem (FMenu* menu)
{
  auto result = addDialogMenuItem ( dialog_menu.close_item
                                  , menu
                                  , [this] () { cb_close(); } );
  if ( result )
  {
    dialog_menu.close_item->setText ("&Close");
    dialog_menu.close_item->setStatusBarMessage ("Close this window");
  }
}

//----------------------------------------------------------------------
void FDialog::leaveMenu()
{
  dialog_menu.menu->unselectItem();
  dialog_menu.menu->hide();
  activateWindow();
  raiseWindow();

  if ( getWindowFocusWidget() )
    getWindowFocusWidget()->setFocus();

  redraw();
  drawStatusBarMessage();
}

//----------------------------------------------------------------------
void FDialog::openMenu()
{
  // Open the title bar menu
  if ( ! dialog_menu.menu )
    return;

  if ( dialog_menu.menu->isShown() )
  {
    leaveMenu();
    drawTitleBar();
  }
  else
  {
    finalcut::closeOpenComboBox();
    setOpenMenu(dialog_menu.menu);
    FPoint pos{getPos()};
    pos.y_ref()++;
    dialog_menu.menu->setPos (pos);
    dialog_menu.menu->setVisible();
    dialog_menu.menu->show();
    dialog_menu.menu->raiseWindow();
    dialog_menu.menu->redraw();
    drawTitleBar();
  }
}

//----------------------------------------------------------------------
void FDialog::selectFirstMenuItem()
{
  // Focus to the first enabled menu item
  dialog_menu.menu->selectFirstItem();
  auto first_item = dialog_menu.menu->getSelectedItem();

  if ( first_item )
    first_item->setFocus();

  dialog_menu.menu->redraw();
  drawStatusBarMessage();
}

//----------------------------------------------------------------------
void FDialog::setMoveSizeItem()
{
  if ( isResizable() )
  {
    dialog_menu.move_size_item->setText ("&Move/Size");
    dialog_menu.move_size_item->setStatusBarMessage ("Change the window position or size");
  }
  else
  {
    dialog_menu.move_size_item->setText ("&Move");
    dialog_menu.move_size_item->setStatusBarMessage ("Change the window position");
  }
}

//----------------------------------------------------------------------
void FDialog::setZoomItem()
{
  if ( isZoomed() )
  {
    dialog_menu.zoom_item->setText ("&Unzoom");
    dialog_menu.zoom_item->setStatusBarMessage ("Restore the window size");
    dialog_menu.move_size_item->setDisable();
  }
  else
  {
    dialog_menu.zoom_item->setText ("&Zoom");
    dialog_menu.zoom_item->setStatusBarMessage ("Enlarge the window to the entire desktop");
    dialog_menu.move_size_item->setEnable();
  }
}

//----------------------------------------------------------------------
void FDialog::setMinimizeItem()
{
  if ( isMinimized() )
  {
    dialog_menu.minimize_item->setText ("&Unminimize");
    dialog_menu.minimize_item->setStatusBarMessage ("Restore the original window size");
  }
  else
  {
    dialog_menu.minimize_item->setText ("&Minimize");
    dialog_menu.minimize_item->setStatusBarMessage ("Minimizes the window");
  }

  if ( getFlags().shadow.shadow )
    drawDialogShadow();
}

//----------------------------------------------------------------------
void FDialog::activateMinimizeButton (const MouseStates& ms)
{
  if ( ! isMouseOverMinimizeButton(ms) )
    return;

  title_bar.minimize_button_pressed = true;
  title_bar.minimize_button_active = true;
  title_bar.zoom_button_pressed = false;
  title_bar.zoom_button_active = false;
  title_bar.close_button_pressed = false;
  title_bar.close_button_active = false;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::deactivateMinimizeButton()
{
  if ( ! title_bar.minimize_button_pressed
    && ! title_bar.minimize_button_active )
    return;

  title_bar.minimize_button_pressed = false;
  title_bar.minimize_button_active = false;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::leaveMinimizeButton (const MouseStates& ms)
{
  bool minimize_button_pressed_before = title_bar.minimize_button_pressed;
  title_bar.minimize_button_pressed = isMouseOverMinimizeButton(ms)
                                   && title_bar.minimize_button_active;

  if ( minimize_button_pressed_before != title_bar.minimize_button_pressed )
    drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::pressMinimizeButton (const MouseStates& ms)
{
  if ( ! isMouseOverMinimizeButton(ms)
    || ! title_bar.minimize_button_pressed )
    return;

  // Zoom to maximum or restore the window size
  minimizeWindow();
  setMinimizeItem();
  title_bar.minimize_button_active = false;
}

//----------------------------------------------------------------------
void FDialog::activateZoomButton (const MouseStates& ms)
{
  if ( ! isMouseOverZoomButton(ms) )
    return;

  title_bar.minimize_button_pressed = false;
  title_bar.minimize_button_active = false;
  title_bar.zoom_button_pressed = true;
  title_bar.zoom_button_active = true;
  title_bar.close_button_pressed = false;
  title_bar.close_button_active = false;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::deactivateZoomButton()
{
  if ( ! title_bar.zoom_button_pressed && ! title_bar.zoom_button_active )
    return;

  title_bar.zoom_button_pressed = false;
  title_bar.zoom_button_active = false;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::leaveZoomButton (const MouseStates& ms)
{
  bool zoom_button_pressed_before = title_bar.zoom_button_pressed;
  title_bar.zoom_button_pressed = isMouseOverZoomButton(ms)
                               && title_bar.zoom_button_active;

  if ( zoom_button_pressed_before != title_bar.zoom_button_pressed )
    drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::pressZoomButton (const MouseStates& ms)
{
  if ( ! isMouseOverZoomButton(ms) || ! title_bar.zoom_button_pressed )
    return;

  // Zoom to maximum or restore the window size
  zoomWindow();
  setZoomItem();
  title_bar.zoom_button_active = false;
}

//----------------------------------------------------------------------
void FDialog::activateCloseButton (const MouseStates& ms)
{
  if ( ! isMouseOverCloseButton(ms) )
    return;

  title_bar.minimize_button_pressed = false;
  title_bar.minimize_button_active = false;
  title_bar.zoom_button_pressed = false;
  title_bar.zoom_button_active = false;
  title_bar.close_button_pressed = true;
  title_bar.close_button_active = true;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::deactivateCloseButton()
{
  if ( ! title_bar.close_button_pressed && ! title_bar.close_button_active )
    return;

  title_bar.close_button_pressed = false;
  title_bar.close_button_active = false;
  drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::leaveCloseButton (const MouseStates& ms)
{
  bool close_button_pressed_before = title_bar.close_button_pressed;
  title_bar.close_button_pressed = isMouseOverCloseButton(ms)
                                && title_bar.close_button_active;

  if ( close_button_pressed_before != title_bar.close_button_pressed )
    drawTitleBar();
}

//----------------------------------------------------------------------
void FDialog::pressCloseButton (const MouseStates& ms)
{
  if ( ! isMouseOverCloseButton(ms) || ! title_bar.close_button_pressed )
    return;

  setClickedWidget(nullptr);
  clearStatusBar();

  if ( isModal() )
    done (ResultCode::Reject);
  else
    close();

  title_bar.close_button_active = false;
}

//----------------------------------------------------------------------
auto FDialog::isMouseOverMenu (const FPoint& term_pos) const -> bool
{
  auto menu_geometry = dialog_menu.menu->getTermGeometry();

  return ( dialog_menu.menu->getCount() > 0
        && menu_geometry.contains(term_pos) );
}

//----------------------------------------------------------------------
auto FDialog::isMouseOverMenuButton (const MouseStates& ms) const -> bool
{
  return ( ms.mouse_x <= int(ms.menu_btn) && ms.mouse_y == 1 );
}

//----------------------------------------------------------------------
inline auto FDialog::isMouseOverMinimizeButton (const MouseStates& ms)  const -> bool
{
  return ( isMinimizable()
        && ms.mouse_x > int(getWidth() - ms.minimize_btn - ms.zoom_btn - ms.close_btn)
        && ms.mouse_x <= int(getWidth() - ms.zoom_btn - ms.close_btn)
        && ms.mouse_y == 1 );
}

//----------------------------------------------------------------------
inline auto FDialog::isMouseOverZoomButton (const MouseStates& ms) const -> bool
{
  return ( isResizable()
        && ms.mouse_x > int(getWidth() - ms.zoom_btn - ms.close_btn)
        && ms.mouse_x <= int(getWidth() - ms.close_btn)
        && ms.mouse_y == 1 );
}

//----------------------------------------------------------------------
inline auto FDialog::isMouseOverCloseButton (const MouseStates& ms)  const -> bool
{
  return ( title_bar.show_close_button
        && ms.mouse_x > int(getWidth() - ms.close_btn)
        && ms.mouse_x <= int(getWidth())
        && ms.mouse_y == 1 );
}

//----------------------------------------------------------------------
auto FDialog::isMouseOverTitleBar (const MouseStates& ms) const -> bool
{
  const auto btn_width = int( getWidth() - ms.minimize_btn
                            - ms.zoom_btn - ms.close_btn );

  return ( ms.mouse_x > int(ms.menu_btn)
        && ms.mouse_x <= btn_width
        && ms.mouse_y == 1 );
}

//----------------------------------------------------------------------
void FDialog::handleTitleBarButtons (const MouseStates& ms)
{
  // Click on title bar menu button
  if ( title_bar.buttons && isMouseOverMenuButton(ms)
    && dialog_menu.menu->isShown()
    && ! dialog_menu.menu->hasSelectedItem() )
  {
    // Sets focus to the first item
    selectFirstMenuItem();
  }
  else
  {
    // Zoom to maximum or restore the window size
    pressZoomButton(ms);
    // Minimize the window
    pressMinimizeButton(ms);
    // Close the window
    pressCloseButton(ms);
  }
}

//----------------------------------------------------------------------
void FDialog::cb_move()
{
  if ( isZoomed() )
    return;

  prepareToMove();
  handleTooltipDisplay();
}

//----------------------------------------------------------------------
void FDialog::cb_minimize()
{
  dialog_menu.menu->unselectItem();
  dialog_menu.menu->hide();
  setClickedWidget(nullptr);
  drawTitleBar();
  minimizeWindow();
  setZoomItem();
}

//----------------------------------------------------------------------
void FDialog::cb_zoom()
{
  dialog_menu.menu->unselectItem();
  dialog_menu.menu->hide();
  setClickedWidget(nullptr);
  drawTitleBar();
  zoomWindow();
  setMinimizeItem();
}

//----------------------------------------------------------------------
void FDialog::cb_close()
{
  dialog_menu.menu->unselectItem();
  dialog_menu.menu->hide();
  setClickedWidget(nullptr);
  drawTitleBar();
  clearStatusBar();
  close();
}

}  // namespace finalcut

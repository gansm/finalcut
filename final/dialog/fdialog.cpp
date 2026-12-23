/***********************************************************************
* fdialog.cpp - Widget FDialog                                         *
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

#include <memory>
#include <utility>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/ftypes.h"
#include "final/core/fwidgetcolors.h"
#include "final/dialog/fdialog.h"
#include "final/input/fkeyboard.h"
#include "final/menu/fmenubar.h"
#include "final/menu/fmenuitem.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDialog
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FDialog::FDialog (FWidget* parent)
  : FWindow{parent}
{
  init();
}

//----------------------------------------------------------------------
FDialog::FDialog (FString&& txt, FWidget* parent)
  : FWindow{parent}
  , tb_text{std::move(txt)}
{
  init();
}

//----------------------------------------------------------------------
FDialog::~FDialog()  // destructor
{
  delete dialog_menu.menu;
  dialog_menu.menuitem = nullptr;

  if ( isModal() )
    unsetModal();

  if ( ! FApplication::isQuit() )
    switchToPrevWindow(this);

  delDialog(this);

  if ( noVisibleDialog() )
    notifyLastDialogClosed();
}


// public methods of FDialog
//----------------------------------------------------------------------
void FDialog::setDialogWidget (bool state)
{
  if ( isDialogWidget() == state )
    return;

  setFlags().type.dialog_widget = state;

  if ( state )
    setTermOffsetWithPadding();
  else
    setParentOffset();
}

//----------------------------------------------------------------------
void FDialog::setModal (bool state)
{
  if ( isModal() == state )
    return;

  setFlags().visibility.modal = state;

  if ( state )
  {
    setModalDialogCounter()++;
    FKeyboard::getInstance().clearKeyBuffer();
    setFlags().feature.minimizable = false;
  }
  else
    setModalDialogCounter()--;
}

//----------------------------------------------------------------------
void FDialog::setBorder (bool state)
{
  setFlags().feature.no_border = ! state;

  if ( state )
  {
    setTopPadding(2);
    setLeftPadding(1);
    setBottomPadding(1);
    setRightPadding(1);
  }
  else
  {
    setTopPadding(1);
    setLeftPadding(0);
    setBottomPadding(0);
    setRightPadding(0);
  }
}

//----------------------------------------------------------------------
void FDialog::resetColors()
{
  const auto& wc_dialog = getColorTheme()->dialog;
  FWindow::setForegroundColor (wc_dialog.fg);
  FWindow::setBackgroundColor (wc_dialog.bg);
  FWindow::resetColors();
}

//----------------------------------------------------------------------
void FDialog::setResizable (bool state)
{
  FWindow::setResizable (state);
  setMoveSizeItem();

  if ( state )
    dialog_menu.zoom_item->setEnable();
  else
    dialog_menu.zoom_item->setDisable();
}

//----------------------------------------------------------------------
void FDialog::setMinimizable (bool state)
{
  FWindow::setMinimizable (state);

  if ( state )
    dialog_menu.minimize_item->setEnable();
  else
    dialog_menu.minimize_item->setDisable();
}

//----------------------------------------------------------------------
void FDialog::show()
{
  if ( ! isVisible() )
    return;

  FWindow::show();

  if ( isModal() )
    enterModalLoop();
}

//----------------------------------------------------------------------
void FDialog::hide()
{
  FWindow::hide();

  if ( noVisibleDialog() )
     notifyLastDialogClosed();

  if ( isModal() )
    exitModalLoop();
}

//----------------------------------------------------------------------
auto FDialog::exec() -> ResultCode
{
  result_code = ResultCode::Reject;
  show();
  return result_code;
}

//----------------------------------------------------------------------
void FDialog::setPos (const FPoint& pos, bool)
{
  error_flags.setPos_error = false;

  // Avoid to move widget completely outside the terminal
  // or moving a zoomed dialog or a motionless dialog
  if ( isOutsideTerminal(pos) || isZoomed() || getPos() == pos )
  {
    error_flags.setPos_error = true;
    position_data.new_pos.setPoint (getPos());
    return;
  }

  // Save current position values
  const auto delta_pos = getPos() - pos;
  const auto old_geometry = getTermGeometryWithShadow();

  // Move to the new position
  FWindow::setPos (pos, false);
  position_data.new_pos.setPoint (getPos());

  // Copy dialog to virtual terminal
  putRegion (getTermPos(), getVWin());

  // Restore isMonochrome outside the dialog
  recoverBackgroundAfterMove (delta_pos, old_geometry);

  FWindow::adjustSize();
  setCursorToFocusWidget();
}

//----------------------------------------------------------------------
void FDialog::move (const FPoint& d_pos)
{
  setPos (getPos() + d_pos);
}

//----------------------------------------------------------------------
auto FDialog::moveUp (int n) -> bool
{
  if ( isBottomOutside() )
  {
    const auto y_max = int(getMaxHeight());
    FWindow::setY(y_max, false);
    putRegion (getTermPos(), getVWin());
  }
  else
    move ({0, -n});

  return ! error_flags.setPos_error;
}

//----------------------------------------------------------------------
auto FDialog::moveDown (int n) -> bool
{
  move ({0, n});
  return ! error_flags.setPos_error;
}

//----------------------------------------------------------------------
auto FDialog::moveLeft (int n) -> bool
{
  if ( isLeftOutside() )
  {
    const auto x_max = int(getMaxWidth());
    FWindow::setX(x_max, false);
    putRegion (getTermPos(), getVWin());
  }
  else
    move ({-n, 0});

  return ! error_flags.setPos_error;
}

//----------------------------------------------------------------------
auto FDialog::moveRight (int n) -> bool
{
  move ({n, 0});
  return ! error_flags.setPos_error;
}

//----------------------------------------------------------------------
void FDialog::setWidth (std::size_t w, bool adjust)
{
  setSize (FSize{w, getHeight()}, adjust);
}

//----------------------------------------------------------------------
void FDialog::setHeight (std::size_t h, bool adjust)
{
  setSize (FSize{getWidth(), h}, adjust);
}

//----------------------------------------------------------------------
void FDialog::setSize (const FSize& size, bool adjust)
{
  error_flags.setSize_error = false;

  if ( getSize() == size || size.isEmpty() || isZoomed() )
  {
    error_flags.setSize_error = true;
    size_data.new_size.setSize (getSize());
    return;
  }

  setTerminalUpdates (FVTerm::TerminalUpdate::Stop);

  const auto& shadow = getShadow();
  scaleGeometry geo
  {
    getTermX(),                                // x
    getTermY(),                                // y
    int(getWidth())  - int(size.getWidth()),   // dw
    int(getHeight()) - int(size.getHeight()),  // dh
    getWidth()  + shadow.getWidth(),           // old_width
    getHeight() + shadow.getHeight(),          // old_height
    0,                                         // new_width
    0                                          // new_height
  };

  // dw > 0 : scale down width
  // dw = 0 : scale only height
  // dw < 0 : scale up width
  // dh > 0 : scale down height
  // dh = 0 : scale only width
  // dh < 0 : scale up height

  FWindow::setSize (size, false);
  size_data.new_size.setSize (getSize());

  if ( adjust )    // Adjust the size after restoreVTerm(),
    adjustSize();  // because adjustSize() can also change x and y

  redraw(RedrawMode::Synchronous);

  // Copy dialog to virtual terminal
  if ( isShown() )
    putRegion (getTermPos(), getVWin());

  // After resizing, get the new width and height with the shadow
  geo.new_width  = getWidth()  + shadow.getWidth();
  geo.new_height = getHeight() + shadow.getHeight();

  // Restoring the non-covered terminal regions
  restoreNonCoveredTerminalRegions(geo);

  // set the cursor to the focus widget
  setCursorToFocusWidget();

  // Update the terminal
  setTerminalUpdates (FVTerm::TerminalUpdate::Continue);
}

//----------------------------------------------------------------------
auto FDialog::reduceHeight (int n) -> bool
{
  if ( ! isResizable() )
    return false;

  setSize (FSize{getWidth(), getHeight() - std::size_t(n)});
  return ! error_flags.setSize_error;
}

//----------------------------------------------------------------------
auto FDialog::expandHeight (int n) -> bool
{
  if ( ! isResizable() || getHeight() + std::size_t(getY()) > getMaxHeight() )
    return false;

  setSize (FSize{getWidth(), getHeight() + std::size_t(n)});
  return ! error_flags.setSize_error;
}

//----------------------------------------------------------------------
auto FDialog::reduceWidth (int n) -> bool
{
  if ( ! isResizable() )
    return false;

  setSize (FSize{getWidth() - std::size_t(n), getHeight()});
  return ! error_flags.setSize_error;
}

//----------------------------------------------------------------------
auto FDialog::expandWidth (int n) -> bool
{
  if ( ! isResizable() || getWidth() + std::size_t(getX()) > getMaxWidth() )
    return false;

  setSize (FSize{getWidth() + std::size_t(n), getHeight()});
  return ! error_flags.setSize_error;
}

//----------------------------------------------------------------------
auto FDialog::zoomWindow() -> bool
{
  bool ret_val = FWindow::zoomWindow();
  setZoomItem();
  return ret_val;
}

//----------------------------------------------------------------------
auto FDialog::minimizeWindow() -> bool
{
  bool ret_val = FWindow::minimizeWindow();
  setMinimizeItem();
  return ret_val;
}

//----------------------------------------------------------------------
void FDialog::flushChanges()
{
  if ( getSize() != size_data.new_size )
    setSize (size_data.new_size);

  if ( getPos() != position_data.new_pos )
    setPos(position_data.new_pos);
}

//----------------------------------------------------------------------
void FDialog::activateDialog()
{
  if ( isWindowActive() )
    return;

  auto old_focus = getFocusWidget();
  auto win_focus = getWindowFocusWidget();
  setActiveWindow(this);
  setFocus();
  setFocusWidget(this);

  if ( win_focus )
  {
    win_focus->setFocus();
    win_focus->redraw();

    if ( old_focus )
      old_focus->redraw();
  }
  else if ( old_focus )
  {
    if ( ! focusFirstChild() )
      old_focus->unsetFocus();

    if ( ! old_focus->isWindowWidget() )
      old_focus->redraw();
  }

  redrawStatusBarMessage();
}


// protected methods of FDialog
//----------------------------------------------------------------------
void FDialog::adjustSize()
{
  FWindow::adjustSize();
  position_data.new_pos.setPoint (getPos());
  size_data.new_size.setSize (getSize());
}

//----------------------------------------------------------------------
void FDialog::done (ResultCode result)
{
  hide();
  result_code = result;
}

//----------------------------------------------------------------------
void FDialog::onClose (FCloseEvent* ev)
{
  ev->accept();
  result_code = ResultCode::Reject;
}


// private methods of FDialog
//----------------------------------------------------------------------
void FDialog::init()
{
  setTopPadding(2);
  setLeftPadding(1);
  setBottomPadding(1);
  setRightPadding(1);
  ignorePadding();
  setDialogWidget();
  // Initialize geometry values
  FWindow::setGeometry (FPoint{1, 1}, FSize{10, 10}, false);
  setMinimumSize (FSize{15, 4});
  mapKeyFunctions();
  addDialog(this);
  setActiveWindow(this);
  setTransparentShadow();
  FDialog::resetColors();
  auto old_focus = getFocusWidget();

  if ( old_focus )
  {
    FDialog::setFocus();
    old_focus->redraw();
  }

  // Add the dialog menu
  initDialogMenu();
}

//----------------------------------------------------------------------
inline void FDialog::recoverBackgroundAfterMove ( const FPoint& delta_pos
                                                , const FRect& old_geometry )
{
  // Restoring the non-covered terminal regions
  if ( getTermGeometry().overlap(old_geometry) && ! isMinimized() )
  {
    const auto& shadow = getShadow();
    const auto width = getWidth() + shadow.getWidth();  // width + right shadow
    const auto height = getHeight() + shadow.getHeight();  // height + bottom shadow
    const int dx = delta_pos.getX();
    const int dy = delta_pos.getY();
    const int old_x = old_geometry.getX();
    const int old_y = old_geometry.getY();
    const auto delta_width = std::size_t(std::abs(dx));
    const auto delta_height = std::size_t(std::abs(dy));

    // dx > 0 : move left
    // dx = 0 : move vertical
    // dx < 0 : move right
    // dy > 0 : move up
    // dy = 0 : move horizontal
    // dy < 0 : move down
    int x1 = ( dx > 0 ) ? old_x + int(width) - dx : old_x;
    int y1 = ( dy > 0 ) ? old_y : old_y - dy;
    int x2 = old_x;
    int y2 = ( dy > 0 ) ? old_y + int(height) - dy : old_y;
    FRect vertical{x1, y1, delta_width, height - delta_height};
    FRect horizontal{x2, y2, width, delta_height};
    // Restore the terminal in the two rectangles
    restoreVTerm (vertical);
    restoreVTerm (horizontal);
  }
  else
  {
    // If the terminal does not overlap or the dialog is minimized,
    // restore the entire old geometry
    restoreVTerm (old_geometry);
  }
}

//----------------------------------------------------------------------
namespace
{

void registerClickedWidget (FWidget* widget)
{
  finalcut::FWindow::setClickedWidget(widget);
}

}  // namespace

//----------------------------------------------------------------------
void FDialog::clearClickedWidget() const
{
  registerClickedWidget(nullptr);
}

//----------------------------------------------------------------------
void FDialog::setMenuAsClickedWidget() const
{
  registerClickedWidget(dialog_menu.menu);
}

//----------------------------------------------------------------------
void FDialog::setMenuAsOpen() const
{
  FWindow::setOpenMenuInterface(dialog_menu.menu);
}

//----------------------------------------------------------------------
void FDialog::setCursorToFocusWidget()
{
  // Set the cursor to the focus widget

  auto focus = getFocusWidget();

  if ( focus
    && focus->isShown()
    && focus->hasVisibleCursor() )
  {
    const FPoint cursor_pos{focus->getCursorPos()};
    focus->setCursorPos(cursor_pos);
    updateVTermCursor(getVWin());
  }
}

//----------------------------------------------------------------------
auto FDialog::isOutsideTerminal (const FPoint& pos) const -> bool
{
  return ( pos.getX() + int(getWidth()) <= 1
        || pos.getX() > int(getMaxWidth())
        || pos.getY() < 1
        || pos.getY() > int(getMaxHeight()) );
}

//----------------------------------------------------------------------
auto FDialog::isLeftOutside() const -> bool
{
  return getX() > int(getMaxWidth());
}

//----------------------------------------------------------------------
auto FDialog::isBottomOutside() const -> bool
{
  return getY() > int(getMaxHeight());
}

//----------------------------------------------------------------------
auto FDialog::noVisibleDialog() const -> bool
{
  // Is true when there is no visible dialog

  if ( ! getDialogList() || getDialogList()->empty() )
    return true;

  // The number of iterations should be very low with only
  // one visible element
  for (const auto& dgl : *getDialogList())
  {
    const auto& win = static_cast<FDialog*>(dgl);

    if ( ! win->isWindowHidden() )
      return false;
  }

  return true;
}

//----------------------------------------------------------------------
void FDialog::enterModalLoop() const
{
  if ( FApplication::isQuit() )
    return;

  if ( auto fapp = FApplication::getApplicationObject() )
  {
    fapp->enterLoop();

    if ( this == getMainWidget() )
      fapp->quit();
  }
}

//----------------------------------------------------------------------
void FDialog::exitModalLoop() const
{
  if ( auto fapp = FApplication::getApplicationObject() )
    fapp->exitLoop();
}

//----------------------------------------------------------------------
void FDialog::notifyLastDialogClosed() const
{
  if ( auto fapp = FApplication::getApplicationObject() )
    fapp->emitCallback("last-dialog-closed");
}

//----------------------------------------------------------------------
void FDialog::addDialog (FWidget* obj)
{
  // Add the dialog object obj to the dialog list

  if ( ! getDialogList() )
    return;

  if ( getDialogList()->empty() )
  {
    auto fapp = FApplication::getApplicationObject();

    if ( fapp )
      fapp->emitCallback("first-dialog-opened");
  }

  getDialogList()->push_back(obj);
}

//----------------------------------------------------------------------
void FDialog::delDialog (const FWidget* obj)
{
  // Delete the dialog object obj from the dialog list

  if ( ! getDialogList() || getDialogList()->empty() )
    return;

  auto iter = getDialogList()->cbegin();

  while ( iter != getDialogList()->cend() )
  {
    if ( (*iter) == obj )
    {
      getDialogList()->erase(iter);
      return;
    }

    ++iter;
  }
}

}  // namespace finalcut

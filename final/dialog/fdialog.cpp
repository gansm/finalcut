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
#include "final/util/flog.h"
#include "final/widget/ftooltip.h"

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

  auto has_entry = bool( getDialogList() && ! getDialogList()->empty() );
  delDialog(this);
  auto fapp = FApplication::getApplicationObject();

  if ( fapp && has_entry && noVisibleDialog() )
    fapp->emitCallback("last-dialog-closed");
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
  FWidget::setForegroundColor (wc_dialog.fg);
  FWidget::setBackgroundColor (wc_dialog.bg);
  FWidget::resetColors();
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

  if ( isModal() && ! FApplication::isQuit() )
  {
    auto fapp = FApplication::getApplicationObject();
    fapp->enterLoop();

    if ( this == getMainWidget() )
      fapp->quit();
  }
}

//----------------------------------------------------------------------
void FDialog::hide()
{
  FWindow::hide();
  auto fapp = FApplication::getApplicationObject();

  if ( noVisibleDialog() )
     fapp->emitCallback("last-dialog-closed");

  if ( isModal() )
    fapp->exitLoop();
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
inline auto FDialog::moveUp (int n) -> bool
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
inline auto FDialog::moveDown (int n) -> bool
{
  move ({0, n});
  return ! error_flags.setPos_error;
}

//----------------------------------------------------------------------
inline auto FDialog::moveLeft (int n) -> bool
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
inline auto FDialog::moveRight (int n) -> bool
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

  auto old_focus = FWidget::getFocusWidget();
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

  drawStatusBarMessage();
}

//----------------------------------------------------------------------
void FDialog::onKeyPress (FKeyEvent* ev)
{
  if ( ! isEnabled() )
    return;

  cancelMouseResize();
  const auto key = ev->key();

  if ( title_bar.buttons && isDialogMenuKey(key) )
  {
    ev->accept();
    // Open the title bar menu
    openMenu();
    // Focus to the first enabled item
    selectFirstMenuItem();
  }

  // Dialog move and resize functions
  if ( getMoveResizeWidget() )
    moveSizeKey(ev);

  if ( this == getMainWidget() )
    return;

  // Escape does not close the dialog: the focus goes to the dialog itself
  // (not to one of its child widgets)
  if ( ! ev->isAccepted() && isEscapeKey(key) )
  {
    ev->accept();
    clearStatusBar();
    setFocus();
  }

  // q closes a modal dialog when the dialog itself has the focus
  if ( ! ev->isAccepted() && key == FKey::q && isModal() )
  {
    ev->accept();
    clearStatusBar();
    done (ResultCode::Reject);
  }
}

//----------------------------------------------------------------------
void FDialog::onMouseDown (FMouseEvent* ev)
{
  const auto& ms = initMouseStates(*ev, false);
  deactivateMinimizeButton();
  deactivateZoomButton();
  deactivateCloseButton();

  if ( ev->getButton() == MouseButton::Left )
  {
    handleLeftMouseDown(ms);
  }
  else
  {
    handleRightAndMiddleMouseDown(ev->getButton(), ms);
  }
}

//----------------------------------------------------------------------
void FDialog::onMouseUp (FMouseEvent* ev)
{
  const auto& ms = initMouseStates(*ev, false);

  if ( ev->getButton() == MouseButton::Left )
  {
    // Handling after dragging the title bar
    handleTitleBarDrag (ms, ev);
    // Handling for the pressed title bar button
    handleTitleBarButtons (ms);
    // Resize the dialog
    resizeMouseUpMove (ms, true);
  }

  deactivateMinimizeButton();
  deactivateZoomButton();
  deactivateCloseButton();
}

//----------------------------------------------------------------------
void FDialog::onMouseMove (FMouseEvent* ev)
{
  auto mouse_over_menu = isMouseOverMenu(ev->getTermPos());
  const auto& ms = initMouseStates(*ev, mouse_over_menu);

  if ( ev->getButton() != MouseButton::Left )
    return;

  if ( ! position_data.title_bar_click_pos.isOrigin() )
  {
    const FPoint deltaPos{ms.term_pos - position_data.title_bar_click_pos};
    position_data.new_pos.setPoint (position_data.new_pos + deltaPos);
    position_data.title_bar_click_pos = ms.term_pos;
    ev->setPos(ev->getPos() - deltaPos);
  }

  // Mouse event handover to the menu
  if ( ms.mouse_over_menu )
    passEventToSubMenu (ms, *ev);

  leaveMinimizeButton(ms);  // Check minimize button pressed
  leaveZoomButton(ms);      // Check zoom button pressed
  leaveCloseButton(ms);     // Check close button pressed
  resizeMouseUpMove(ms);    // Resize the dialog
}

//----------------------------------------------------------------------
void FDialog::onMouseDoubleClick (FMouseEvent* ev)
{
  const auto& ms = initMouseStates(*ev, false);

  if ( ev->getButton() != MouseButton::Left )
    return;

  if ( isMouseOverMenuButton(ms) )
  {
    // Double click on title button
    dialog_menu.menu->unselectItem();
    dialog_menu.menu->hide();
    activateWindow();
    raiseWindow();
    auto window_focus_widget = getWindowFocusWidget();

    if ( window_focus_widget )
      window_focus_widget->setFocus();

    setClickedWidget(nullptr);
    clearStatusBar();

    if ( isModal() )
      done (ResultCode::Reject);
    else
      close();
  }
  else if ( isResizable() && isMouseOverTitleBar(ms) )
  {
    // Double click on title bar
    zoomWindow();  // window zoom/unzoom
  }
}

//----------------------------------------------------------------------
void FDialog::onAccel (FAccelEvent* ev)
{
  // q: a window closes; a modal dialog takes the q (it closes when the dialog
  // itself has the focus, see onKeyPress); the main window keeps q for Quit
  if ( FKeyboard::getInstance().getKey() == FKey::q && this != getMainWidget() )
  {
    ev->accept();
    clearStatusBar();

    if ( ! isModal() )
      close();
    return;
  }

  if ( ! isWindowHidden() && isMinimized() )
    minimizeWindow();  // unminimize window

  if ( isWindowHidden() || isWindowActive() )
    return;

  const auto menu_bar = getMenuBar();

  if ( menu_bar )
  {
    menu_bar->resetMenu();
    menu_bar->asWidget()->redraw();
  }

  const bool has_raised = raiseWindow();
  activateDialog();

  if ( has_raised )
    redraw();
}

//----------------------------------------------------------------------
void FDialog::onWindowActive (FEvent*)
{
  if ( isShown() )
    drawTitleBar();

  if ( ! FWidget::getFocusWidget() )
  {
    auto win_focus = getWindowFocusWidget();

    if ( win_focus
      && win_focus->isShown() )
    {
      win_focus->setFocus();
      win_focus->redraw();
    }
    else
      focusFirstChild();
  }

  drawStatusBarMessage();
}

//----------------------------------------------------------------------
void FDialog::onWindowInactive (FEvent*)
{
  if ( dialog_menu.menu && ! dialog_menu.menu->isShown() )
    FWindow::setPreviousWindow(this);

  if ( isShown() && isEnabled() )
    drawTitleBar();

  if ( hasFocus() )
    unsetFocus();
}

//----------------------------------------------------------------------
void FDialog::onWindowRaised (FEvent*)
{
  if ( ! isShown() )
    return;

  putRegion (getTermPos(), getVWin());

  // Handle always-on-top windows
  if ( getAlwaysOnTopList() && ! getAlwaysOnTopList()->empty() )
  {
    for (auto&& win : *getAlwaysOnTopList())
      putRegion (win->getTermPos(), win->getVWin());
  }
}

//----------------------------------------------------------------------
void FDialog::onWindowLowered (FEvent*)
{
  const auto* vterm_win_list = getWindowList();

  if ( ! vterm_win_list || vterm_win_list->empty() )
    return;

  for (auto&& vterm_obj : *vterm_win_list)
  {
    const auto win = static_cast<FWidget*>(vterm_obj);
    putRegion (win->getTermPos(), win->getVWin());
  }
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
  // q closes the dialog: an accelerator, so it works whatever child has the
  // focus (a text field takes the q as a letter before this is reached)
  addAccelerator (FKey::q, this);
  // Initialize geometry values
  FWindow::setGeometry (FPoint{1, 1}, FSize{10, 10}, false);
  setMinimumSize (FSize{15, 4});
  mapKeyFunctions();
  addDialog(this);
  setActiveWindow(this);
  setTransparentShadow();
  FDialog::resetColors();
  auto old_focus = FWidget::getFocusWidget();

  if ( old_focus )
  {
    FWidget::setFocus();
    old_focus->redraw();
  }

  // Add the dialog menu
  initDialogMenu();
}

//----------------------------------------------------------------------
inline auto
    FDialog::initMouseStates ( const FMouseEvent& ev
                             , bool mouse_over_menu ) const -> MouseStates
{
  return {
           ev.getX(),
           ev.getY(),
           ev.getTermPos(),
           getMenuButtonWidth(),
           getMinimizeButtonWidth(),
           getZoomButtonWidth(),
           getCloseButtonWidth(),
           mouse_over_menu
         };
}

//----------------------------------------------------------------------
inline void FDialog::mapKeyFunctions()
{
  key_map =
  {
    { FKey::Up            , [this] () { moveUp(1); } },
    { FKey::Down          , [this] () { moveDown(1); } },
    { FKey::Left          , [this] () { moveLeft(1); } },
    { FKey::Right         , [this] () { moveRight(1); } },
    { FKey::Meta_up       , [this] () { reduceHeight(1); } },
    { FKey::Shift_up      , [this] () { reduceHeight(1); } },
    { FKey::Meta_down     , [this] () { expandHeight(1); } },
    { FKey::Shift_down    , [this] () { expandHeight(1); } },
    { FKey::Meta_left     , [this] () { reduceWidth(1); } },
    { FKey::Shift_left    , [this] () { reduceWidth(1); } },
    { FKey::Meta_right    , [this] () { expandWidth(1); } },
    { FKey::Shift_right   , [this] () { expandWidth(1); } },
    { FKey::Return        , [this] () { acceptMoveSize(); } },
    { FKey::Enter         , [this] () { acceptMoveSize(); } },
    { FKey::Escape        , [this] () { cancelMoveSize(); } },
    { FKey::Escape_mintty , [this] () { cancelMoveSize(); } }
  };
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
void FDialog::setCursorToFocusWidget()
{
  // Set the cursor to the focus widget

  auto focus = FWidget::getFocusWidget();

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
inline void FDialog::passEventToSubMenu ( const MouseStates& ms
                                        , const FMouseEvent& ev )
{
  // Mouse event handover to the dialog menu
  if ( ! ms.mouse_over_menu || ! dialog_menu.menu->isShown() )
    return;

  const auto& g = ms.term_pos;
  const auto& p = dialog_menu.menu->termToWidgetPos(g);
  const auto b = ev.getButton();
  const auto new_ev = makeMouseMovementEvent(p, g, b);
  dialog_menu.menu->mouse_down = true;
  setClickedWidget(dialog_menu.menu);
  dialog_menu.menu->onMouseMove(new_ev.get());
}

//----------------------------------------------------------------------
inline void FDialog::handleLeftMouseDown (const MouseStates& ms)
{
  // Click on title bar or window: raise + activate
  raiseActivateDialog();

  if ( isMouseOverTitleBar(ms) )
  {
    position_data.title_bar_click_pos.setPoint (ms.term_pos);
    position_data.new_pos.setPoint (getPos());
  }
  else
    position_data.title_bar_click_pos.setPoint (0, 0);

  // Click on title bar menu button
  if ( isMouseOverMenuButton(ms) )
    openMenu();
  else
  {
    activateMinimizeButton(ms);
    activateZoomButton(ms);
    activateCloseButton(ms);
  }

  // Click on the lower right resize corner
  resizeMouseDown(ms);
}

//----------------------------------------------------------------------
inline auto FDialog::isClickOnTitleBar ( const MouseStates& ms
                                       , int first, int width ) const -> bool
{
  return ms.mouse_x >= first && ms.mouse_x <= width && ms.mouse_y == 1;
}

//----------------------------------------------------------------------
inline void FDialog::handleRightAndMiddleMouseDown ( const MouseButton& button
                                                   , const MouseStates& ms )
{
  // Click on title bar menu button
  if ( isMouseOverMenuButton(ms) && dialog_menu.menu->isShown() )
    leaveMenu();  // close menu

  cancelMouseResize();  // Cancel resize
  const auto width = int(getWidth());
  const auto first = int(getMenuButtonWidth() + 1);

  // Click on title bar: just activate
  if ( button == MouseButton::Right && isClickOnTitleBar(ms, first, width) )
    activateDialog();

  // Click on title bar: lower + activate
  if ( button == MouseButton::Middle && isClickOnTitleBar(ms, first, width) )
    lowerActivateDialog();
}

//----------------------------------------------------------------------
inline void FDialog::moveSizeKey (FKeyEvent* ev)
{
  const auto& iter = key_map.find(ev->key());

  if ( iter != key_map.end() )
    iter->second();

  // Accept for all, so that parent widgets will not receive keystrokes
  ev->accept();
}

//----------------------------------------------------------------------
inline void FDialog::raiseActivateDialog()
{
  const bool has_raised = raiseWindow();
  activateDialog();

  if ( has_raised )
    redraw();
}

//----------------------------------------------------------------------
inline void FDialog::lowerActivateDialog()
{
  lowerWindow();

  if ( ! isWindowActive() )
    activateDialog();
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
auto FDialog::isLowerRightResizeCorner (const MouseStates& ms) const -> bool
{
  // 3 characters in the lower right corner  |
  //                                         x
  //                                   -----xx

  return ( (ms.mouse_x == int(getWidth()) && ms.mouse_y == int(getHeight()) - 1)
        || ( ( ms.mouse_x == int(getWidth()) - 1
            || ms.mouse_x == int(getWidth()) ) && ms.mouse_y == int(getHeight()) ) );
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
void FDialog::handleTitleBarDrag (const MouseStates& ms, FMouseEvent* ev)
{
  const int title_bar_x = position_data.title_bar_click_pos.getX();
  const int title_bar_y = position_data.title_bar_click_pos.getY();

  if ( ! position_data.title_bar_click_pos.isOrigin()
    && title_bar_x > getTermX() + int(ms.menu_btn)
    && title_bar_x < getTermX() + int(getWidth())
    && title_bar_y == getTermY() )
  {
    const FPoint deltaPos{ms.term_pos - position_data.title_bar_click_pos};
    move (deltaPos);
    position_data.title_bar_click_pos = ms.term_pos;
    ev->setPos(ev->getPos() - deltaPos);
  }
}

//----------------------------------------------------------------------
void FDialog::resizeMouseDown (const MouseStates& ms)
{
  // Click on the lower right resize corner (mouse button down)

  if ( isResizable() && isLowerRightResizeCorner(ms) )
  {
    position_data.resize_click_pos = ms.term_pos;
    const FPoint lower_right_pos{getTermGeometry().getLowerRightPos()};

    if ( ms.term_pos != lower_right_pos )
    {
      const FPoint deltaPos{ms.term_pos - lower_right_pos};
      const int w = lower_right_pos.getX() + deltaPos.getX() - getTermX() + 1;
      const int h = lower_right_pos.getY() + deltaPos.getY() - getTermY() + 1;
      const FSize& size = FSize(std::size_t(w), std::size_t(h));
      setSize (size, true);
    }
    else
      redraw();  // with border color change
  }
  else
    position_data.resize_click_pos.setPoint (0, 0);
}

//----------------------------------------------------------------------
void FDialog::resizeMouseUpMove (const MouseStates& ms, bool mouse_up)
{
  // Resize dialog on mouse button up or on mouse movements

  if ( ! isResizable() || position_data.resize_click_pos.isOrigin() )
    return;

  position_data.resize_click_pos = ms.term_pos;

  if ( ms.term_pos != getTermGeometry().getLowerRightPos() )
  {
    const FSize size = calculateNewSize(ms);
    size_data.new_size.setSize (size);
    position_data.resize_click_pos = ms.term_pos;
  }

  if ( ! mouse_up )
    return;

  // Reset the border color
  position_data.resize_click_pos.setPoint (0, 0);

  // redraw() is required to draw the standard (black) border
  // and client objects with ignorePadding() option.
  redraw();
}

//----------------------------------------------------------------------
auto FDialog::calculateNewSize (const MouseStates& ms) const -> FSize
{
  const auto& root = getRootWidget();
  const int x2_offset = root ? root->getLeftPadding() : 0;
  const int y2_offset = root ? root->getTopPadding() : 0;

  const auto& resize_pos = position_data.resize_click_pos;
  const FPoint delta_pos{ms.term_pos - resize_pos};

  const int term_x = getTermX();
  const int term_y = getTermY();
  const int x2 = resize_pos.getX();
  const int y2 = resize_pos.getY();
  const auto max_width = static_cast<int>(getMaxWidth());
  const auto max_height = static_cast<int>(getMaxHeight());

  const int width = \
      std::max( std::min( x2 + delta_pos.getX() - term_x + 1
                        , max_width - term_x + x2_offset + 1 ), 0 );
  const int height = \
      std::max ( std::min( y2 + delta_pos.getY() - term_y + 1
                         , max_height - term_y + y2_offset + 1 ), 0 );
  return FSize{width, height};
}

//----------------------------------------------------------------------
void FDialog::cancelMouseResize()
{
  // Cancel resize by mouse

  if ( position_data.resize_click_pos.isOrigin() )
    return;

  position_data.resize_click_pos.setPoint (0, 0);
  drawBorder();
}

//----------------------------------------------------------------------
void FDialog::prepareToMove()
{
  setMoveSizeWidget(this);
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(true);

  drawBorder();

  if ( is_monochrome )
    setReverse(false);

  size_data.save_geometry = getGeometry();
}

//----------------------------------------------------------------------
void FDialog::handleTooltipDisplay()
{
  try
  {
    tooltip = new FToolTip(this);
  }
  catch (const std::bad_alloc&)
  {
    badAllocOutput ("FToolTip");
    return;
  }

  if ( isResizable() )
  {
    if ( FVTerm::getFOutput()->areMetaAndArrowKeysSupported() )
      tooltip->setText ( "       Arrow keys: Move\n"
                         "Meta + Arrow keys: Resize\n"
                         "            Enter: Done\n"
                         "              Esc: Cancel" );
    else
      tooltip->setText ( "        Arrow keys: Move\n"
                         "Shift + Arrow keys: Resize\n"
                         "             Enter: Done\n"
                         "               Esc: Cancel" );
  }
  else
  {
    tooltip->setText ( "Arrow keys: Move\n"
                       "     Enter: Done\n"
                       "       Esc: Cancel" );
  }

  tooltip->show();
}

//----------------------------------------------------------------------
inline void FDialog::acceptMoveSize()
{
  setMoveSizeWidget(nullptr);
  delete tooltip;
  tooltip = nullptr;
  redraw();
}

//----------------------------------------------------------------------
inline void FDialog::cancelMoveSize()
{
  setMoveSizeWidget(nullptr);
  delete tooltip;
  tooltip = nullptr;
  setPos (size_data.save_geometry.getPos());

  if ( isResizable() )
    setSize (size_data.save_geometry.getSize());

  redraw();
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

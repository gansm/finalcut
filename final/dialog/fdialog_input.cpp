/***********************************************************************
* fdialog_input.cpp - FDialog mouse and keyboard input                 *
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
#include "final/widget/ftooltip.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDialog
//----------------------------------------------------------------------

// public methods of FDialog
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

  if ( ! ev->isAccepted() && isEscapeKey(key) )
  {
    ev->accept();
    clearStatusBar();

    if ( isModal() )
      done (ResultCode::Reject);
    else
      close();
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
void FDialog::onAccel (FAccelEvent*)
{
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


// private methods of FDialog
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
void FDialog::mapKeyFunctions()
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

}  // namespace finalcut

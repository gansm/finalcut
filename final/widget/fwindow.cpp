/***********************************************************************
* fwindow.cpp - Intermediate base class for all window objects         *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2015-2026 Markus Gans                                      *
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

#include "final/core/fevent.h"
#include "final/core/fmenu_interface.h"
#include "final/input/fmouse.h"
#include "final/widget/fcombobox.h"
#include "final/widget/fstatusbar.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

namespace internal
{

struct var
{
  static bool fwindow_init_flag;  // FWindow init state
};

bool var::fwindow_init_flag{false};

}  // namespace internal

// static attributes
FWindow* FWindow::previous_window{nullptr};

//----------------------------------------------------------------------
// class FWindow
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FWindow::FWindow(FWidget* parent)
  : FWidget{parent}
{
  if ( ! internal::var::fwindow_init_flag )
  {
    auto app_object = FApplication::getApplicationObject();

    if ( ! app_object )
      return;

    app_object->registerMouseHandler (closeDropDownMouseHandler);
    app_object->registerMouseHandler (unselectMenubarItemsMouseHandler);
    internal::var::fwindow_init_flag = true;
  }

  setWindowWidget();
  createVWin();
  addWindow (this);
}

//----------------------------------------------------------------------
FWindow::~FWindow()  // destructor
{
  if ( previous_window == this )
    previous_window = nullptr;

  if ( isAlwaysOnTop() )
    deleteFromAlwaysOnTopList (this);

  // Unset the global active window
  if ( this == FWindow::getActiveWindow() )
    unsetActiveWindow();

  delWindow (this);

  if ( ! FApplication::isQuit() )
  {
    const auto& t_geometry = getTermGeometryWithShadow();
    restoreVTerm (t_geometry);
  }
}


// public methods of FWindow
//----------------------------------------------------------------------
auto FWindow::getWindowFocusWidget() const -> FWidget*
{
  // Returns the focused widget of this window
  return win_focus_widget;
}

//----------------------------------------------------------------------
void FWindow::setWindowWidget (bool state)
{
  if ( isWindowWidget() == state )
    return;

  setFlags().type.window_widget = state;

  if ( state )
    setTermOffset();
  else
    setParentOffset();
}

//----------------------------------------------------------------------
void FWindow::setResizable (bool state)
{
  setFlags().feature.resizable = state;
}

//----------------------------------------------------------------------
void FWindow::setMinimizable (bool state)
{
  setFlags().feature.minimizable = state;
}

//----------------------------------------------------------------------
void FWindow::setTransparentShadow (bool state)
{
  setFlags().shadow.shadow = state;
  setFlags().shadow.trans_shadow = state;

  if ( state )
    setShadowSize (FSize{2, 1});
  else
    setShadowSize (FSize{0, 0});
}

//----------------------------------------------------------------------
void FWindow::setShadow (bool state)
{
  if ( FVTerm::getFOutput()->isMonochrome() )
    return;

  if ( state )
  {
    setFlags().shadow.shadow = true;
    setFlags().shadow.trans_shadow = false;
    setShadowSize (FSize{1, 1});
  }
  else
  {
    setFlags().shadow.shadow = false;
    setFlags().shadow.trans_shadow = false;
    setShadowSize (FSize{0, 0});
  }
}

//----------------------------------------------------------------------
void FWindow::setAlwaysOnTop (bool state)
{
  if ( isAlwaysOnTop() == state )
    return;

  setFlags().visibility.always_on_top = state;

  if ( state )
  {
    if ( getAlwaysOnTopList() )
    {
      deleteFromAlwaysOnTopList (this);
      getAlwaysOnTopList()->push_back (this);
    }

    unsetMinimizable();
  }
  else
    deleteFromAlwaysOnTopList (this);
}

//----------------------------------------------------------------------
auto FWindow::isMinimized() const -> bool
{
  // Returns the window minimized state

  if ( isVirtualWindow() )
    return getVWin()->minimized;

  return false;
}

//----------------------------------------------------------------------
auto FWindow::isWindowHidden() const -> bool
{
  // Returns the window hidden state

  if ( isVirtualWindow() )
    return ! getVWin()->visible;

  return false;
}

//----------------------------------------------------------------------
void FWindow::drawBorder()
{
  if ( FVTerm::getFOutput()->isNewFont() )  // Draw a newfont outer frame
  {
    const FRect r{FPoint{1, 1}, getSize()};
    print() << r.getUpperLeftPos()
            << UniChar::NF_border_corner_upper_left                      // ⎡
            << FString{r.getWidth() - 2, UniChar::NF_border_line_upper}  // ¯
            << UniChar::NF_rev_border_corner_upper_right;                // ⎤

    for (auto y = r.getY1() + 1; y < r.getY2(); y++)
    {
      print() << FPoint{r.getX1(), y}
              << UniChar::NF_border_line_left        // border left ⎸
              << FPoint{r.getX2(), y}
              << UniChar::NF_rev_border_line_right;  // border right⎹
    }

    print() << r.getLowerLeftPos()
            << UniChar::NF_border_corner_lower_left                       // ⎣
            << FString{r.getWidth() - 2, UniChar::NF_border_line_bottom}  // _
            << UniChar::NF_rev_border_corner_lower_right;                 // ⎦
  }
  else
  {
    FWidget::drawBorder();
  }
}

//----------------------------------------------------------------------
void FWindow::show()
{
  if ( isVirtualWindow() )
    getVWin()->visible = true;

  FWidget::show();
}

//----------------------------------------------------------------------
void FWindow::hide()
{
  const auto& virtual_win = getVWin();

  if ( isActive(virtual_win)
    && virtual_win->visible
    && virtual_win->input_cursor_visible )
  {
    hideVTermCursor();
  }

  if ( isVirtualWindow() )
    virtual_win->visible = false;

  FWidget::hide();
  const auto& t_geometry = getTermGeometryWithShadow();
  restoreVTerm (t_geometry);
}

//----------------------------------------------------------------------
void FWindow::setX (int x, bool adjust)
{
  FWidget::setX (x, adjust);

  if ( isVirtualWindow() )
    getVWin()->position.x = getTermX() - 1;
}

//----------------------------------------------------------------------
void FWindow::setY (int y, bool adjust)
{
  y = std::max(y, 1);
  FWidget::setY (y, adjust);

  if ( isVirtualWindow() )
    getVWin()->position.y = getTermY() - 1;
}

//----------------------------------------------------------------------
void FWindow::setPos (const FPoint& p, bool adjust)
{
  FPoint pos{p};
  pos.y_ref() = std::max(pos.y_ref(), 1);
  FWidget::setPos (pos, adjust);

  if ( isVirtualWindow() )
  {
    auto virtual_win = getVWin();
    virtual_win->position.x = getTermX() - 1;
    virtual_win->position.y = getTermY() - 1;
  }
}

//----------------------------------------------------------------------
void FWindow::setWidth (std::size_t w, bool adjust)
{
  const std::size_t old_width = getWidth();
  FWidget::setWidth (w, adjust);

  if ( isVirtualWindow() && getWidth() != old_width )
  {
    FRect geometry {getTermGeometry()};
    geometry.move(-1, -1);
    resizeRegion ({geometry, getShadow()}, getVWin());
  }
}

//----------------------------------------------------------------------
void FWindow::setHeight (std::size_t h, bool adjust)
{
  const std::size_t old_height = getHeight();
  FWidget::setHeight (h, adjust);

  if ( isVirtualWindow() && getHeight() != old_height )
  {
    FRect geometry {getTermGeometry()};
    geometry.move(-1, -1);
    resizeRegion ({geometry, getShadow()}, getVWin());
  }
}

//----------------------------------------------------------------------
void FWindow::setSize (const FSize& size, bool adjust)
{
  const FSize old_size{getSize()};
  FWidget::setSize (size, adjust);

  if ( isVirtualWindow() && getSize() != old_size )
  {
    FRect geometry {getTermGeometry()};
    geometry.move(-1, -1);
    resizeRegion ({geometry, getShadow()}, getVWin());
  }
}

//----------------------------------------------------------------------
void FWindow::setGeometry ( const FPoint& p, const FSize& size, bool adjust)
{
  // Sets the geometry of the widget

  const int old_x = getX();
  const int old_y = getY();
  FPoint pos{p};
  const FSize old_size{getSize()};
  pos.y_ref() = std::max(pos.y_ref(), 1);
  FWidget::setGeometry (pos, size, adjust);

  if ( ! isVirtualWindow() )
    return;

  if ( getSize() != old_size )
  {
    FRect geometry {getTermGeometry()};
    geometry.move(-1, -1);
    resizeRegion ({geometry, getShadow()}, getVWin());
  }
  else
  {
    if ( getX() != old_x )
      getVWin()->position.x = getTermX() - 1;

    if ( getY() != old_y )
      getVWin()->position.y = getTermY() - 1;
  }
}

//----------------------------------------------------------------------
void FWindow::move (const FPoint& pos)
{
  FWidget::move(pos);

  if ( isVirtualWindow() )
  {
    auto virtual_win = getVWin();
    virtual_win->position.x = getTermX() - 1;
    virtual_win->position.y = getTermY() - 1;
  }
}

//----------------------------------------------------------------------
auto FWindow::zoomWindow() -> bool
{
  if ( zoomed )
  {
    zoomed = false;
    const FRect oldGeometry (getTermGeometryWithShadow());
    setGeometry (normalGeometry);
    redraw();
    restoreVTerm (oldGeometry);
  }
  else
  {
    if ( isMinimized() )
      minimizeWindow();  // Unminimize window

    zoomed = true;
    // Save the current geometry
    normalGeometry = getGeometry();
    const FRect oldGeometry (getTermGeometryWithShadow());
    setGeometry (FPoint{1, 1}, FSize{getMaxWidth(), getMaxHeight()});
    redraw();
    restoreVTerm (oldGeometry);
  }

  return zoomed;
}

//----------------------------------------------------------------------
auto FWindow::minimizeWindow() -> bool
{
  if ( ! isVirtualWindow() )
    return false;

  if ( zoomed )
    zoomWindow();  // Unzoom window

  const auto& virtual_win = getVWin();
  virtual_win->minimized = bool( ! isMinimized() );
  const auto& t_geometry = getTermGeometryWithShadow();
  restoreVTerm (t_geometry);

  return virtual_win->minimized;
}

//----------------------------------------------------------------------
void FWindow::setShadowSize (const FSize& size)
{
  const FSize& old_shadow = getShadow();
  FWidget::setShadowSize (size);
  const FSize& new_shadow = getShadow();

  if ( isVirtualWindow() && (new_shadow != old_shadow) )
  {
    auto geometry = getTermGeometry();
    geometry.move(-1, -1);
    resizeRegion ({geometry, getShadow()}, getVWin());
  }
}


// protected methods of FWindow
//----------------------------------------------------------------------
void FWindow::adjustSize()
{
  const int old_x = getTermX();
  const int old_y = getTermY();
  FWidget::adjustSize();

  if ( zoomed )
    setGeometry (FPoint{1, 1}, FSize{getMaxWidth(), getMaxHeight()}, false);
  else if ( isVirtualWindow() )
  {
    if ( getTermX() != old_x )
      getVWin()->position.x = getTermX() - 1;

    if ( getTermY() != old_y )
      getVWin()->position.y = getTermY() - 1;
  }
}

//----------------------------------------------------------------------
auto FWindow::getMoveResizeWindow() -> FWindow*
{
  return static_cast<FWindow*>(getMoveResizeWidget());
}

//----------------------------------------------------------------------
void FWindow::setMoveResizeWindow (FWindow* obj)
{
  FWidget::setMoveResizeWidget(static_cast<FWidget*>(obj));
}

//----------------------------------------------------------------------
void FWindow::drawWindowBorder()
{
  drawBorder();
}

//----------------------------------------------------------------------
void FWindow::drawWindowBorder (const FRect& box)
{
  finalcut::drawBorder(this, box);
}

//----------------------------------------------------------------------
void FWindow::drawWindowNewFontUShapedBorder (const FRect& box)
{
  finalcut::drawNewFontUShapedBox(this, box);  // Draw a newfont U-shaped frame
}

//----------------------------------------------------------------------
void FWindow::drawWindowShadow()
{
  drawShadow(this);
}

//----------------------------------------------------------------------
auto FWindow::event (FEvent* ev) -> bool
{
  const auto event_type = ev->getType();

  if ( event_type == Event::WindowActive )
  {
    onWindowActive (ev);
    return true;
  }

  if ( event_type == Event::WindowInactive )
  {
    onWindowInactive (ev);
    return true;
  }

  if ( event_type == Event::WindowRaised )
  {
    onWindowRaised (ev);
    return true;
  }

  if ( event_type == Event::WindowLowered )
  {
    onWindowLowered (ev);
    return true;
  }

  return FWidget::event(ev);
}

//----------------------------------------------------------------------
void FWindow::onWindowActive (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive activation events for this window
}

//----------------------------------------------------------------------
void FWindow::onWindowInactive (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive deactivation events for this window
}

//----------------------------------------------------------------------
void FWindow::onWindowRaised (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive window raising events for this window
}

//----------------------------------------------------------------------
void FWindow::onWindowLowered (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive window lowering events for this window
}


// private methods of FWindow
//----------------------------------------------------------------------
inline void FWindow::createVWin() noexcept
{
  // Initialize virtual window

  FRect geometry {getTermGeometry()};
  geometry.move(-1, -1);
  setVWin(createRegion({geometry, getShadow()}));
}

//----------------------------------------------------------------------
auto FWindow::getVisibleTermGeometry (FWindow* win) -> FRect
{
  auto& term_geometry = win->getTermGeometry();

  if ( win->isMinimized() )
  {
    FRect minimized_term_geometry(term_geometry);
    auto min_height = std::size_t(win->getVWin()->min_size.height);
    minimized_term_geometry.setHeight(min_height);
    return minimized_term_geometry;
  }

  return term_geometry;
}


// non-member functions
//----------------------------------------------------------------------
void closeDropDownMouseHandler (const FMouseData& md)
{
  if ( md.isMoved() )
    return;

  const auto& mouse_position = md.getPos();
  auto app_object = FApplication::getApplicationObject();
  finalcut::closeDropDown (app_object, mouse_position);
}

//----------------------------------------------------------------------
void closeDropDown (const FWidget* widget, const FPoint& mouse_position)
{
  // Close the pop down windows

  auto* openmenu = FWidget::getOpenMenu();

  if ( ! openmenu )
    return;

  bool is_dialog_menu{false};

  if ( auto* menu = FWidget::getOpenMenuInterface() )
  {
    const auto result = menu->closePopupMenu(mouse_position);

    if ( result.click_in_menu_structure )
      return;

    is_dialog_menu = result.is_dialog_menu;
  }
  else if ( openmenu->isInstanceOf("FDropDownListBox") )
  {
    auto* drop_down = static_cast<FDropDownListBox*>(openmenu);

    if ( ! closeComboBox(drop_down, mouse_position) )
      return;
  }

  // No widget was clicked and the menu is not a dialog menu
  if ( ! FWidget::getClickedWidget() && ! is_dialog_menu )
    FWindow::switchToPrevWindow(widget);

  drawStatusBarMessage();
}

//----------------------------------------------------------------------
void unselectMenubarItemsMouseHandler (const FMouseData& md)
{
  if ( md.isMoved() )
    return;

  const auto& mouse_position = md.getPos();
  auto app_object = FApplication::getApplicationObject();
  finalcut::unselectMenubarItems (app_object, mouse_position);
}

//----------------------------------------------------------------------
void unselectMenubarItems (const FWidget* widget, const FPoint& mouse_position)
{
  // Unselect the menu bar items

  auto menu_bar = FWidget::getMenuBar();

  if ( FWidget::getOpenMenu()
    || ! (menu_bar && menu_bar->hasActiveItem())
    || menu_bar->asWidget()->getTermGeometry().contains(mouse_position) )
    return;

  if ( FWidget::getStatusBar() )
    FWidget::getStatusBar()->clearMessage();

  menu_bar->resetMenu();
  menu_bar->asWidget()->redraw();

  // No widget was been clicked
  if ( ! FWidget::getClickedWidget() )
    FWindow::switchToPrevWindow(widget);

  drawStatusBarMessage();
}

}  // namespace finalcut

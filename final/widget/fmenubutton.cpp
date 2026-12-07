/***********************************************************************
* fmenubutton.cpp - [brief description]                                *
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

#include "final/core/fevent.h"
#include "final/menu/fmenu.h"
#include "final/widget/fcombobox.h"  // for closeOpenComboBox
#include "final/widget/fmenubutton.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FMenuButton
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FMenuButton::FMenuButton (FWidget* parent)
  : FButton{parent}
{ }

//----------------------------------------------------------------------
FMenuButton::~FMenuButton() = default;  // destructor

// public methods of FMenuButton
//----------------------------------------------------------------------
void FMenuButton::setMenu (FMenu* m) noexcept
{
  menu = m;

  if ( ! menu )
    return;

  menu->setSuperMenu(this);
  menu->setParent(this);
}

//----------------------------------------------------------------------
void FMenuButton::setText (const FString& txt)
{
  FString new_text{txt};
  new_text.reserve(txt.getLength() + 2);
  new_text += L' ';
  new_text += FVTerm::getFOutput()->isMonochrome()
            ? L'>'
            : static_cast<wchar_t>(UniChar::BlackRightPointingPointer);

  FButton::setText(new_text);
}

//----------------------------------------------------------------------
void FMenuButton::onMouseDown (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left || ! menu )
    return;

  setWidgetFocus(this);
  openMenu();
}

//----------------------------------------------------------------------
void FMenuButton::onMouseUp (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left || ! menu )
    return;
}

//----------------------------------------------------------------------
void FMenuButton::onMouseMove (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left || ! menu )
    return;

  passEventToMenu(*ev);
}

//----------------------------------------------------------------------
void FMenuButton::onKeyPress (FKeyEvent* ev)
{
  // Opening by pressing the enter, spacebar, or right arrow key
  const auto key = ev->key();
  const bool action_key_pressed = isEnterKey(key)
                               || key == FKey::Space
                               || key == FKey::Right;

  if ( menu && action_key_pressed )
  {
    openMenu();
    selectMenuItem();
    drawStatusBarMessage();
    ev->accept();
    return;
  }

  FButton::onKeyPress(ev);
}

//----------------------------------------------------------------------
void FMenuButton::onAccel (FAccelEvent* ev)
{
  if ( ! isEnabled() )
    return;

  if ( ! hasFocus() )
  {
    auto focused_widget = ev->focusedWidget();

    if ( ! focused_widget || ! focused_widget->isWidget() )
      return;

    setFocus();
    focused_widget->redraw();
    redraw();
  }

  if ( menu )
  {
    openMenu();
    selectMenuItem();
  }

  drawStatusBarMessage();
  ev->accept();
}

// protected methods of FMenuButton
//----------------------------------------------------------------------
void FMenuButton::initLayout()
{
  setMenuPos();
  FButton::initLayout();
}

//----------------------------------------------------------------------
void FMenuButton::adjustSize()
{
  setMenuPos();
  FButton::adjustSize();
}

// private methods of FMenuButton
//----------------------------------------------------------------------
auto FMenuButton::needFlipping() const -> bool
{
  if ( ! menu )
    return false;

  const auto max_height = int(getDesktopHeight());
  const auto menu_height = int(menu->getHeight());
  return (max_height - menu_height) < (getTermY() - 1);
}

//----------------------------------------------------------------------
void FMenuButton::selectMenuItem() const
{
  if ( needFlipping() )
    menu->selectLastItem();
  else
    menu->selectFirstItem();

  menu->getSelectedItem()->setFocus();
}

//----------------------------------------------------------------------
void FMenuButton::setMenuPos() const
{
  if ( ! menu )
    return;

  const auto menu_height = int(menu->getHeight());
  const auto y_offset = ( needFlipping() ) ? 1 - menu_height : -2;
  const auto x_offset = int(getWidth());
  const auto& term_pos = getTermPos();
  FPoint pos { term_pos.getX() + x_offset
             , term_pos.getY() + y_offset };
  menu->setPos(pos);  // Position the menu right next to the button
}

//----------------------------------------------------------------------
void FMenuButton::passEventToMenu (const FMouseEvent& ev) const
{
  const auto& type = ev.getType();
  const auto& tpos = ev.getTermPos();
  const auto& par = menu->termToWidgetPos(tpos);
  const MouseButton btn = ev.getButton();
  const auto& new_ev = \
      std::make_shared<FMouseEvent>(type, par, tpos, btn);
  setClickedWidget(menu);
  menu->mouse_down = true;
  menu->onMouseMove(new_ev.get());
}

//----------------------------------------------------------------------
void FMenuButton::draw()
{
  const auto& wc_button = getColorTheme()->button;

  if ( menu && menu->isShown() )
  {
    setForegroundColor(wc_button.focus_fg);
    setBackgroundColor(wc_button.focus_bg);
  }
  else
  {
    setForegroundColor(wc_button.fg);
    setBackgroundColor(wc_button.bg);
  }

  FButton::draw();
}

//----------------------------------------------------------------------
void FMenuButton::leaveMenu()
{
  menu->unselectItem();
  menu->hide();

  FWidget* widget = FWindow::getWindowWidget(this);

  if ( ! widget )
    return;

  auto window = static_cast<FWindow*>(widget);
  window->activateWindow();
  window->raiseWindow();
  setFocus();
}

//----------------------------------------------------------------------
void FMenuButton::openMenu()
{
  if ( ! menu )
    return;

  if ( menu->isShown() )
  {
    leaveMenu();
    return;
  }

  finalcut::closeOpenComboBox();
  setOpenMenu(menu);
  setMenuPos();
  menu->setVisible();
  menu->show();
  menu->raiseWindow();
  FWindow::setActiveWindow(menu);
  menu->setFocus();
}

}  // namespace finalcut


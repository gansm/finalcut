/***********************************************************************
* fwidget_focus.cpp - Focus control and tabbing navigation             *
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

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fwidget_functions.h"
#include "final/core/fwidget.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FWidget
//----------------------------------------------------------------------

// public methods of FWidget
//----------------------------------------------------------------------
auto FWidget::setFocus (bool state, FocusTypes ft) -> bool
{
  // Check if the widget is inactive
  if ( ! isEnabled() )
    return false;

  // The widget already has the focus
  if ( hasFocus() == state )
    return true;

  // Set widget focus
  if ( state && ! hasFocus() )
    setFocusOnThisWidget(ft);
  else
    flags.focus.focus = false;

  // Set status bar text for widget focus
  setStatusBarText (state);
  return state;
}

//----------------------------------------------------------------------
auto FWidget::unsetFocus() -> bool
{
  return setFocus(false, FocusTypes::DefiniteWidget);
}

//----------------------------------------------------------------------
void FWidget::setFocusable (bool state)
{
  flags.focus.focusable = state;
}

//----------------------------------------------------------------------
void FWidget::unsetFocusable()
{
  flags.focus.focusable = false;
}

//----------------------------------------------------------------------
auto FWidget::focusNextChild() -> bool
{
  // Focusing the next widget

  if ( isDialogWidget() || ! hasParent() )
    return false;

  const auto& parent = getParentWidget();

  if ( ! parent
    || ! parent->hasChildren()
    || parent->numOfFocusableChildren() < 1 )
    return false;

  FWidget* next = nullptr;
  static constexpr auto ft = FocusTypes::NextWidget;
  auto iter = searchForwardForWidget(parent, this);
  auto iter_of_this_widget = iter;

  do  // Search the next focusable widget
  {
    ++iter;

    if ( iter == parent->cend() )
      iter = parent->cbegin();

    if ( (*iter)->isWidget() )
      next = static_cast<FWidget*>(*iter);
  } while ( iter != iter_of_this_widget && canReceiveFocus(next) );

  // Focus exception handling
  if ( iter == iter_of_this_widget && next && next->hasFocus() )
    return sendFailAtChildFocusEvent (parent, ft);

  // Change focus to the next widget and return true if successful
  return next
       ? next->setFocus (true, ft)
       : false;
}

//----------------------------------------------------------------------
auto FWidget::focusPrevChild() -> bool
{
  // Focusing the previous widget

  if ( isDialogWidget() || ! hasParent() )
    return false;

  const auto& parent = getParentWidget();

  if ( ! parent
    || ! parent->hasChildren()
    || parent->numOfFocusableChildren() < 1 )
    return false;

  FWidget* prev{nullptr};
  static constexpr auto ft = FocusTypes::PreviousWidget;
  auto iter = searchBackwardsForWidget(parent, this);
  auto iter_of_this_widget = iter;

  do  // Search the previous focusable widget
  {
    ++iter;

    if ( iter == parent->crend() )
      iter = parent->crbegin();

    if ( (*iter)->isWidget() )
      prev = static_cast<FWidget*>(*iter);
  } while ( iter != iter_of_this_widget && canReceiveFocus(prev) );

  if ( iter == iter_of_this_widget && prev && prev->hasFocus() )
    return sendFailAtChildFocusEvent (parent, ft);  // Send event to the parent widget

  // Change focus to the previous widget and return true if successful
  return prev
       ? prev->setFocus (true, ft)
       : false;
}

//----------------------------------------------------------------------
auto FWidget::focusFirstChild() & -> bool
{
  // Focusing the first child widget

  if ( ! hasChildren() )
    return false;

  for (auto* item : getChildren())
  {
    if ( ! item->isWidget() )  // Skip non-widget elements
      continue;

    auto first = static_cast<FWidget*>(item);

    if ( first->isEnabled()
      && first->acceptFocus()
      && ! first->isMenuWidget() )
    {
      if ( first->numOfChildren() >= 1 && first->focusFirstChild() )
        return true;

      // Change focus to the first widget and return true if successful
      return first->setFocus (true, FocusTypes::NextWidget);
    }
  }

  return false;
}

//----------------------------------------------------------------------
auto FWidget::focusLastChild() & -> bool
{
  // Focusing the last child widget

  if ( ! hasChildren() )
    return false;

  for ( auto iter = FObject::crbegin();
        iter != FObject::crend();
        ++iter )
  {
    if ( ! (*iter)->isWidget() )  // Skip non-widget elements
      continue;

    auto last = static_cast<FWidget*>(*iter);

    if ( last->isEnabled()
      && last->acceptFocus()
      && ! last->isMenuWidget() )
    {
      if ( last->numOfChildren() >= 1 && last->focusLastChild() )
        return true;

      // Change focus to the last widget and return true if successful
      return last->setFocus (true, FocusTypes::PreviousWidget);
    }
  }

  return false;
}

// private methods of FWidget
//----------------------------------------------------------------------
void FWidget::setWindowFocus (bool state)
{
  // Set the focus of the window that contains this FWidget object

  if ( ! state )
    return;

  // Get the FWindow object that contains this FWidget object
  auto window = FWindow::getWindowWidget(this);

  if ( ! window )
    return;

  if ( ! (window->isWindowActive() || dont_raise_window) )
  {
    // Raise the window, set it active and redraw it
    bool has_raised = window->raiseWindow();
    FWindow::setActiveWindow(window);

    if ( has_raised && window->isVisible() && window->isShown() )
      window->redraw();
  }

  // set focus widget of this window
  window->setWindowFocusWidget(this);
}

//----------------------------------------------------------------------
inline auto FWidget::searchForwardForWidget ( const FWidget* parent
                                            , const FWidget* widget ) const -> FObjectList::const_iterator
{
  auto iter = parent->cbegin();
  const auto last = parent->cend();

  while ( iter != last )  // Search forward for this widget
  {
    if ( ! (*iter)->isWidget() )  // Skip non-widget elements
    {
      ++iter;
      continue;
    }

    if ( static_cast<FWidget*>(*iter) == widget )
      break;  // Stop search when we reach this widget

    ++iter;
  }

  return iter;
}

//----------------------------------------------------------------------
inline auto FWidget::searchBackwardsForWidget ( const FWidget* parent
                                              , const FWidget* widget ) const -> FObjectList::const_reverse_iterator
{
  auto iter = parent->crbegin();
  const auto first = parent->crend();

  while ( iter != first )  // Search backwards for this widget
  {
    if ( ! (*iter)->isWidget() )  // Skip non-widget elements
    {
      ++iter;
      continue;
    }

    if ( static_cast<FWidget*>(*iter) == widget )
      break;  // Stop search when we reach this widget

    ++iter;
  }

  return iter;
}

//----------------------------------------------------------------------
auto FWidget::isViewable() const -> bool
{
  return isVisible()
      && ! isShown()
      && ! FApplication::isQuit();
}

//----------------------------------------------------------------------
inline auto FWidget::canReceiveFocus (const FWidget* widget) const -> bool
{
  return ! widget
      || ! widget->isEnabled()
      || ! widget->acceptFocus()
      || ! widget->isShown()
      || widget->isWindowWidget();
}

//----------------------------------------------------------------------
inline void FWidget::setFocusOnThisWidget (FocusTypes ft)
{
  auto last_focus = FWidget::getFocusWidget();

  if ( last_focus )
  {
    // Unfocus the currently focused widget
    last_focus->unsetFocus();

    // Send events for this widget
    if ( ! sendFocusOutEvent(last_focus, ft) )
      return;
  }

  // Use this widget for global focus
  FWidget::setFocusWidget(this);
  flags.focus.focus = true;

  // Activates the window with the focused widget
  setWindowFocus();

  // Send events for the follow widget
  sendFocusInEvent(this, ft);
}

//----------------------------------------------------------------------
inline auto FWidget::sendFailAtChildFocusEvent ( FWidget* widget
                                               , FocusTypes ft ) const -> bool
{
  if ( ! widget )
    return false;

  // Send event to the given widget
  FFocusEvent ncfc (Event::FailAtChildFocus);
  ncfc.setFocusType(ft);
  FApplication::sendEvent(widget, &ncfc);
  return ncfc.isAccepted();
}

//----------------------------------------------------------------------
inline auto FWidget::sendFocusOutEvent ( FWidget* widget
                                       , FocusTypes ft ) const -> bool
{
  if ( ! widget )
    return false;

  // Send event to the focus widget
  FFocusEvent f_out (Event::FocusOut);  // isAccepted() is default
  f_out.setFocusType(ft);
  FApplication::sendEvent(widget, &f_out);

  const auto& parent_widget = getParentWidget();

  if ( parent_widget )
  {
    // Send event to parent focus
    FFocusEvent cf_out (Event::ChildFocusOut);
    cf_out.setFocusType(ft);
    cf_out.ignore();
    FApplication::sendEvent(parent_widget, &cf_out);

    if ( cf_out.isAccepted() )
      f_out.ignore();
  }

  return f_out.isAccepted();
}

//----------------------------------------------------------------------
inline auto FWidget::sendFocusInEvent ( FWidget* widget
                                      , FocusTypes ft ) const -> bool
{
  if ( ! widget )
    return false;

  const auto& parent_widget = widget->getParentWidget();

  if ( parent_widget )
  {
    // Send event to the parent of the follow widget
    FFocusEvent cf_in (Event::ChildFocusIn);
    cf_in.setFocusType(ft);
    FApplication::sendEvent(parent_widget, &cf_in);
  }

  // Send event to the follow widget
  FFocusEvent f_in (Event::FocusIn);
  f_in.setFocusType(ft);
  FApplication::sendEvent(widget, &f_in);

  return f_in.isAccepted();
}


// non-member functions
//----------------------------------------------------------------------
auto isFocusNextKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Tab
        || key == FKey::Right
        || key == FKey::Down );
}

//----------------------------------------------------------------------
auto isFocusPrevKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Back_tab
        || key == FKey::Left
        || key == FKey::Up );
}

//----------------------------------------------------------------------
auto isDialogMenuKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Ctrl_caret     // Ctrl+^ (Ctrl+6)
        || key == FKey::F22            // Shift+F10
        || key == FKey::Shift_menu );  // Shift+Menu
}

//----------------------------------------------------------------------
auto isEnterKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Return
        || key == FKey::Enter );
}

//----------------------------------------------------------------------
auto isEscapeKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Escape
        || key == FKey::Escape_mintty );
}

//----------------------------------------------------------------------
auto isExpandComboBoxKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::F4
        || key == FKey::Meta_down
        || key == FKey::Ctrl_down );
}

//----------------------------------------------------------------------
auto isCollapseComboBoxKey (const FKey key) noexcept -> bool
{
  return ( key == FKey::Meta_up
        || key == FKey::Ctrl_up
        || isEscapeKey(key) );
}

//----------------------------------------------------------------------
auto getFirstFocusableWidget (const FObject::FObjectList& list) -> FWidget*
{
  if ( list.empty() )
    return nullptr;

  auto iter = list.cbegin();

  while ( iter != list.cend() )
  {
    if ( (*iter)->isWidget() )
    {
      auto child = static_cast<FWidget*>(*iter);

      if ( child->isEnabled() && child->acceptFocus() )
        return child;
    }

    ++iter;
  }

  return nullptr;
}

//----------------------------------------------------------------------
auto getLastFocusableWidget (const FObject::FObjectList& list) -> FWidget*
{
  if ( list.empty() )
    return nullptr;

  auto iter  = list.cend();

  do
  {
    --iter;

    if ( ! (*iter)->isWidget() )
      continue;

    auto child = static_cast<FWidget*>(*iter);

    if ( child->isEnabled() && child->acceptFocus() )
      return child;
  }
  while ( iter != list.cbegin() );

  return nullptr;
}

//----------------------------------------------------------------------
void setWidgetFocus (FWidget* widget)
{
  if ( ! widget || widget->hasFocus() )
    return;

  auto focused_widget = FWidget::getFocusWidget();
  widget->setFocus();

  if ( focused_widget && focused_widget->isWidget() )  // old focused widget
    focused_widget->redraw();

  widget->redraw();
  drawStatusBarMessage();
}

}  // namespace finalcut

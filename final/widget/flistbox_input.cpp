/***********************************************************************
* flistbox_input.cpp - FListBox keyboard, mouse, and search logic      *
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

#include "final/widget/flistbox.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListBox
//----------------------------------------------------------------------

// public methods of FListBox
//----------------------------------------------------------------------
void FListBox::onKeyPress (FKeyEvent* ev)
{
  const std::size_t current_before = selection.current;
  const int xoffset_before = scroll.xoffset;
  const int yoffset_before = scroll.yoffset;
  processKeyAction(ev);  // Process the keystrokes

  if ( current_before != selection.current )
    processRowChanged();

  if ( ev->isAccepted() )
  {
    const bool draw_vbar( yoffset_before != scroll.yoffset );
    const bool draw_hbar( xoffset_before != scroll.xoffset );
    updateDrawing (draw_vbar, draw_hbar);
  }
}

//----------------------------------------------------------------------
void FListBox::onMouseDown (FMouseEvent* ev)
{
  if ( isNonSelectMouseButtonPressed(ev) )
    return;

  setWidgetFocus(this);
  auto multi_selection = [this] (std::size_t pos) { multiSelection(pos); };
  handleMouseWithinListBounds(ev, multi_selection);
}

//----------------------------------------------------------------------
void FListBox::onMouseUp (FMouseEvent* ev)
{
  selection.click_on_list = false;

  if ( isDragging(drag_scroll) )
    stopDragScroll();

  if ( ev->getButton() != MouseButton::Left )
    return;

  if ( isWithinListBounds(ev->getPos())
    && ! isMultiSelection() )
    processSelect();
}

//----------------------------------------------------------------------
void FListBox::onMouseMove (FMouseEvent* ev)
{
  if ( isNonSelectMouseButtonPressed(ev) )
    return;

  auto multi_selection = [this] (std::size_t pos) { multiSelectionUpTo(pos); };
  handleMouseWithinListBounds(ev, multi_selection);

  // Auto-scrolling when dragging mouse outside the widget
  handleMouseDragging(ev);
}

//----------------------------------------------------------------------
void FListBox::onMouseDoubleClick (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left
    || ! isWithinListBounds(ev->getPos()) )
    return;

  if ( scroll.yoffset + ev->getY() - 1 > int(getCount()) )
    return;

  processClick();
}

//----------------------------------------------------------------------
void FListBox::onTimer (FTimerEvent*)
{
  const std::size_t current_before = selection.current;
  const int yoffset_before = scroll.yoffset;

  if ( canSkipDragScrolling() )
    return;

  if ( current_before != selection.current )
  {
    data.inc_search.clear();
    processRowChanged();

    // Handle multiple selections
    if ( isDragSelect() )
      multiSelectionUpTo(selection.current);
  }

  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.yoffset);

  if ( yoffset_before != scroll.yoffset )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListBox::onWheel (FWheelEvent* ev)
{
  const std::size_t current_before = selection.current;
  const int yoffset_before = scroll.yoffset;
  static constexpr int wheel_distance = 4;
  const auto& wheel = ev->getWheel();

  if ( isDragging(drag_scroll) )
    stopDragScroll();

  if ( wheel == MouseWheel::Up )
    wheelUp (wheel_distance);
  else if ( wheel == MouseWheel::Down )
    wheelDown (wheel_distance);
  else if ( wheel == MouseWheel::Left )
    wheelLeft (wheel_distance);
  else if ( wheel == MouseWheel::Right )
    wheelRight (wheel_distance);

  if ( current_before != selection.current )
  {
    data.inc_search.clear();
    processRowChanged();
  }

  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.yoffset);

  if ( yoffset_before != scroll.yoffset )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListBox::onFocusIn (FFocusEvent* in_ev)
{
  drawStatusBarMessage();
  data.inc_search.clear();
  FWidget::onFocusIn(in_ev);
}

//----------------------------------------------------------------------
void FListBox::onFocusOut (FFocusEvent* out_ev)
{
  delOwnTimers();
  data.inc_search.clear();
  FWidget::onFocusOut(out_ev);
}


// private methods of FListBox
//----------------------------------------------------------------------
void FListBox::mapKeyFunctions()
{
  data.key_map =
  {
    { FKey::Return    , [this] { acceptSelection(); } },
    { FKey::Enter     , [this] { acceptSelection(); } },
    { FKey::Up        , [this] { onePosUp(); } },
    { FKey::Down      , [this] { onePosDown(); } },
    { FKey::Left      , [this] { scrollLeft(); } },
    { FKey::Right     , [this] { scrollRight(); } },
    { FKey::Page_up   , [this] { onePageUp(); } },
    { FKey::Page_down , [this] { onePageDown(); } },
    { FKey::Home      , [this] { firstPos(); } },
    { FKey::End       , [this] { lastPos(); } }
  };

  data.key_map_result =
  {
    { FKey::Insert        , [this] { return changeSelectionAndPosition(); } },
    { FKey::Space         , [this] { return spacebarProcessing(); } },
    { FKey::Erase         , [this] { return deletePreviousCharacter(); } },
    { FKey::Backspace     , [this] { return deletePreviousCharacter(); } },
    { FKey::Escape        , [this] { return skipIncrementalSearch(); } },
    { FKey::Escape_mintty , [this] { return skipIncrementalSearch(); } }
  };
}

//----------------------------------------------------------------------
void FListBox::processKeyAction (FKeyEvent* ev)
{
  const auto idx = ev->key();
  const auto& iter = data.key_map.find(idx);

  if ( iter != data.key_map.end() )
  {
    iter->second();
    ev->accept();
  }
  else
  {
    const auto& iter_result = data.key_map_result.find(idx);

    if ( iter_result != data.key_map_result.end() )
    {
      if ( iter_result->second() )
        ev->accept();
    }
    else if ( keyIncSearchInput(idx) )
    {
      ev->accept();
    }
  }
}

//----------------------------------------------------------------------
void FListBox::multiSelection (std::size_t pos)
{
  if ( ! isMultiSelection() )
    return;

  if ( isSelected(pos) )
  {
    selection.mouse_select = false;
    unselectItem(pos);
  }
  else
  {
    selection.mouse_select = true;
    selectItem(pos);
  }

  processSelect();
  selection.select_from_item = int(pos);
}

//----------------------------------------------------------------------
void FListBox::multiSelectionUpTo (std::size_t pos)
{
  std::size_t from{};
  std::size_t to{};

  if ( ! isMultiSelection() || selection.select_from_item < 0 )
    return;

  if ( std::size_t(selection.select_from_item) > pos )
  {
    from = pos;
    to = std::size_t(selection.select_from_item) - 1;
  }
  else
  {
    from = std::size_t(selection.select_from_item) + 1;
    to = pos;
  }

  for (std::size_t i = from; i <= to; i++)
  {
    if ( selection.mouse_select )
    {
      selectItem(i);
      processSelect();
    }
    else
    {
      unselectItem(i);
      processSelect();
    }
  }

  selection.select_from_item = int(pos);
}

//----------------------------------------------------------------------
inline auto FListBox::isWithinListBounds (const FPoint& pos) const -> bool
{
  const auto max_x = int(getWidth());
  const auto max_y = int(getHeight());
  const int x = pos.getX();
  const int y = pos.getY();

  return x > 1
      && x < max_x
      && y > 1
      && y < max_y;
}

//----------------------------------------------------------------------
inline auto FListBox::skipIncrementalSearch() -> bool
{
  if ( ! data.inc_search.isEmpty() )
  {
    data.inc_search.clear();
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
auto FListBox::isNonSelectMouseButtonPressed (const FMouseEvent* ev) const -> bool
{
  if ( ev->getButton() != MouseButton::Left
    && ev->getButton() != MouseButton::Right )
    return true;

  if ( ev->getButton() == MouseButton::Right && ! isMultiSelection() )
    return true;

  return false;
}

//----------------------------------------------------------------------
template <typename MultiSelectionFunction>
void FListBox::handleMouseWithinListBounds ( const FMouseEvent* ev,
                                             const MultiSelectionFunction& multi_selection )
{
  const std::size_t current_before = selection.current;
  const int yoffset_before = scroll.yoffset;

  if ( ! isWithinListBounds(ev->getPos()) )
    return;

  selection.click_on_list = true;
  const std::size_t element_count = getCount();
  selection.current = std::size_t(scroll.yoffset + ev->getY() - 1);

  if ( selection.current > element_count )
    selection.current = element_count;

  data.inc_search.clear();

  // Handle multiple selections
  if ( ev->getButton() == MouseButton::Right )
    multi_selection(selection.current);

  if ( current_before != selection.current )
    processRowChanged();

  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.yoffset);

  if ( yoffset_before != scroll.yoffset )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListBox::handleMouseDragging (const FMouseEvent* ev)
{
  const int mouse_y = ev->getY();

  if ( selection.click_on_list && mouse_y < 2 )
    dragUp (ev->getButton());
  else if ( selection.click_on_list && mouse_y >= int(getHeight()) )
    dragDown (ev->getButton());
  else
    stopDragScroll();
}

//----------------------------------------------------------------------
inline void FListBox::acceptSelection()
{
  processClick();
  data.inc_search.clear();
}

//----------------------------------------------------------------------
inline auto FListBox::spacebarProcessing() -> bool
{
  const auto& inc_len = data.inc_search.getLength();

  if ( inc_len > 0 )  // Enter a spacebar for incremental search
  {
    data.inc_search += L' ';
    bool inc_found{false};
    auto iter = data.itemlist.begin();

    while ( iter != data.itemlist.end() )
    {
      if ( ! inc_found
        && data.inc_search.toLower()
        == iter->getText().left(inc_len + 1).toLower() )
      {
        setCurrentItem(iter);
        inc_found = true;
        break;
      }

      ++iter;
    }

    if ( ! inc_found )
    {
      data.inc_search.remove(inc_len, 1);
      return false;
    }
  }
  else if ( isMultiSelection() )  // Change selection
  {
    if ( isSelected(selection.current) )
      unselectItem(selection.current);
    else
      selectItem(selection.current);

    processSelect();
    data.inc_search.clear();
  }

  return true;
}

//----------------------------------------------------------------------
inline auto FListBox::changeSelectionAndPosition() -> bool
{
  if ( isMultiSelection() )
  {
    const auto& element_count = getCount();

    if ( isSelected(selection.current) )
      unselectItem(selection.current);
    else
      selectItem(selection.current);

    processSelect();
    selection.current++;

    if ( selection.current > element_count )
      selection.current = element_count;

    if ( selection.current - std::size_t(scroll.yoffset) + 1 >= getHeight() )
      scroll.yoffset++;

    return true;
  }

  data.inc_search.clear();
  return false;
}

//----------------------------------------------------------------------
inline auto FListBox::deletePreviousCharacter() -> bool
{
  const auto& inc_len = data.inc_search.getLength();

  if ( inc_len == 0 )
    return false;

  data.inc_search.remove(inc_len - 1, 1);

  if ( inc_len > 1 )
  {
    auto iter = data.itemlist.begin();

    while ( iter != data.itemlist.end() )
    {
      if ( data.inc_search.toLower()
           == iter->getText().left(inc_len - 1).toLower() )
      {
        setCurrentItem(iter);
        break;
      }

      ++iter;
    }
  }

  return true;
}

//----------------------------------------------------------------------
inline auto FListBox::keyIncSearchInput (FKey key) -> bool
{
  if ( key <= 0x20 || key > 0x10fff )
    return false;

  // incremental search
  if ( data.inc_search.isEmpty() )
    data.inc_search = wchar_t(key);
  else
    data.inc_search += wchar_t(key);

  const auto& inc_len = data.inc_search.getLength();
  bool inc_found{false};
  auto iter = data.itemlist.begin();

  while ( iter != data.itemlist.end() )
  {
    if ( ! inc_found
      && data.inc_search.toLower()
      == iter->getText().left(inc_len).toLower() )
    {
      setCurrentItem(iter);
      inc_found = true;
      break;
    }

    ++iter;
  }

  if ( ! inc_found )
  {
    data.inc_search.remove(inc_len - 1, 1);
    return inc_len != 1;
  }

  return true;
}

//----------------------------------------------------------------------
inline auto FListBox::isDragSelect() const -> bool
{
  return drag_scroll == DragScrollMode::SelectUpward
      || drag_scroll == DragScrollMode::SelectDownward;
}

//----------------------------------------------------------------------
inline auto FListBox::canSkipDragScrolling() -> bool
{
  bool is_upward_scroll ( drag_scroll == DragScrollMode::Upward
                       || drag_scroll == DragScrollMode::SelectUpward );
  bool is_downward_scroll ( drag_scroll == DragScrollMode::Downward
                         || drag_scroll == DragScrollMode::SelectDownward );
  return ( is_upward_scroll && ! dragScrollUp() )
      || ( is_downward_scroll && ! dragScrollDown() );
}

}  // namespace finalcut

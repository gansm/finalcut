/***********************************************************************
* flistbox_scroll.cpp - FListBox navigation and drag scrolling         *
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

// private methods of FListBox
//----------------------------------------------------------------------
void FListBox::wheelUp (int pagesize)
{
  if ( scroll.yoffset == 0 )
    return;

  scroll.yoffset -= pagesize;

  if ( scroll.yoffset < 0 )
  {
    selection.current -= std::size_t(pagesize) + std::size_t(scroll.yoffset);
    scroll.yoffset = 0;
  }
  else
    selection.current -= std::size_t(pagesize);

  if ( selection.current < 1 )
    selection.current = 1;
}

//----------------------------------------------------------------------
void FListBox::wheelDown (int pagesize)
{
  const auto& element_count = getCount();
  auto yoffset_end = int(element_count - getClientHeight());

  if ( yoffset_end < 0 )
    yoffset_end = 0;

  if ( scroll.yoffset == yoffset_end )
    return;

  scroll.yoffset += pagesize;

  if ( scroll.yoffset > yoffset_end )
  {
    selection.current += std::size_t(pagesize - (scroll.yoffset - yoffset_end));
    scroll.yoffset = yoffset_end;
  }
  else
    selection.current += std::size_t(pagesize);

  if ( selection.current > element_count )
    selection.current = element_count;
}

//----------------------------------------------------------------------
void FListBox::wheelLeft (int pagesize)
{
  if ( getCount() == 0 || scroll.xoffset == 0 )
    return;

  const int xoffset_before = scroll.xoffset;
  scrollLeft (pagesize);
  const bool draw_hbar(xoffset_before != scroll.xoffset);
  updateDrawing (false, draw_hbar);
}

//----------------------------------------------------------------------
void FListBox::wheelRight (int pagesize)
{
  if ( getCount() == 0 )
    return;

  const int xoffset_before = scroll.xoffset;
  scrollRight (pagesize);
  const bool draw_hbar(xoffset_before != scroll.xoffset);
  updateDrawing (false, draw_hbar);
}

//----------------------------------------------------------------------
auto FListBox::dragScrollUp() -> bool
{
  if ( selection.current == 1 )
  {
    drag_scroll = DragScrollMode::None;
    return false;
  }

  prevListItem (scroll.distance);
  return true;
}

//----------------------------------------------------------------------
auto FListBox::dragScrollDown() -> bool
{
  const auto& element_count = getCount();

  if ( selection.current == element_count )
  {
    drag_scroll = DragScrollMode::None;
    return false;
  }

  nextListItem (scroll.distance);
  return true;
}

//----------------------------------------------------------------------
void FListBox::dragUp (MouseButton mouse_button)
{
  if ( isDragging(drag_scroll)
    && scroll.distance < int(getClientHeight()) )
    scroll.distance++;

  if ( ! scroll.timer && selection.current > 1 )
  {
    scroll.timer = true;
    addTimer(scroll.repeat);

    if ( mouse_button == MouseButton::Right )
      drag_scroll = DragScrollMode::SelectUpward;
    else
      drag_scroll = DragScrollMode::Upward;
  }

  if ( selection.current == 1 )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
void FListBox::dragDown (MouseButton mouse_button)
{
  if ( isDragging(drag_scroll)
    && scroll.distance < int(getClientHeight()) )
    scroll.distance++;

  if ( ! scroll.timer && selection.current < getCount() )
  {
    scroll.timer = true;
    addTimer(scroll.repeat);

    if ( mouse_button == MouseButton::Right )
      drag_scroll = DragScrollMode::SelectDownward;
    else
      drag_scroll = DragScrollMode::Downward;
  }

  if ( selection.current == getCount() )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
void FListBox::stopDragScroll()
{
  delOwnTimers();
  drag_scroll = DragScrollMode::None;
  scroll.distance = 1;
  scroll.timer = false;
}

//----------------------------------------------------------------------
void FListBox::prevListItem (int distance)
{
  if ( selection.current == 1 )
    return;

  if ( selection.current <= std::size_t(distance) )
    selection.current = 1;
  else
    selection.current -= std::size_t(distance);

  if ( selection.current <= std::size_t(scroll.yoffset) )
  {
    if ( scroll.yoffset < distance )
      scroll.yoffset = 0;
    else
      scroll.yoffset -= distance;
  }
}

//----------------------------------------------------------------------
void FListBox::nextListItem (int distance)
{
  const auto& element_count = getCount();
  const auto yoffset_end = int(element_count - getClientHeight());

  if ( selection.current == element_count )
    return;

  if ( selection.current + std::size_t(distance) > element_count  )
    selection.current = element_count;
  else
    selection.current += std::size_t(distance);

  if ( selection.current - std::size_t(scroll.yoffset) > getClientHeight() )
  {
    if ( scroll.yoffset > yoffset_end - distance )
      scroll.yoffset = yoffset_end;
    else
      scroll.yoffset += distance;
  }
}
//----------------------------------------------------------------------
void FListBox::scrollToX (int val)
{
  static constexpr std::size_t padding_space = 2;  // 1 leading + 1 trailing space
  const std::size_t xoffset_end = max_line_width - getClientWidth()
                                + padding_space;

  if ( scroll.xoffset == val )
    return;

  scroll.xoffset = val;

  if ( scroll.xoffset > int(xoffset_end) )
    scroll.xoffset = int(xoffset_end);

  if ( scroll.xoffset < 0 )
    scroll.xoffset = 0;
}

//----------------------------------------------------------------------
void FListBox::scrollToY (int val)
{
  const std::size_t element_count = getCount();
  const auto yoffset_end = int(element_count - getClientHeight());

  if ( scroll.yoffset == val )
    return;

  const int c = int(selection.current) - scroll.yoffset;
  scroll.yoffset = val;

  if ( scroll.yoffset > yoffset_end )
    scroll.yoffset = yoffset_end;

  if ( scroll.yoffset < 0 )
    scroll.yoffset = 0;

  selection.current = std::size_t(scroll.yoffset) + std::size_t(c);

  if ( selection.current < std::size_t(scroll.yoffset) )
    selection.current = std::size_t(scroll.yoffset);

  if ( selection.current > element_count )
    selection.current = element_count;
}

//----------------------------------------------------------------------
void FListBox::scrollLeft (int distance)
{
  if ( scroll.xoffset == 0 )
    return;

  scroll.xoffset -= distance;

  if ( scroll.xoffset < 0 )
    scroll.xoffset = 0;
}

//----------------------------------------------------------------------
void FListBox::scrollRight (int distance)
{
  static constexpr std::size_t padding_space = 2;  // 1 leading + 1 trailing space
  const std::size_t xoffset_end = max_line_width - getClientWidth()
                                + padding_space;
  scroll.xoffset += distance;

  if ( scroll.xoffset == int(xoffset_end) )
    return;

  if ( scroll.xoffset > int(xoffset_end) )
    scroll.xoffset = int(xoffset_end);

  if ( scroll.xoffset < 0 )
    scroll.xoffset = 0;
}

//----------------------------------------------------------------------
void FListBox::scrollLeft()
{
  scrollLeft(1);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::scrollRight()
{
  scrollRight(1);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::onePosUp()
{
  prevListItem (1);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::onePosDown()
{
  nextListItem (1);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::onePageUp()
{
  const int pagesize = int(getClientHeight()) - 1;
  prevListItem (pagesize);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::onePageDown()
{
  const int pagesize = int(getClientHeight()) - 1;
  nextListItem (pagesize);
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::firstPos()
{
  selection.current = 1;
  scroll.yoffset = 0;
  data.inc_search.clear();
}

//----------------------------------------------------------------------
void FListBox::lastPos()
{
  const auto& element_count = getCount();
  const auto yoffset_end = int(element_count - getClientHeight());
  selection.current = element_count;

  if ( selection.current > getClientHeight() )
    scroll.yoffset = yoffset_end;

  data.inc_search.clear();
}

//----------------------------------------------------------------------
inline void FListBox::handleSelectionChange (const std::size_t current_before)
{
  if ( current_before == selection.current )
    return;

  data.inc_search.clear();
  processRowChanged();
}

//----------------------------------------------------------------------
inline void FListBox::handleXOffsetChange (const int xoffset_before)
{
  if ( xoffset_before == scroll.xoffset )
    return;

  data.inc_search.clear();
}

//----------------------------------------------------------------------
inline void FListBox::handleVerticalScrollBarUpdate ( const FScrollBar::ScrollType scroll_type
                                                    , const int yoffset_before ) const
{
  if ( scroll_type < FScrollBar::ScrollType::StepBackward )
    return;

  scroll.vbar->setValue (scroll.yoffset);

  if ( yoffset_before != scroll.yoffset )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
inline void FListBox::handleHorizontalScrollBarUpdate ( const FScrollBar::ScrollType scroll_type
                                                      , const int xoffset_before ) const
{
  if ( scroll_type < FScrollBar::ScrollType::StepBackward )
    return;

  scroll.hbar->setValue (scroll.xoffset);

  if ( xoffset_before != scroll.xoffset )
    scroll.hbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
inline auto FListBox::getVerticalScrollDistance (const FScrollBar::ScrollType scroll_type) const -> int
{
  if ( scroll_type == FScrollBar::ScrollType::PageBackward
    || scroll_type == FScrollBar::ScrollType::PageForward )
  {
    return int(getClientHeight());
  }

  return 1;
}

//----------------------------------------------------------------------
inline auto FListBox::getHorizontalScrollDistance (const FScrollBar::ScrollType scroll_type) const -> int
{
  if ( scroll_type == FScrollBar::ScrollType::PageBackward
    || scroll_type == FScrollBar::ScrollType::PageForward )
  {
    static constexpr int padding_space = 2;  // 1 leading space + 1 trailing space
    return int(getClientWidth()) - padding_space;
  }

  return 1;
}

//----------------------------------------------------------------------
void FListBox::executeVerticalScroll (FScrollBar::ScrollType scroll_type)
{
  static constexpr int wheel_distance = 4;
  const int distance = getVerticalScrollDistance(scroll_type);

  switch ( scroll_type )
  {
    case FScrollBar::ScrollType::PageBackward:
    case FScrollBar::ScrollType::StepBackward:
      prevListItem (distance);
      break;

    case FScrollBar::ScrollType::PageForward:
    case FScrollBar::ScrollType::StepForward:
      nextListItem (distance);
      break;

    case FScrollBar::ScrollType::Jump:
      scrollToY (scroll.vbar->getValue());
      break;

    case FScrollBar::ScrollType::WheelUp:
    case FScrollBar::ScrollType::WheelLeft:
      wheelUp (wheel_distance);
      break;

    case FScrollBar::ScrollType::WheelDown:
    case FScrollBar::ScrollType::WheelRight:
      wheelDown (wheel_distance);
      break;

    default:
      throw std::invalid_argument{"Invalid scroll type"};
  }
}

//----------------------------------------------------------------------
void FListBox::executeHorizontalScroll (FScrollBar::ScrollType scroll_type)
{
  static constexpr int wheel_distance = 4;
  const int distance = getHorizontalScrollDistance(scroll_type);

  switch ( scroll_type )
  {
    case FScrollBar::ScrollType::PageBackward:
    case FScrollBar::ScrollType::StepBackward:
      scrollLeft (distance);
      break;

    case FScrollBar::ScrollType::PageForward:
    case FScrollBar::ScrollType::StepForward:
      scrollRight (distance);
      break;

    case FScrollBar::ScrollType::Jump:
      scrollToX (scroll.hbar->getValue());
      break;

    case FScrollBar::ScrollType::WheelUp:
    case FScrollBar::ScrollType::WheelLeft:
      scrollLeft (wheel_distance);
      break;

    case FScrollBar::ScrollType::WheelDown:
    case FScrollBar::ScrollType::WheelRight:
      scrollRight (wheel_distance);
      break;

    default:
      throw std::invalid_argument{"Invalid scroll type"};
  }
}

//----------------------------------------------------------------------
void FListBox::cb_vbarChange (const FWidget*)
{
  const auto scroll_type = scroll.vbar->getScrollType();
  const std::size_t current_before = selection.current;
  const int yoffset_before = scroll.yoffset;
  executeVerticalScroll(scroll_type);
  handleSelectionChange(current_before);

  if ( isShown() )
    drawList();

  handleVerticalScrollBarUpdate(scroll_type, yoffset_before);
}

//----------------------------------------------------------------------
void FListBox::cb_hbarChange (const FWidget*)
{
  const auto scroll_type = scroll.hbar->getScrollType();
  const int xoffset_before = scroll.xoffset;
  executeHorizontalScroll(scroll_type);
  handleXOffsetChange(xoffset_before);

  if ( isShown() )
    drawList();

  handleHorizontalScrollBarUpdate(scroll_type, xoffset_before);
}

}  // namespace finalcut

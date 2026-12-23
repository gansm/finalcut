/***********************************************************************
* flistview_scroll.cpp - FListView navigation and drag scrolling       *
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

#include "final/widget/flistview.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListView
//----------------------------------------------------------------------

// protected methods of FListView
//----------------------------------------------------------------------
void FListView::adjustViewport (const int element_count)
{
  const auto height = int(getClientHeight());

  if ( height <= 0 || element_count == 0 )
    return;

  if ( element_count < height )
  {
    scroll.first_visible_line = data.itemlist.begin();
    scroll.last_visible_line = scroll.first_visible_line + element_count - 1;
  }

  if ( scroll.first_visible_line.getPosition() > element_count - height  )
  {
    const int difference = scroll.first_visible_line.getPosition()
                         - (element_count - height);

    if ( scroll.first_visible_line.getPosition() >= difference )
    {
      scroll.first_visible_line -= difference;
      scroll.last_visible_line -= difference;
    }
  }

  const int after_last_visible_line = scroll.first_visible_line.getPosition()
                                    + height;

  if ( scroll.last_visible_line.getPosition() >= after_last_visible_line )
    scroll.last_visible_line = scroll.first_visible_line + height - 1;

  if ( selection.current_iter.getPosition() > scroll.last_visible_line.getPosition() )
    selection.current_iter = scroll.last_visible_line;
}

//----------------------------------------------------------------------
void FListView::adjustScrollBars (const std::size_t element_count) const
{
  const std::size_t width = getClientWidth();
  const std::size_t height = getClientHeight();
  scroll.vbar->setMaximum (getScrollBarMaxVertical(element_count));
  scroll.vbar->setPageSize (int(element_count), int(height));
  scroll.vbar->setX (int(getWidth()));
  scroll.vbar->setHeight (height, false);
  scroll.vbar->resize();

  scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
  scroll.hbar->setPageSize (int(max_line_width), int(width));
  scroll.hbar->setY (int(getHeight()));
  scroll.hbar->setWidth (width, false);
  scroll.hbar->resize();

  if ( isHorizontallyScrollable() )
    scroll.hbar->show();
  else
    scroll.hbar->hide();

  if ( isVerticallyScrollable() )
    scroll.vbar->show();
  else
    scroll.vbar->hide();
}

//----------------------------------------------------------------------
void FListView::adjustSize()
{
  FWidget::adjustSize();
  const std::size_t element_count = getCount();
  adjustViewport (int(element_count));
  adjustScrollBars (element_count);
}


// private methods of FListView
//----------------------------------------------------------------------
auto FListView::canSkipDragScrolling() -> bool
{
  const int position_before = selection.current_iter.getPosition();
  bool is_upward_scroll ( drag_scroll == DragScrollMode::Upward
                       || drag_scroll == DragScrollMode::SelectUpward );
  bool is_downward_scroll ( drag_scroll == DragScrollMode::Downward
                         || drag_scroll == DragScrollMode::SelectDownward );
  return ( is_upward_scroll && ! dragScrollUp(position_before) )
      || ( is_downward_scroll && ! dragScrollDown(position_before) );
}

//----------------------------------------------------------------------
void FListView::wheelUp (int pagesize)
{
  if ( isItemListEmpty() || selection.current_iter.getPosition() == 0 )
    return;

  if ( scroll.first_visible_line.getPosition() >= pagesize )
  {
    selection.current_iter -= pagesize;
    scroll.first_visible_line -= pagesize;
    scroll.last_visible_line -= pagesize;
  }
  else
  {
    // Save relative position from the first line
    const int ry = selection.current_iter.getPosition() - scroll.first_visible_line.getPosition();
    // Save difference from top
    const int difference = scroll.first_visible_line.getPosition();
    scroll.first_visible_line -= difference;
    scroll.last_visible_line -= difference;
    setRelativePosition(ry);
  }
}

//----------------------------------------------------------------------
void FListView::wheelDown (int pagesize)
{
  if ( isItemListEmpty() )
    return;

  const auto element_count = int(getCount());

  if ( selection.current_iter.getPosition() + 1 == element_count )
    return;

  if ( scroll.last_visible_line.getPosition() < element_count - pagesize )
  {
    selection.current_iter += pagesize;
    scroll.first_visible_line += pagesize;
    scroll.last_visible_line += pagesize;
  }
  else
  {
    // Save relative position from the first line
    const int ry = selection.current_iter.getPosition() - scroll.first_visible_line.getPosition();
    // Save difference from bottom
    const int difference = element_count - scroll.last_visible_line.getPosition() - 1;
    scroll.first_visible_line += difference;
    scroll.last_visible_line += difference;
    setRelativePosition(ry);
  }
}

//----------------------------------------------------------------------
void FListView::wheelLeft (int pagesize)
{
  if ( isItemListEmpty() || scroll.xoffset == 0 )
    return;

  const int xoffset_before = scroll.xoffset;
  scrollBy (-pagesize, 0);
  const bool draw_hbar(xoffset_before != scroll.xoffset);
  updateDrawing (false, draw_hbar);
}

//----------------------------------------------------------------------
void FListView::wheelRight (int pagesize)
{
  if ( isItemListEmpty() )
    return;

  const int xoffset_before = scroll.xoffset;
  scrollBy (pagesize, 0);
  const bool draw_hbar(xoffset_before != scroll.xoffset);
  updateDrawing (false, draw_hbar);
}

//----------------------------------------------------------------------
auto FListView::dragScrollUp (int position_before) -> bool
{
  if ( position_before == 0 )
  {
    drag_scroll = DragScrollMode::None;
    return false;
  }

  stepBackward_impl(scroll.distance);
  return true;
}

//----------------------------------------------------------------------
auto FListView::dragScrollDown (int position_before) -> bool
{
  const auto element_count = int(getCount());

  if ( position_before + 1 == element_count )
  {
    drag_scroll = DragScrollMode::None;
    return false;
  }

  stepForward_impl(scroll.distance);
  return true;
}

//----------------------------------------------------------------------
void FListView::dragUp (MouseButton mouse_button)
{
  if ( isDragging(drag_scroll)
    && scroll.distance < int(getClientHeight()) )
    scroll.distance++;

  if ( ! scroll.timer && selection.current_iter.getPosition() > 0 )
  {
    scroll.timer = true;
    addTimer(scroll.repeat);

    if ( mouse_button == MouseButton::Right )
      drag_scroll = DragScrollMode::SelectUpward;
    else
      drag_scroll = DragScrollMode::Upward;
  }

  if ( selection.current_iter.getPosition() == 0 )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
void FListView::dragDown (MouseButton mouse_button)
{
  if ( isDragging(drag_scroll)
    && scroll.distance < int(getClientHeight()) )
    scroll.distance++;

  if ( ! scroll.timer && selection.current_iter.getPosition() <= int(getCount()) )
  {
    scroll.timer = true;
    addTimer(scroll.repeat);

    if ( mouse_button == MouseButton::Right )
      drag_scroll = DragScrollMode::SelectDownward;
    else
      drag_scroll = DragScrollMode::Downward;
  }

  if ( selection.current_iter.getPosition() - 1 == int(getCount()) )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
void FListView::stopDragScroll()
{
  delOwnTimers();
  scroll.timer = false;
  scroll.distance = 1;
  drag_scroll = DragScrollMode::None;
}

//----------------------------------------------------------------------
void FListView::collapseAndScrollLeft()
{
  const auto item = getCurrentItem();

  if ( scroll.xoffset != 0 || ! item || isItemListEmpty() )
  {
    if ( scroll.xoffset > 0 )  // Scroll left
      scroll.xoffset--;

    return;
  }

  if ( isTreeView() && item->isExpandable() && item->isExpand() )
  {
    // Collapse element
    item->collapse();
    adjustSize();
    scroll.vbar->calculateSliderValues();
    // Force vertical scroll bar redraw
    scroll.first_line_position_before = -1;
    return;
  }

  jumpToParentElement(item);
}

//----------------------------------------------------------------------
inline void FListView::jumpToParentElement (const FListViewItem* item)
{
  if ( ! item->hasParent()
    || ! item->getParent()->isInstanceOf("FListViewItem") )
    return;

  const int position_before = selection.current_iter.getPosition();
  selection.current_iter.parentElement();  // Set the iterator to the parent

  if ( selection.current_iter.getPosition() >= scroll.first_line_position_before )
    return;

  const int difference = position_before - selection.current_iter.getPosition();

  if ( scroll.first_visible_line.getPosition() >= difference )
  {
    scroll.first_visible_line -= difference;
    scroll.last_visible_line -= difference;
  }
  else
  {
    const int d = scroll.first_visible_line.getPosition();
    scroll.first_visible_line -= d;
    scroll.last_visible_line -= d;
  }
}

//----------------------------------------------------------------------
void FListView::expandAndScrollRight()
{
  const int xoffset_end = int(max_line_width) - int(getClientWidth());
  const auto item = getCurrentItem();

  if ( isTreeView() && ! isItemListEmpty() && item
    && item->isExpandable() && ! item->isExpand() )
  {
    // Expand element
    item->expand();
    adjustScrollBars (getCount());
    // Force vertical scroll bar redraw
    scroll.first_line_position_before = -1;
  }
  else
  {
    // Scroll right
    if ( scroll.xoffset < xoffset_end )
      scroll.xoffset++;

    if ( scroll.xoffset < 0 )
      scroll.xoffset = 0;
  }
}

//----------------------------------------------------------------------
void FListView::firstPos_impl()
{
  if ( isItemListEmpty() )
    return;

  selection.current_iter -= selection.current_iter.getPosition();
  const int difference = scroll.first_visible_line.getPosition();
  scroll.first_visible_line -= difference;
  scroll.last_visible_line -= difference;
}

//----------------------------------------------------------------------
void FListView::lastPos_impl()
{
  if ( isItemListEmpty() )
    return;

  const auto element_count = int(getCount());
  const int current_pos_offset = element_count - (selection.current_iter.getPosition() + 1);
  selection.current_iter += current_pos_offset;
  const int difference = element_count - (scroll.last_visible_line.getPosition() + 1);
  scroll.first_visible_line += difference;
  scroll.last_visible_line += difference;
}

//----------------------------------------------------------------------
auto FListView::expandSubtree() -> bool
{
  if ( isItemListEmpty() )
    return false;

  auto item = getCurrentItem();

  if ( isTreeView() && item->isExpandable() && ! item->isExpand() )
  {
    item->expand();
    adjustScrollBars (getCount());
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
auto FListView::collapseSubtree() -> bool
{
  if ( isItemListEmpty() )
    return false;

  auto item = getCurrentItem();

  if ( isTreeView() && item->isExpandable() && item->isExpand() )
  {
    item->collapse();
    adjustScrollBars (getCount());
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
void FListView::setRelativePosition (int ry)
{
  selection.current_iter = scroll.first_visible_line + ry;
}

//----------------------------------------------------------------------
void FListView::stepForward_impl()
{
  if ( isItemListEmpty() )
    return;

  // Scroll logic
  if ( selection.current_iter == scroll.last_visible_line )
  {
    ++scroll.last_visible_line;

    if ( scroll.last_visible_line == data.itemlist.end() )
      --scroll.last_visible_line;
    else
      ++scroll.first_visible_line;
  }

  // Iterator logic
  ++selection.current_iter;

  if ( selection.current_iter == data.itemlist.end() )
    --selection.current_iter;
}

//----------------------------------------------------------------------
void FListView::stepBackward_impl()
{
  if ( isItemListEmpty() )
    return;

  // Scroll logic
  if ( selection.current_iter == scroll.first_visible_line
    && selection.current_iter != data.itemlist.begin() )
  {
    --scroll.first_visible_line;
    --scroll.last_visible_line;
  }

  // Iterator logic
  if ( selection.current_iter != data.itemlist.begin() )
    --selection.current_iter;
}

//----------------------------------------------------------------------
void FListView::stepForward_impl (int distance)
{
  if ( isItemListEmpty() )
    return;

  // Iterator logic
  const auto element_count = int(getCount());
  const int current_pos = selection.current_iter.getPosition();

  if ( current_pos + 1 >= element_count )
    return;

  distance = std::min(distance, element_count - current_pos - 1);
  selection.current_iter += distance;

  // Scroll logic
  const auto last_visible_line_pos = scroll.last_visible_line.getPosition();

  if ( selection.current_iter.getPosition() > last_visible_line_pos )
  {
    const int difference = std::min(distance, element_count - last_visible_line_pos - 1);
    scroll.first_visible_line += difference;
    scroll.last_visible_line += difference;
  }
}

//----------------------------------------------------------------------
void FListView::stepBackward_impl (int distance)
{
  if ( isItemListEmpty() || selection.current_iter.getPosition() == 0 )
    return;

  // Iterator logic
  const int current_pos = selection.current_iter.getPosition();
  distance = std::min(distance, current_pos);
  selection.current_iter -= distance;

  // Scroll logic
  const auto first_visible_line_pos = scroll.first_visible_line.getPosition();

  if ( selection.current_iter.getPosition() < first_visible_line_pos )
  {
    const int difference = std::min(distance, first_visible_line_pos);
    scroll.first_visible_line -= difference;
    scroll.last_visible_line -= difference;
  }
}

//----------------------------------------------------------------------
void FListView::scrollToX (int x)
{
  if ( scroll.xoffset == x )
    return;

  scroll.xoffset = x;
  const int xoffset_end = int(max_line_width) - int(getClientWidth());
  scroll.xoffset = std::max(0, std::min(scroll.xoffset, xoffset_end));
}

//----------------------------------------------------------------------
void FListView::scrollToY (int y)
{
  const int pagesize = int(getClientHeight()) - 1;
  const auto element_count = int(getCount());

  if ( scroll.first_visible_line.getPosition() == y )
    return;

  // Save relative position from the top line
  const int ry = selection.current_iter.getPosition() - scroll.first_visible_line.getPosition();

  if ( y + pagesize <= element_count )
  {
    scroll.first_visible_line = FListViewIterator(data.itemlist.begin()) + y;
    setRelativePosition (ry);
    scroll.last_visible_line = scroll.first_visible_line + pagesize;
  }
  else
  {
    const int difference = element_count - scroll.last_visible_line.getPosition() - 1;
    selection.current_iter += difference;
    scroll.first_visible_line += difference;
    scroll.last_visible_line += difference;
  }
}

//----------------------------------------------------------------------
void FListView::scrollTo (int x, int y)
{
  scrollToX(x);
  scrollToY(y);
}

//----------------------------------------------------------------------
void FListView::scrollBy (int dx, int dy)
{
  scrollToX(scroll.xoffset + dx);

  if ( dy > 0 )
    stepForward_impl(dy);

  if ( dy < 0 )
    stepBackward_impl(-dy);
}

//----------------------------------------------------------------------
auto FListView::getScrollBarMaxHorizontal() const noexcept -> int
{
  const std::size_t width = getClientWidth();
  return max_line_width > width
         ? int(max_line_width - width)
         : 0;
}

//----------------------------------------------------------------------
auto FListView::getScrollBarMaxVertical (const std::size_t element_count) const noexcept -> int
{
  const std::size_t height = getClientHeight();
  return element_count > height
         ? int(element_count - height)
         : 0;
}

//----------------------------------------------------------------------
inline void FListView::updateViewAfterVBarChange (const FScrollBar::ScrollType scroll_type)
{
  if ( isShown() )
    drawList();

  if ( scroll_type >= FScrollBar::ScrollType::StepBackward
    && scroll_type <= FScrollBar::ScrollType::PageForward )
  {
    scroll.vbar->setValue (scroll.first_visible_line.getPosition());

    if ( scroll.first_line_position_before != scroll.first_visible_line.getPosition() )
      scroll.vbar->drawBar();

    forceTerminalUpdate();
  }
}

//----------------------------------------------------------------------
inline void FListView::updateViewAfterHBarChange ( const FScrollBar::ScrollType scroll_type
                                                 , const int xoffset_before )
{
  if ( isShown() )
  {
    drawHeadlines();
    drawList();
  }

  if ( scroll_type >= FScrollBar::ScrollType::StepBackward )
  {
    scroll.hbar->setValue (scroll.xoffset);

    if ( xoffset_before != scroll.xoffset )
      scroll.hbar->drawBar();

    forceTerminalUpdate();
  }
}

//----------------------------------------------------------------------
inline auto FListView::getVerticalScrollDistance (const FScrollBar::ScrollType scroll_type) const -> int
{
  if ( scroll_type == FScrollBar::ScrollType::PageBackward
    || scroll_type == FScrollBar::ScrollType::PageForward )
  {
    return int(getClientHeight());
  }

  return 1;
}

//----------------------------------------------------------------------
inline auto FListView::getHorizontalScrollDistance (const FScrollBar::ScrollType scroll_type) const -> int
{
  if ( scroll_type == FScrollBar::ScrollType::PageBackward
    || scroll_type == FScrollBar::ScrollType::PageForward )
  {
    return int(getClientWidth());
  }

  return 1;
}

//----------------------------------------------------------------------
void FListView::executeVerticalScroll (FScrollBar::ScrollType scroll_type)
{
  static constexpr int wheel_distance = 4;
  int distance = getVerticalScrollDistance(scroll_type);

  switch ( scroll_type )
  {
    case FScrollBar::ScrollType::PageBackward:
    case FScrollBar::ScrollType::StepBackward:
      stepBackward_impl(distance);
      break;

    case FScrollBar::ScrollType::PageForward:
    case FScrollBar::ScrollType::StepForward:
      stepForward_impl(distance);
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
void FListView::executeHorizontalScroll (FScrollBar::ScrollType scroll_type)
{
  static constexpr int wheel_distance = 4;
  int distance = getHorizontalScrollDistance(scroll_type);

  switch ( scroll_type )
  {
    case FScrollBar::ScrollType::PageBackward:
    case FScrollBar::ScrollType::StepBackward:
      scrollBy (-distance, 0);
      break;

    case FScrollBar::ScrollType::PageForward:
    case FScrollBar::ScrollType::StepForward:
      scrollBy (distance, 0);
      break;

    case FScrollBar::ScrollType::Jump:
      scrollToX (scroll.hbar->getValue());
      break;

    case FScrollBar::ScrollType::WheelUp:
    case FScrollBar::ScrollType::WheelLeft:
      scrollBy (-wheel_distance, 0);
      break;

    case FScrollBar::ScrollType::WheelDown:
    case FScrollBar::ScrollType::WheelRight:
      scrollBy (wheel_distance, 0);
      break;

    default:
      throw std::invalid_argument{"Invalid scroll type"};
  }
}

//----------------------------------------------------------------------
void FListView::cb_vbarChange (const FWidget*)
{
  const auto scroll_type = scroll.vbar->getScrollType();
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();
  executeVerticalScroll(scroll_type);
  updateViewAfterVBarChange (scroll_type);
}

//----------------------------------------------------------------------
void FListView::cb_hbarChange (const FWidget*)
{
  const auto scroll_type = scroll.hbar->getScrollType();
  const int xoffset_before = scroll.xoffset;
  executeHorizontalScroll(scroll_type);
  updateViewAfterHBarChange (scroll_type, xoffset_before);
}

}  // namespace finalcut

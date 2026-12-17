/***********************************************************************
* flistbox.cpp - Widget FListBox and FListBoxItem                      *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2014-2026 Markus Gans                                      *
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

#include <algorithm>
#include <memory>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fwidgetcolors.h"
#include "final/util/fstring.h"
#include "final/vterm/fcolorpair.h"
#include "final/widget/flistbox.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListBox
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FListBox::FListBox (FWidget* parent)
  : FWidget{parent}
{
  init();
}

//----------------------------------------------------------------------
FListBox::~FListBox()  // destructor
{
  delete data.source_container;  // for lazy conversion
  data.source_container = nullptr;
  delOwnTimers();
}


// public methods of FListBox
//----------------------------------------------------------------------
void FListBox::setCurrentItem (std::size_t index)
{
  if ( index == selection.current )
    return;

  const std::size_t element_count = getCount();

  if ( index > element_count )
    selection.current = element_count;
  else if ( index < 1 )
    selection.current = 1;
  else
    selection.current = index;

  scroll.xoffset = 0;
  scroll.yoffset = 0;
  adjustSize();
  scroll.vbar->setValue(scroll.yoffset);
  redraw();
}

//----------------------------------------------------------------------
void FListBox::setCurrentItem (FListBoxItems::iterator iter)
{
  const auto index = std::size_t(std::distance(data.itemlist.begin(), iter)) + 1;
  setCurrentItem(index);
}

//----------------------------------------------------------------------
void FListBox::showInsideBrackets ( const std::size_t index
                                  , BracketType b )
{
  auto iter = index2iterator(index - 1);
  iter->brackets = b;

  if ( b == BracketType::None )
    return;

  const auto column_width = getColumnWidth(iter->getText()) + 2;

  if ( column_width <= max_line_width )
    return;

  max_line_width = column_width;

  if ( column_width >= getWidth() - nf_offset - 3 )
  {
    scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
    scroll.hbar->setPageSize (int(max_line_width), int(getMaxWidth()));
    scroll.hbar->setValue (scroll.xoffset);

    if ( ! scroll.hbar->isShown() )
      scroll.hbar->show();
  }
}

//----------------------------------------------------------------------
void FListBox::setSize (const FSize& size, bool adjust)
{
  FWidget::setSize (size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListBox::setGeometry ( const FPoint& pos, const FSize& size
                           , bool adjust )
{
  FWidget::setGeometry (pos, size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListBox::setText (const FString& txt)
{
  data.text.setString(txt);
}

//----------------------------------------------------------------------
void FListBox::hide()
{
  FWidget::hide();
  hideRegion (getSize());
}

//----------------------------------------------------------------------
void FListBox::insert (const FListBoxItem& listItem)
{
  insert (FListBoxItem{listItem});
}

//----------------------------------------------------------------------
void FListBox::insert (FListBoxItem&& listItem)
{
  const auto column_width = getColumnWidth(listItem.text);
  const bool has_brackets(listItem.brackets != BracketType::None);
  recalculateHorizontalBar (column_width, has_brackets);

  data.itemlist.push_back (std::move(listItem));

  if ( selection.current == 0 )
    selection.current = 1;

  recalculateVerticalBar (getCount());
  processChanged();
}

//----------------------------------------------------------------------
void FListBox::remove (std::size_t item)
{
  if ( item > getCount() )
    return;

  data.itemlist.erase (data.itemlist.cbegin() + int(item) - 1);

  recalculateMaximumLineWidth();
  updateScrollBarAfterRemoval (item);
  processChanged();
}

//----------------------------------------------------------------------
auto FListBox::findItem (const FString& search_text) -> FListBoxItems::iterator
{
  auto iter = data.itemlist.begin();

  while ( iter != data.itemlist.end() )
  {
    if ( search_text == iter->getText() )
      break;

    ++iter;
  }

  return iter;
}

//----------------------------------------------------------------------
void FListBox::clear()
{
  data.itemlist.clear();
  data.itemlist.shrink_to_fit();
  selection.current = 0;
  scroll.xoffset = 0;
  scroll.yoffset = 0;
  max_line_width = 0;
  selection.last_current = -1;
  scroll.last_yoffset = -1;

  scroll.vbar->setMinimum(0);
  scroll.vbar->setValue(0);
  scroll.vbar->hide();

  scroll.hbar->setMinimum(0);
  scroll.hbar->setValue(0);
  scroll.hbar->hide();

  // clear list from screen
  const auto& wc_list = getColorTheme()->list;
  setColor (wc_list.fg, wc_list.bg);
  const std::size_t size = std::max(std::size_t(2), getWidth()) - 2;
  const auto height = int(getHeight());
  drawBorder();
  drawHeadline();

  if ( size == 0 || height <= 0 )
    return;

  const FString spaces{size, L' '};

  for (auto y{2}; y < height; y++)
  {
    print() << FPoint{2, y} << spaces;
  }

  processChanged();
}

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


// protected methods of FListBox
//----------------------------------------------------------------------
void FListBox::initLayout()
{
  nf_offset = FVTerm::getFOutput()->isNewFont() ? 1 : 0;
  setTopPadding(1);
  setLeftPadding(1);
  setBottomPadding(1);
  setRightPadding(1);
}

//----------------------------------------------------------------------
void FListBox::adjustYOffset (std::size_t element_count)
{
  const std::size_t height = getClientHeight();

  if ( height == 0 || element_count == 0 )
    return;

  if ( scroll.yoffset > int(element_count - height) )
    scroll.yoffset = int(element_count - height);

  if ( scroll.yoffset < 0 )
    scroll.yoffset = 0;

  if ( selection.current < std::size_t(scroll.yoffset) )
    selection.current = std::size_t(scroll.yoffset);

  if ( scroll.yoffset < int(selection.current - height) )
    scroll.yoffset = int(selection.current - height);
}

//----------------------------------------------------------------------
void FListBox::adjustSize()
{
  FWidget::adjustSize();
  const std::size_t element_count = getCount();
  const std::size_t width = getClientWidth();
  const std::size_t height = getClientHeight();
  adjustYOffset (element_count);
  scroll.vbar->setMaximum (getScrollBarMaxVertical());
  scroll.vbar->setPageSize (int(element_count), int(height));
  scroll.vbar->setX (int(getWidth()));
  scroll.vbar->setHeight (height, false);
  scroll.vbar->resize();
  scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
  scroll.hbar->setPageSize (int(max_line_width), int(width) - 2);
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


// private methods of FListBox
//----------------------------------------------------------------------
auto FListBox::getString (FListBoxItems::iterator iter) -> FString
{
  return iter->getText();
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

//----------------------------------------------------------------------
void FListBox::init()
{
  initScrollBar (scroll.vbar, Orientation::Vertical, this, &FListBox::cb_vbarChange);
  initScrollBar (scroll.hbar, Orientation::Horizontal, this, &FListBox::cb_hbarChange);
  FListBox::setGeometry (FPoint{1, 1}, FSize{5, 4}, false);  // initialize geometry values
  mapKeyFunctions();
}

//----------------------------------------------------------------------
inline void FListBox::mapKeyFunctions()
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
void FListBox::processClick() const
{
  emitCallback("clicked");
}

//----------------------------------------------------------------------
void FListBox::processSelect() const
{
  emitCallback("row-selected");
}

//----------------------------------------------------------------------
void FListBox::processRowChanged() const
{
  emitCallback("row-changed");
}

//----------------------------------------------------------------------
void FListBox::processChanged() const
{
  emitCallback("changed");
}

//----------------------------------------------------------------------
void FListBox::changeOnResize() const
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    scroll.vbar->setGeometry (FPoint{int(getWidth()), 2}, FSize{2, getHeight() - 2});
    scroll.hbar->setGeometry (FPoint{1, int(getHeight())}, FSize{getWidth() - 2, 1});
  }
  else
  {
    scroll.vbar->setGeometry (FPoint{int(getWidth()), 2}, FSize{1, getHeight() - 2});
    scroll.hbar->setGeometry (FPoint{2, int(getHeight())}, FSize{getWidth() - 2, 1});
  }
}

//----------------------------------------------------------------------
inline void FListBox::updateScrollBarAfterRemoval (std::size_t item)
{
  scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
  scroll.hbar->setPageSize (int(max_line_width), int(getMaxWidth()));

  if ( scroll.hbar->isShown() && isHorizontallyScrollable() )
    scroll.hbar->hide();

  const std::size_t element_count = getCount();
  scroll.vbar->setMaximum (getScrollBarMaxVertical());
  scroll.vbar->setPageSize (int(element_count), int(getHeight()) - 2);

  if ( scroll.vbar->isShown() && isVerticallyScrollable() )
    scroll.vbar->hide();

  if ( selection.current >= item && selection.current > 1 )
    selection.current--;

  selection.current = std::min(selection.current, element_count);
  scroll.yoffset = std::min(scroll.yoffset, int(element_count - getHeight()) + 2);
  scroll.yoffset = std::max(scroll.yoffset, 0);
}

//----------------------------------------------------------------------
auto FListBox::getScrollBarMaxHorizontal() const noexcept -> int
{
  return max_line_width > getMaxWidth()
         ? int(max_line_width - getMaxWidth())
         : 0;
}

//----------------------------------------------------------------------
auto FListBox::getScrollBarMaxVertical() const noexcept -> int
{
  const auto element_count = getCount();
  return element_count + 2 > getHeight()
         ? int(element_count - getHeight()) + 2
         : 0;
}

//----------------------------------------------------------------------
inline void FListBox::recalculateMaximumLineWidth()
{
  max_line_width = 0;

  for (const auto& listbox_item : data.itemlist)
  {
    const auto column_width = getColumnWidth(listbox_item.getText());
    max_line_width = std::max(column_width, max_line_width);
  }
}

//----------------------------------------------------------------------
void FListBox::lazyConvert(FListBoxItems::iterator iter, std::size_t y)
{
  if ( conv_type != ConvertType::Lazy || ! iter->getText().isEmpty() )
    return;

  lazy_inserter (*iter, data.source_container, y + std::size_t(scroll.yoffset));
  const auto column_width = getColumnWidth(iter->text);
  recalculateHorizontalBar (column_width, hasBrackets(iter));

  if ( scroll.hbar->isShown() )
    scroll.hbar->redraw();
}

}  // namespace finalcut

/***********************************************************************
* flistview.cpp - Widget FListView                                     *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2017-2026 Markus Gans                                      *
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
#include <limits>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fwidgetcolors.h"
#include "final/util/emptyfstring.h"
#include "final/util/fstring.h"
#include "final/vterm/fcolorpair.h"
#include "final/vterm/fvtermbuffer.h"
#include "final/widget/flistview.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

// Function prototypes
auto firstNumberFromString (const FString&) -> uInt64;
auto sortByName (const FObject*, const FObject*) -> int;
auto sortAscendingByName (const FObject*, const FObject*) -> bool;
auto sortDescendingByName (const FObject*, const FObject*) -> bool;
auto sortByNumber (const FObject* lhs, const FObject* rhs) -> int;
auto sortAscendingByNumber (const FObject*, const FObject*) -> bool;
auto sortDescendingByNumber (const FObject*, const FObject*) -> bool;

// non-member functions
//----------------------------------------------------------------------
auto firstNumberFromString (const FString& str) -> uInt64
{
  auto iter = str.cbegin();

  while ( iter != str.cend() )
  {
    if ( wchar_t(*iter) >= L'0' && wchar_t(*iter) <= L'9' )
    {
      if ( iter != str.cbegin() && wchar_t(*(iter - 1)) == L'-' )
        --iter;

      break;
    }

    ++iter;
  }

  auto first_pos = iter;

  if ( first_pos == str.cend() )
    return 0;

  while ( iter != str.cend() )
  {
    if ( wchar_t(*iter) < L'0' || wchar_t(*iter) > L'9' )
      break;

    ++iter;
  }

  auto last_pos = iter;

  if ( last_pos == str.cend() )
    return 0;

  uInt64 number;
  const auto pos = std::size_t(std::distance(str.cbegin(), first_pos)) + 1;
  const auto length = std::size_t(std::distance(first_pos, last_pos));
  const auto& num_str = str.mid(pos, length);

  try
  {
    number = uInt64(num_str.toLong());
  }
  catch (const std::invalid_argument&)
  {
    return 0;
  }
  catch (const std::underflow_error&)
  {
    return std::numeric_limits<uInt64>::min();
  }
  catch (const std::overflow_error&)
  {
    return std::numeric_limits<uInt64>::max();
  }

  return number;
}

//----------------------------------------------------------------------
auto sortByName (const FObject* lhs, const FObject* rhs) -> int
{
  const auto& l_item = static_cast<const FListViewItem*>(lhs);
  const auto& r_item = static_cast<const FListViewItem*>(rhs);
  const int column = l_item->getSortColumn();
  const auto& l_string = l_item->getText(column);
  const auto& r_string = r_item->getText(column);

  // Compare lhs with rhs
  return caseInsensitiveCompare(l_string, r_string);
}

//----------------------------------------------------------------------
auto sortAscendingByName (const FObject* lhs, const FObject* rhs) -> bool
{
  // lhs < rhs
  return sortByName(lhs, rhs) < 0;
}

//----------------------------------------------------------------------
auto sortDescendingByName (const FObject* lhs, const FObject* rhs) -> bool
{
  // lhs > rhs
  return sortByName(lhs, rhs) > 0;
}

//----------------------------------------------------------------------
auto sortByNumber (const FObject* lhs, const FObject* rhs) -> int
{
  const auto& l_item = static_cast<const FListViewItem*>(lhs);
  const auto& r_item = static_cast<const FListViewItem*>(rhs);
  const int column = l_item->getSortColumn();
  const auto& l_number = firstNumberFromString(l_item->getText(column));
  const auto& r_number = firstNumberFromString(r_item->getText(column));

  // Compare lhs with rhs
  if ( l_number < r_number )
    return -1;

  return l_number == r_number ? 0 : 1;
}

//----------------------------------------------------------------------
auto sortAscendingByNumber (const FObject* lhs, const FObject* rhs) -> bool
{
  // lhs < rhs
  return sortByNumber(lhs, rhs) < 0;
}

//----------------------------------------------------------------------
auto sortDescendingByNumber (const FObject* lhs, const FObject* rhs) -> bool
{
  // lhs > rhs
  return sortByNumber(lhs, rhs) > 0;
}


//----------------------------------------------------------------------
// class FListView
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FListView::FListView (FWidget* parent)
  : FWidget{parent}
{
  init();
}

//----------------------------------------------------------------------
FListView::~FListView()  // destructor
{
  delOwnTimers();
}

// public methods of FListView
//----------------------------------------------------------------------
auto FListView::getCount() const -> std::size_t
{
  std::size_t n{0};

  for (auto&& item : data.itemlist)
  {
    const auto& listitem = static_cast<FListViewItem*>(item);
    n += listitem->getVisibleLines();
  }

  return n;
}

//----------------------------------------------------------------------
auto FListView::getColumnAlignment (int column) const -> Align
{
  // Get the alignment for a column

  if ( isColumnIndexInvalid(column) )
    return Align::Left;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  return data.header[index].alignment;
}

//----------------------------------------------------------------------
auto FListView::getColumnText (int column) const -> FString
{
  // Get the text of column

  if ( isColumnIndexInvalid(column) )
    return fc::emptyFString::get();

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  return data.header[index].name;
}

//----------------------------------------------------------------------
auto FListView::getColumnSortType (int column) const -> SortType
{
  SortType s_type;
  const auto col = std::size_t(column);

  try
  {
    s_type = sorting.type.at(col);
  }
  catch (const std::out_of_range&)
  {
    s_type = SortType::Unknown;
  }

  return s_type;
}

//----------------------------------------------------------------------
void FListView::setSize (const FSize& size, bool adjust)
{
  FWidget::setSize (size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListView::setGeometry ( const FPoint& pos, const FSize& size
                            , bool adjust)
{
  FWidget::setGeometry (pos, size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListView::setColumnAlignment (int column, Align align)
{
  // Set the alignment for a column

  if ( isColumnIndexInvalid(column) )
    return;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  data.header[index].alignment = align;
}

//----------------------------------------------------------------------
void FListView::setColumnText (int column, const FString& label)
{
  // Set the text for a column

  if ( isColumnIndexInvalid(column) )
    return;

  // Convert column position to address offset (index)
  auto index = std::size_t(column - 1);

  if ( ! data.header[index].fixed_width )
  {
    const auto column_width = int(getColumnWidth(label));

    if ( column_width > data.header[index].width )
      data.header[index].width = column_width;
  }

  data.header[index].name = label;
}

//----------------------------------------------------------------------
void FListView::setColumnSortType (int column, SortType type)
{
  // Sets the sort type by which the list is to be sorted

  if ( isColumnIndexInvalid(column) )
    return;

  const std::size_t size = std::size_t(column) + 1;

  if ( sorting.type.empty() || sorting.type.size() < size )
    sorting.type.resize(size);

  sorting.type[uInt(column)] = type;
}

//----------------------------------------------------------------------
void FListView::setColumnSort (int column, SortOrder order)
{
  // Sets the column to sort by + the sorting order

  if ( isColumnIndexInvalid(column) )
    column = -1;

  sorting.column = column;
  sorting.order = order;
}

//----------------------------------------------------------------------
void FListView::showColumn (int column)
{
  // Shows the column with the given column value

  if ( isColumnIndexInvalid(column) )
    return;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  data.header[index].visible = true;
  // Update and redraw the layout of the list view
  updateLayout();
}

//----------------------------------------------------------------------
void FListView::hideColumn (int column)
{
  // Hides the column with the given column value

  if ( isColumnIndexInvalid(column) )
    return;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  data.header[index].visible = false;
  // Update and redraw the layout of the list view
  updateLayout();
}

//----------------------------------------------------------------------
auto FListView::isColumnHidden (int column) const -> bool
{
  if ( isColumnIndexInvalid(column) )
    return true;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  return ! data.header[index].visible;
}

//----------------------------------------------------------------------
auto FListView::addColumn (const FString& label, int width) -> int
{
  Header new_column{};
  new_column.name = label;
  new_column.width = width;

  if ( new_column.width == USE_MAX_SIZE )
    new_column.width = int(getColumnWidth(label));
  else
    new_column.fixed_width = true;

  data.header.push_back (new_column);
  return int(data.header.size());
}

//----------------------------------------------------------------------
auto FListView::removeColumn (int column) -> int
{
  // Deletes a column from the list and empties it if all columns are gone

  if ( isColumnIndexInvalid(column) )
    return int(data.header.size());

  if ( data.header.size() == 1 )
  {
    data.header.clear();
    clear();
    return 0;
  }

  data.header.erase (data.header.begin() + column - 1);
  max_line_width = 0;
  auto iter = data.itemlist.begin();

  while ( iter != data.itemlist.end() )
  {
    const auto& item = static_cast<FListViewItem*>(*iter);
    item->column_list.erase (item->column_list.begin() + column - 1);
    std::size_t line_width = determineLineWidth (item);
    recalculateHorizontalBar (line_width);
    ++iter;
  }

  selection.current_iter = data.itemlist.begin();
  scroll.first_visible_line = data.itemlist.begin();
  adjustScrollBars(getCount());
  drawList();
  drawBorder();
  drawHeadlines();
  drawScrollBars();
  processChanged();
  return int(data.header.size());
}

//----------------------------------------------------------------------
void FListView::removeAllColumns()
{
  // Deletes all columns and clears the list

  max_line_width = 0;
  adjustScrollBars(0);
  data.header.clear();
  clear();
}

//----------------------------------------------------------------------
void FListView::hide()
{
  FWidget::hide();
  hideRegion (getSize());
}

//----------------------------------------------------------------------
void FListView::firstPos()
{
  if ( ! isLayoutInitialized() )
    return;

  firstPos_impl();
}

//----------------------------------------------------------------------
void FListView::lastPos()
{
  if ( ! isLayoutInitialized() )
    return;

  lastPos_impl();
}

//----------------------------------------------------------------------
void FListView::stepForward()
{
  if ( ! isLayoutInitialized() )
    return;

  stepForward_impl();
}

//----------------------------------------------------------------------
void FListView::stepBackward()
{
  if ( ! isLayoutInitialized() )
    return;

  stepBackward_impl();
}

//----------------------------------------------------------------------
void FListView::stepForward (int distance)
{
  if ( ! isLayoutInitialized() )
    return;

  stepForward_impl (distance);
}

//----------------------------------------------------------------------
void FListView::stepBackward (int distance)
{
  if ( ! isLayoutInitialized() )
    return;

  stepBackward_impl (distance);
}

//----------------------------------------------------------------------
auto FListView::insert ( FListViewItem* item
                       , iterator parent_iter ) -> FObject::iterator
{
  iterator item_iter;

  if ( parent_iter == getNullIterator() )
    return getNullIterator();

  beforeInsertion(item);  // preprocessing

  if ( parent_iter == data.root )
  {
    item_iter = appendItem (item);
  }
  else if ( *parent_iter )
  {
    if ( (*parent_iter)->isInstanceOf("FListView") )
    {
      // Add FListViewItem to a FListView parent
      auto parent = static_cast<FListView*>(*parent_iter);
      item_iter = parent->appendItem (item);
    }
    else if ( (*parent_iter)->isInstanceOf("FListViewItem") )
    {
      // Add FListViewItem to a FListViewItem parent
      auto parent = static_cast<FListViewItem*>(*parent_iter);
      item_iter = parent->appendItem (item);
    }
    else
      item_iter = getNullIterator();
  }
  else
    item_iter = getNullIterator();

  afterInsertion();  // post-processing
  return item_iter;
}

//----------------------------------------------------------------------
void FListView::remove (FListViewItem* item)
{
  if ( ! item || isItemListEmpty() )
    return;

  adjustListBeforeRemoval (item);
  removeItemFromParent (item);
  updateListAfterRemoval();
  processChanged();
}

//----------------------------------------------------------------------
void FListView::clear()
{
  data.itemlist.clear();
  selection.current_iter = getNullIterator();
  scroll.first_visible_line = getNullIterator();
  scroll.last_visible_line = getNullIterator();
  recalculateVerticalBar (0);
  scroll.first_line_position_before = -1;
  scroll.xoffset = 0;
  scroll.vbar->setMinimum(0);
  scroll.vbar->setValue(0);
  scroll.vbar->hide();
  clearList();
  processChanged();
}

//----------------------------------------------------------------------
void FListView::sort()
{
  // Sorts the list view according to the specified setting

  if ( sorting.column < 1 || sorting.column > int(data.header.size()) )
    return;

  SortType column_sort_type = getColumnSortType(sorting.column);
  std::function<bool(const FObject*, const FObject*)> comparator;

  switch ( column_sort_type )
  {
    case SortType::Unknown:
    case SortType::Name:
      comparator = ( sorting.order == SortOrder::Ascending )
                 ? sortAscendingByName
                 : sortDescendingByName;
      break;

    case SortType::Number:
      comparator = ( sorting.order == SortOrder::Ascending )
                 ? sortAscendingByNumber
                 : sortDescendingByNumber;
      break;

    case SortType::UserDefined:
      comparator = ( sorting.order == SortOrder::Ascending )
                 ? user_defined_ascending
                 : user_defined_descending;
      break;

    default:
      throw std::invalid_argument{"Invalid sort type"};
  }

  sort(std::move(comparator));
  selection.current_iter = data.itemlist.begin();
  scroll.first_visible_line = data.itemlist.begin();
  processChanged();
}

//----------------------------------------------------------------------
void FListView::onKeyPress (FKeyEvent* ev)
{
  const int position_before = selection.current_iter.getPosition();
  const int xoffset_before = scroll.xoffset;
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();
  selection.clicked_expander_pos.setPoint(-1, -1);
  processKeyAction(ev);  // Process the keystrokes

  if ( position_before != selection.current_iter.getPosition() )
    processRowChanged();

  if ( ev->isAccepted() )
  {
    const bool draw_vbar( scroll.first_line_position_before
                       != scroll.first_visible_line.getPosition() );
    const bool draw_hbar(xoffset_before != scroll.xoffset);
    updateDrawing (draw_vbar, draw_hbar);
  }
}

//----------------------------------------------------------------------
void FListView::onMouseDown (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
  {
    selection.clicked_expander_pos.setPoint(-1, -1);
    return;
  }

  setWidgetFocus(this);
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();

  if ( isWithinHeaderBounds(ev->getPos()) )
  {
    selection.clicked_header_pos = ev->getPos();  // Handle events in the header
  }
  else if ( isWithinListBounds(ev->getPos()) && ! isItemListEmpty() )
  {
    handleListEvent(ev);  // Handle events in the list
  }
}

//----------------------------------------------------------------------
void FListView::onMouseUp (FMouseEvent* ev)
{
  if ( isDragging(drag_scroll) )
    stopDragScroll();

  if ( ev->getButton() != MouseButton::Left )
  {
    resetClickedPositions();
    return;
  }

  if ( isWithinHeaderBounds(ev->getPos())
    && selection.clicked_header_pos == ev->getPos() )  // Header
  {
    mouseHeaderClicked();
    return;
  }

  if ( ! isWithinListBounds(ev->getPos()) )  // List
  {
    resetClickedPositions();
    return;
  }

  if ( isItemListEmpty() )
    return;

  handleTreeExpanderClick(ev);
  handleCheckboxClick(ev);
  processRowChanged();
  resetClickedPositions();
}

//----------------------------------------------------------------------
void FListView::onMouseMove (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
  {
    selection.clicked_expander_pos.setPoint(-1, -1);
    return;
  }

  const int mouse_y = ev->getY();
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();

  if ( isWithinListBounds(ev->getPos()) )
  {
    const int new_pos = scroll.first_visible_line.getPosition() + mouse_y - 2;

    if ( new_pos < int(getCount()) )
      setRelativePosition (mouse_y - 2);

    if ( isShown() )
      drawList();

    scroll.vbar->setValue (scroll.first_visible_line.getPosition());

    if ( scroll.first_line_position_before != scroll.first_visible_line.getPosition() )
      scroll.vbar->drawBar();

    forceTerminalUpdate();
  }

  // auto-scrolling when dragging mouse outside the widget
  if ( mouse_y < 2 )
    dragUp (ev->getButton());
  else if ( mouse_y >= int(getHeight()) )
    dragDown (ev->getButton());
  else
    stopDragScroll();
}

//----------------------------------------------------------------------
void FListView::onMouseDoubleClick (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left )
    return;

  if ( isWithinListBounds(ev->getPos()) )
  {
    if ( scroll.first_visible_line.getPosition() + ev->getY() - 1 > int(getCount()) )
      return;

    if ( isItemListEmpty() )
      return;

    auto item = getCurrentItem();

    if ( isTreeView() && item->isExpandable() )
    {
      toggleItemExpandState(item);
      adjustScrollBars (getCount());  // after expand or collapse

      if ( isShown() )
        draw();
    }

    processClick();
  }

  selection.clicked_expander_pos.setPoint(-1, -1);
}

//----------------------------------------------------------------------
void FListView::onTimer (FTimerEvent*)
{
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();

  if ( canSkipDragScrolling() )
    return;

  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.first_visible_line.getPosition());

  if ( scroll.first_line_position_before != scroll.first_visible_line.getPosition() )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListView::onWheel (FWheelEvent* ev)
{
  const int position_before = selection.current_iter.getPosition();
  static constexpr int wheel_distance = 4;
  const auto& wheel = ev->getWheel();
  scroll.first_line_position_before = scroll.first_visible_line.getPosition();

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

  if ( position_before != selection.current_iter.getPosition() )
    processRowChanged();

  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.first_visible_line.getPosition());

  if ( scroll.first_line_position_before != scroll.first_visible_line.getPosition() )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListView::onFocusOut (FFocusEvent* out_ev)
{
  delOwnTimers();
  FWidget::onFocusOut(out_ev);
}


// protected methods of FListView
//----------------------------------------------------------------------
void FListView::initLayout()
{
  nf_offset = FVTerm::getFOutput()->isNewFont() ? 1 : 0;
  setTopPadding(1);
  setLeftPadding(1);
  setBottomPadding(1);
  setRightPadding(1);
}


// private methods of FListView
//----------------------------------------------------------------------
auto FListView::getNullIterator() -> FObject::iterator
{
  return data.selflist.end();
}

//----------------------------------------------------------------------
void FListView::init()
{
  initScrollBar (scroll.vbar, Orientation::Vertical, this, &FListView::cb_vbarChange);
  initScrollBar (scroll.hbar, Orientation::Horizontal, this, &FListView::cb_hbarChange);
  data.selflist.push_back(this);
  data.root = data.selflist.begin();
  FListView::setGeometry (FPoint{1, 1}, FSize{5, 4}, false);  // initialize geometry values
  mapKeyFunctions();
}

//----------------------------------------------------------------------
inline void FListView::mapKeyFunctions()
{
  data.key_map =
  {
    { FKey::Return    , [this] { processClick(); } },
    { FKey::Enter     , [this] { processClick(); } },
    { FKey::Space     , [this] { toggleCheckbox(); } },
    { FKey::Up        , [this] { stepBackward_impl(); } },
    { FKey::Down      , [this] { stepForward_impl(); } },
    { FKey::Left      , [this] { collapseAndScrollLeft(); } },
    { FKey::Right     , [this] { expandAndScrollRight(); } },
    { FKey::Page_up   , [this] { stepBackward_impl(int(getClientHeight()) - 1); } },
    { FKey::Page_down , [this] { stepForward_impl(int(getClientHeight()) - 1); } },
    { FKey::Home      , [this] { firstPos_impl(); } },
    { FKey::End       , [this] { lastPos_impl(); } }
  };

  data.key_map_result =
  {
    { FKey('+'), [this] { return expandSubtree(); } },
    { FKey('-'), [this] { return collapseSubtree(); } }
  };
}

//----------------------------------------------------------------------
void FListView::processKeyAction (FKeyEvent* ev)
{
  const auto idx = ev->key();
  const auto& iter = data.key_map.find(idx);

  if ( iter != data.key_map.end() )
  {
    iter->second();
    ev->accept();
    return;
  }

  const auto& iter_result = data.key_map_result.find(idx);

  if ( iter_result != data.key_map_result.end() )
  {
    if ( iter_result->second() )
      ev->accept();

    return;
  }

  ev->ignore();
}

//----------------------------------------------------------------------
template <typename Compare>
void FListView::sort (Compare cmp)
{
  // Sort the top level
  std::sort(data.itemlist.begin(), data.itemlist.end(), cmp);

  // Sort the sublevels
  for (auto&& item : data.itemlist)
    static_cast<FListViewItem*>(item)->sort(cmp);
}

//----------------------------------------------------------------------
auto FListView::getAlignOffset ( const Align align
                               , const std::size_t column_width
                               , const std::size_t width ) const -> std::size_t
{
  if ( align == Align::Center )
  {
    if ( column_width < width )
      return (width - column_width) / 2;
  }
  else if ( align == Align::Right && column_width < width )
  {
    return width - column_width;
  }

  return 0;
}

//----------------------------------------------------------------------
auto FListView::getListEnd (const FListViewItem* item) -> FObject::iterator
{
  auto parent = item->getParent();

  if ( ! parent )
    return getNullIterator();

  if ( this == parent )
    return data.itemlist.end();

  if ( parent->isInstanceOf("FListViewItem") )
    return static_cast<FListViewItem*>(parent)->end();

  return getNullIterator();
}

//----------------------------------------------------------------------
inline void FListView::beforeInsertion (FListViewItem* item)
{
  std::size_t line_width = determineLineWidth (item);
  recalculateHorizontalBar (line_width);
}

//----------------------------------------------------------------------
inline void FListView::afterInsertion()
{
  // Select first item
  selection.current_iter = data.itemlist.begin();

  // The visible region of the list begins with the first element
  scroll.first_visible_line = data.itemlist.begin();

  // Sort list by a column (only if activated)
  sort();

  const std::size_t element_count = getCount();
  recalculateVerticalBar (element_count);
  adjustViewport (int(element_count));
  processChanged();
}

//----------------------------------------------------------------------
void FListView::adjustListBeforeRemoval (const FListViewItem* item)
{
  const auto* current_item = static_cast<FListViewItem*>(*selection.current_iter);
  const auto* first_item = data.itemlist.front();
  auto end_iter = static_cast<FListViewIterator>(data.itemlist.end());
  const auto& last_item = *(--end_iter);
  const bool is_current_line( item == current_item );
  const bool is_first_line( item == first_item );
  const bool is_last_line( item == last_item );

  if ( is_current_line )
  {
    if ( is_last_line || current_item == data.itemlist.back() )
      stepBackward_impl();
    else
    {
      collapseSubtree();
      stepForward_impl();
    }
  }

  if ( is_first_line )
    ++scroll.first_visible_line;
}

//----------------------------------------------------------------------
void FListView::removeItemFromParent (FListViewItem* item)
{
  auto parent = item->getParent();

  if ( ! parent )
    return;

  if ( this == parent )
  {
    auto last = std::remove (data.itemlist.begin(), data.itemlist.end(), item);
    data.itemlist.erase(last, data.itemlist.end());
    delChild(item);
    selection.current_iter.getPosition()--;
    return;
  }

  parent->delChild(item);
  auto parent_item = static_cast<FListViewItem*>(parent);
  parent_item->visible_lines--;
  selection.current_iter.getPosition()--;

  if ( parent_item->hasChildren() )
    return;

  parent_item->expandable = false;
  parent_item->is_expand = false;
}

//----------------------------------------------------------------------
void FListView::updateListAfterRemoval()
{
  const std::size_t element_count = getCount();
  recalculateVerticalBar (element_count);

  if ( isItemListEmpty() )
  {
    selection.current_iter = getNullIterator();
    scroll.first_visible_line = getNullIterator();
    scroll.last_visible_line = getNullIterator();
    clearList();
  }
  else
  {
    drawList();
    drawBorder();
    drawHeadlines();
    drawScrollBars();
  }
}

//----------------------------------------------------------------------
void FListView::mouseHeaderClicked()
{
  int column{1};
  const int checkbox_offset = ( hasCheckableItems() ) ? checkbox_space : 0;
  const int header_pos = selection.clicked_header_pos.getX() + scroll.xoffset;
  int header_start = 2 + checkbox_offset;

  for (const auto& item : data.header)
  {
    if ( isColumnHidden(column) )
    {
      column++;
      continue;
    }

    const auto click_width = getHeaderClickWidth (item, column);

    if ( isPositionWithinHeader(header_start, click_width, header_pos) )
    {
      handleColumnSort(column);
      break;
    }

    static constexpr int leading_space = 1;
    header_start += leading_space + item.width;
    column++;
  }
}

//----------------------------------------------------------------------
inline auto FListView::getHeaderClickWidth (const Header& item, int column) const -> int
{
  const bool has_sort_indicator( column == sorting.column );
  auto click_width = int(getColumnWidth(item.name));

  if ( has_sort_indicator )
    click_width += 2;

  if ( click_width > item.width )
    return item.width;

  return click_width;
}

//----------------------------------------------------------------------
inline auto FListView::isPositionWithinHeader (int start, int width, int pos) const -> bool
{
  const int end = start + width;
  return pos > start && pos <= end;
}

//----------------------------------------------------------------------
void FListView::handleColumnSort (int column)
{
  const bool has_sort_indicator( column == sorting.column );

  if ( has_sort_indicator && sorting.order == SortOrder::Ascending )
    setColumnSort (column, SortOrder::Descending);
  else
    setColumnSort (column, SortOrder::Ascending);

  sort();

  if ( isShown() )
    updateDrawing (true, false);
}

//----------------------------------------------------------------------
void FListView::handleTreeExpanderClick (const FMouseEvent* ev)
{
  const auto& item = getCurrentItem();

  if ( ! isTreeView()
    || ! item->isExpandable()
    || selection.clicked_expander_pos != ev->getPos() )
    return;

  toggleItemExpandState(item);
  adjustScrollBars (getCount());

  if ( isShown() )
    draw();
}

//----------------------------------------------------------------------
void FListView::handleCheckboxClick (const FMouseEvent* ev)
{
  const auto& item = getCurrentItem();
  int indent = isTreeView() ? int(item->getTreeDepth() << 1u)  // indent = 2 * depth
                            : 0;

  if ( ! ( hasCheckableItems()
        && selection.clicked_checkbox_item == item
        && isCheckboxClicked(ev->getX(), indent) ) )
    return;

  toggleItemCheckState(item);

  if ( isShown() )
    draw();
}

//----------------------------------------------------------------------
inline void FListView::toggleItemExpandState (FListViewItem* item) const
{
  if ( item->isExpand() )
    item->collapse();
  else
    item->expand();
}

//----------------------------------------------------------------------
inline auto FListView::isCheckboxClicked (int mouse_x, int indent) const -> bool
{
  if ( isTreeView() )
    indent++;  // Plus one space

  return mouse_x >= 3 + indent - scroll.xoffset
      && mouse_x <= 5 + indent - scroll.xoffset;
}

//----------------------------------------------------------------------
inline void FListView::resetClickedPositions()
{
  selection.clicked_expander_pos.setPoint(-1, -1);
  selection.clicked_header_pos.setPoint(-1, -1);
  selection.clicked_checkbox_item = nullptr;
}

//----------------------------------------------------------------------
auto FListView::isWithinHeaderBounds (const FPoint& pos) const -> bool
{
  const auto max_x = int(getWidth());
  const int x = pos.getX();
  const int y = pos.getY();

  return x > 1
      && x < max_x
      && y == 1;
}

//----------------------------------------------------------------------
auto FListView::isWithinListBounds (const FPoint& pos) const -> bool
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
auto FListView::appendItem (FListViewItem* item) -> FObject::iterator
{
  item->root = data.root;
  addChild (item);
  data.itemlist.push_back (item);
  return --data.itemlist.end();
}

//----------------------------------------------------------------------
void FListView::handleListEvent (const FMouseEvent* ev)
{
  const int new_pos = scroll.first_visible_line.getPosition() + ev->getY() - 2;

  if ( new_pos < int(getCount()) )
    setRelativePosition (ev->getY() - 2);

  const auto& item = getCurrentItem();

  // Handle specialized events
  handleTreeViewEvents(ev, item);
  handleCheckableItemsEvents(ev, item);

  // Redraw the list and update the vertical scroll bar
  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.first_visible_line.getPosition());

  if ( scroll.first_line_position_before != scroll.first_visible_line.getPosition() )
    scroll.vbar->drawBar();

  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FListView::handleTreeViewEvents (const FMouseEvent* ev, const FListViewItem* item)
{
  if ( ! isTreeView() )
    return;

  const auto indent = int(item->getTreeDepth() << 1u);  // indent = 2 * depth

  if ( item->isExpandable() && ev->getX() - 2 == indent - scroll.xoffset )
    selection.clicked_expander_pos = ev->getPos();
}

//----------------------------------------------------------------------
void FListView::handleCheckableItemsEvents (const FMouseEvent* ev, const FListViewItem* item)
{
  if ( ! hasCheckableItems() )
    return;

  auto indent = int(item->getTreeDepth() << 1u);  // indent = 2 * depth

  if ( isTreeView() )
    indent++;  // Plus one space

  if ( item->isCheckable() && isCheckboxClicked(ev->getX(), indent) )
  {
    selection.clicked_checkbox_item = item;
  }
}

//----------------------------------------------------------------------
void FListView::processClick() const
{
  if ( isItemListEmpty() )
    return;

  emitCallback("clicked");
}

//----------------------------------------------------------------------
void FListView::processRowChanged() const
{
  emitCallback("row-changed");
}

//----------------------------------------------------------------------
void FListView::processChanged() const
{
  emitCallback("changed");
}

//----------------------------------------------------------------------
void FListView::changeOnResize() const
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
inline void FListView::toggleCheckbox()
{
  if ( isItemListEmpty() )
    return;

  const auto item = getCurrentItem();

  if ( item->isCheckable() )
    toggleItemCheckState(item);
}

}  // namespace finalcut

/***********************************************************************
* flistview_draw.cpp - FListView drawing                               *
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

#include "final/core/fwidgetcolors.h"
#include "final/widget/flistview.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListView
//----------------------------------------------------------------------

// private methods of FListView
//----------------------------------------------------------------------
void FListView::draw()
{
  if ( selection.current_iter.getPosition() < 1 )
    selection.current_iter = data.itemlist.begin();

  useParentWidgetColor();
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(true);

  drawBorder();

  if ( FVTerm::getFOutput()->isNewFont() && ! scroll.vbar->isShown() )
  {
    setColor();
    const auto height = int(getHeight());
    const auto x = int(getWidth()) - 1;

    for (auto y{2}; y < height; y++)
    {
      print() << FPoint{x, y}
              << ' ';  // clear right side of the scroll bar
    }
  }

  drawHeadlines();

  if ( is_monochrome )
    setReverse(false);

  drawScrollBars();
  drawList();
  updateStatusBar (this);
}

//----------------------------------------------------------------------
void FListView::drawBorder()
{
  const FRect box(FPoint{1, 1}, getSize());
  finalcut::drawListBorder (this, box);
}

//----------------------------------------------------------------------
void FListView::drawScrollBars() const
{
  if ( ! scroll.hbar->isShown() && isHorizontallyScrollable() )
    scroll.hbar->show();
  else
    scroll.hbar->redraw();

  if ( ! scroll.vbar->isShown() && isVerticallyScrollable() )
    scroll.vbar->show();
  else
    scroll.vbar->redraw();
}

//----------------------------------------------------------------------
void FListView::drawHeadlines()
{
  const auto height = getHeight();
  const auto width = getWidth();

  if ( data.header.empty()
    || height <= 2
    || width <= 4
    || max_line_width < 1 )
    return;

  auto iter = data.header.cbegin();
  data.headerline.clear();

  if ( hasCheckableItems() )
    drawHeaderBorder(4);  // Draw into FVTermBuffer object

  while ( iter != data.header.cend() )
  {
    if ( iter->visible && ! iter->name.isEmpty() )
      drawHeadlineLabel(iter);  // Draw into FVTermBuffer object

    ++iter;
  }

  // Print the FVTermBuffer object
  drawBufferedHeadline();
}

//----------------------------------------------------------------------
void FListView::drawList()
{
  if ( canSkipListDrawing() )
    return;

  int y{2};
  const auto page_height = int(getHeight());
  const auto& itemlist_end = data.itemlist.end();
  auto path_end = itemlist_end;
  auto iter = scroll.first_visible_line;

  while ( y < page_height)
  {
    if ( iter == path_end || iter == itemlist_end )
      break;

    const auto is_current_line = bool( iter == selection.current_iter );
    const auto& item = static_cast<FListViewItem*>(*iter);
    path_end = getListEnd(item);

    const FPoint print_pos{2, y};
    print() << print_pos;

    // Draw one FListViewItem
    drawListLine (item, getFlags().focus.focus, is_current_line);

    // Place the input cursor at the beginning of the line
    setInputCursor (item, y, is_current_line);

    scroll.last_visible_line = iter;
    y++;
    ++iter;
  }

  finalizeListDrawing(y);
}

//----------------------------------------------------------------------
inline void FListView::setInputCursor ( const FListViewItem* item
                                      , int y, bool is_current_line )
{
  if ( ! (getFlags().focus.focus && is_current_line) )
    return;

  const int tree_offset = isTreeView() ? int(item->getTreeDepth() << 1u) + 1 : 0;
  const int checkbox_offset = item->isCheckable() ? 1 : 0;
  int xpos = 3 + tree_offset + checkbox_offset - scroll.xoffset;

  if ( xpos < 2 )  // Hide the cursor
    xpos = -9999;  // by moving it outside the visible region

  setVisibleCursor (item->isCheckable());
  setCursorPos ({xpos, 2 + y});  // first character
}

//----------------------------------------------------------------------
inline void FListView::finalizeListDrawing (volatile int y)
{
  // Reset color
  setColor();

  if ( FVTerm::getFOutput()->isMonochrome() )
    setReverse(true);

  const auto client_height = int(getClientHeight());

  // Clean empty space after last element
  while ( y < client_height )
  {
    print() << FPoint{2, 2 + y}
            << FString{std::size_t(getClientWidth()), ' '};
    y++;
  }
}

//----------------------------------------------------------------------
inline void FListView::adjustWidthForTreeView ( std::size_t& width
                                              , std::size_t indent
                                              , bool is_checkable ) const
{
  width -= (indent + 1);

  if ( is_checkable )
    width -= checkbox_space;
}

//----------------------------------------------------------------------
void FListView::drawListLine ( const FListViewItem* item
                             , bool is_focus
                             , bool is_current )
{
  // Set line color and attributes
  setLineAttributes (is_current, is_focus);

  // Create a string that contains the columns
  FString line = createColumnsString(item);

  // Print the entry
  printColumnsString (line);
}

//----------------------------------------------------------------------
auto FListView::createColumnsString (const FListViewItem* item) -> FString
{
  if ( item->column_list.empty() )
    return {};

  // Get prefix
  const std::size_t indent = item->getTreeDepth() << 1u;  // indent = 2 * depth
  FString line{getLinePrefix (item, indent)};

  for (std::size_t col{0}; col < item->column_list.size(); )
  {
    if ( ! data.header[col].visible )
    {
      col++;
      continue;
    }

    static constexpr std::size_t ellipsis_length = 2;
    const auto& text = item->column_list[col];
    auto width = std::size_t(data.header[col].width);
    const std::size_t column_width = getColumnWidth(text);
    // Increment the value of col for the column position
    // and the next iteration
    col++;
    const auto align = getColumnAlignment(int(col));
    const std::size_t align_offset = getAlignOffset (align, column_width, width);

    if ( isTreeView() && col == 1 )
      adjustWidthForTreeView (width, indent, item->isCheckable());

    // Insert alignment spaces
    if ( align_offset > 0 )
      line += FString{align_offset, L' '};

    if ( align_offset + column_width <= width )
    {
      // Insert text and trailing space
      static constexpr std::size_t leading_space = 1;
      line += getColumnSubString (text, 1, width);
      line += FString { leading_space + width
                      - align_offset - column_width, L' '};
    }
    else if ( align == Align::Right )
    {
      // Ellipse right align text
      const std::size_t first = getColumnWidth(text) + 1 - width;
      line += FString {L".."};
      line += getColumnSubString (text, first, width - ellipsis_length);
      line += L' ';
    }
    else
    {
      // Ellipse left align text and center text
      line += getColumnSubString (text, 1, width - ellipsis_length);
      line += FString {L".. "};
    }
  }

  return line;
}

//----------------------------------------------------------------------
void FListView::printColumnsString (FString& line)
{
  const std::size_t width = getWidth() - nf_offset - 2;
  line = getColumnSubString (line, std::size_t(scroll.xoffset) + 1, width);
  const std::size_t len = line.getLength();
  std::size_t char_width{0};

  for (std::size_t i{0}; i < len; i++)
  {
    try
    {
      char_width += getColumnWidth(line[i]);
      print() << line[i];
    }
    catch (const std::out_of_range&)
    {
      return;
    }
  }

  for (std::size_t i = char_width; i < width; i++)
    print (' ');
}

//----------------------------------------------------------------------
void FListView::clearList()
{
  // Clear list from terminal screen

  const auto& wc_list = getColorTheme()->list;
  setColor (wc_list.fg, wc_list.bg);
  const std::size_t size = getWidth() - 2;
  const auto height = int(getHeight());
  drawBorder();
  drawHeadlines();

  if ( size == 0 )
    return;

  const FString spaces{size, L' '};

  for (auto y{2}; y < height; y++)
  {
    print() << FPoint{2, y} << spaces;
  }

  drawScrollBars();
}

//----------------------------------------------------------------------
inline void FListView::setLineAttributes ( bool is_current
                                         , bool is_focus ) const
{
  // Set line color and attributes

  const auto& wc = getColorTheme();
  const auto& wc_list = wc->list;
  const auto& wc_current_element = wc->current_element;
  setColor (wc_list.fg, wc_list.bg);
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_current )
  {
    if ( is_focus && FVTerm::getFOutput()->getMaxColor() < 16 )
      setBold();

    if ( is_monochrome )
      unsetBold();

    if ( is_focus )
    {
      setColor (wc_current_element.focus_fg, wc_current_element.focus_bg);
    }
    else
      setColor (wc_current_element.fg, wc_current_element.bg);

    if ( is_monochrome )
      setReverse(false);
  }
  else
  {
    if ( is_monochrome )
      setReverse(true);
    else if ( is_focus && FVTerm::getFOutput()->getMaxColor() < 16 )
      unsetBold();
  }
}

//----------------------------------------------------------------------
inline auto FListView::getCheckBox (const FListViewItem* item) const -> FString
{
  FString checkbox{""};

  if ( FVTerm::getFOutput()->isNewFont() )
  {
    checkbox = ( item->isChecked() ) ? CHECKBOX_ON : CHECKBOX;
    checkbox += L' ';
  }
  else
  {
    checkbox.setString("[ ] ");

    if ( item->isChecked() )
    {
      try
      {
        checkbox[1] = wchar_t(UniChar::Times);  // Times ×
      }
      catch (const std::out_of_range&)
      {
        return checkbox;
      }
    }
  }

  return checkbox;
}

//----------------------------------------------------------------------
inline auto FListView::getLinePrefix ( const FListViewItem* item
                                     , std::size_t indent ) const -> FString
{
  FString line{""};

  if ( isTreeView() )
  {
    if ( indent > 0 )
      line = FString{indent, L' '};

    if ( item->isExpandable()  )
    {
      if ( item->isExpand() )
      {
        line += UniChar::BlackDownPointingTriangle;  // ▼
        line += L' ';
      }
      else
      {
        line += UniChar::BlackRightPointingPointer;  // ►
        line += L' ';
      }
    }
    else
      line += L"  ";
  }
  else
    line.setString(" ");

  if ( item->isCheckable() )
    line += getCheckBox(item);

  return line;
}

//----------------------------------------------------------------------
inline void FListView::drawSortIndicator ( std::size_t& length
                                         , std::size_t  column_max )
{
  if ( length >= column_max )
    return;

  setColor();
  length++;

  if ( sorting.order == SortOrder::Ascending )
    data.headerline << UniChar::BlackUpPointingTriangle;    // ▲
  else if ( sorting.order == SortOrder::Descending )
    data.headerline << UniChar::BlackDownPointingTriangle;  // ▼

  if ( length < column_max  )
  {
    length++;
    data.headerline << ' ';
  }
}

//----------------------------------------------------------------------
inline void FListView::drawHeaderBorder (std::size_t length)
{
  setColor();
  const FString line {length, UniChar::BoxDrawingsHorizontal};
  data.headerline << line;  // horizontal line
}


//----------------------------------------------------------------------
void FListView::drawHeadlineLabel (const HeaderItems::const_iterator& iter)
{
  // Print label text
  static constexpr std::size_t leading_space = 1;
  const auto& text = iter->name;
  FString txt{" " + text};
  const auto width = std::size_t(iter->width);
  std::size_t column_width = getColumnWidth(txt);
  const std::size_t column_max = leading_space + width;
  const auto first = data.header.cbegin();
  const auto column = int(std::distance(first, iter)) + 1;
  const bool has_sort_indicator( sorting.column == column && ! sorting.hide_sort_indicator );
  const auto& wc_label = getColorTheme()->label;

  if ( isEnabled() )
    setColor (wc_label.emphasis_fg, wc_label.bg);
  else
    setColor (wc_label.inactive_fg, wc_label.inactive_bg);

  if ( has_sort_indicator && column_width >= column_max - 1 && column_width > 1 )
  {
    column_width = column_max - 2;
    txt = getColumnSubString (txt, 1, column_width);
  }

  if ( column_width <= column_max )
  {
    data.headerline << txt;

    if ( column_width < column_max )
    {
      column_width++;
      data.headerline << ' ';  // trailing space
    }

    if ( has_sort_indicator )
      drawSortIndicator (column_width, column_max );

    if ( column_width < column_max )
      drawHeaderBorder (column_max - column_width);
  }
  else
    drawColumnEllipsis (iter, text);  // Print ellipsis
}

//----------------------------------------------------------------------
inline auto FListView::findHeaderStartPos (bool& left_trunc) -> FVTermBuffer::iterator
{
  std::size_t column_offset{0};
  std::size_t offset{0};
  bool stop = false;

  for (const auto& term_char : data.headerline)
  {
    if ( stop )
      break;

    if ( scroll.xoffset == 0 )
      stop = true;
    else
    {
      column_offset += getColumnWidth(term_char);
      offset++;

      if ( column_offset == std::size_t(scroll.xoffset) )
        stop = true;
      else if ( column_offset > std::size_t(scroll.xoffset) && column_offset >= 2 )
      {
        left_trunc = true;
        stop = true;
      }
    }
  }

  auto first = data.headerline.begin();
  using distance_type = FVTermBuffer::difference_type;
  std::advance(first, distance_type(offset));
  return first;
}

//----------------------------------------------------------------------
inline auto FListView::findHeaderEndPos ( FVTermBuffer::iterator first
                                        , bool left_trunc
                                        , bool& right_trunc ) -> FVTermBuffer::iterator
{
  std::size_t character{0};
  std::size_t column_width{0};
  auto last = data.headerline.end();
  auto client_width = getClientWidth();

  if ( getColumnWidth(data.headerline) <= client_width )
    return last;

  if ( left_trunc )
    column_width++;

  for (const auto& tc : FVTermBuffer(first, last))
  {
    const auto char_width = tc.getCharWidth();
    const bool is_overflow = (column_width + char_width > client_width);

    if ( is_overflow )
    {
      right_trunc = true;
    }
    else
    {
      column_width += char_width;
      character++;
    }

    if ( is_overflow || column_width == client_width )
      break;
  }

  last = first;
  using distance_type = FVTermBuffer::difference_type;
  std::advance(last, distance_type(character));
  return last;
}

//----------------------------------------------------------------------
void FListView::drawBufferedHeadline()
{
  // Print the FVTermBuffer object

  if ( data.headerline.isEmpty() )
    return;

  bool left_trunc{false};  // left truncated full-width
  bool right_trunc{false};  // right truncated full-width

  // Search for the start position
  auto first = findHeaderStartPos(left_trunc);

  // Search for the end position
  auto last = findHeaderEndPos (first, left_trunc, right_trunc);

  // Print the header line
  print() << FPoint{2, 1};

  if ( left_trunc )
    print (UniChar::SingleLeftAngleQuotationMark);  // ‹

  print() << FVTermBuffer(first, last);

  if ( right_trunc )
    print (UniChar::SingleRightAngleQuotationMark);  // ›

  for ( std::size_t column_width = getColumnWidth(data.headerline);
        column_width < getClientWidth();
        column_width++ )
  {
    setColor();
    print(UniChar::BoxDrawingsHorizontal);
  }
}

//----------------------------------------------------------------------
void FListView::drawColumnEllipsis ( const HeaderItems::const_iterator& iter
                                   , const FString& text )
{
  // Print label ellipsis
  static constexpr int ellipsis_length = 2;
  const int width = iter->width;
  const auto& wc_label = getColorTheme()->label;

  data.headerline << ' '
                  << getColumnSubString (text, 1, uInt(width - ellipsis_length))
                  << FColorPair {wc_label.ellipsis_fg, wc_label.bg}
                  << "..";

  if ( iter == data.header.cend() - 1 )  // Last element
    data.headerline << ' ';
}

//----------------------------------------------------------------------
void FListView::updateLayout()
{
  max_line_width = 0;
  scroll.xoffset = 0;
  std::for_each ( data.itemlist.begin()
                , data.itemlist.end()
                , [this] (FObject* obj_item)
                  {
                    const auto& item = static_cast<FListViewItem*>(obj_item);
                    std::size_t line_width = determineLineWidth (item);
                    recalculateHorizontalBar (line_width);
                  }
                );
  adjustScrollBars(getCount());
  drawList();
  drawBorder();
  drawHeadlines();
  drawScrollBars();
}

//----------------------------------------------------------------------
void FListView::updateDrawing (bool draw_vbar, bool draw_hbar)
{
  if ( isShown() )
    draw();

  scroll.vbar->setValue (scroll.first_visible_line.getPosition());

  if ( draw_vbar )
    scroll.vbar->drawBar();

  scroll.hbar->setValue (scroll.xoffset);

  if ( draw_hbar )
    scroll.hbar->drawBar();
}

//----------------------------------------------------------------------
auto FListView::determineLineWidth (FListViewItem* item) -> std::size_t
{
  std::size_t padding_space = 1;
  std::size_t line_width = padding_space;  // leading space
  std::size_t column_idx{0};
  const auto entries = std::size_t(item->column_list.size());

  if ( hasCheckableItems() )
    line_width += checkbox_space;

  for (auto&& header_item : data.header)
  {
    const auto width = std::size_t(header_item.width);
    const bool fixed_width = header_item.fixed_width;

    if ( ! fixed_width )
    {
      std::size_t len{0};

      if ( column_idx < entries )
        len = getColumnWidth(item->column_list[column_idx]);

      if ( len > width )
        header_item.width = int(len);
    }

    if ( &header_item == &data.header.back() )  // Last column
      padding_space = 0;

    // width + trailing space
    if ( header_item.visible )
      line_width += std::size_t(header_item.width) + padding_space;

    column_idx++;
  }

  return line_width;
}

//----------------------------------------------------------------------
void FListView::recalculateHorizontalBar (std::size_t len)
{
  if ( len <= max_line_width )
    return;

  max_line_width = len;

  if ( len >= getWidth() - nf_offset - 3 )
  {
    scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
    scroll.hbar->setPageSize (int(max_line_width), int(getWidth() - nf_offset) - 4);
    scroll.hbar->calculateSliderValues();

    if ( ! isShown() )
      return;

    if ( isHorizontallyScrollable() )
      scroll.hbar->show();
    else
      scroll.hbar->hide();
  }
}

//----------------------------------------------------------------------
void FListView::recalculateVerticalBar (std::size_t element_count) const
{
  const std::size_t height = getClientHeight();
  scroll.vbar->setMaximum (getScrollBarMaxVertical(element_count));
  scroll.vbar->setPageSize (int(element_count), int(height));
  scroll.vbar->calculateSliderValues();

  if ( ! isShown() )
    return;

  if ( isVerticallyScrollable() )
    scroll.vbar->show();
  else
    scroll.vbar->hide();
}

}  // namespace finalcut

/***********************************************************************
* flistbox_draw.cpp - FListBox drawing                                 *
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
#include "final/widget/flistbox.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListBox
//----------------------------------------------------------------------

// private methods of FListBox
//----------------------------------------------------------------------
void FListBox::draw()
{
  if ( selection.current < 1 )
    selection.current = 1;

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
              << ' ';  // Clear right side of the scroll bar
    }
  }

  drawHeadline();

  if ( is_monochrome )
    setReverse(false);

  drawScrollBars();
  drawList();
  updateStatusBar (this);
}

//----------------------------------------------------------------------
void FListBox::drawBorder()
{
  FRect box(FPoint{1, 1}, getSize());
  finalcut::drawListBorder (this, box);
}

//----------------------------------------------------------------------
void FListBox::drawScrollBars() const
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
void FListBox::drawHeadline()
{
  if ( data.text.isEmpty() )
    return;

  const FString txt{" " + data.text + " "};
  const auto column_width = getColumnWidth(txt);
  print() << FPoint{2, 1};
  const auto& wc_label = getColorTheme()->label;

  if ( isEnabled() )
    setColor(wc_label.emphasis_fg, wc_label.bg);
  else
    setColor(wc_label.inactive_fg, wc_label.inactive_bg);

  if ( column_width <= getClientWidth() )
    print (txt);
  else
  {
    // Print ellipsis
    print() << getColumnSubString (data.text, 1, getClientWidth() - 2)
            << FColorPair {wc_label.ellipsis_fg, wc_label.bg} << "..";
  }
}

//----------------------------------------------------------------------
inline auto FListBox::canSkipDrawing() const -> bool
{
  const auto height = getHeight();
  const auto width = getWidth();
  return data.itemlist.empty()
      || height <= 2
      || width <= 4;
}

//----------------------------------------------------------------------
inline auto FListBox::calculateNumberItemsToDraw() const -> std::size_t
{
  std::size_t num{getHeight() - 2};
  return std::min(num, getCount());
}

//----------------------------------------------------------------------
inline auto FListBox::canRedrawPartialList() const -> bool
{
  return scroll.last_yoffset >= 0
      && scroll.last_yoffset == scroll.yoffset
      && selection.last_current != int(selection.current);
}

//----------------------------------------------------------------------
inline void FListBox::updateRedrawParameters (std::size_t& start, std::size_t& num) const
{
  // speed up: redraw only the changed rows
  const auto last_pos = selection.current - std::size_t(scroll.yoffset) - 1;
  const auto current_pos = std::size_t(selection.last_current - scroll.yoffset) - 1;
  start = std::min(last_pos, current_pos);
  num = std::max(last_pos, current_pos) + 1;
}

//----------------------------------------------------------------------
inline void FListBox::finalizeDrawing()
{
  unsetAttributes();
  scroll.last_yoffset = scroll.yoffset;
  selection.last_current = int(selection.current);
}

//----------------------------------------------------------------------
void FListBox::drawList()
{
  if ( canSkipDrawing() )
    return;

  std::size_t start{};
  std::size_t num = calculateNumberItemsToDraw();

  if ( canRedrawPartialList() )
    updateRedrawParameters(start, num);

  auto iter = index2iterator(start + std::size_t(scroll.yoffset));

  for (std::size_t y = start; y < num && iter != data.itemlist.end() ; y++)
  {
    // Import data via lazy conversion
    lazyConvert (iter, y);

    bool serach_mark{false};
    const bool line_has_brackets = hasBrackets(iter);

    // Set screen position and attributes
    setLineAttributes ( int(y), isSelected(iter), line_has_brackets
                      , serach_mark );

    // print the entry
    if ( line_has_brackets )
    {
      drawListBracketsLine (int(y), iter, serach_mark);
    }
    else  // line has no brackets
    {
      drawListLine (int(y), iter, serach_mark);
    }

    ++iter;
  }

  finalizeDrawing();
}

//----------------------------------------------------------------------
inline void FListBox::drawListLine ( int y
                                   , FListBoxItems::iterator iter
                                   , bool serach_mark )
{
  const std::size_t first = std::size_t(scroll.xoffset) + 1;
  const std::size_t max_width = getMaxWidth();
  const FString element(getColumnSubString (getString(iter), first, max_width));
  ElementData line_data
  {
    serach_mark,
    0,
    data.inc_search.getLength(),
    element,
    getColumnWidth(getString(iter)),
    getColumnWidth(element)
  };

  printLeftCurrentLineArrow(y);
  printElement (line_data);
  printRightCurrentLineArrow(y);
  line_data.column_width++;
  printRemainingSpacesFromPos (line_data.column_width);
}

//----------------------------------------------------------------------
inline void FListBox::printLeftBracket (BracketType bracket_type)
{
  static constexpr std::array<char, 5> brackets {{ '\0', '[', '(', '{', '<' }};

  if ( bracket_type != BracketType::None )
    print (brackets[std::size_t(bracket_type)]);
}

//----------------------------------------------------------------------
inline void FListBox::printRightBracket (BracketType bracket_type)
{
  static constexpr std::array<char, 5> brackets {{ '\0', ']', ')', '}', '>' }};

  if ( bracket_type != BracketType::None )
    print (brackets[std::size_t(bracket_type)]);
}

//----------------------------------------------------------------------
void FListBox::setCurrentFocusedElementColor() const
{
  const auto& wc_current_element = getColorTheme()->current_element;
  setColor (wc_current_element.focus_fg, wc_current_element.focus_bg);
}

//----------------------------------------------------------------------
inline void FListBox::drawListBracketsLine ( int y
                                           , FListBoxItems::iterator iter
                                           , bool serach_mark )
{
  // Calculate bracket space
  const std::size_t bracket_space = (scroll.xoffset == 0) ? 1 : 0;
  const std::size_t max_width = getMaxWidth() - bracket_space;
  const auto first = std::size_t(scroll.xoffset);
  const FString element(getColumnSubString (getString(iter), first, max_width));
  auto has_no_xoffset = [] (std::size_t x) { return x == 0; };

  ElementData line_data
  {
    serach_mark,
    bracket_space,
    data.inc_search.getLength(),
    element,
    getColumnWidth(getString(iter)),
    getColumnWidth(element)
  };

  printLeftCurrentLineArrow(y);
  printLeftBracket_if (iter->brackets, has_no_xoffset(first) );
  printElement (line_data);
  printRightBracket_if ( iter->brackets
                       , line_data
                       , shouldPrintRightBracket(line_data, first) );
  printRightCurrentLineArrow(y);
  line_data.column_width++;
  printRemainingSpacesFromPos (bracket_space + line_data.column_width);
}

//----------------------------------------------------------------------
void FListBox::printElement (const ElementData& elem)
{
  const auto& wc_current_element = getColorTheme()->current_element;

  for (std::size_t i{0}; i < elem.text.getLength(); i++)
  {
    if ( elem.search_mark && (i == 0 || i == elem.inc_len) )
    {
      const auto& current_color = (i == 0)
                                ? wc_current_element.inc_search_fg
                                : wc_current_element.focus_fg;
      setColor (current_color, wc_current_element.focus_bg);
    }

    print (elem.text[i]);
  }
}

//----------------------------------------------------------------------
auto FListBox::shouldPrintRightBracket (const ElementData& elem, std::size_t first) const -> bool
{
  return elem.bracket_space + elem.column_width < getMaxWidth()
      && first <= elem.text_width;
}

//----------------------------------------------------------------------
inline void FListBox::printLeftCurrentLineArrow (int y)
{
  if ( FVTerm::getFOutput()->isMonochrome()
    && isCurrentLine(y)
    && getFlags().focus.focus )
    print (UniChar::BlackRightPointingPointer);  // ►
  else
    print (' ');
}

//----------------------------------------------------------------------
inline void FListBox::printRightCurrentLineArrow (int y)
{
  if ( FVTerm::getFOutput()->isMonochrome()
    && isCurrentLine(y)
    && getFlags().focus.focus )
    print (UniChar::BlackLeftPointingPointer);  // ◄
  else
    print (' ');
}

//----------------------------------------------------------------------
void FListBox::printRemainingSpacesFromPos (std::size_t  x)
{
  for (; x < getWidth() - nf_offset - 3; x++)
    print (' ');
}

//----------------------------------------------------------------------
inline void FListBox::setInitialLineAttributes (bool is_line_selected) const
{
  const auto& wc_list = getColorTheme()->list;
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_line_selected )
  {
    if ( is_monochrome )
      setBold();
    else
      setColor (wc_list.selected_fg, wc_list.selected_bg);
  }
  else
  {
    if ( is_monochrome )
      unsetBold();
    else
      setColor (wc_list.fg, wc_list.bg);
  }
}

//----------------------------------------------------------------------
inline void FListBox::setCurrentLineAttributes ( int y
                                               , bool is_line_selected
                                               , bool line_has_brackets
                                               , bool& search_mark )
{
  const auto& widget_flags = getFlags();
  const auto& output = FVTerm::getFOutput();

  if ( widget_flags.focus.focus && output->getMaxColor() < 16 )
    setBold();

  if ( is_line_selected )
    setSelectedCurrentLineAttributes (y);
  else
    setUnselectedCurrentLineAttributes (y, line_has_brackets, search_mark);

  if ( output->isMonochrome() )
    setReverse(false);
}

//----------------------------------------------------------------------
inline void FListBox::setSelectedCurrentLineAttributes (int y)
{
  const auto& widget_flags = getFlags();
  const auto& output = FVTerm::getFOutput();
  const auto& wc_current_element = getColorTheme()->current_element;

  if ( output->isMonochrome() )
    setBold();
  else if ( widget_flags.focus.focus )
    setColor ( wc_current_element.selected_focus_fg
             , wc_current_element.selected_focus_bg );
  else
    setColor ( wc_current_element.selected_fg
             , wc_current_element.selected_bg );

  setCursorPos ({3, 2 + y});  // first character
}

//----------------------------------------------------------------------
inline void FListBox::setUnselectedCurrentLineAttributes ( int y
                                                         , bool line_has_brackets
                                                         , bool& search_mark )
{
  const auto& widget_flags = getFlags();
  const auto& output = FVTerm::getFOutput();
  const std::size_t inc_len = data.inc_search.getLength();
  const std::size_t inc_width = getColumnWidth(data.inc_search);
  const auto& wc_current_element = getColorTheme()->current_element;

  if ( output->isMonochrome() )
    unsetBold();

  if ( ! widget_flags.focus.focus )
  {
     setColor (wc_current_element.fg, wc_current_element.bg);
     return;
  }

  setColor (wc_current_element.focus_fg, wc_current_element.focus_bg);
  const int b = line_has_brackets ? 1 : 0;

  if ( inc_len > 0 )  // incremental search
  {
    search_mark = true;
    // Place the cursor on the last found character
    setCursorPos ({2 + b + int(inc_width), 2 + y});
  }
  else  // only highlighted
    setCursorPos ({3 + b, 2 + y});  // first character
}

//----------------------------------------------------------------------
inline void FListBox::setLineAttributes ( int y
                                        , bool is_line_selected
                                        , bool line_has_brackets
                                        , bool& serach_mark )
{
  print() << FPoint{2, 2 + y};
  setInitialLineAttributes(is_line_selected);

  if ( isCurrentLine(y) )
  {
    setCurrentLineAttributes(y, is_line_selected, line_has_brackets, serach_mark);
  }
  else
  {
    if ( FVTerm::getFOutput()->isMonochrome() )
      setReverse(true);
    else if ( getFlags().focus.focus && FVTerm::getFOutput()->getMaxColor() < 16 )
      unsetBold();
  }
}

//----------------------------------------------------------------------
inline void FListBox::unsetAttributes() const
{
  if ( FVTerm::getFOutput()->isMonochrome() )  // unset for the last element
    setReverse(false);

  unsetBold();
}

//----------------------------------------------------------------------
void FListBox::updateDrawing (bool draw_vbar, bool draw_hbar)
{
  if ( isShown() )
    drawList();

  scroll.vbar->setValue (scroll.yoffset);

  if ( draw_vbar )
    scroll.vbar->drawBar();

  scroll.hbar->setValue (scroll.xoffset);

  if ( draw_hbar )
    scroll.hbar->drawBar();
}

//----------------------------------------------------------------------
void FListBox::recalculateHorizontalBar (std::size_t len, bool has_brackets)
{
  if ( has_brackets )
    len += 2;

  if ( len <= max_line_width )
    return;

  max_line_width = len;

  if ( len >= getWidth() - nf_offset - 3 )
  {
    scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
    scroll.hbar->setPageSize (int(max_line_width), int(getWidth() - nf_offset) - 4);
    scroll.hbar->calculateSliderValues();

    if ( isShown() )
    {
      if ( isHorizontallyScrollable() )
        scroll.hbar->show();
      else
        scroll.hbar->hide();
    }
  }
}

//----------------------------------------------------------------------
void FListBox::recalculateVerticalBar (std::size_t element_count) const
{
  scroll.vbar->setMaximum (getScrollBarMaxVertical());
  scroll.vbar->setPageSize (int(element_count), int(getHeight()) - 2);
  scroll.vbar->calculateSliderValues();

  if ( isShown() )
  {
    if ( isVerticallyScrollable() )
      scroll.vbar->show();
    else
      scroll.vbar->hide();
  }
}

}  // namespace finalcut

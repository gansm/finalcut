/***********************************************************************
* flineedit_draw.cpp - FLineEdit drawing                               *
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

#include "final/util/flog.h"
#include "final/widget/flineedit.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FLineEdit
//----------------------------------------------------------------------

// private methods of FLineEdit
//----------------------------------------------------------------------
void FLineEdit::draw()
{
  if ( cursor_pos == NOT_SET && ! isReadOnly() )
    cursorEnd();

  if ( ! isShown() )
    adjustTextOffset();

  drawInputField();
  updateStatusBar (this);
}

//----------------------------------------------------------------------
void FLineEdit::drawInputField()
{
  initializeDrawing();
  std::size_t text_offset_column;
  std::size_t x_pos;
  std::tie(text_offset_column, x_pos) = choosePrintMethod();
  printTrailingSpaces (x_pos);
  finalizingDrawing();
  drawShadow();

  // set the cursor to the insert pos.
  const auto cursor_pos_column = getCursorColumnPos();
  const auto xpos = int(2 + align_offset
                          + cursor_pos_column
                          - text_offset_column
                          + char_width_offset);
  setCursorPos ({xpos, 1});
}

//----------------------------------------------------------------------
inline void FLineEdit::initializeDrawing()
{
  const bool isActiveFocus = getFlags().feature.active
                          && getFlags().focus.focus;
  print() << FPoint{1, 1};

  if ( FVTerm::getFOutput()->isMonochrome() )
  {
    setReverse(true);
    print (' ');

    if ( isActiveFocus )
      setReverse(false);
    else
      setUnderline(true);
  }
  else
  {
    setColor();
    print (' ');
  }

  if ( isActiveFocus && FVTerm::getFOutput()->getMaxColor() < 16 )
    setBold();
}

//----------------------------------------------------------------------
inline void FLineEdit::finalizingDrawing() const
{
  const bool isActiveFocus = getFlags().feature.active
                          && getFlags().focus.focus;

  if ( isActiveFocus && FVTerm::getFOutput()->getMaxColor() < 16 )
    unsetBold();

  if ( ! FVTerm::getFOutput()->isMonochrome() )
    return;

  setReverse(false);
  setUnderline(false);
}

//----------------------------------------------------------------------
inline void FLineEdit::printTrailingSpaces (std::size_t x_pos)
{
  if ( x_pos + align_offset + 1 >= getWidth() )
    return;

  const auto trailing_spaces = getWidth() - x_pos - align_offset - 1;
  print(FString{trailing_spaces, L' '});
}

//----------------------------------------------------------------------
inline auto FLineEdit::choosePrintMethod() -> std::tuple<std::size_t, std::size_t>
{
  switch ( input_type )
  {
    case InputType::Textfield:
      return printTextField();

    case InputType::Password:
      return printPassword();

    default:
      throw std::invalid_argument{"Invalid input type"};
  }
}

//----------------------------------------------------------------------
auto FLineEdit::getAlignOffset (const std::size_t length) const -> std::size_t
{
  return finalcut::getAlignOffset (alignment, getWidth(), length);
}

//----------------------------------------------------------------------
inline auto FLineEdit::printTextField() -> std::tuple<std::size_t, std::size_t>
{
  const std::size_t text_offset_column = getColumnWidth (print_text, text_offset);
  const std::size_t start_column = text_offset_column - char_width_offset + 1;
  const FString& show_text = \
      getColumnSubString(print_text, start_column, getWidth() - 2);
  const auto x_pos = getColumnWidth(show_text);
  align_offset = getAlignOffset(x_pos + 2);

  if ( align_offset > 0 )
    print (FString{align_offset, L' '});  // leading spaces

  if ( ! show_text.isEmpty() )
    print (show_text);

  return std::make_tuple (text_offset_column, x_pos);
}

//----------------------------------------------------------------------
inline auto FLineEdit::printPassword() -> std::tuple<std::size_t, std::size_t>
{
  const std::size_t text_offset_column = text_offset;
  const FString show_text{print_text.mid(1 + text_offset, getWidth() - 2)};
  const auto x_pos = show_text.getLength();
  align_offset = getAlignOffset(x_pos + 2);

  if ( align_offset > 0 )
    print (FString{align_offset, ' '});  // leading spaces

  if ( ! show_text.isEmpty() )
    print() << FString{x_pos, UniChar::Bullet};  // •

  return std::make_tuple (text_offset_column, x_pos);
}

//----------------------------------------------------------------------
inline void FLineEdit::drawShadow()
{
  if ( getFlags().shadow.shadow )
    finalcut::drawShadow(this);
}

//----------------------------------------------------------------------
inline auto FLineEdit::getCursorColumnPos() const -> std::size_t
{
  if ( input_type == InputType::Textfield )
    return getColumnWidth (print_text, cursor_pos);

  if ( input_type == InputType::Password )
    return cursor_pos;

  return 0;
}

//----------------------------------------------------------------------
auto FLineEdit::getPasswordText() const -> FString
{
  return {text.getLength(), UniChar::Bullet};  // •
}

//----------------------------------------------------------------------
auto FLineEdit::isPasswordField() const -> bool
{
  return input_type == InputType::Password;
}

//----------------------------------------------------------------------
inline auto FLineEdit::isFullwidthChar (std::size_t pos) const -> bool
{
  try
  {
    return getColumnWidth(print_text[pos]) == 2;  // pos is always > 0
  }
  catch (const std::out_of_range& ex)
  {
    handleOutOfRangeError(ex);
    return false;
  }
}

//----------------------------------------------------------------------
auto FLineEdit::getColumnWidthWithErrorHandling
                ( FString::const_reference cref_string
                , std::size_t fallback_size ) const -> std::size_t
{
  try
  {
    return getColumnWidth(cref_string);
  }
  catch (const std::out_of_range& ex)
  {
    handleOutOfRangeError(ex);
    return fallback_size;
  }
}

//----------------------------------------------------------------------
auto FLineEdit::endPosToOffset (std::size_t pos) -> offsetPair
{
  std::size_t input_width =  ( getWidth() > 2 ) ? getWidth() - 2 : 0;
  std::size_t fullwidth_char_offset{0};
  const std::size_t len = print_text.getLength();

  if ( pos >= len && len > 0 )
    pos = len - 1;

  while ( pos > 0 && input_width > 0 && fullwidth_char_offset == 0 )
  {
    std::size_t char_width = \
        getColumnWidthWithErrorHandling (print_text[pos]);

    if ( input_width <= char_width )
      break;

    input_width -= char_width;

    if ( input_width == 1)
    {
      if ( char_width == 1 && isFullwidthChar(pos - 1) )
        fullwidth_char_offset = 1;

      if ( char_width == 2 )
        fullwidth_char_offset = 1;
    }

    pos--;
  }

  return {pos, fullwidth_char_offset};
}

//----------------------------------------------------------------------
auto FLineEdit::clickPosToCursorPos (std::size_t pos) -> std::size_t
{
  std::size_t click_width{align_offset};
  std::size_t idx = text_offset;
  const std::size_t len = print_text.getLength();
  pos -= char_width_offset;

  while ( click_width < pos && idx < len )
  {
    std::size_t char_width = \
        getColumnWidthWithErrorHandling (print_text[idx]);
    idx++;
    click_width += char_width;

    if ( char_width == 2 && click_width == pos + 1)
      idx--;
  }

  return idx;
}

//----------------------------------------------------------------------
void FLineEdit::setCursorPositionByMouseClick (const FMouseEvent* ev)
{
  const std::size_t len = print_text.getLength();
  const int mouse_x = ev->getX();
  const int mouse_y = ev->getY();

  if ( mouse_x < 2 || mouse_x > int(getWidth()) || mouse_y != 1 )
    return;

  cursor_pos = clickPosToCursorPos (std::size_t(mouse_x) - 2);

  if ( cursor_pos >= len )
    cursor_pos = len;

  adjustTextOffset();
  drawInputField();
  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FLineEdit::handleAutoScroll (const FMouseEvent* ev)
{
  // Auto-scrolling when dragging mouse outside the widget

  const int mouse_x = ev->getX();

  if ( mouse_x < 2 )  // drag left
  {
    handleLeftDragScroll();
  }
  else if ( mouse_x >= int(getWidth()) )  // drag right
  {
    handleRightDragScroll();
  }
  else
  {
    // no dragging
    delOwnTimers();
    scroll_timer = false;
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
inline void FLineEdit::handleLeftDragScroll()
{
  if ( ! scroll_timer && text_offset > 0 )
  {
    scroll_timer = true;
    addTimer(scroll_repeat);
    drag_scroll = DragScrollMode::Leftward;
  }

  if ( text_offset == 0 )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
inline void FLineEdit::handleRightDragScroll()
{
  const std::size_t len = print_text.getLength();

  if ( ! scroll_timer && cursor_pos < len )
  {
    scroll_timer = true;
    addTimer(scroll_repeat);
    drag_scroll = DragScrollMode::Rightward;
  }

  if ( cursor_pos == len )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
  }
}

//----------------------------------------------------------------------
void FLineEdit::adjustTextOffset()
{
  const auto input_width = getWidth() - 2;
  const auto len = print_text.getLength();
  const auto len_column = getColumnWidth (print_text);

  // Calculate offsets and cursor column positions
  auto text_offset_column = getColumnWidth (print_text, text_offset);
  const auto cursor_pos_column = getColumnWidth (print_text, cursor_pos);
  char_width_offset = 0;

  // Cache character widths
  std::size_t first_char_width = \
      len > 0 ? getColumnWidthWithErrorHandling (print_text[0]) : 0;
  std::size_t cursor_char_width = \
      cursor_pos < len ? getColumnWidthWithErrorHandling (print_text[cursor_pos], 1) : 1;

  // Text alignment right for long lines
  while ( text_offset > 0 && len_column - text_offset_column < input_width )
  {
    text_offset--;
    text_offset_column = getColumnWidth (print_text, text_offset);
  }

  // Right cursor overflow
  if ( isRightCursorOverflow(cursor_pos_column, text_offset_column + input_width) )
  {
    const auto& offset_pair = endPosToOffset(cursor_pos);
    text_offset = offset_pair.first;
    char_width_offset = offset_pair.second;
    text_offset_column = getColumnWidth (print_text, text_offset);
  }

  // Right full-width cursor overflow
  if ( isRightFullWidthCursorOverflow(cursor_pos_column, text_offset_column + input_width, cursor_char_width) )
  {
    text_offset++;

    if ( first_char_width == 2 )
      char_width_offset = 1;  // Deletes a half character at the beginning
  }

  // Left cursor underflow
  if ( isLeftCursorUnderflow() )
    text_offset = cursor_pos;
}

//----------------------------------------------------------------------
inline auto FLineEdit::isRightCursorOverflow ( std::size_t cursor_pos_column,
                                               std::size_t last_column ) const -> bool
{
  return cursor_pos_column + 1 > last_column;
}

//----------------------------------------------------------------------
inline auto FLineEdit::isRightFullWidthCursorOverflow ( std::size_t cursor_pos_column,
                                                        std::size_t last_column,
                                                        std::size_t cursor_char_width ) const -> bool
{
  return cursor_pos_column + 2 > last_column
      && cursor_char_width == 2;
}

//----------------------------------------------------------------------
inline auto FLineEdit::isLeftCursorUnderflow() const -> bool
{
  return text_offset > cursor_pos;
}

}  // namespace finalcut

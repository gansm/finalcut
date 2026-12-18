/***********************************************************************
* flineedit_input.cpp - FLineEdit mouse and keyboard input             *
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

#include <regex>

#include "final/core/fapplication.h"
#include "final/util/flog.h"
#include "final/widget/flineedit.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FLineEdit
//----------------------------------------------------------------------

// public methods of FLineEdit
//----------------------------------------------------------------------
void FLineEdit::onKeyPress (FKeyEvent* ev)
{
  if ( isReadOnly() )
    return;

  const auto key = ev->key();
  const auto& iter = key_map.find(key);

  if ( iter != key_map.end() )
  {
    iter->second();
    ev->accept();
  }
  else if ( key == FKey::Tab || key == FKey::Back_tab
         || key == FKey::Up || key == FKey::Down )
  {
    ev->ignore();
  }
  else if ( keyInput(key) )
  {
    ev->accept();
  }

  if ( ev->isAccepted() && ! isEnterKey(key) )
  {
    drawInputField();
    forceTerminalUpdate();
  }
}

//----------------------------------------------------------------------
void FLineEdit::onMouseDown (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left || isReadOnly() )
    return;

  setWidgetFocus(this);
  const int mouse_x = ev->getX();
  const int mouse_y = ev->getY();
  const int xmin = 2 + int(char_width_offset);

  if ( mouse_x < xmin || mouse_x > int(getWidth()) || mouse_y != 1 )
    return;

  const std::size_t len = print_text.getLength();
  cursor_pos = clickPosToCursorPos (std::size_t(mouse_x) - 2);
  cursor_pos = std::min(cursor_pos, len);

  if ( mouse_x == int(getWidth()) )
    adjustTextOffset();

  drawInputField();
  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FLineEdit::onMouseUp (FMouseEvent*)
{
  if ( isDragging(drag_scroll) )
  {
    delOwnTimers();
    drag_scroll = DragScrollMode::None;
    scroll_timer = false;
  }
}

//----------------------------------------------------------------------
void FLineEdit::onMouseMove (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left || isReadOnly() )
    return;

  setCursorPositionByMouseClick(ev);
  handleAutoScroll(ev);
}

//----------------------------------------------------------------------
void FLineEdit::onWheel (FWheelEvent* ev)
{
  // Sends the wheel event to the parent widget

  auto widget = getParentWidget();

  if ( widget )
  {
    FApplication::sendEvent(widget, ev);
  }
}

//----------------------------------------------------------------------
void FLineEdit::onTimer (FTimerEvent*)
{
  const auto len = print_text.getLength();

  if ( drag_scroll == DragScrollMode::Leftward )
  {
    if ( text_offset == 0 )
    {
      drag_scroll = DragScrollMode::None;
      return;
    }

    text_offset--;

    if ( cursor_pos > 0 )
      cursor_pos--;
  }
  else if ( drag_scroll == DragScrollMode::Rightward )
  {
    const auto& offset = endPosToOffset(len).first;

    if ( text_offset == offset )
    {
      drag_scroll = DragScrollMode::None;
      return;
    }

    if ( text_offset < offset )
      text_offset++;

    if ( cursor_pos < len )
      cursor_pos++;
  }

  adjustTextOffset();
  drawInputField();
  forceTerminalUpdate();
}

//----------------------------------------------------------------------
void FLineEdit::onAccel (FAccelEvent* ev)
{
  if ( ! isEnabled() )
    return;

  setWidgetFocus(this);
  ev->accept();
}

//----------------------------------------------------------------------
void FLineEdit::onHide (FHideEvent*)
{
  if ( ! insert_mode && ! isReadOnly() )
    FVTerm::getFOutput()->setCursor(CursorMode::Insert);
}

//----------------------------------------------------------------------
void FLineEdit::onFocusIn (FFocusEvent* in_ev)
{
  resetColors();

  if ( ! isReadOnly() )
  {
    if ( insert_mode )
      FVTerm::getFOutput()->setCursor(CursorMode::Insert);
    else
      FVTerm::getFOutput()->setCursor(CursorMode::Overwrite);
  }

  FWidget::onFocusIn(in_ev);
}

//----------------------------------------------------------------------
void FLineEdit::onFocusOut (FFocusEvent* out_ev)
{
  resetColors();

  if ( ! insert_mode && ! isReadOnly() )
    FVTerm::getFOutput()->setCursor(CursorMode::Insert);

  FWidget::onFocusOut(out_ev);
}


// private methods of FLineEdit
//----------------------------------------------------------------------
void FLineEdit::mapKeyFunctions()
{
  key_map =
  {
    { FKey::Left      , [this] { cursorLeft(); } },
    { FKey::Right     , [this] { cursorRight(); } },
    { FKey::Home      , [this] { cursorHome(); } },
    { FKey::End       , [this] { cursorEnd(); } },
    { FKey::Del_char  , [this] { deleteCurrentCharacter(); } },
    { FKey::Erase     , [this] { deletePreviousCharacter(); } },
    { FKey::Backspace , [this] { deletePreviousCharacter(); } },
    { FKey::Insert    , [this] { switchInsertMode(); } },
    { FKey::Return    , [this] { acceptInput(); } },
    { FKey::Enter     , [this] { acceptInput(); } }
  };
}

//----------------------------------------------------------------------
inline void FLineEdit::cursorLeft()
{
  auto prev_char_len = getPrevCharLength(text, cursor_pos);

  if ( prev_char_len < 0 )
  {
    const auto pos = searchLeftCharBegin(text, cursor_pos);

    if ( pos != NOT_FOUND )
    {
      cursor_pos = pos;
      adjustTextOffset();
    }

    return;
  }

  if ( cursor_pos >= std::size_t(prev_char_len) )
  {
    cursor_pos -= std::size_t(prev_char_len);
    adjustTextOffset();
  }
}

//----------------------------------------------------------------------
inline void FLineEdit::cursorRight()
{
  const auto len = text.getLength();
  const auto char_len = getCharLength(text, cursor_pos);

  if ( char_len < 0 )
  {
    const auto pos = searchRightCharBegin(text, cursor_pos);

    if ( pos != NOT_FOUND )
    {
      cursor_pos = pos;
      adjustTextOffset();
    }

    return;
  }

  if ( cursor_pos + std::size_t(char_len) <= len )
  {
    cursor_pos += std::size_t(char_len);
    adjustTextOffset();
  }
}

//----------------------------------------------------------------------
inline void FLineEdit::cursorHome()
{
  cursor_pos = 0;
  text_offset = 0;
  char_width_offset = 0;
}

//----------------------------------------------------------------------
void FLineEdit::cursorEnd()
{
  const auto& len = text.getLength();

  if ( cursor_pos == len )
    return;

  cursor_pos = len;
  adjustTextOffset();
}

//----------------------------------------------------------------------
inline void FLineEdit::deleteCurrentCharacter()
{
  // Delete key functionality

  const auto& len = text.getLength();
  const auto char_len = getCharLength(text, cursor_pos);

  if ( char_len < 0 )
    return;

  if ( len >= std::size_t(char_len)
    && cursor_pos <= len - std::size_t(char_len) )
  {
    text.remove(cursor_pos, std::size_t(char_len));
    print_text = ( isPasswordField() ) ? getPasswordText() : text;
    processChanged();
  }

  if ( cursor_pos >= len )
    cursor_pos = len;

  adjustTextOffset();
}

//----------------------------------------------------------------------
inline void FLineEdit::deletePreviousCharacter()
{
  // Backspace functionality

  if ( text.isEmpty() || cursor_pos == 0 )
    return;

  cursorLeft();
  deleteCurrentCharacter();
}

//----------------------------------------------------------------------
inline void FLineEdit::switchInsertMode()
{
  setOverwriteMode (insert_mode);
}

//----------------------------------------------------------------------
inline void FLineEdit::acceptInput()
{
  processActivate();
}

//----------------------------------------------------------------------
inline auto FLineEdit::keyInput (FKey key) -> bool
{
  if ( text.getLength() >= max_length )
  {
    FVTerm::getFOutput()->beep();
    return true;
  }

  if ( key >= 0x20 && key <= 0x10fff )
  {
    auto len = text.getLength();
    const auto ch = characterFilter(wchar_t(key));

    if ( ch == L'\0' )
      return false;

    if ( cursor_pos == len )
      text += ch;
    else if ( len > 0 )
    {
      if ( insert_mode )
        text.insert(ch, cursor_pos);
      else
        text.overwrite(ch, cursor_pos);
    }
    else
      text.setString(ch);

    cursor_pos++;
    print_text = ( isPasswordField() ) ? getPasswordText() : text;
    adjustTextOffset();
    processChanged();
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
inline auto FLineEdit::characterFilter (const wchar_t c) const -> wchar_t
{
  if ( input_filter.empty() )
    return c;

  if ( std::regex_match(std::wstring(1, c), std::wregex(input_filter)) )
    return c;

  return L'\0';
}

}  // namespace finalcut

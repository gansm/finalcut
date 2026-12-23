/***********************************************************************
* flineedit.cpp - Widget FLineEdit                                     *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2012-2026 Markus Gans                                      *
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

#include <array>
#include <regex>

#include "final/core/fevent.h"
#include "final/core/fwidgetcolors.h"
#include "final/core/fwidget_functions.h"
#include "final/util/fpoint.h"
#include "final/util/fsize.h"
#include "final/widget/flabel.h"
#include "final/widget/flineedit.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FLineEdit
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FLineEdit::FLineEdit (FWidget* parent)
  : FWidget{parent}
  , label{new FLabel("", parent)}
{
  init();
}

//----------------------------------------------------------------------
FLineEdit::FLineEdit (const FString& txt, FWidget* parent)
  : FWidget{parent}
  , text{txt}
  , label{new FLabel("", parent)}
{
  init();
  setText(txt);
}

//----------------------------------------------------------------------
FLineEdit::~FLineEdit()  // destructor
{
  if ( input_type == InputType::Password )  // Zero password in memory
    std::fill (text.begin(), text.end(), '\0');

  if ( ! insert_mode )
    FVTerm::getFOutput()->setCursor(CursorMode::Insert);
}

// FLineEdit operators
//----------------------------------------------------------------------
auto FLineEdit::operator = (const FString& s) -> FLineEdit&
{
  setText(s);
  return *this;
}

//----------------------------------------------------------------------
auto FLineEdit::operator << (UniChar c) -> FLineEdit&
{
  setText(text + static_cast<wchar_t>(c));
  return *this;
}

//----------------------------------------------------------------------
auto FLineEdit::operator << (const wchar_t c) -> FLineEdit&
{
  setText(text + c);
  return *this;
}


// public methods of FLineEdit
//----------------------------------------------------------------------
void FLineEdit::setEnable (bool state)
{
  FWidget::setEnable(state);
  resetColors();
}

//----------------------------------------------------------------------
void FLineEdit::setShadow (bool state)
{
  setWidgetShadow(this, state);
}

//----------------------------------------------------------------------
void FLineEdit::setReadOnly (bool state)
{
  if ( state )
    unsetVisibleCursor();
  else
    setVisibleCursor();

  read_only = state;
}

//----------------------------------------------------------------------
void FLineEdit::setAlignment (Align align) noexcept
{
  if ( align != Align::Left
    && align != Align::Center
    && align != Align::Right )
    alignment = Align::Left;
  else
    alignment = align;
}

//----------------------------------------------------------------------
void FLineEdit::setText (const FString& txt)
{
  if ( txt )
  {
    if ( txt.getLength() > max_length )
      text.setString(txt.left(max_length));
    else
      text.setString(txt);
  }
  else
    text.setString("");

  print_text = ( isPasswordField() ) ? getPasswordText() : text;

  if ( isShown() )
  {
    if ( ! isReadOnly() )
      cursorEnd();

    adjustTextOffset();
  }
}

//----------------------------------------------------------------------
void FLineEdit::inputText (const FString& input)
{
  if ( insert_mode )
    text.insert(input, cursor_pos);
  else
    text.overwrite(input, cursor_pos);

  print_text = ( isPasswordField() ) ? getPasswordText() : text;

  if ( isShown() )
  {
    if ( ! isReadOnly() )
      cursor_pos += input.getLength();

    adjustTextOffset();
  }

  processChanged();
}

//----------------------------------------------------------------------
void FLineEdit::deletesCharacter()
{
  deleteCurrentCharacter();
}

//----------------------------------------------------------------------
void FLineEdit::setMaxLength (std::size_t max)
{
  max_length = max;

  if ( text.getLength() > max_length )
  {
    text.setString(text.left(max_length));
    print_text = ( isPasswordField() ) ? getPasswordText() : text;
  }

  if ( isShown() )
  {
    if ( ! isReadOnly() )
      cursorEnd();

    adjustTextOffset();
  }
}

//----------------------------------------------------------------------
void FLineEdit::setCursorPosition (std::size_t pos)
{
  if ( isReadOnly() )
    return;

  cursor_pos = ( pos != 0 ) ? pos - 1 : 1;
  cursor_pos = std::min(cursor_pos, text.getLength());

  if ( isShown() )
    adjustTextOffset();
}

//----------------------------------------------------------------------
void FLineEdit::moveCursorToBegin()
{
  cursorHome();
}

//----------------------------------------------------------------------
void FLineEdit::moveCursorToEnd()
{
  cursorEnd();
}

//----------------------------------------------------------------------
void FLineEdit::stepCursorForward (std::size_t steps)
{
  while ( steps-- )
    cursorRight();
}

//----------------------------------------------------------------------
void FLineEdit::stepCursorBackward (std::size_t steps)
{
  while ( steps-- )
    cursorLeft();
}

//----------------------------------------------------------------------
void FLineEdit::setLabelText (const FString& ltxt)
{
  label_text.setString(ltxt);
  label->setText(label_text);
  adjustLabel();
}

//----------------------------------------------------------------------
void FLineEdit::setOverwriteMode (bool overwrite)
{
  insert_mode = ! overwrite;

  if ( insert_mode )
    FVTerm::getFOutput()->setCursor(CursorMode::Insert);     // Insert mode
  else
    FVTerm::getFOutput()->setCursor(CursorMode::Overwrite);  // Overtype mode
}

//----------------------------------------------------------------------
void FLineEdit::setLabelOrientation (const LabelOrientation o)
{
  label_orientation = o;
  adjustLabel();
}

//----------------------------------------------------------------------
void FLineEdit::resetColors()
{
  const auto& wc_input_field = getColorTheme()->input_field;

  if ( isEnabled() )  // active
  {
    if ( hasFocus() )
    {
      FWidget::setForegroundColor (wc_input_field.focus_fg);
      FWidget::setBackgroundColor (wc_input_field.focus_bg);
    }
    else
    {
      FWidget::setForegroundColor (wc_input_field.fg);
      FWidget::setBackgroundColor (wc_input_field.bg);
    }
  }
  else  // inactive
  {
    FWidget::setForegroundColor (wc_input_field.inactive_fg);
    FWidget::setBackgroundColor (wc_input_field.inactive_bg);
  }

  FWidget::resetColors();
}


//----------------------------------------------------------------------
void FLineEdit::setSize (const FSize& size, bool adjust)
{
  FWidget::setSize (size, adjust);

  if ( isShown() )
    adjustTextOffset();
}

//----------------------------------------------------------------------
void FLineEdit::setGeometry ( const FPoint& pos, const FSize& size
                            , bool adjust )
{
  FWidget::setGeometry(pos, size, adjust);

  if ( isShown() )
    adjustTextOffset();
}

//----------------------------------------------------------------------
void FLineEdit::show()
{
  FWidget::show();

  if ( label )
    label->show();
}

//----------------------------------------------------------------------
void FLineEdit::hide()
{
  if ( label )
    label->hide();

  FWidget::hide();
  const auto& shadow = hasShadow() ? FSize{1, 1} : FSize{0, 0};
  hideRegion (getSize() + shadow);
}

//----------------------------------------------------------------------
void FLineEdit::clear()
{
  if ( ! isReadOnly() )
    cursor_pos = 0;

  text_offset = 0;
  char_width_offset = 0;
  text.clear();
  print_text.clear();
}


// protected methods of FListBox
//----------------------------------------------------------------------
void FLineEdit::adjustLabel()
{
  auto label_width = getColumnWidth(label_text);
  const auto& w = label_associated_widget;

  if ( ! w )
    return;

  if ( hasHotkey() )
    label_width--;

  assert ( label_orientation == LabelOrientation::Above
        || label_orientation == LabelOrientation::Left );

  if ( label_orientation == LabelOrientation::Above )
  {
    label->setGeometry ( FPoint{w->getX(), w->getY() - 1}
                       , FSize{label_width, 1} );
  }
  else if ( label_orientation == LabelOrientation::Left )
  {
    label->setGeometry ( FPoint{w->getX() - int(label_width) - 1, w->getY()}
                       , FSize{label_width, 1} );
  }
}

//----------------------------------------------------------------------
void FLineEdit::adjustSize()
{
  FWidget::adjustSize();
  adjustLabel();

  if ( isShown() )
    adjustTextOffset();
}


// private methods of FLineEdit
//----------------------------------------------------------------------
void FLineEdit::init()
{
  label->setAccelWidget(this);
  setShadow();
  FLineEdit::resetColors();
  mapKeyFunctions();

  if ( isReadOnly() )
    FLineEdit::setVisibleCursor(false);
  else
    FLineEdit::setVisibleCursor(true);
}

//----------------------------------------------------------------------
auto FLineEdit::hasHotkey() const -> bool
{
  if ( label_text.isEmpty() )
    return false;

  return label_text.includes('&');
}

//----------------------------------------------------------------------
void FLineEdit::processActivate()
{
  setWidgetFocus(this);
  emitCallback("activate");
}

//----------------------------------------------------------------------
void FLineEdit::processChanged() const
{
  emitCallback("changed");
}

}  // namespace finalcut

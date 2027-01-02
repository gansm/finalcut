/***********************************************************************
* fpickedit.cpp - Widget FPickEdit (a text field with a pick button)   *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                     *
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

#include "final/dialog/fdialog.h"
#include "final/widget/fbutton.h"
#include "final/widget/flabel.h"
#include "final/core/fwidget_functions.h"
#include "final/widget/flistbox.h"
#include "final/widget/fpickedit.h"

namespace finalcut
{

// fpickedit.cpp - A text field with a "..." pick button at its right end.


namespace
{

//----------------------------------------------------------------------
// The list of a PickChoiceDialog. A left click emits "choose" and a right
// click emits "cancel", after the list has handled the click. The mouse
// wheel moves the selection one row.
//----------------------------------------------------------------------
class PickChoiceList final : public finalcut::FListBox
{
  public:
    explicit PickChoiceList (finalcut::FWidget* parent) : FListBox{parent} {}

  protected:
    void onMouseDown (finalcut::FMouseEvent* ev) override
    {
      FListBox::onMouseDown (ev);

      if (ev->getButton() == finalcut::MouseButton::Left)
        emitCallback ("choose");
      else if (ev->getButton() == finalcut::MouseButton::Right)
        emitCallback ("cancel");
    }

    // Enter chooses the selected row, Escape cancels the dialog
    void onKeyPress (finalcut::FKeyEvent* ev) override
    {
      const auto key = ev->key();

      if (key == finalcut::FKey::Enter || key == finalcut::FKey::Return)
      {
        ev->accept();
        emitCallback ("choose");
        return;
      }

      if (key == finalcut::FKey::Escape)
      {
        ev->accept();
        emitCallback ("cancel");
        return;
      }

      FListBox::onKeyPress (ev);
    }

    void onWheel (finalcut::FWheelEvent* ev) override
    {
      const auto direction = ev->getWheel();
      const std::size_t count = getCount();

      if (count == 0 || (direction != finalcut::MouseWheel::Up
                      && direction != finalcut::MouseWheel::Down))
      {
        FListBox::onWheel (ev);
        return;
      }

      const std::size_t current = currentItem();  // rows are numbered from 1
      std::size_t target = current;

      if (direction == finalcut::MouseWheel::Up)
        target = (current > 1) ? current - 1 : 1;
      else
        target = std::min (current + 1, count);

      setCurrentItem (target);
      redraw();
    }
};

//----------------------------------------------------------------------
// A dialog with the choices of a FPickEdit. value() is the chosen value.
//----------------------------------------------------------------------
class PickChoiceDialog final : public finalcut::FDialog
{
  public:
    PickChoiceDialog (finalcut::FWidget* parent, const std::string& title,
                      const std::vector<FPickEdit::Choice>& choices,
                      const std::string& current)
      : FDialog{finalcut::FString{title.c_str()}, parent}
      , choices_{choices}
    {
      setModal();

      for (const auto& choice : choices_)
        list.insert (finalcut::FString{choice.display_name.c_str()});

      // The rows of a FListBox are numbered from 1
      for (std::size_t i = 0; i < choices_.size(); ++i)
      {
        if (choices_[i].value == current)
        {
          list.setCurrentItem (i + 1);
          break;
        }
      }

      btnOk.addCallback ("clicked", this, &PickChoiceDialog::cb_ok);
      btnCancel.addCallback ("clicked", this, &PickChoiceDialog::cb_cancel);
      list.addCallback ("choose", this, &PickChoiceDialog::cb_ok);
      list.addCallback ("cancel", this, &PickChoiceDialog::cb_cancel);
    }

    std::string value() const { return chosen; }

  private:
    void initLayout() override
    {
      FDialog::initLayout();
      // in the middle of the screen, as the date dialog: the position of a
      // window is absolute (the root widget gives the screen size)
      int max_width = 80;   // fallback to xterm default size
      int max_height = 24;
      const auto& root_widget = getRootWidget();

      if ( root_widget )
      {
        max_width = int(root_widget->getClientWidth());
        max_height = int(root_widget->getClientHeight());
      }

      const int x = 1 + (max_width - 40) / 2;
      const int y = 1 + (max_height - 16) / 3;
      setGeometry ( finalcut::FPoint{x, y}, finalcut::FSize{40, 16} );
      list.setGeometry (finalcut::FPoint{2, 2}, finalcut::FSize{36, 10});
      // below the list (rows 2 to 11), above the frame: the shadow fits inside
      btnOk.setGeometry (finalcut::FPoint{8, 12}, finalcut::FSize{10, 1});
      btnCancel.setGeometry (finalcut::FPoint{22, 12}, finalcut::FSize{10, 1});
      list.setFocus();  // the list gets the keyboard and the mouse first
    }

    void cb_ok()
    {
      const std::size_t row = list.currentItem();  // 1-based

      if (row >= 1 && row <= choices_.size())
        chosen = choices_[row - 1].value;

      done (ResultCode::Accept);
    }

    void cb_cancel() { done (ResultCode::Reject); }

    std::vector<FPickEdit::Choice> choices_;
    std::string chosen{};
    PickChoiceList list{this};
    finalcut::FButton btnOk{"&OK", this};
    finalcut::FButton btnCancel{"&Cancel", this};
};

}  // namespace

//----------------------------------------------------------------------
FPickEdit::FPickEdit (finalcut::FWidget* parent)
  : finalcut::FWidget{parent}
  , label{new FLabel("", parent)}  // owned by the parent, as FLineEdit does
{
  setVisibleCursor();            // the input cursor is shown when focused
  setWidgetShadow (this, true);  // a shadow under and right of the field
  setSize (FSize{10, 1});
  resetColors();  // the input field colours from the theme, as FLineEdit
}

//----------------------------------------------------------------------
FPickEdit::~FPickEdit() noexcept = default;

//----------------------------------------------------------------------
void FPickEdit::setText (const FString& new_text)
{
  text = new_text;
  cursor_pos = text.getLength();
  adjustOffset();
  redraw();
}

//----------------------------------------------------------------------
void FPickEdit::setLabelText (const FString& ltxt)
{
  label_text = ltxt;
  label->setText (label_text);
  adjustLabel();
}

//----------------------------------------------------------------------
void FPickEdit::setGeometry (const FPoint& pos, const FSize& size, bool adjust)
{
  FWidget::setGeometry (pos, size, adjust);
  adjustOffset();  // the text area may have changed
  adjustLabel();
}

//----------------------------------------------------------------------
void FPickEdit::adjustLabel()
{
  // Only a label with a text moves with the field; otherwise the owner
  // of the field places the label
  if ( label_text.isEmpty() )
    return;

  const auto label_width = getColumnWidth(label_text);
  label->setGeometry ( FPoint{getX() - int(label_width) - 1, getY()}
                     , FSize{label_width, 1} );
}

//----------------------------------------------------------------------
void FPickEdit::setChoices (const std::vector<Choice>& new_choices)
{
  choices = new_choices;
}

//----------------------------------------------------------------------
void FPickEdit::setPickColours (FColor fg, FColor bg)
{
  pick_fg = fg;
  pick_bg = bg;
  redraw();
}

//----------------------------------------------------------------------
auto FPickEdit::textWidth() const -> int
{
  // column 1 is a blank, the text starts at column 2 and the dots end the field
  return std::max(int(getWidth()) - BUTTON_WIDTH - 1, 1);
}

//----------------------------------------------------------------------
void FPickEdit::adjustOffset()
{
  // offset and cursor_pos are character indexes; the room in the field is
  // measured in columns, because a wide character takes two columns
  const auto w = std::size_t(textWidth());

  if ( cursor_pos < offset )
    offset = cursor_pos;

  // Keep the cursor on a text column: never on the dots
  while ( offset < cursor_pos
       && getColumnWidth(text, cursor_pos) - getColumnWidth(text, offset) >= w )
    offset++;

  // The text and the cursor cell after it: scroll back when they fit
  const std::size_t total = getColumnWidth(text) + 1;

  while ( offset > 0 && total - getColumnWidth(text, offset) < w )
    offset--;
}

//----------------------------------------------------------------------
void FPickEdit::resetColors()
{
  const auto& wc_input_field = getColorTheme()->input_field;

  if ( isEnabled() )
  {
    // While the pick button has the focus, the text field keeps its normal colours
    if ( hasFocus() && ! pick_focus )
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
  else
  {
    FWidget::setForegroundColor (wc_input_field.inactive_fg);
    FWidget::setBackgroundColor (wc_input_field.inactive_bg);
  }

  FWidget::resetColors();
}

//----------------------------------------------------------------------
void FPickEdit::draw()
{
  adjustOffset();
  resetColors();

  // Monochrome terminals have no focus colours: the focused field is bold
  const bool field_bold = FVTerm::getFOutput()->isMonochrome()
                       && hasFocus() && ! pick_focus;

  if ( field_bold )
    setBold();

  // the colours of the field, as FLineEdit: the blank column and the text
  // the text from the first visible character, cut to the width in columns
  const std::size_t w = std::size_t(textWidth());
  const std::size_t offset_column = getColumnWidth(text, offset);
  const FString visible = getColumnSubString(text, offset_column + 1, w);
  print() << FPoint{1, 1};
  setColor();
  print (' ');
  print() << FPoint{2, 1} << visible;

  // the rest of the text area is blank
  for (auto i = getColumnWidth(visible); i < w; i++)
    print() << FString{L' '};

  drawPickButton();

  if ( field_bold )
    unsetBold();

  drawShadow (this);

  // The input cursor is shown only while the text has the focus, not on the dots
  if ( hasFocus() && ! pick_focus )
  {
    setVisibleCursor();
    const std::size_t cursor_column = getColumnWidth(text, cursor_pos);
    setCursorPos ({int(cursor_column - offset_column) + 2, 1});
  }
  else
  {
    // Hidden where terminfo can hide the cursor; otherwise it is parked on the
    // blank first column of the field, so it does not invert one of the pointers
    unsetVisibleCursor();
    setCursorPos ({1, 1});
  }
}

//----------------------------------------------------------------------
void FPickEdit::drawPickButton()
{
  // The dots are drawn after the text, in their own colours
  // Default: the colours of an FButton, so the dots look like its "..."
  const auto& wc_button = getColorTheme()->button;
  // With the focus (Tab) the button takes the focus colours of the buttons
  const FColor fg = pick_focus ? wc_button.focus_fg
                  : (pick_fg == FColor::Default ? wc_button.fg : pick_fg);
  const FColor bg = pick_focus ? wc_button.focus_bg
                  : (pick_bg == FColor::Default ? wc_button.bg : pick_bg);
  setColor (fg, bg);

  // Monochrome terminals: the pointers around the dots show the focus
  const bool pointer_focus = pick_focus && FVTerm::getFOutput()->isMonochrome();
  const FString dots = pointer_focus
      ? FString{wchar_t(finalcut::UniChar::BlackRightPointingPointer)}
        + FString{L".."}
        + FString{wchar_t(finalcut::UniChar::BlackLeftPointingPointer)}
      : FString{L" .. "};
  print() << FPoint{textWidth() + 2, 1} << dots;

  setColor();  // back to the colours of the field
}

//----------------------------------------------------------------------
void FPickEdit::onFocusIn (finalcut::FFocusEvent* ev)
{
  // Shift+Tab from the next widget comes in on the " .. " button first
  pick_focus = ev->getFocusType() == finalcut::FocusTypes::PreviousWidget;
  resetColors();
  FVTerm::getFOutput()->setCursor (CursorMode::Insert);  // show the cursor, as FLineEdit
  redraw();
  FWidget::onFocusIn (ev);
}

//----------------------------------------------------------------------
void FPickEdit::onFocusOut (finalcut::FFocusEvent* ev)
{
  pick_focus = false;
  resetColors();
  redraw();
  FWidget::onFocusOut (ev);
}

//----------------------------------------------------------------------
void FPickEdit::onKeyPress (finalcut::FKeyEvent* ev)
{
  const auto key = ev->key();
  const bool enter = key == finalcut::FKey::Enter || key == finalcut::FKey::Return;

  // Tab goes from the text to the " .." button, and from the button on to the
  // next widget; Back_tab goes back from the button to the text
  if ( key == finalcut::FKey::Tab && ! pick_focus )
  {
    pick_focus = true;
    redraw();
    ev->accept();
    return;
  }

  if ( key == finalcut::FKey::Back_tab && pick_focus )
  {
    pick_focus = false;
    redraw();
    ev->accept();
    return;
  }

  if ( key == finalcut::FKey::Tab )  // leaves the button: not accepted
  {
    pick_focus = false;
    redraw();
    return;
  }

  // any other key moves the focus back to the text
  if ( pick_focus && ! enter )
    pick_focus = false;

  if ( enter )
  {
    // Enter opens the choices; a field without choices reports "activate"
    ev->accept();

    if ( choices.empty() )
      emitCallback ("activate");
    else
      cb_pick();

    return;
  }

  const std::size_t len = text.getLength();

  switch ( key )
  {
    case finalcut::FKey::Left:
      if ( cursor_pos > 0 )
        cursor_pos--;
      break;

    case finalcut::FKey::Right:
      if ( cursor_pos < len )
        cursor_pos++;
      break;

    case finalcut::FKey::Home:
      cursor_pos = 0;
      break;

    case finalcut::FKey::End:
      cursor_pos = len;
      break;

    case finalcut::FKey::Backspace:
    case finalcut::FKey::Erase:
      if ( cursor_pos == 0 )
      {
        FWidget::onKeyPress (ev);
        return;
      }
      text.remove (cursor_pos - 1, 1);
      cursor_pos--;
      break;

    case finalcut::FKey::Del_char:
      if ( cursor_pos >= len )
      {
        FWidget::onKeyPress (ev);
        return;
      }
      text.remove (cursor_pos, 1);
      break;

    default:
      if ( key >= 0x20 && key <= 0x10ffff )
      {
        text.insert (FString{wchar_t(key)}, cursor_pos);
        cursor_pos++;
        break;
      }
      // other keys (Tab, function keys, ...) go to the dialog
      FWidget::onKeyPress (ev);
      return;
  }

  ev->accept();
  adjustOffset();
  redraw();
}

//----------------------------------------------------------------------
void FPickEdit::onMouseDown (finalcut::FMouseEvent* ev)
{
  if ( ev->getButton() != finalcut::MouseButton::Left )
    return;

  setFocus();
  const int x = ev->getX();  // column in the widget, from 1

  // the dots: the press gives the button the focus colours, the release opens the choices
  if ( x >= textWidth() + 2 )
  {
    pick_focus = true;
    redraw();
    return;
  }

  // a click in the text moves the cursor, but not beyond the text
  if ( x >= 2 )
  {
    // the character under the click: the first one that ends at or after it
    const std::size_t target = getColumnWidth(text, offset) + std::size_t(x - 2);
    std::size_t pos = offset;

    while ( pos < text.getLength() && getColumnWidth(text, pos) < target )
      pos++;

    cursor_pos = pos;
    adjustOffset();
    redraw();
  }
}

//----------------------------------------------------------------------
void FPickEdit::onMouseUp (finalcut::FMouseEvent* ev)
{
  if ( ev->getButton() != finalcut::MouseButton::Left || ! pick_focus )
    return;

  // released on the dots: the choices open; elsewhere the button gives up the focus colours
  if ( ev->getX() >= textWidth() + 2 )
  {
    cb_pick();
    return;
  }

  pick_focus = false;
  redraw();
}

//----------------------------------------------------------------------
void FPickEdit::cb_pick()
{
  if (choices.empty())
  {
    // No choices: the user of the widget handles the pick
    emitCallback ("pick");
    return;
  }

  auto* dialog = new PickChoiceDialog{ getParentWidget(), "Choose a value"
                                     , choices, text.toString() };
  const bool accepted = dialog->exec() == finalcut::FDialog::ResultCode::Accept;
  const std::string value = dialog->value();
  delete dialog;

  // the popup covered the form: repaint the whole window the field is in
  if (auto* window = FWindow::getWindowWidget(this))
    window->redraw();

  if (accepted)
  {
    setText (finalcut::FString{value.c_str()});
    emitCallback ("changed");
  }
  else
  {
    // Cancel (or Escape) in the choices clears the field
    setText (finalcut::FString{});
    emitCallback ("changed");
  }
}

}  // namespace finalcut

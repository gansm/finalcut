/***********************************************************************
* fmessagebox.cpp - Widget FMessageBox (a text message window)         *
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
#include <array>

#include "final/core/fapplication.h"
#include "final/dialog/fmessagebox.h"
#include "final/util/flog.h"
#include "final/widget/fbutton.h"

namespace finalcut
{

constexpr std::array<const char* const, 8> button_text =
{{
  nullptr,
  "&OK",
  "&Cancel",
  "&Yes",
  "&No",
  "&Abort",
  "&Retry",
  "&Ignore"
}};

//----------------------------------------------------------------------
// class FMessageBox
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FMessageBox::FMessageBox (FWidget* parent)
  : FDialog{parent}
  , button_digit{{ButtonType::Ok, ButtonType::Reject, ButtonType::Reject}}
{
  setTitleBarText("Message for you");
  init();
}

//----------------------------------------------------------------------
FMessageBox::FMessageBox ( const FString& caption
                         , FString&& message
                         , ButtonType button0
                         , ButtonType button1
                         , ButtonType button2
                         , FWidget* parent )
  : FDialog{parent}
  , text{std::move(message)}
  , button_digit{{button0, button1, button2}}
{
  setTitleBarText(caption);
  init();
}

//----------------------------------------------------------------------
FMessageBox::~FMessageBox() noexcept = default;  // destructor


// public methods of FMessageBox
//----------------------------------------------------------------------
void FMessageBox::setHeadline (const FString& headline)
{
  headline_text.setString(headline);
  setHeight(getHeight() + 2, true);
  std::for_each ( button.cbegin()
                , button.cend()
                , [this] (const auto& btn)
                  {
                    if ( btn )
                      btn->setY (int(getHeight()) - 4, false);
                  }
                );

  const std::size_t column_width = getColumnWidth(headline_text);

  if ( column_width > max_line_width )
    max_line_width = column_width;
}

//----------------------------------------------------------------------
void FMessageBox::setText (const FString& txt)
{
  text.setString(txt);
  calculateDimensions();

  if ( button[0] )
    button[0]->setY (int(getHeight()) - 4, false);

  if ( button[1] && button_digit[1] != ButtonType::Reject )
    button[1]->setY (int(getHeight()) - 4, false);

  if ( button[2] && button_digit[2] != ButtonType::Reject )
    button[2]->setY (int(getHeight()) - 4, false);

  adjustButtons();
}

//----------------------------------------------------------------------
auto FMessageBox::exec() -> ButtonType
{
  result_code = ButtonType::Reject;
  show();
  return result_code;
}

// protected methods of FMessageBox
//----------------------------------------------------------------------
void FMessageBox::initLayout()
{
  calculateDimensions();
  adjustButtons();
}

//----------------------------------------------------------------------
void FMessageBox::adjustSize()
{
  const auto* root_widget = getRootWidget();

  // Fallback to xterm default size (80×24)
  const auto max_width  = root_widget
                        ? root_widget->getClientWidth()
                        : std::size_t{80};
  const auto max_height = root_widget
                        ? root_widget->getClientHeight()
                        : std::size_t{24};

  const auto x_offset = ( max_width > getWidth() )
                      ? (max_width - getWidth()) / 2
                      : 0;
  const auto y_offset = ( max_height > getHeight() )
                      ? (max_height - getHeight()) / 3
                      : 0;

  const int x = 1 + int(x_offset);
  const int y = 1 + int(y_offset);

  FWindow::setPos(FPoint{x, y}, false);
  FDialog::adjustSize();
}

//----------------------------------------------------------------------
void FMessageBox::done (ButtonType result)
{
  hide();
  result_code = result;
}

//----------------------------------------------------------------------
void FMessageBox::cb_processClick (ButtonType reply)
{
  done(reply);
}


// private methods of FMessageBox
//----------------------------------------------------------------------
void FMessageBox::init()
{
  if ( (button_digit[2] != ButtonType::Reject && button_digit[1] == ButtonType::Reject)
    || (button_digit[1] != ButtonType::Reject && button_digit[0] == ButtonType::Reject) )
  {
    button_digit[0] = ButtonType::Reject;
    button_digit[1] = ButtonType::Reject;
    button_digit[2] = ButtonType::Reject;
  }

  if ( button_digit[0] != ButtonType::Reject )
  {
    if ( button_digit[1] == ButtonType::Reject
      && button_digit[2] == ButtonType::Reject )
      num_buttons = 1;
    else if ( button_digit[2] == ButtonType::Reject )
      num_buttons = 2;
    else
      num_buttons = 3;
  }

  calculateDimensions();
  allocation();
  resizeButtons();
  adjustButtons();
  initCallbacks();
  setModal();
}

//----------------------------------------------------------------------
inline void FMessageBox::allocation()
{
  try
  {
    if ( button_digit[0] > ButtonType::Reject )
    {
      button[0] = std::make_unique<FButton>(this);
      button[0]->setText(button_text[std::size_t(button_digit[0])]);
      button[0]->setPos(FPoint{3, int(getHeight()) - 4}, false);
      button[0]->setWidth(1, false);
      button[0]->setHeight(1, false);

      if ( num_buttons == 1 )
        button[0]->setFocus();
    }

    if ( button_digit[1] > ButtonType::Reject )
    {
      button[1] = std::make_unique<FButton>(this);
      button[1]->setText(button_text[std::size_t(button_digit[1])]);
      button[1]->setPos(FPoint{17, int(getHeight()) - 4}, false);
      button[1]->setWidth(0, false);
      button[1]->setHeight(1, false);

      if ( num_buttons == 2 )
        button[1]->setFocus();
    }

    if ( button_digit[2] > ButtonType::Reject )
    {
      button[2] = std::make_unique<FButton>(this);
      button[2]->setText(button_text[std::size_t(button_digit[2])]);
      button[2]->setPos(FPoint{32, int(getHeight()) - 4}, false);
      button[2]->setWidth(0, false);
      button[2]->setHeight(1, false);

      if ( num_buttons == 3 )
        button[2]->setFocus();
    }
  }
  catch (const std::bad_alloc&)
  {
    badAllocOutput ("FButton");
    return;
  }
}

//----------------------------------------------------------------------
inline void FMessageBox::initCallbacks()
{
  if ( button[0] && button_digit[0] != ButtonType::Reject )
  {
    button[0]->addCallback
    (
      "clicked",
      this, &FMessageBox::cb_processClick,
      button_digit[0]
    );
  }

  if ( button[1] && button_digit[1] != ButtonType::Reject )
  {
    button[1]->addCallback
    (
      "clicked",
      this, &FMessageBox::cb_processClick,
      button_digit[1]
    );
  }

  if ( button[2] && button_digit[2] != ButtonType::Reject )
  {
    button[2]->addCallback
    (
      "clicked",
      this, &FMessageBox::cb_processClick,
      button_digit[2]
    );
  }
}

//----------------------------------------------------------------------
void FMessageBox::calculateDimensions()
{
  text_components = text.split("\n");
  text_num_lines = std::size_t(text_components.size());

  if ( text_num_lines == 0 )
    return;

  max_line_width = 0;

  for (const auto& line : text_components)
    max_line_width = std::max(max_line_width, getColumnWidth(line));

  if ( ! headline_text.isEmpty() )
    max_line_width = std::max(max_line_width, getColumnWidth(headline_text));

  const std::size_t headline_height = headline_text.isEmpty() ? 0 : 2;
  const std::size_t button_height = num_buttons == 0 ? 0 : 3;
  const std::size_t width  = std::max(max_line_width + 4, std::size_t{20});
  const std::size_t height = text_num_lines + 5 + button_height + headline_height;
  FWindow::setSize({width, height});
}

//----------------------------------------------------------------------
auto FMessageBox::getCenterOffset (std::size_t line_width) const noexcept -> int
{
  // center one line

  if ( ! center_text || max_line_width <= line_width )
    return 0;

  return static_cast<int>((max_line_width - line_width) / 2);
}

//----------------------------------------------------------------------
void FMessageBox::draw()
{
  FDialog::draw();

  // center the whole block
  const auto width = getWidth();
  const auto msg_x = ( width > max_line_width )
                   ? static_cast<int>((width - max_line_width) / 2)
                   : 0;
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(true);

  int head_offset{0};

  if ( ! headline_text.isEmpty() )
  {
    setColor (emphasis_color, getBackgroundColor());
    const auto center_x = getCenterOffset(getColumnWidth(headline_text));
    print() << FPoint{1 + msg_x + center_x, 4} << headline_text;
    head_offset = 2;
  }

  setColor();
  int y = 4 + head_offset;

  for (const auto& line : text_components)
  {
    const auto center_x = getCenterOffset(getColumnWidth(line));
    print() << FPoint{1 + msg_x + center_x, y} << line;
    ++y;
  }

  if ( is_monochrome )
    setReverse(false);
}

//----------------------------------------------------------------------
inline auto FMessageBox::getButtonLengthArray() const -> std::array<std::size_t, MAX_BUTTONS>
{
  std::array<std::size_t, MAX_BUTTONS> len{};

  for (std::size_t n{0}; n < num_buttons && n < MAX_BUTTONS; n++)
  {
    if ( ! button[n] )
      continue;

    len[n] = button[n]->getText().getLength();

    if ( button[n]->getText().includes('&') )
      len[n]--;
  }

  return len;
}

//----------------------------------------------------------------------
inline auto FMessageBox::calculateMaxButtonSize() const -> std::size_t
{
  std::size_t max_size{};
  auto len = getButtonLengthArray();

  if ( num_buttons < 2 )
    max_size = len[0];
  else
  {
    max_size = std::max(len[0], len[1]);

    if ( num_buttons == 3 )
      max_size = std::max(max_size, len[2]);
  }

  if ( max_size < 7 )
    max_size = 7;

  return max_size;
}

//----------------------------------------------------------------------
void FMessageBox::resizeButtons() const
{
  auto max_size = calculateMaxButtonSize();

  for (std::size_t n{0}; n < num_buttons && n < MAX_BUTTONS; n++)
    if ( button[n] )
      button[n]->setWidth(max_size + 3, false);
}

//----------------------------------------------------------------------
void FMessageBox::adjustButtons()
{
  std::size_t total_width = calculateTotalButtonWidth();
  adjustWindowSize (total_width);
  setButtonPositions (total_width);
}

//----------------------------------------------------------------------
inline auto FMessageBox::calculateTotalButtonWidth() const -> std::size_t
{
  std::size_t total_width{0};

  for (std::size_t n{0}; n < num_buttons && n < MAX_BUTTONS; n++)
  {
    if ( ! button[n] )
      continue;

    total_width += button[n]->getWidth();

    if ( n < num_buttons - 1 )
      total_width += GAP;
  }

  return total_width;
}

//----------------------------------------------------------------------
inline void FMessageBox::adjustWindowSize (std::size_t total_button_width)
{
  if ( total_button_width + PADDING < getWidth() )
    return;

  FDialog::setWidth (total_button_width + PADDING);
  const auto& root_widget = getRootWidget();
  std::size_t max_width = root_widget ? root_widget->getClientWidth() : 80;
  FWindow::setX (int((max_width - getWidth()) / 2));
}

//----------------------------------------------------------------------
inline void FMessageBox::setButtonPositions (std::size_t total_button_width)
{
  auto btn_x = int((getWidth() - total_button_width) / 2);

  for (std::size_t n{0}; n < num_buttons && n < MAX_BUTTONS; n++)
  {
    if ( ! button[n] )
      continue;

    button[n]->setX(btn_x);
    const auto btn_size = int(button[n]->getWidth());
    btn_x += btn_size + int(n < num_buttons - 1 ? GAP : 0);
  }
}

}  // namespace finalcut

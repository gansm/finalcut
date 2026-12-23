/***********************************************************************
* fdatewheeldialog.cpp - A date chooser with day, month and year wheels*
*                                                                     *
* This file is part of the FINAL CUT widget toolkit                   *
*                                                                     *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                    *
*                                                                     *
* FINAL CUT is free software; you can redistribute it and/or modify it under the*
* terms of the GNU Lesser General Public License as published by the Free Software*
* Foundation; either version 3 of the License, or (at your option) any later version.*
***********************************************************************/

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

#include "final/dialog/fdatewheeldialog.h"
#include "final/core/fapplication.h"

namespace finalcut
{

// Definitions of the static constants (see fdatedialogbase.cpp)
constexpr int FDateWheelDialog::ROW_OFFSET;
constexpr int FDateWheelDialog::GRID_X;
constexpr int FDateWheelDialog::WHEEL_LABEL_ROW;
constexpr int FDateWheelDialog::WHEEL_TOP_ROW;
constexpr int FDateWheelDialog::WHEEL_ROWS;
constexpr int FDateWheelDialog::WHEEL_BOX_TOP;
constexpr int FDateWheelDialog::WHEEL_VALUE_ROW;
constexpr int FDateWheelDialog::WHEEL_BOX_BOTTOM;
constexpr int FDateWheelDialog::WHEEL_WIDTH;
constexpr int FDateWheelDialog::WHEEL_X;
constexpr int FDateWheelDialog::WHEEL_SPACING;
constexpr int FDateWheelDialog::WHEEL_COUNT;

namespace
{

constexpr std::array<const char* const, 3> wheel_labels =
{{ "Day", "Month", "Year" }};

// Sakamoto's table for computing the weekday (0 = Sunday)

}  // namespace


// constructors and destructor
//----------------------------------------------------------------------
FDateWheelDialog::FDateWheelDialog (FWidget* parent)
  : FDateDialogBase{parent}
{
  createWheelWidgets();
}

//----------------------------------------------------------------------
FDateWheelDialog::FDateWheelDialog (FString&& title, FWidget* parent)
  : FDateDialogBase{std::move(title), parent}
{
  createWheelWidgets();
}

//----------------------------------------------------------------------
FDateWheelDialog::~FDateWheelDialog() noexcept = default;


// public methods of FDateWheelDialog
//----------------------------------------------------------------------
auto FDateWheelDialog::getClassName() const -> FString
{
  return {"FDateWheelDialog"};
}

//----------------------------------------------------------------------
void FDateWheelDialog::show()
{
  // The keyboard starts on the day wheel. The window takes the focus while it
  // is shown, and FDialog::show() runs the event loop of a modal dialog, so the
  // day gets the focus from a timer in that loop.
  if ( wheel_pads[0] )
    focus_timer = addTimer(1);

  FDialog::show();
}


// protected methods of FDateWheelDialog
//----------------------------------------------------------------------
void FDateWheelDialog::onTimer (FTimerEvent* ev)
{
  if ( focus_timer && ev->getTimerId() == focus_timer )
  {
    delTimer(focus_timer);
    focus_timer = 0;

    if ( wheel_pads[0] )
      wheel_pads[0]->setFocus();  // the day
    return;
  }

  FDialog::onTimer(ev);
}

//----------------------------------------------------------------------
void FDateWheelDialog::draw()
{
  FDialog::draw();
  setColor();
  drawWheels();
}

//----------------------------------------------------------------------
void FDateWheelDialog::onKeyPress (FKeyEvent* ev)
{
  const auto key = ev->key();

  if ( key == FKey::Left )
    moveWheel(-1);
  else if ( key == FKey::Right )
    moveWheel(1);
  else if ( key == FKey::Up )
    adjustWheel(1);
  else if ( key == FKey::Down )
    adjustWheel(-1);
  else
  {
    FDateDialogBase::onKeyPress(ev);
    return;
  }

  ev->accept();
}

//----------------------------------------------------------------------
void FDateWheelDialog::onWheel (FWheelEvent* ev)
{
  const int wheel = wheelAt(ev->getX());

  if ( wheel < 0 )
  {
    FDialog::onWheel(ev);
    return;
  }

  // Scrolling over a wheel changes its value
  const auto direction = ev->getWheel();

  if ( direction == MouseWheel::Up )
  {
    active_wheel = wheel;
    adjustWheel(1);
  }
  else if ( direction == MouseWheel::Down )
  {
    active_wheel = wheel;
    adjustWheel(-1);
  }
  else
    FDialog::onWheel(ev);
}


// private methods of FDateWheelDialog
//----------------------------------------------------------------------
void FDateWheelDialog::createWheelWidgets()
{
  if ( wheel_pads[0] )
    return;

  // Created in the order day, month, year: Tab goes OK, Cancel, day, month, year
  for (int wheel = 0; wheel < 3; wheel++)
  {
    wheel_pads[wheel] = std::make_unique<WheelPad>(this, this, wheel);
    wheel_pads[wheel]->setGeometry (FPoint{GRID_X + wheel, BUTTON_ROW - 1}, FSize{1, 1});

    if ( isShown() )
      wheel_pads[wheel]->show();
  }
}

//----------------------------------------------------------------------
void FDateWheelDialog::focusWheel (int wheel)
{
  if ( wheel >= 0 && wheel < 3 && wheel_pads[wheel] )
    wheel_pads[wheel]->setFocus();
}

//----------------------------------------------------------------------
void FDateWheelDialog::drawWheels()
{
  for ( int wheel = 0; wheel < WHEEL_COUNT; wheel++ )
    drawWheel(wheel);

  unsetReverse();
  setColor();
}

//----------------------------------------------------------------------
void FDateWheelDialog::drawWheel (int wheel)
{
  const int x = WHEEL_X + wheel * WHEEL_SPACING;
  const char* const label = wheel_labels[std::size_t(wheel)];
  const int label_len = int(std::strlen(label));
  setColor();
  print() << FPoint{ x + (WHEEL_WIDTH - label_len) / 2
                   , WHEEL_LABEL_ROW + ROW_OFFSET }
          << FString{label};

  const int value = wheelValue(wheel);

  const int lowest = wheel == 2 ? MIN_YEAR : 1;
  const int highest = wheelMax(wheel);

  for ( int row = 0; row < WHEEL_ROWS; row++ )
  {
    const int y = WHEEL_TOP_ROW + row + ROW_OFFSET;

    // The box lines around the selected value
    if ( row == WHEEL_BOX_TOP || row == WHEEL_BOX_BOTTOM )
    {
      // Eight columns wide, the same as WHEEL_WIDTH
      const char* const box_line = row == WHEEL_BOX_TOP
                                 ? "┌──────┐"
                                 : "└──────┘";
      setColor (accent_color, getBackgroundColor());
      unsetReverse();
      print() << FPoint{x, y} << FString{box_line};
      continue;
    }

    // Values above and below the selected one, three on each side
    int offset = 0;

    if ( row < WHEEL_BOX_TOP )
      offset = row - WHEEL_BOX_TOP;
    else if ( row > WHEEL_BOX_BOTTOM )
      offset = row - WHEEL_BOX_BOTTOM;

    const int number = value + offset;
    const bool selected = (row == WHEEL_VALUE_ROW);
    const bool in_range = number >= lowest && number <= highest;

    if ( selected )
    {
      // The accent color marks the selected value
      setColor (accent_color, getBackgroundColor());
      setReverse (wheel == active_wheel);
    }
    else
    {
      setColor();
      unsetReverse();
    }

    std::string cell (std::size_t(WHEEL_WIDTH), ' ');

    if ( in_range )
    {
      char digits[16]{};
      const int len = std::snprintf (digits, sizeof(digits), "%d", number);
      const int pad = (WHEEL_WIDTH - len) / 2;
      cell.replace (std::size_t(pad), std::size_t(len), digits);
    }

    print() << FPoint{x, y} << FString{cell.c_str()};
  }
}

//----------------------------------------------------------------------
auto FDateWheelDialog::wheelValue (int wheel) const noexcept -> int
{
  if ( wheel == 0 )
    return sel_day;

  if ( wheel == 1 )
    return sel_month;

  return sel_year;
}

//----------------------------------------------------------------------
auto FDateWheelDialog::wheelMax (int wheel) const noexcept -> int
{
  if ( wheel == 0 )
    return daysInMonth(sel_year, sel_month);

  if ( wheel == 1 )
    return 12;

  return MAX_YEAR;
}

//----------------------------------------------------------------------
auto FDateWheelDialog::wheelAt (int x) const noexcept -> int
{
  // Return the wheel whose columns contain x, or -1 outside the wheels
  for ( int wheel = 0; wheel < WHEEL_COUNT; wheel++ )
  {
    const int left = WHEEL_X + wheel * WHEEL_SPACING;

    if ( x >= left && x < left + WHEEL_WIDTH )
      return wheel;
  }

  return -1;
}

//----------------------------------------------------------------------
void FDateWheelDialog::adjustWheel (int delta)
{
  const int low = active_wheel == 2 ? MIN_YEAR : 1;
  const int old_value = wheelValue(active_wheel);
  const int new_value = clampInt ( old_value + delta
                                 , low, wheelMax(active_wheel) );

  if ( new_value == old_value )
    return;

  if ( active_wheel == 0 )
    sel_day = new_value;
  else if ( active_wheel == 1 )
    sel_month = new_value;
  else
    sel_year = new_value;

  // Keep the day inside the selected month
  sel_day = clampInt(sel_day, 1, daysInMonth(sel_year, sel_month));
  selectionChanged();
}

//----------------------------------------------------------------------
void FDateWheelDialog::moveWheel (int delta)
{
  const int new_wheel = clampInt(active_wheel + delta, 0, WHEEL_COUNT - 1);

  if ( new_wheel != active_wheel )
  {
    active_wheel = new_wheel;
    redraw();
  }
}

}  // namespace finalcut

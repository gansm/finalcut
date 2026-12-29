/***********************************************************************
* fdatecalendardialog.cpp - A date chooser with a month calendar      *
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

#include "final/dialog/fdatecalendardialog.h"
#include "final/core/fapplication.h"

namespace finalcut
{

// Definitions of the static constants (see fdatedialogbase.cpp)
constexpr int FDateCalendarDialog::GRID_X;
constexpr int FDateCalendarDialog::CELL_WIDTH;
constexpr int FDateCalendarDialog::DAYS_PER_WEEK;
constexpr int FDateCalendarDialog::WEEK_ROWS;
constexpr int FDateCalendarDialog::ROW_OFFSET;
constexpr int FDateCalendarDialog::YEAR_ROW;
constexpr int FDateCalendarDialog::HEADER_ROW;
constexpr int FDateCalendarDialog::WEEKDAY_ROW;
constexpr int FDateCalendarDialog::FIRST_WEEK_ROW;

namespace
{

constexpr std::array<const char* const, 12> month_names =
{{
  "January", "February", "March",     "April",
  "May",     "June",     "July",      "August",
  "September", "October", "November", "December"
}};

constexpr std::array<int, 12> sakamoto_table =
{{ 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }};

constexpr std::array<const char* const, 7> weekday_names =
{{ "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" }};

}  // namespace


// constructors and destructor
//----------------------------------------------------------------------
FDateCalendarDialog::FDateCalendarDialog (FWidget* parent)
  : FDateDialogBase{parent}
{
  createCalendarWidgets();
}

//----------------------------------------------------------------------
FDateCalendarDialog::FDateCalendarDialog (FString&& title, FWidget* parent)
  : FDateDialogBase{std::move(title), parent}
{
  createCalendarWidgets();
}

//----------------------------------------------------------------------
FDateCalendarDialog::~FDateCalendarDialog() noexcept = default;


// public methods of FDateCalendarDialog
//----------------------------------------------------------------------
auto FDateCalendarDialog::getClassName() const -> FString
{
  return {"FDateCalendarDialog"};
}

//----------------------------------------------------------------------
void FDateCalendarDialog::show()
{
  // The keyboard starts on the year. The window takes the focus while it is
  // shown, and FDialog::show() runs the event loop of a modal dialog, so the
  // year gets the focus from a timer in that loop.
  if ( year_field )
    focus_timer = addTimer(1);

  FDialog::show();
}


// protected methods of FDateCalendarDialog
//----------------------------------------------------------------------
void FDateCalendarDialog::onTimer (FTimerEvent* ev)
{
  if ( focus_timer && ev->getTimerId() == focus_timer )
  {
    delTimer(focus_timer);
    focus_timer = 0;

    if ( year_field )
      year_field->setFocus();
    return;
  }

  FDialog::onTimer(ev);
}

//----------------------------------------------------------------------
void FDateCalendarDialog::draw()
{
  FDialog::draw();
  setColor();
  drawWeekdays();
  drawDays();
}

//----------------------------------------------------------------------
void FDateCalendarDialog::onKeyPress (FKeyEvent* ev)
{
  const auto key = ev->key();

  if ( key == FKey::Left )
    moveDays(-1);
  else if ( key == FKey::Right )
    moveDays(1);
  else if ( key == FKey::Up )
    moveDays(-DAYS_PER_WEEK);
  else if ( key == FKey::Down )
    moveDays(DAYS_PER_WEEK);
  else if ( key == FKey::Page_up )
    moveMonths(-1);
  else if ( key == FKey::Page_down )
    moveMonths(1);
  else
  {
    FDateDialogBase::onKeyPress(ev);
    return;
  }

  ev->accept();
}

//----------------------------------------------------------------------
void FDateCalendarDialog::onMouseDown (FMouseEvent* ev)
{
  const int day = dayAt(ev->getX(), ev->getY());

  if ( day > 0 )
  {
    if ( day != sel_day )
    {
      sel_day = day;
      selectionChanged();
    }

    return;
  }

  FDialog::onMouseDown(ev);
}

//----------------------------------------------------------------------
void FDateCalendarDialog::onMouseDoubleClick (FMouseEvent* ev)
{
  const int day = dayAt(ev->getX(), ev->getY());

  if ( day > 0 )
  {
    sel_day = day;
    done (ResultCode::Accept);
    return;
  }

  FDialog::onMouseDoubleClick(ev);
}

//----------------------------------------------------------------------
void FDateCalendarDialog::refreshParts()
{
  if ( year_field )
    year_field->redraw();
  if ( month_field )
    month_field->redraw();
}


// private methods of FDateCalendarDialog
//----------------------------------------------------------------------
void FDateCalendarDialog::createCalendarWidgets()
{
  if ( year_field )
    return;

  // Calendar layout: the year above the month, both in the same column
  year_field = std::make_unique<YearField>(this, this);
  year_field->setGeometry (FPoint{12, YEAR_ROW}, FSize{12, 1});

  // Tab goes year, month, day grid, OK, Cancel
  month_field = std::make_unique<MonthChooser>(this, this);
  month_field->setGeometry (FPoint{12, HEADER_ROW}, FSize{12, 1});
  day_pad = std::make_unique<DayPad>(this, this);
  day_pad->setGeometry (FPoint{GRID_X, BUTTON_ROW - 1}, FSize{1, 1});

  // A widget created on a shown dialog must be drawn now
  if ( isShown() )
  {
    year_field->show();
    month_field->show();
    day_pad->show();
  }
}

//----------------------------------------------------------------------
void FDateCalendarDialog::YearField::draw()
{
  // the year centred in the field, the spin markers after it; the whole
  // field is in the focus colours while it has the focus
  const std::string name = std::to_string(owner_dialog->sel_year);
  // the name centred in the columns before the arrows, the arrows at the right edge
  const int width = int(getWidth());
  const int area = width - 2;
  const int name_len = int(name.size());
  const int left = std::max(0, (area - name_len) / 2);
  const int right = std::max(0, area - name_len - left);
  FString line{std::size_t(left), L' '};
  line += FString{name.c_str()};
  line += FString{std::size_t(right), L' '};
  line += FString{L"▼▲"};
  const auto& wc_button = getColorTheme()->button;
  setColor ( has_focus ? wc_button.focus_fg : wc_button.fg
           , has_focus ? wc_button.focus_bg : wc_button.bg );
  print() << FPoint{0, 1} << line;
}

//----------------------------------------------------------------------
void FDateCalendarDialog::MonthChooser::draw()
{
  // the month name centred in the field, the spin markers after it; the whole
  // field is in the focus colours while it has the focus
  const std::string name = std::string{month_names[std::size_t(owner_dialog->sel_month - 1)]};
  // the name centred in the columns before the arrows, the arrows at the right edge
  const int width = int(getWidth());
  const int area = width - 2;
  const int name_len = int(name.size());
  const int left = std::max(0, (area - name_len) / 2);
  const int right = std::max(0, area - name_len - left);
  FString line{std::size_t(left), L' '};
  line += FString{name.c_str()};
  line += FString{std::size_t(right), L' '};
  line += FString{L"▼▲"};
  const auto& wc_button = getColorTheme()->button;
  setColor ( has_focus ? wc_button.focus_fg : wc_button.fg
           , has_focus ? wc_button.focus_bg : wc_button.bg );
  print() << FPoint{0, 1} << line;
}

//----------------------------------------------------------------------
void FDateCalendarDialog::drawWeekdays()
{
  for ( std::size_t i = 0; i < weekday_names.size(); i++ )
  {
    const int x = GRID_X + int(i) * CELL_WIDTH;
    print() << FPoint{x, WEEKDAY_ROW + ROW_OFFSET}
            << FString{weekday_names[i]};
  }
}

//----------------------------------------------------------------------
void FDateCalendarDialog::drawDays()
{
  const int offset = firstWeekdayOffset();
  const int days = daysInMonth(sel_year, sel_month);

  for ( int week = 0; week < WEEK_ROWS; week++ )
  {
    for ( int col = 0; col < DAYS_PER_WEEK; col++ )
    {
      const int day = week * DAYS_PER_WEEK + col - offset + 1;

      if ( day < 1 || day > days )
        continue;

      char text[16]{};
      std::snprintf (text, sizeof(text), "%2d", day);
      const int x = GRID_X + col * CELL_WIDTH;
      if ( day == sel_day )
      {
        // the selected day in the colours of the buttons: the focus colours
        // while the grid has the focus, the normal colours otherwise
        const auto& wc_button = getColorTheme()->button;
        setColor ( grid_focused ? wc_button.focus_fg : wc_button.fg
                 , grid_focused ? wc_button.focus_bg : wc_button.bg );
        print() << FPoint{x, FIRST_WEEK_ROW + week + ROW_OFFSET}
                << FString{text};
        setColor();
        continue;
      }
      print() << FPoint{x, FIRST_WEEK_ROW + week + ROW_OFFSET}
              << FString{text};
    }
  }

  unsetReverse();
}

//----------------------------------------------------------------------
auto FDateCalendarDialog::firstWeekdayOffset() const noexcept -> int
{
  // Weekday of the 1st of the selected month, Monday = 0
  const int y = sel_month < 3 ? sel_year - 1 : sel_year;
  const int sunday_based = ( y + y / 4 - y / 100 + y / 400
                           + sakamoto_table[std::size_t(sel_month - 1)]
                           + 1 ) % DAYS_PER_WEEK;
  return (sunday_based + DAYS_PER_WEEK - 1) % DAYS_PER_WEEK;
}

//----------------------------------------------------------------------
auto FDateCalendarDialog::dayAt (int x, int y) const noexcept -> int
{
  const int row = y - FIRST_WEEK_ROW - ROW_OFFSET;

  if ( row < 0 || row >= WEEK_ROWS )
    return 0;

  const int rel_x = x - GRID_X;

  if ( rel_x < 0 )
    return 0;

  const int col = rel_x / CELL_WIDTH;

  // The day number occupies the first two columns of each cell
  if ( col >= DAYS_PER_WEEK || rel_x % CELL_WIDTH >= 2 )
    return 0;

  const int day = row * DAYS_PER_WEEK + col - firstWeekdayOffset() + 1;

  if ( day < 1 || day > daysInMonth(sel_year, sel_month) )
    return 0;

  return day;
}

//----------------------------------------------------------------------
void FDateCalendarDialog::moveDays (int n)
{
  for ( int i = 0; i < std::abs(n); i++ )
  {
    if ( n > 0 )
    {
      if ( sel_day < daysInMonth(sel_year, sel_month) )
      {
        sel_day++;
      }
      else if ( sel_year < MAX_YEAR || sel_month < 12 )
      {
        sel_day = 1;

        if ( sel_month == 12 )
        {
          sel_month = 1;
          sel_year++;
        }
        else
        {
          sel_month++;
        }
      }
      else
      {
        break;  // end of supported range
      }
    }
    else
    {
      if ( sel_day > 1 )
      {
        sel_day--;
      }
      else if ( sel_year > MIN_YEAR || sel_month > 1 )
      {
        if ( sel_month == 1 )
        {
          sel_month = 12;
          sel_year--;
        }
        else
        {
          sel_month--;
        }

        sel_day = daysInMonth(sel_year, sel_month);
      }
      else
      {
        break;  // start of supported range
      }
    }
  }

  selectionChanged();
}

//----------------------------------------------------------------------
void FDateCalendarDialog::moveMonths (int n)
{
  const int total = sel_year * 12 + (sel_month - 1) + n;
  const int year = total / 12;
  const int month = total % 12 + 1;

  if ( year < MIN_YEAR || year > MAX_YEAR )
    return;

  sel_year = year;
  sel_month = month;
  sel_day = std::min(sel_day, daysInMonth(year, month));
  selectionChanged();
}


// private callback methods of FDateDialogBase

//----------------------------------------------------------------------
void FDateCalendarDialog::moveYears (int n)
{
  const int year = std::min(std::max(sel_year + n, MIN_YEAR), MAX_YEAR);

  if ( year == sel_year )
    return;

  sel_year = year;
  sel_day = std::min(sel_day, daysInMonth(sel_year, sel_month));
  selectionChanged();
}

}  // namespace finalcut

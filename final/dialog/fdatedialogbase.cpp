/***********************************************************************
* fdatedialogbase.cpp - The shared code of the date dialogs           *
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
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "final/dialog/fdatedialogbase.h"
#include "final/core/fapplication.h"
#include "final/core/fwidget_functions.h"

namespace finalcut
{

// Definitions of the static constants: needed when a constant is used by
// reference (as in std::min) and the compiler does not optimize it away
// (for example with -O0). Needed until C++17.
constexpr int FDateDialogBase::MIN_YEAR;
constexpr int FDateDialogBase::MAX_YEAR;
constexpr int FDateDialogBase::DIALOG_WIDTH;
constexpr int FDateDialogBase::DIALOG_HEIGHT;
constexpr int FDateDialogBase::BUTTON_ROW;


// constructors and destructor
//----------------------------------------------------------------------
FDateDialogBase::FDateDialogBase (FWidget* parent)
  : FDialog{parent}
{
  setText("Select date");
  init();
}

//----------------------------------------------------------------------
FDateDialogBase::FDateDialogBase (FString&& title, FWidget* parent)
  : FDialog{std::move(title), parent}
{
  init();
}

//----------------------------------------------------------------------
FDateDialogBase::~FDateDialogBase() noexcept = default;


// public methods of FDateDialogBase
//----------------------------------------------------------------------
auto FDateDialogBase::getDate() const -> FString
{
  char buffer[32]{};
  std::snprintf ( buffer, sizeof(buffer), "%04d-%02d-%02d"
                , sel_year, sel_month, sel_day );
  return FString{buffer};
}

//----------------------------------------------------------------------
auto FDateDialogBase::setDate (int year, int month, int day) -> bool
{
  if ( year < MIN_YEAR || year > MAX_YEAR
    || month < 1 || month > 12
    || day < 1 || day > daysInMonth(year, month) )
  {
    return false;
  }

  sel_year = year;
  sel_month = month;
  sel_day = day;
  selectionChanged();
  return true;
}


// protected methods of FDateDialogBase
//----------------------------------------------------------------------
auto FDateDialogBase::clampInt (int value, int low, int high) noexcept -> int
{
  if ( value < low )
    return low;

  if ( value > high )
    return high;

  return value;
}

//----------------------------------------------------------------------
auto FDateDialogBase::daysInMonth (int year, int month) noexcept -> int
{
  constexpr std::array<int, 12> days_per_month =
  {{ 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }};

  if ( month == 2 && isLeapYear(year) )
    return 29;

  return days_per_month[std::size_t(month - 1)];
}


// protected methods of FDateDialogBase

//----------------------------------------------------------------------
void FDateDialogBase::adjustSize()
{
  int max_width = 80;   // fallback to xterm default size
  int max_height = 24;
  const auto& root_widget = getRootWidget();

  if ( root_widget )
  {
    max_width = int(root_widget->getClientWidth());
    max_height = int(root_widget->getClientHeight());
  }

  const int x = 1 + (max_width - int(getWidth())) / 2;
  const int y = 1 + (max_height - int(getHeight())) / 3;
  FWindow::setPos (FPoint{x, y}, false);
  FDialog::adjustSize();
}

//----------------------------------------------------------------------
void FDateDialogBase::onKeyPress (FKeyEvent* ev)
{
  if ( isEnterKey(ev->key()) )
  {
    ev->accept();
    done (ResultCode::Accept);
    return;
  }

  FDialog::onKeyPress(ev);
}

//----------------------------------------------------------------------
void FDateDialogBase::init()
{
  const std::time_t now = std::time(nullptr);
  const std::tm* today = std::localtime(&now);

  if ( today )
  {
    sel_year = today->tm_year + 1900;
    sel_month = today->tm_mon + 1;
    sel_day = today->tm_mday;
  }

  setModal();
  setSize (FSize{DIALOG_WIDTH, DIALOG_HEIGHT}, false);

  // Dialog buttons
  ok_button.setGeometry (FPoint{8, BUTTON_ROW}, FSize{10, 1});
  cancel_button.setGeometry (FPoint{19, BUTTON_ROW}, FSize{10, 1});

  ok_button.unsetShadow();
  cancel_button.unsetShadow();

  ok_button.addCallback
  (
    "clicked",
    this, &FDateDialogBase::cb_processOk
  );

  cancel_button.addCallback
  (
    "clicked",
    this, &FDateDialogBase::cb_processCancel
  );
}

//----------------------------------------------------------------------
void FDateDialogBase::selectionChanged()
{
  refreshParts();
  redraw();
  emitCallback("changed");
}


// private callback methods of FDateDialogBase
//----------------------------------------------------------------------
void FDateDialogBase::cb_processOk()
{
  done (ResultCode::Accept);
}

//----------------------------------------------------------------------
void FDateDialogBase::cb_processCancel()
{
  done (ResultCode::Reject);
}

}  // namespace finalcut

/***********************************************************************
* fdatedialogbase.h - Base class of the date dialogs                  *
*                                                                     *
* This file is part of the FINAL CUT widget toolkit                   *
*                                                                     *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                    *
*                                                                     *
* FINAL CUT is free software; you can redistribute it and/or modify it under the*
* terms of the GNU Lesser General Public License as published by the Free Software*
* Foundation; either version 3 of the License, or (at your option) any later version.*
***********************************************************************/

#ifndef FDATEDIALOGBASE_H
#define FDATEDIALOGBASE_H

#include "final/dialog/fdialog.h"
#include "final/widget/fbutton.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDateDialogBase
//----------------------------------------------------------------------

class FDateDialogBase : public FDialog
{
  public:
    // Accessors
    auto getYear() const noexcept -> int;
    auto getMonth() const noexcept -> int;
    auto getDay() const noexcept -> int;
    auto getDate() const -> FString;  // "YYYY-MM-DD"

    // Mutators
    auto setDate (int, int, int) -> bool;

  public:
    // Destructor
    ~FDateDialogBase() noexcept override;

  protected:
    // Constructors
    explicit FDateDialogBase (FWidget* = nullptr);
    explicit FDateDialogBase (FString&&, FWidget* = nullptr);

    // Methods
    void init();
    void adjustSize() override;
    void onKeyPress (FKeyEvent*) override;
    void selectionChanged();
    virtual void refreshParts() {}  // the parts of the layout that show the date
    static auto clampInt (int, int, int) noexcept -> int;
    static auto daysInMonth (int, int) noexcept -> int;
    static auto isLeapYear (int) noexcept -> bool;

    // Constants
    static constexpr int MIN_YEAR = 1;
    static constexpr int MAX_YEAR = 9999;
    static constexpr int DIALOG_WIDTH = 33;
    static constexpr int DIALOG_HEIGHT = 16;
    static constexpr int BUTTON_ROW = 12;

    // Data members
    FButton ok_button{"&OK", this};
    FButton cancel_button{"&Cancel", this};
    int     sel_year{2000};
    int     sel_month{1};
    int     sel_day{1};

  private:
    // Callback methods
    void cb_processOk();
    void cb_processCancel();
};

// Inline functions
//----------------------------------------------------------------------
inline auto FDateDialogBase::getYear() const noexcept -> int
{ return sel_year; }

//----------------------------------------------------------------------
inline auto FDateDialogBase::getMonth() const noexcept -> int
{ return sel_month; }

//----------------------------------------------------------------------
inline auto FDateDialogBase::getDay() const noexcept -> int
{ return sel_day; }

//----------------------------------------------------------------------
inline auto FDateDialogBase::isLeapYear (int year) noexcept -> bool
{ return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

}  // namespace finalcut

#endif  // FDATEDIALOGBASE_H

/***********************************************************************
* fdatecalendardialog.h - A date chooser with a month calendar (FDateCalendarDialog)*
*                                                                     *
* This file is part of the FINAL CUT widget toolkit                   *
*                                                                     *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                    *
*                                                                     *
* FINAL CUT is free software; you can redistribute it and/or modify it under the*
* terms of the GNU Lesser General Public License as published by the Free Software*
* Foundation; either version 3 of the License, or (at your option) any later version.*
***********************************************************************/

#ifndef FDATECALENDARDIALOG_H
#define FDATECALENDARDIALOG_H

#include <memory>

#include "final/dialog/fdatedialogbase.h"
#include "final/core/fwidget.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDateCalendarDialog
//----------------------------------------------------------------------

class FDateCalendarDialog : public FDateDialogBase
{
  public:
    // Constructors
    explicit FDateCalendarDialog (FWidget* = nullptr);
    explicit FDateCalendarDialog (FString&&, FWidget* = nullptr);

    // Destructor
    ~FDateCalendarDialog() noexcept override;

    // Accessors
    auto getClassName() const -> FString override;

    // Mutators
    void show() override;  // the keyboard starts on the year

  protected:
    void onTimer (FTimerEvent*) override;
    void draw() override;
    void onKeyPress (FKeyEvent*) override;
    void onMouseDown (FMouseEvent*) override;
    void onMouseDoubleClick (FMouseEvent*) override;
    void refreshParts() override;

  private:
    // Constants
    // The grid is 26 columns wide: centred in the 30 columns inside the border
    static constexpr int GRID_X = 4;
    static constexpr int CELL_WIDTH = 4;
    static constexpr int DAYS_PER_WEEK = 7;
    static constexpr int WEEK_ROWS = 6;
    static constexpr int ROW_OFFSET = 2;  // title bar and border rows
    static constexpr int YEAR_ROW = 1;    // the year is above the month
    static constexpr int HEADER_ROW = 2;  // the month with its spin markers
    static constexpr int WEEKDAY_ROW = 4;
    static constexpr int FIRST_WEEK_ROW = 5;

    // Methods
    void createCalendarWidgets();
    void drawWeekdays();
    void drawDays();
    auto firstWeekdayOffset() const noexcept -> int;
    auto dayAt (int, int) const noexcept -> int;
    void moveDays (int);
    void moveMonths (int);
    void moveYears (int);

    // The parts of the calendar are focusable widgets, so Tab goes from one to
    // the next: year, month, day grid, OK, Cancel. Each part has its own keys.
    // The calendar parts are focusable widgets, so Tab goes from one to the
    // next: year, month, day grid, OK, Cancel. Each part has its own keys.
    // Tab and Back_tab are not accepted here, so the focus moves on.

    // The year: Up and Down change the year, Page Up and Page Down ten years
    class YearField final : public FWidget
    {
      public:
        YearField (FDateCalendarDialog* owner, FWidget* parent)
          : FWidget{parent}, owner_dialog{owner}
        {
          setFocusable();
        }

      protected:
        void draw() override;

        void onFocusIn (FFocusEvent* in_ev) override
        {
          has_focus = true;
          redraw();
          FWidget::onFocusIn(in_ev);
        }

        void onFocusOut (FFocusEvent* out_ev) override
        {
          has_focus = false;
          redraw();
          FWidget::onFocusOut(out_ev);
        }

        void onKeyPress (FKeyEvent* ev) override
        {
          const auto key = ev->key();

          if ( key == FKey::Up )
            owner_dialog->moveYears(1);
          else if ( key == FKey::Down )
            owner_dialog->moveYears(-1);
          else if ( key == FKey::Page_up )
            owner_dialog->moveYears(10);
          else if ( key == FKey::Page_down )
            owner_dialog->moveYears(-10);
          else if ( key != FKey::Left && key != FKey::Right )
            return;  // Tab and the rest move the focus

          ev->accept();  // Left and Right do nothing here
        }

        // The arrows at the right end: the down arrow goes back a year,
        // the up arrow forward
        void onMouseDown (FMouseEvent* ev) override
        {
          const int column = ev->getX() - getTermX();

          if ( column == int(getWidth()) - 2 )
            owner_dialog->moveYears(-1);
          else if ( column == int(getWidth()) - 1 )
            owner_dialog->moveYears(1);
        }

      private:
        FDateCalendarDialog* owner_dialog;
        bool         has_focus{false};
    };

    // The month: Up and Down (and Left and Right) change the month, shown as
    // a spin box with the name of the month
    class MonthChooser final : public FWidget
    {
      public:
        MonthChooser (FDateCalendarDialog* owner, FWidget* parent)
          : FWidget{parent}, owner_dialog{owner}
        {
          setFocusable();
        }

      protected:
        void draw() override;

        void onFocusIn (FFocusEvent* in_ev) override
        {
          has_focus = true;
          redraw();
          FWidget::onFocusIn(in_ev);
        }

        void onFocusOut (FFocusEvent* out_ev) override
        {
          has_focus = false;
          redraw();
          FWidget::onFocusOut(out_ev);
        }

        void onKeyPress (FKeyEvent* ev) override
        {
          const auto key = ev->key();

          if ( key == FKey::Up || key == FKey::Right )
            owner_dialog->moveMonths(1);
          else if ( key == FKey::Down || key == FKey::Left )
            owner_dialog->moveMonths(-1);
          else
            return;

          ev->accept();
        }

        // The arrows at the right end: the down arrow goes back a month,
        // the up arrow forward
        void onMouseDown (FMouseEvent* ev) override
        {
          const int column = ev->getX() - getTermX();

          if ( column == int(getWidth()) - 2 )
            owner_dialog->moveMonths(-1);
          else if ( column == int(getWidth()) - 1 )
            owner_dialog->moveMonths(1);
        }

      private:
        FDateCalendarDialog* owner_dialog;
        bool         has_focus{false};
    };

    // The day grid: the arrow keys move the selected day
    class DayPad final : public FWidget
    {
      public:
        DayPad (FDateCalendarDialog* owner, FWidget* parent)
          : FWidget{parent}, owner_dialog{owner}
        {
          setFocusable();
        }

      protected:
        void onFocusIn (FFocusEvent* in_ev) override
        {
          owner_dialog->grid_focused = true;
          owner_dialog->redraw();
          FWidget::onFocusIn(in_ev);
        }

        void onFocusOut (FFocusEvent* out_ev) override
        {
          owner_dialog->grid_focused = false;
          owner_dialog->redraw();
          FWidget::onFocusOut(out_ev);
        }

        void onKeyPress (FKeyEvent* ev) override
        {
          const auto key = ev->key();

          if ( key == FKey::Left )
            owner_dialog->moveDays(-1);
          else if ( key == FKey::Right )
            owner_dialog->moveDays(1);
          else if ( key == FKey::Up )
            owner_dialog->moveDays(-DAYS_PER_WEEK);
          else if ( key == FKey::Down )
            owner_dialog->moveDays(DAYS_PER_WEEK);
          else
            return;

          ev->accept();
        }

      private:
        FDateCalendarDialog* owner_dialog;
    };


    std::unique_ptr<YearField>    year_field{};   // calendar layout only
    std::unique_ptr<MonthChooser> month_field{};
    std::unique_ptr<DayPad>       day_pad{};
    bool                          grid_focused{false};  // the day grid has the focus
    int                           focus_timer{0};  // gives the year the focus after show()
};

}  // namespace finalcut

#endif  // FDATECALENDARDIALOG_H

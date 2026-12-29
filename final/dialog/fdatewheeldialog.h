/***********************************************************************
* fdatewheeldialog.h - A date chooser with day, month and year wheels (FDateWheelDialog)*
*                                                                     *
* This file is part of the FINAL CUT widget toolkit                   *
*                                                                     *
* Copyright 2026 Wim Stockman <wim@thinkerwim.org>                    *
*                                                                     *
* FINAL CUT is free software; you can redistribute it and/or modify it under the*
* terms of the GNU Lesser General Public License as published by the Free Software*
* Foundation; either version 3 of the License, or (at your option) any later version.*
***********************************************************************/

#ifndef FDATEWHEELDIALOG_H
#define FDATEWHEELDIALOG_H

#include <memory>

#include "final/dialog/fdatedialogbase.h"
#include "final/core/fwidget.h"
#include "final/core/fwidgetcolors.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FDateWheelDialog
//----------------------------------------------------------------------

class FDateWheelDialog : public FDateDialogBase
{
  public:
    // Constructors
    explicit FDateWheelDialog (FWidget* = nullptr);
    explicit FDateWheelDialog (FString&&, FWidget* = nullptr);

    // Destructor
    ~FDateWheelDialog() noexcept override;

    // Accessors
    auto getClassName() const -> FString override;

    // Mutators
    void show() override;  // the keyboard starts on the day wheel

  protected:
    void onTimer (FTimerEvent*) override;
    void draw() override;
    void onKeyPress (FKeyEvent*) override;
    void onWheel (FWheelEvent*) override;

  private:
    // Constants
    static constexpr int ROW_OFFSET = 2;  // title bar and border rows
    static constexpr int GRID_X = 4;      // the column of the focus parts
    static constexpr int WHEEL_LABEL_ROW = 1;
    static constexpr int WHEEL_TOP_ROW = 2;
    // Wheel rows: 3 values, box top, selected value, box bottom, 3 values
    static constexpr int WHEEL_ROWS = 9;
    static constexpr int WHEEL_BOX_TOP = 3;
    static constexpr int WHEEL_VALUE_ROW = 4;
    static constexpr int WHEEL_BOX_BOTTOM = 5;
    static constexpr int WHEEL_WIDTH = 8;
    static constexpr int WHEEL_X = 3;
    static constexpr int WHEEL_SPACING = 10;
    static constexpr int WHEEL_COUNT = 3;

    // Methods
    void createWheelWidgets();
    void focusWheel (int);
    void drawWheels();
    void drawWheel (int);
    auto wheelValue (int) const noexcept -> int;
    auto wheelMax (int) const noexcept -> int;
    auto wheelAt (int) const noexcept -> int;
    void adjustWheel (int);
    void moveWheel (int);

    // A wheel (day, month or year): Up and Down change its value, Left and
    // Right go to the neighbour wheel. Tab goes OK, Cancel, day, month, year.
    class WheelPad final : public FWidget
    {
      public:
        WheelPad (FDateWheelDialog* owner, FWidget* parent, int wheel)
          : FWidget{parent}, owner_dialog{owner}, index{wheel}
        {
          setFocusable();
        }

      protected:
        void onFocusIn (FFocusEvent* in_ev) override
        {
          owner_dialog->active_wheel = index;
          owner_dialog->redraw();
          FWidget::onFocusIn(in_ev);
        }

        void onFocusOut (FFocusEvent* out_ev) override
        {
          owner_dialog->redraw();
          FWidget::onFocusOut(out_ev);
        }

        void onKeyPress (FKeyEvent* ev) override
        {
          const auto key = ev->key();

          if ( key == FKey::Up )
            owner_dialog->adjustWheel(1);
          else if ( key == FKey::Down )
            owner_dialog->adjustWheel(-1);
          else if ( key == FKey::Left )
            owner_dialog->focusWheel(index - 1);
          else if ( key == FKey::Right )
            owner_dialog->focusWheel(index + 1);
          else
            return;  // Tab and the rest move the focus

          ev->accept();
        }

      private:
        FDateWheelDialog* owner_dialog;
        int          index;
    };




    std::unique_ptr<WheelPad> wheel_pads[3]{};  // day, month, year
    int                       active_wheel{0};  // 0 = day, 1 = month, 2 = year
    int                       focus_timer{0};   // gives the day the focus after show()
    FColor                    accent_color{getColorTheme()->dialog.emphasis_fg};
};

}  // namespace finalcut

#endif  // FDATEWHEELDIALOG_H

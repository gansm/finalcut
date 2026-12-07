/***********************************************************************
* fscrollbar.cpp - Widget FScrollBar                                   *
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

#include <algorithm>

#include "final/core/fevent.h"
#include "final/core/fwidgetcolors.h"
#include "final/util/fsize.h"
#include "final/widget/fscrollbar.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FScrollBar
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FScrollBar::FScrollBar(FWidget* parent)
  : FWidget{parent}
{
  // The default scroll bar orientation is vertical
  FScrollBar::setGeometry(FPoint{1, 1}, FSize{1, length}, false);
  init();
}

//----------------------------------------------------------------------
FScrollBar::FScrollBar(Orientation o, FWidget* parent)
  : FWidget{parent}
{
  setOrientation (o);
  init();
}

//----------------------------------------------------------------------
FScrollBar::~FScrollBar()  // destructor
{
  delOwnTimers();
}


// public methods of FScrollBar
//----------------------------------------------------------------------
void FScrollBar::setMinimum (int minimum)
{
  min = minimum;
  calculateSliderValues();
}

//----------------------------------------------------------------------
void FScrollBar::setMaximum (int maximum)
{
  max = maximum;
  calculateSliderValues();
}

//----------------------------------------------------------------------
void FScrollBar::setRange (int minimum, int maximum)
{
  min = minimum;
  max = maximum;
  calculateSliderValues();
}

//----------------------------------------------------------------------
void FScrollBar::setValue (int value)
{
  val = std::max(min, std::min(value, max));
  calculateSliderValues();
}

//----------------------------------------------------------------------
void FScrollBar::setSteps (double st)
{
  steps = (st <= 0.0) ? 1.0 : st;

  if ( pagesize == 0 )
    pagesize = int(double(max)/steps);
}

//----------------------------------------------------------------------
void FScrollBar::setPageSize (int document_size, int page_size)
{
  if ( page_size == 0 )
  {
    pagesize = document_size;
    steps = 1.0;
  }
  else
  {
    pagesize = page_size;

    if ( document_size <= 0 || page_size <= 0 )
      steps = 1.0;
    else
      steps = double(double(document_size) / double(page_size));
  }
}

//----------------------------------------------------------------------
void FScrollBar::setOrientation (Orientation o)
{
  length = ( o == Orientation::Vertical ) ? getHeight() : getWidth();

  if ( o == Orientation::Vertical && bar_orientation == Orientation::Horizontal )
  {
    FWidget::setWidth(1);
    FWidget::setHeight(length);
  }
  else if ( o == Orientation::Horizontal && bar_orientation == Orientation::Vertical )
  {
    FWidget::setWidth(length);
    FWidget::setHeight(1);
  }

  calculateSliderValues();
  bar_orientation = o;
}

//----------------------------------------------------------------------
void FScrollBar::setSize (const FSize& size, bool adjust)
{
  // Set the scroll bar size

  FWidget::setSize (size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FScrollBar::setGeometry ( const FPoint& pos, const FSize& size
                             , bool adjust )
{
  // Set the scroll bar geometry

  FWidget::setGeometry (pos, size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FScrollBar::resize()
{
  FWidget::resize();
  setOrientation (bar_orientation);
  setValue (val);
  calculateSliderValues();
}

//----------------------------------------------------------------------
void FScrollBar::calculateSliderValues()
{
  if ( FVTerm::getFOutput()->isNewFont()
    && bar_orientation == Orientation::Horizontal )
    bar_length = ( length > 2 ) ? length - 4 : 1;
  else
    bar_length = ( length > 2 ) ? length - 2 : 1;

  slider_length = std::size_t(double(bar_length) / steps);
  slider_length = std::max(std::size_t(1), std::min(slider_length, bar_length));

  if ( val == min )
  {
    slider_pos = 0;
    return;
  }

  if ( val == max )
  {
    slider_pos = int(bar_length - slider_length);
    return;
  }

  const std::size_t v = ( min < 0 ) ? std::size_t(val - min) : std::size_t(val);

  if ( slider_length >= bar_length )
    slider_pos = 0;
  else
    slider_pos = int( round ( double((bar_length - slider_length) * v)
                            / double(max - min) ) );

  slider_pos = std::min(slider_pos, int(bar_length - slider_length));
}



//----------------------------------------------------------------------
void FScrollBar::drawBar()
{
  if ( ! isShown() )
    return;

  if ( slider_pos == current_slider_pos || length < 3 )
    return;

  if ( bar_orientation == Orientation::Vertical )
    drawVerticalBar();
  else  // horizontal
    drawHorizontalBar();

  current_slider_pos = slider_pos;
}

//----------------------------------------------------------------------
void FScrollBar::onMouseDown (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left
    && ev->getButton() != MouseButton::Middle )
    return;

  handleWidgetFocus();

  if ( min == max )
    return;

  const int mouse_x = ev->getX();
  const int mouse_y = ev->getY();

  if ( ev->getButton() == MouseButton::Middle )
  {
    jumpToClickPos (mouse_x, mouse_y);
    return;
  }

  // Process left mouse button
  scroll_type = getClickedScrollType (mouse_x, mouse_y);
  handleSliderClick (mouse_x, mouse_y);
  handleTrackClick (mouse_x, mouse_y);
}

//----------------------------------------------------------------------
void FScrollBar::onMouseUp (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left
    && ev->getButton() != MouseButton::Middle )
    return;

  slider_click_pos = -1;

  if ( scroll_type != ScrollType::None )
  {
    delOwnTimers();
    scroll_type = ScrollType::None;
  }
}

//----------------------------------------------------------------------
void FScrollBar::onMouseMove (FMouseEvent* ev)
{
  if ( ev->getButton() != MouseButton::Left
    && ev->getButton() != MouseButton::Middle )
    return;

  const int mouse_x = ev->getX();
  const int mouse_y = ev->getY();

  if ( ev->getButton() == MouseButton::Middle )
  {
    jumpToClickPos (mouse_x, mouse_y);
    return;
  }

  // Process left mouse button
  const auto scroll_type_changed = \
      bool( scroll_type != getClickedScrollType(mouse_x, mouse_y) );

  if ( scroll_type == ScrollType::Jump )
    handleJumpScroll(mouse_x, mouse_y);

  if ( isMouseOutsideScrollBar(mouse_x, mouse_y) )
    delOwnTimers();
  else if ( scroll_type != ScrollType::Jump )
    addTimer(repeat_time);

  if ( scroll_type_changed )
    delOwnTimers();
}

//----------------------------------------------------------------------
void FScrollBar::onWheel (FWheelEvent* ev)
{
  const MouseWheel wheel = ev->getWheel();

  if ( scroll_type != ScrollType::None )
  {
    delOwnTimers();
    scroll_type = ScrollType::None;
  }

  if ( wheel == MouseWheel::Up )
    scroll_type = ScrollType::WheelUp;
  else if ( wheel == MouseWheel::Down )
    scroll_type = ScrollType::WheelDown;
  else if ( wheel == MouseWheel::Left )
    scroll_type = ScrollType::WheelLeft;
  else if ( wheel == MouseWheel::Right )
    scroll_type = ScrollType::WheelRight;

  processScroll();
}

//----------------------------------------------------------------------
void FScrollBar::onTimer (FTimerEvent*)
{
  if ( scroll_type == ScrollType::None )
    return;

  if ( ! threshold_reached )
  {
    threshold_reached = true;
    delOwnTimers();
    addTimer(repeat_time);
  }

  if ( shouldStopTimer() )  // Timer stop condition
  {
    stopTimer();
    return;
  }

  processScroll();
}


// private methods of FScrollBar
//----------------------------------------------------------------------
void FScrollBar::init()
{
  unsetFocusable();
  ignorePadding();
  FScrollBar::setGeometry(FPoint{1, 1}, FSize{getWidth(), getHeight()});
}

//----------------------------------------------------------------------
void FScrollBar::draw()
{
  if ( length < 2 )
    return;

  if ( isShown() )
    drawButtons();

  current_slider_pos = -1;
  max_color = FVTerm::getFOutput()->getMaxColor();
  drawBar();
}

//----------------------------------------------------------------------
void FScrollBar::drawVerticalBar()
{
  const auto& wc_scroll_bar = getColorTheme()->scroll_bar;
  setColor (wc_scroll_bar.fg, wc_scroll_bar.bg);

  for (auto z{1}; z <= slider_pos; z++)
  {
    print() << FPoint{1, 1 + z};
    drawVerticalBackgroundLine();
  }

  setColor (wc_scroll_bar.bg, wc_scroll_bar.fg);
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(false);

  for (auto z{1}; z <= int(slider_length); z++)  // Draw slider
  {
    print() << FPoint{1, 1 + slider_pos + z};

    if ( FVTerm::getFOutput()->isNewFont() )
      print (' ');

    print (' ');
  }

  if ( is_monochrome )
    setReverse(true);

  setColor (wc_scroll_bar.fg, wc_scroll_bar.bg);

  for (auto z = slider_pos + int(slider_length) + 1; z <= int(bar_length); z++)
  {
    print() << FPoint{1, 1 + z};
    drawVerticalBackgroundLine();
  }

  if ( is_monochrome )
    setReverse(false);
}

//----------------------------------------------------------------------
inline void FScrollBar::drawVerticalBackgroundLine()
{
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( FVTerm::getFOutput()->isNewFont() )
  {
    if ( is_monochrome || max_color < 16 )
      print (UniChar::MediumShade);  // ▒
    else
      print (UniChar::NF_border_line_left);  // ⎸
  }

  if ( is_monochrome || max_color < 16 )
    print (UniChar::MediumShade);  // ▒
  else if ( FVTerm::getFOutput()->isNewFont() )
    print (UniChar::NF_rev_border_line_right);  //⎹
  else
    print (' ');
}

//----------------------------------------------------------------------
void FScrollBar::drawHorizontalBar()
{
  const auto& wc_scroll_bar = getColorTheme()->scroll_bar;
  setColor (wc_scroll_bar.fg, wc_scroll_bar.bg);

  if ( FVTerm::getFOutput()->isNewFont() )
    print() << FPoint{3, 1};
  else
    print() << FPoint{2, 1};

  for (auto z{0}; z < slider_pos; z++)
    drawHorizontalBackgroundColumn();

  setColor (wc_scroll_bar.bg, wc_scroll_bar.fg);
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(false);

  for (auto z{0}; z < int(slider_length); z++)  // Draw slider
    print (' ');

  if ( is_monochrome )
    setReverse(true);

  setColor (wc_scroll_bar.fg, wc_scroll_bar.bg);
  int z = slider_pos + int(slider_length) + 1;

  for (; z <= int(bar_length); z++)
    drawHorizontalBackgroundColumn();

  if ( is_monochrome )
    setReverse(false);
}

//----------------------------------------------------------------------
inline void FScrollBar::drawHorizontalBackgroundColumn()
{
  if ( FVTerm::getFOutput()->isNewFont() && max_color > 8 )
    print (UniChar::NF_border_line_up_and_down);  // ニ
  else if ( FVTerm::getFOutput()->isMonochrome() || max_color < 16 )
    print (UniChar::MediumShade);  // ▒
  else
    print (' ');
}

//----------------------------------------------------------------------
void FScrollBar::drawButtons()
{
  const auto& wc_scroll_bar = getColorTheme()->scroll_bar;
  setColor (wc_scroll_bar.button_fg, wc_scroll_bar.button_bg);
  print() << FPoint{1, 1};  // Set cursor position for printing

  if ( FVTerm::getFOutput()->isNewFont() )
    drawNewFontButtons();
  else
    drawDefaultButtons();
}

//----------------------------------------------------------------------
inline void FScrollBar::drawNewFontButtons()
{
  if ( bar_orientation == Orientation::Vertical )
  {
    print() << NF_button_arrow_up
            << FPoint{1, int(length)}
            << NF_button_arrow_down;
  }
  else  // horizontal
  {
    print() << NF_button_arrow_left
            << FPoint{int(length) - 1, 1}
            << NF_button_arrow_right;
  }
}

//----------------------------------------------------------------------
inline void FScrollBar::drawDefaultButtons()
{
  const bool is_monochrome = FVTerm::getFOutput()->isMonochrome();

  if ( is_monochrome )
    setReverse(true);

  if ( bar_orientation == Orientation::Vertical )
  {
    print() << UniChar::BlackUpPointingTriangle     // ▲
            << FPoint{1, int(length)}
            << UniChar::BlackDownPointingTriangle;  // ▼
  }
  else  // horizontal
  {
    print() << UniChar::BlackLeftPointingPointer    // ◄
            << FPoint{int(length), 1}
            << UniChar::BlackRightPointingPointer;  // ►
  }

  if ( is_monochrome )
    setReverse(false);
}

//----------------------------------------------------------------------
auto FScrollBar::getClickedScrollType (int x, int y) const -> ScrollType
{
  if ( bar_orientation == Orientation::Vertical )
    return getVerticalClickedScrollType(y);

  return getHorizontalClickedScrollType(x);  // horizontal
}

//----------------------------------------------------------------------
auto FScrollBar::getVerticalClickedScrollType (int y) const -> ScrollType
{
  if ( y == 1 )
    return ScrollType::StepBackward;  // decrement button

  if ( y > 1 && y <= slider_pos + 1 )
    return ScrollType::PageBackward;  // before slider

  const auto slider_end = slider_pos + int(slider_length) + 1;
  const auto scroll_height = int(getHeight());

  if ( y > slider_end && y < scroll_height )
    return ScrollType::PageForward;  // after slider

  if ( y == int(getHeight()) )
    return ScrollType::StepForward;  // increment button

  return ScrollType::None;
}

//----------------------------------------------------------------------
auto FScrollBar::getHorizontalClickedScrollType (int x) const -> ScrollType
{
  return FVTerm::getFOutput()->isNewFont()
       ? getNewFontHorizontalScrollType (x)
       : getHorizontalScrollType (x);
}

//----------------------------------------------------------------------
auto FScrollBar::getNewFontHorizontalScrollType (int x) const -> ScrollType
{
  if ( x == 1 || x == 2 )
    return ScrollType::StepBackward;  // decrement button

  if ( x > 2 && x <= slider_pos + 2 )
    return ScrollType::PageBackward;  // before slider

  if ( x > slider_pos + int(slider_length) + 2 && x < int(getWidth()) - 1 )
    return ScrollType::PageForward;  // after slider

  if ( x == int(getWidth()) - 1 || x == int(getWidth()) )
    return ScrollType::StepForward;  // increment button

  return ScrollType::None;
}

//----------------------------------------------------------------------
auto FScrollBar::getHorizontalScrollType (int x) const -> ScrollType
{
  if ( x == 1 )
    return ScrollType::StepBackward;  // decrement button

  if ( x > 1 && x <= slider_pos + 1 )
    return ScrollType::PageBackward;  // before slider

  const auto slider_end = slider_pos + int(slider_length) + 1;
  const auto scroll_width = int(getWidth());

  if ( x > slider_end && x < scroll_width )
    return ScrollType::PageForward;  // after slider

  if ( x == int(getWidth()) )
    return ScrollType::StepForward;  // increment button

  return ScrollType::None;
}

//----------------------------------------------------------------------
auto FScrollBar::getSliderClickPos (int mouse_x, int mouse_y) const -> int
{
  // Get the clicked position on the slider

  if ( bar_orientation == Orientation::Vertical )
  {
    if ( mouse_y > slider_pos + 1
      && mouse_y <= slider_pos + int(slider_length) + 1 )
      return mouse_y;  // on slider
  }
  else  // horizontal bar orientation
  {
    if ( FVTerm::getFOutput()->isNewFont() )
    {
      if ( mouse_x > slider_pos + 2
        && mouse_x <= slider_pos + int(slider_length) + 2 )
        return mouse_x;  // on slider
    }
    else
    {
      if ( mouse_x > slider_pos + 1
        && mouse_x <= slider_pos + int(slider_length) + 1 )
        return mouse_x;  // on slider
    }
  }

  return -1;
}

//----------------------------------------------------------------------
inline auto FScrollBar::isMouseOutsideScrollBar ( int mouse_x
                                                , int mouse_y ) const -> bool
{
  return mouse_x < 1
      || mouse_x > int(getWidth())
      || mouse_y < 1
      || mouse_y > int(getHeight());
}

//----------------------------------------------------------------------
inline auto FScrollBar::shouldStopTimer() const -> bool
{
  return ( scroll_type == ScrollType::PageBackward
        && slider_pos == slider_click_stop_pos )
      || ( scroll_type == ScrollType::PageForward
        && slider_pos == slider_click_stop_pos );
}

//----------------------------------------------------------------------
void FScrollBar::jumpToClickPos (int x, int y)
{
  int new_val{};

  if ( bar_orientation == Orientation::Vertical )
  {
    if ( y > 1 && std::size_t(y) < getHeight() )
    {
      new_val = int( round ( double(max - min) * (y - 2.0 - (double(slider_length) / 2))
                           / double(bar_length - slider_length) ) );
    }
    else
      return;
  }
  else  // horizontal
  {
    const int nf = FVTerm::getFOutput()->isNewFont() ? 1 : 0;

    if ( x > 1 + nf && std::size_t(x) < getWidth() - std::size_t(nf) )
    {
      new_val = int( round ( double(max - min) * (x - 2.0 - nf - (double(slider_length) / 2))
                           / double(bar_length - slider_length) ) );
    }
    else
      return;
  }

  if ( new_val != val )
  {
    setValue(new_val);
    drawBar();
    scroll_type = ScrollType::Jump;
    processScroll();
  }
}

//----------------------------------------------------------------------
void FScrollBar::jumpToClickPos (int pos)
{
  if ( bar_orientation == Orientation::Vertical )
    jumpToClickPos (0, pos + 2);
  else
  {
    if ( FVTerm::getFOutput()->isNewFont() )
      jumpToClickPos (pos + 3, 0);
    else
      jumpToClickPos (pos + 2, 0);
  }
}

//----------------------------------------------------------------------
inline void FScrollBar::handleJumpScroll (int mouse_x, int mouse_y)
{
  int new_val{};

  if ( bar_orientation == Orientation::Vertical )
  {
    const int dy = mouse_y - slider_click_pos;
    slider_click_pos = mouse_y;
    new_val = int( round ( double((max - min) * (slider_pos + dy))
                         / double(bar_length - slider_length) ) );
  }
  else  // horizontal
  {
    const int dx = mouse_x - slider_click_pos;
    slider_click_pos = mouse_x;
    new_val = int( round ( double((max - min) * (slider_pos + dx))
                         / double(bar_length - slider_length) ) );
  }

  if ( new_val == val )
    return;

  setValue(new_val);
  drawBar();
  processScroll();
}

//----------------------------------------------------------------------
void FScrollBar::stopTimer()
{
  const auto max_slider_pos = int(bar_length - slider_length);

  if ( scroll_type == ScrollType::PageBackward
    && slider_pos == 0 )
  {
    jumpToClickPos(0);  // Scroll to the start
    processScroll();
  }
  else if ( scroll_type == ScrollType::PageForward
         && slider_pos == max_slider_pos )
  {
    jumpToClickPos (max_slider_pos);  // Scroll to the end
    processScroll();
  }

  delOwnTimers();
}

//----------------------------------------------------------------------
void FScrollBar::avoidScrollOvershoot()
{
  // Avoid overshoot
  if ( ( scroll_type == ScrollType::PageBackward
      && slider_pos < slider_click_stop_pos )
    || ( scroll_type == ScrollType::PageForward
      && slider_pos > slider_click_stop_pos ) )
  {
    jumpToClickPos (slider_click_stop_pos);
    delOwnTimers();
  }
}

//----------------------------------------------------------------------
void FScrollBar::processScroll()
{
  FVTerm::startDrawing();  // Avoid printing an overshoot on the emit callback
  emitCallback("change-value");
  avoidScrollOvershoot();
  FVTerm::finishDrawing();
}

//----------------------------------------------------------------------
void FScrollBar::changeOnResize()
{
  const FSize& size = getSize();
  const std::size_t w = size.getWidth();
  const std::size_t h = size.getHeight();
  length = ( bar_orientation == Orientation::Vertical ) ? h : w;

  if ( bar_orientation == Orientation::Vertical )
  {
    FWidget::setWidth(FVTerm::getFOutput()->isNewFont() ? 2 : 1);
    FWidget::setHeight(length);
  }
  else  // horizontal
  {
    FWidget::setWidth(length);
    FWidget::setHeight(1);
  }

  calculateSliderValues();
}

//----------------------------------------------------------------------
inline void FScrollBar::handleWidgetFocus() const
{
  const auto& parent_widget = getParentWidget();

  if ( parent_widget && ! parent_widget->isInstanceOf("FScrollView") )
    setWidgetFocus(parent_widget);
}

//----------------------------------------------------------------------
inline void FScrollBar::handleSliderClick (int mouse_x, int mouse_y)
{
  if ( scroll_type != ScrollType::None )
    return;

  slider_click_pos = getSliderClickPos (mouse_x, mouse_y);

  if ( slider_click_pos > 0 )
    scroll_type = ScrollType::Jump;
}

//----------------------------------------------------------------------
inline void FScrollBar::handleTrackClick (int mouse_x, int mouse_y)
{
  if ( scroll_type == ScrollType::PageBackward
    || scroll_type == ScrollType::PageForward )
  {
    if ( bar_orientation == Orientation::Vertical )
      slider_click_stop_pos = mouse_y - 2;
    else
    {
      if ( FVTerm::getFOutput()->isNewFont() )
        slider_click_stop_pos = mouse_x - 3;
      else
        slider_click_stop_pos = mouse_x - 2;
    }
  }
  else
    slider_click_stop_pos = -1;

  if ( scroll_type >= ScrollType::StepBackward
    && scroll_type <= ScrollType::PageForward )
  {
    processScroll();
    threshold_reached = false;
    addTimer(threshold_time);
  }
}

}  // namespace finalcut

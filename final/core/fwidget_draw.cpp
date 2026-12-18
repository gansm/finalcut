/***********************************************************************
* fwidget_draw.cpp - FWidget drawing                                   *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2026 Markus Gans                                           *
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

#include "final/core/fapplication.h"
#include "final/core/fwidgetcolors.h"
#include "final/core/fwidget.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

// public methods of FWidget
//----------------------------------------------------------------------
auto FWidget::childWidgetAt (const FPoint& pos) & -> FWidget*
{
  if ( ! hasChildren() )
    return nullptr;

  for (auto* child : getChildren())
  {
    if ( ! child->isWidget() )
      continue;

    auto widget = static_cast<FWidget*>(child);

    if ( widget->isEnabled()
      && widget->isShown()
      && ! widget->isWindowWidget()
      && widget->getTermGeometry().contains(pos) )
    {
      auto sub_child = widget->childWidgetAt(pos);
      return ( sub_child != nullptr ) ? sub_child : widget;
    }
  }

  return nullptr;
}

//----------------------------------------------------------------------
auto FWidget::numOfFocusableChildren() & -> int
{
  if ( ! hasChildren() )
    return 0;

  int num{0};

  for (const auto* child : getChildren())
  {
    if ( child->isWidget() )
    {
      const auto& widget = static_cast<const FWidget*>(child);

      if ( widget->isEnabled()
        && widget->isShown()
        && widget->acceptFocus()
        && ! widget->isWindowWidget() )
        num++;
    }
  }

  return num;
}


//----------------------------------------------------------------------
void FWidget::redraw (RedrawMode redraw_mode)
{
  if ( ! isShown() )
    return;

  if ( redraw_mode == RedrawMode::Synchronous )
  {
    recursiveDraw();
    flags.visibility.needs_redraw = false;
    return;
  }

  if ( needsRedraw() )
    return;

  flags.visibility.needs_redraw = true;
  auto app_object = FApplication::getApplicationObject();

  if ( app_object )
    app_object->queueDraw(this);
}

//----------------------------------------------------------------------
void FWidget::resize()
{
  adjustSize();

  // Resize the four merging border masks
  merging_border_mask.setSize (getWidth(), getHeight());
}

//----------------------------------------------------------------------
void FWidget::show()
{
  // Make the widget visible and draw it

  if ( ! isViewable() )
    return;

  initDesktopOnShown();  // Initialize desktop on first call
  startShow();
  initWidgetLayout();    // Makes initial layout settings
  adjustSize();          // Alignment before drawing
  draw();                // Draw the widget
  flags.visibility.hidden = false;
  flags.visibility.shown = true;
  showChildWidgets();
  finalizeShow();

  FShowEvent show_ev (Event::Show);
  FApplication::sendEvent(this, &show_ev);
}

//----------------------------------------------------------------------
void FWidget::hide()
{
  // Hide the widget

  flags.visibility.hidden = true;

  if ( ! isVisible() )
    return;

  flags.visibility.shown = false;

  if ( flags.visibility.visible_cursor && FWidget::getFocusWidget() == this )
  {
    getPrintRegion()->input_cursor_visible = false;
  }

  if ( ! isDialogWidget()
    && FWidget::getFocusWidget() == this
    && ! focusPrevChild() )
  {
    if ( FWidget::getFocusWidget() )
      FWidget::getFocusWidget()->unsetFocus();

    FWidget::setFocusWidget(getParentWidget());
  }

  FHideEvent hide_ev (Event::Hide);
  FApplication::sendEvent(this, &hide_ev);
}

//----------------------------------------------------------------------
void FWidget::move (const FPoint& pos)
{
  wsize.move(pos);
  adjust_wsize.move(pos);
}

//----------------------------------------------------------------------
void FWidget::drawBorder()
{
  finalcut::drawBorder (this, FRect(FPoint{1, 1}, getSize()));
}


// protected methods of FWidget
//----------------------------------------------------------------------
auto FWidget::getPrintRegion() -> FVTerm::FTermRegion*
{
  // returns the print region of this object

  if ( getCurrentPrintRegion() )
    return getCurrentPrintRegion();

  FWidget* obj{};
  FWidget* p_obj = this;

  do
  {
    obj = p_obj;
    p_obj = static_cast<FWidget*>(obj->getParent());
  }
  while ( ! obj->getVWin() && ! obj->getChildPrintRegion() && p_obj );

  if ( obj->getVWin() )
  {
    setPrintRegion (obj->getVWin());
    return getCurrentPrintRegion();
  }

  if ( obj->getChildPrintRegion() )
  {
    setPrintRegion (obj->getChildPrintRegion());
    return getCurrentPrintRegion();
  }

  return getVirtualDesktop();
}

//----------------------------------------------------------------------
auto FWidget::isChildPrintRegion() const -> bool
{
  const auto& p_obj = static_cast<FWidget*>(getParent());
  return ( p_obj
        && p_obj->getChildPrintRegion()
        && p_obj->getChildPrintRegion() == getCurrentPrintRegion() );
}

//----------------------------------------------------------------------
void FWidget::hideRegion (const FSize& size)
{
  if ( size.isEmpty() )
    return;

  const auto& parent_widget = getParentWidget();

  if ( parent_widget )
  {
    FColor fg = parent_widget->getForegroundColor();
    FColor bg = parent_widget->getBackgroundColor();
    setColor (fg, bg);
  }
  else
  {
    auto color_theme_dialog = getColorTheme()->dialog;
    FColor fg = color_theme_dialog.fg;
    FColor bg = color_theme_dialog.bg;
    setColor (fg, bg);
  }

  if ( size.getWidth() == 0 )
    return;

  for (auto y{0}; y < int(size.getHeight()); y++)
  {
    print() << FPoint{1, 1 + y} << FString{size.getWidth(), L' '};
  }

  flush();
}


// private methods of FWidget
//----------------------------------------------------------------------
void FWidget::initWidgetLayout()
{
  initLayout();

  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    if ( child->isWidget() )
    {
      auto widget = static_cast<FWidget*>(child);
      widget->initWidgetLayout();
    }
  }

  flags.visibility.initialize_layout = true;
}

//----------------------------------------------------------------------
inline void FWidget::initDesktopOnShown() const
{
  // Initialize desktop on first call

  auto& root_widget = getGlobalWidget();

  if ( init_desktop || ! root_widget )
    return;

  root_widget->initDesktop();
}

//----------------------------------------------------------------------
inline void FWidget::drawDesktop()
{
  auto color_theme_term = getColorTheme()->term;
  setColor (color_theme_term.fg, color_theme_term.bg);
  clearRegion (getVirtualDesktop());
}

//----------------------------------------------------------------------
inline void FWidget::startShow()
{
  if ( first_shown_widget )
    return;

  FVTerm::startDrawing();
  first_shown_widget = this;
}

//----------------------------------------------------------------------
inline void FWidget::finalizeShow() const
{
  if ( ! first_shown_widget || first_shown_widget != this )
    return ;

  FVTerm::finishDrawing();
  forceTerminalUpdate();
  first_shown_widget = nullptr;
}

//----------------------------------------------------------------------
inline void FWidget::showChildWidgets()
{
  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    auto child_widget = static_cast<FWidget*>(child);

    if ( child->isWidget() && ! child_widget->flags.visibility.hidden )
      child_widget->show();
  }
}

//----------------------------------------------------------------------
void FWidget::draw()
{
  // This method must be reimplemented in a subclass
  // for drawing the widget

  if ( isRootWidget() )
    drawDesktop();
}

//----------------------------------------------------------------------
void FWidget::recursiveDraw()
{
  // Redraw the widgets recursively unless they are hidden.

  draw();
  flags.visibility.needs_redraw = false;  // Reset flag
  drawChildren();
}

//----------------------------------------------------------------------
inline void FWidget::drawChildren()
{
  // Draw child elements

  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    if ( ! child->isWidget() )
      continue;

    auto child_widget = static_cast<FWidget*>(child);
    child_widget->recursiveDraw();
  }
}

//----------------------------------------------------------------------
auto FWidget::getPrintPos() -> FPoint
{
  const auto& cur = getPrintCursor();
  return { cur.getX() - woffset.getX1() - getX() + 1
         , cur.getY() - woffset.getY1() - getY() + 1 };
}


//----------------------------------------------------------------------
auto FWidget::setCursorPos (const FPoint& pos) -> bool
{
  // sets the input cursor position

  widget_cursor_position.setPoint(pos);

  if ( ! flags.focus.focus
    || flags.visibility.hidden
    || isWindowWidget()
    || ! FWindow::getWindowWidget(this) )
    return false;

  const auto& region = getPrintRegion();

  if ( ! region->hasOwner() )
    return false;

  const auto& region_owner = region->getOwner<FVTerm*>();
  const auto& region_widget = static_cast<FWidget*>(region_owner);
  int woffsetX = getTermX() - region_widget->getTermX();
  int woffsetY = getTermY() - region_widget->getTermY();

  if ( isChildPrintRegion() )
  {
    woffsetX += (1 - region_widget->getLeftPadding());
    woffsetY += (1 - region_widget->getTopPadding());
  }

  bool visible = ! isCursorHideable() || flags.visibility.visible_cursor;
  setRegionCursor ( { woffsetX + pos.getX()
                    , woffsetY + pos.getY() }
                  , visible
                  , region );
  return true;
}

//----------------------------------------------------------------------
void FWidget::unsetCursorPos()
{
  setCursorPos ({-1, -1});
}

//----------------------------------------------------------------------
void FWidget::setPrintPos (const FPoint& pos)
{
  const FPoint p{ woffset.getX1() + getX() + pos.getX() - 1,
                  woffset.getY1() + getY() + pos.getY() - 1 };
  setCursor(p);
}

//----------------------------------------------------------------------
void FWidget::print (const FPoint& pos)
{
  setPrintPos (pos);
}

//----------------------------------------------------------------------
auto FWidget::mergingBorder_ref (Side side) -> std::vector<bool>&
{
  auto& mask = merging_border_mask;

  switch ( side )
  {
    case Side::Top:
      return mask.top;

    case Side::Right:
      return mask.right;

    case Side::Bottom:
      return mask.bottom;

    case Side::Left:
      return mask.left;

    default:
      throw std::invalid_argument{"Invalid side"};
  }
}

//----------------------------------------------------------------------
void FWidget::setMergingBorder (Side side, bool bit)
{
  auto& mask = merging_border_mask;

  switch ( side )
  {
    case Side::Top:
      std::fill(mask.top.begin(), mask.top.end(), bit);
      break;

    case Side::Right:
      std::fill(mask.right.begin(), mask.right.end(), bit);
      break;

    case Side::Bottom:
      std::fill(mask.bottom.begin(), mask.bottom.end(), bit);
      break;

    case Side::Left:
      std::fill(mask.left.begin(), mask.left.end(), bit);
      break;

    default:
      throw std::invalid_argument{"Invalid side"};
  }
}

//----------------------------------------------------------------------
void FWidget::unsetMergingBorder (Side side)
{
  setMergingBorder(side, false);
}

//----------------------------------------------------------------------
void FWidget::setMergingBorder (Side side, int pos, bool bit)
{
  if ( pos < 1 )
    return;

  const auto index = uLong(pos - 1);
  auto& mask = merging_border_mask;

  auto& side_line = [&mask, side] () -> std::vector<bool>&
  {
    switch ( side )
    {
      case Side::Top:
        return mask.top;

      case Side::Right:
        return mask.right;

      case Side::Bottom:
        return mask.bottom;

      case Side::Left:
        return mask.left;

      default:
        throw std::invalid_argument{"Invalid side"};
    }
  }();

  if ( index < side_line.size() )
    side_line[index] = bit;
}

//----------------------------------------------------------------------
void FWidget::unsetMergingBorder (Side side, int pos)
{
  setMergingBorder(side, pos, false);
}

}  // namespace finalcut

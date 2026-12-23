/***********************************************************************
* fwidget_layout.cpp - Geometry, position, padding, and resizing       *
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

#include "final/core/fwidgetcolors.h"
#include "final/core/fwidget.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FWidget
//----------------------------------------------------------------------

// public methods of FWidget
//----------------------------------------------------------------------
void FWidget::setX (int x, bool adjust)
{
  if ( getX() == x && wsize.getX() == x )
    return;

  if ( ! isWindowWidget() )
    x = std::max(x, 1);

  wsize.setX(x);
  adjust_wsize.setX(x);

  if ( adjust )
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setY (int y, bool adjust)
{
  if ( getY() == y && wsize.getY() == y )
    return;

  if ( ! isWindowWidget() )
    y = std::max(y, 1);

  wsize.setY(y);
  adjust_wsize.setY(y);

  if ( adjust )
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setPos (const FPoint& p, bool adjust)
{
  FPoint pos{p};

  if ( getX() == pos.getX() && wsize.getX() == pos.getX()
    && getY() == pos.getY() && wsize.getY() == pos.getY() )
  {
    return;
  }

  if ( ! isWindowWidget() )  // A widgets must be inside the client region
  {
    pos.setX(std::max(pos.getX(), 1));
    pos.setY(std::max(pos.getY(), 1));
  }

  wsize.setPos(pos);
  adjust_wsize.setPos(pos);

  if ( adjust )
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setWidth (std::size_t width, bool adjust)
{
  width = std::max ( std::min (width, size_hints.max_width)
                   , size_hints.min_width );

  if ( getWidth() == width && wsize.getWidth() == width  )
    return;

  // A width can never be narrower than 1 character
  width = std::max(width, std::size_t(1));
  // Set the width
  wsize.setWidth(width);
  adjust_wsize.setWidth(width);

  if ( adjust )
    adjustSize();

  merging_border_mask.setWidth (getWidth());
}

//----------------------------------------------------------------------
void FWidget::setHeight (std::size_t height, bool adjust)
{
  height = std::max ( std::min (height, size_hints.max_height)
                    , size_hints.min_height );

  if ( getHeight() == height && wsize.getHeight() == height )
    return;

  // A height can never be narrower than 1 character
  height = std::max(height, std::size_t(1));
  // Set the height
  wsize.setHeight(height);
  adjust_wsize.setHeight(height);

  if ( adjust )
    adjustSize();

  merging_border_mask.setHeight (getHeight());
}

//----------------------------------------------------------------------
void FWidget::setSize (const FSize& size, bool adjust)
{
  std::size_t width = std::max ( std::min (size.getWidth(), size_hints.max_width)
                               , size_hints.min_width );
  std::size_t height = std::max ( std::min (size.getHeight(), size_hints.max_height)
                                , size_hints.min_height );

  if ( getWidth() == width && wsize.getWidth() == width
    && getHeight() == height && wsize.getHeight() == height )
    return;

  // A width or a height can never be narrower than 1 character
  wsize.setSize ( std::max(width, std::size_t(1))
                , std::max(height, std::size_t(1)) );
  adjust_wsize = wsize;
  merging_border_mask.setSize (getWidth(), getHeight());

  if ( adjust )
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setTopPadding (int top, bool adjust)
{
  if ( padding.top == top )
    return;

  padding.top = top;

  if ( ! adjust )
    return;

  if ( isRootWidget() )
  {
    auto& r = getGlobalWidget();
    r->wclient_offset.setY1 (r->padding.top);
    adjustSizeGlobal();
  }
  else
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setLeftPadding (int left, bool adjust)
{
  if ( padding.left == left )
    return;

  padding.left = left;

  if ( ! adjust )
    return;

  if ( isRootWidget() )
  {
    auto& r = getGlobalWidget();
    r->wclient_offset.setX1 (r->padding.left);
    adjustSizeGlobal();
  }
  else
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setBottomPadding (int bottom, bool adjust)
{
  if ( padding.bottom == bottom )
    return;

  padding.bottom = bottom;

  if ( ! adjust )
    return;

  if ( isRootWidget() )
  {
    auto& r = getGlobalWidget();
    auto root_height = int(r->getHeight());
    auto root_pb = r->padding.bottom;

    if ( root_height > 1 + root_pb )
      r->wclient_offset.setY2 (root_height - 1 - root_pb);

    adjustSizeGlobal();
  }
  else
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setRightPadding (int right, bool adjust)
{
  if ( padding.right == right )
    return;

  padding.right = right;

  if ( ! adjust )
    return;

  if ( isRootWidget() )
  {
    auto& r = getGlobalWidget();
    auto root_width = int(r->getWidth());
    auto root_pr = r->padding.right;

    if ( root_width > 1 + root_pr )
      r->wclient_offset.setX2  (root_width - 1 - root_pr);

    adjustSizeGlobal();
  }
  else
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setTerminalSize (const FSize& size) const
{
  // Set terminal size to width x height

  if ( ! FVTerm::getFOutput()->allowsTerminalSizeManipulation() )
    return;

  auto& r = getGlobalWidget();
  r->wsize.setRect(FPoint{1, 1}, size);
  r->adjust_wsize = getGlobalWidget()->wsize;
  FVTerm::getFOutput()->setTerminalSize(size);
  detectTerminalSize();
}

//----------------------------------------------------------------------
void FWidget::setGeometry (const FRect& box, bool adjust)
{
  setGeometry (box.getPos(), box.getSize(), adjust);
}

//----------------------------------------------------------------------
void FWidget::setGeometry (const FPoint& p, const FSize& s, bool adjust)
{
  // Sets the geometry of the widget relative to its parent

  const int x = p.getX();
  const int y = p.getY();
  std::size_t w = std::max ( std::min (s.getWidth(), size_hints.max_width)
                           , size_hints.min_width );
  std::size_t h = std::max ( std::min (s.getHeight(), size_hints.max_height)
                           , size_hints.min_height );

  if ( getPos() == p && getWidth() == w && getHeight() == h )
    return;

  if ( isWindowWidget() )  // A window widget can be outside
  {
    wsize.setX(x);
    wsize.setY(y);
  }
  else  // A normal widget must be inside the client region
  {
    wsize.setX(std::max(x, 1));
    wsize.setY(std::max(y, 1));
  }

  // A width or a height can never be narrower than 1 character
  wsize.setSize ( std::max(w, std::size_t(1u))
                , std::max(h, std::size_t(1u)) );
  adjust_wsize = wsize;
  const int term_x = getTermX();
  const int term_y = getTermY();

  wclient_offset.setCoordinates ( term_x - 1 + padding.left
                                , term_y - 1 + padding.top
                                , term_x - 2 + int(getWidth()) - padding.right
                                , term_y - 2 + int(getHeight()) - padding.bottom );

  merging_border_mask.setSize (getWidth(), getHeight());

  if ( adjust )
    adjustSize();
}

//----------------------------------------------------------------------
void FWidget::setShadowSize (const FSize& size)
{
  // width = right shadow  /  height = bottom shadow
  wshadow.setSize (size);
}

//----------------------------------------------------------------------
void FWidget::setMinimumWidth (std::size_t min_width)
{
  size_hints.setMinimum (FSize(min_width, size_hints.min_height));
}

//----------------------------------------------------------------------
void FWidget::setMinimumHeight (std::size_t min_height)
{
  size_hints.setMinimum (FSize(size_hints.min_width, min_height));
}

//----------------------------------------------------------------------
void FWidget::setMinimumSize (const FSize& size)
{
  // Sets the lower size limit to which the widget can be resized
  size_hints.setMinimum (size);
}

//----------------------------------------------------------------------
void FWidget::setMaximumWidth (std::size_t max_width)
{
  size_hints.setMaximum (FSize(max_width, size_hints.max_height));
}

//----------------------------------------------------------------------
void FWidget::setMaximumHeight (std::size_t max_height)
{
  size_hints.setMaximum (FSize(size_hints.max_width, max_height));
}

//----------------------------------------------------------------------
void FWidget::setMaximumSize (const FSize& size)
{
  // Sets the upper size limit to which the widget can be resized
  size_hints.setMaximum (size);
}

//----------------------------------------------------------------------
void FWidget::setFixedSize (const FSize& size)
{
  // Sets the minimum and maximum size limit to fixed sizes to prevent
  // the widget resizing
  size_hints.setMinimum (size);
  size_hints.setMaximum (size);
}

// protected methods of FWidget
//----------------------------------------------------------------------
void FWidget::setParentOffset()
{
  const auto& p = getParentWidget();

  if ( p )
    woffset = p->wclient_offset;
}

//----------------------------------------------------------------------
void FWidget::setTermOffset()
{
  const auto& r = getRootWidget();
  const auto w = int(r->getWidth());
  const auto h = int(r->getHeight());
  woffset.setCoordinates (0, 0, w - 1, h - 1);
}

//----------------------------------------------------------------------
void FWidget::setTermOffsetWithPadding()
{
  const auto& r = getRootWidget();
  woffset.setCoordinates
  (
    r->getLeftPadding(),
    r->getTopPadding(),
    int(r->getWidth()) - 1 - r->getRightPadding(),
    int(r->getHeight()) - 1 - r->getBottomPadding()
  );
}

//----------------------------------------------------------------------
void FWidget::setDesktopWidgetSize (std::size_t width, std::size_t height)
{
  wsize.setRect(1, 1, width, height);
  adjust_wsize = wsize;
  woffset.setRect(0, 0, width, height);
  auto r = getGlobalWidget();
  wclient_offset.setRect(r->padding.left, r->padding.top, width, height);
}

//----------------------------------------------------------------------
void FWidget::initTerminal()
{
  if ( hasParent() || init_terminal )
    return;

  // Initialize the physical and virtual terminal
  FVTerm::initTerminal();

  // Initialize default widget colors (after terminal detection)
  initColorTheme();

  // Set default foreground and background color of the desktop/terminal
  auto color_theme_term = getColorTheme()->term;
  auto& r = getGlobalWidget();
  r->foreground_color = color_theme_term.fg;
  r->background_color = color_theme_term.bg;
  resetColors();

  // The terminal is now initialized
  init_terminal = true;
}

//----------------------------------------------------------------------
void FWidget::initDesktop()
{
  if ( hasParent() || init_desktop )
    return;

  if ( ! init_terminal )
    initTerminal();

  // Sets the initial screen settings
  FVTerm::getFOutput()->initScreenSettings();

  // Initializing vdesktop
  const auto& r = getRootWidget();
  setColor(r->getForegroundColor(), r->getBackgroundColor());
  clearRegion (getVirtualDesktop());
  flags.visibility.hidden = false;
  flags.visibility.shown = true;

  // Destop is now initialized
  init_desktop = true;
}

//----------------------------------------------------------------------
void FWidget::initLayout()
{
  // This method must be reimplemented in a subclass to automatically
  // set the widget layouts, before the initial drawing on the terminal
}

//----------------------------------------------------------------------
void FWidget::adjustSize()
{
  // Adjust widget size and position
  adjustWidget();
  adjustSizeWithinRegion(adjust_wsize);

  // Move and shrink in case of lack of space
  if ( ! hasChildPrintRegion() )
    insufficientSpaceAdjust();

  // Set the size of the client region
  setClientOffset();

  // Recursively adjusts child widget sizes
  adjustChildWidgetSizes();
}

//----------------------------------------------------------------------
void FWidget::adjustSizeGlobal()
{
  if ( ! isRootWidget() )
  {
    getRootWidget()->adjustSizeGlobal();
    return;
  }

  adjustSize();  // Root widget / FApplication object
  const auto* vterm_win_list = getWindowList();

  if ( vterm_win_list && ! vterm_win_list->empty() )
  {
    for (auto&& vterm_obj : *vterm_win_list)
      static_cast<FWidget*>(vterm_obj)->adjustSize();
  }
}

// private methods of FWidget
//----------------------------------------------------------------------
inline void FWidget::moveLeftIfNotEnoughSpace()
{
  int diff = getTermX() + int(getWidth()) - padding.right - (woffset.getX2() + 2);

  if ( diff <= 0 )
    return;

  adjust_wsize.x1_ref() = std::max(adjust_wsize.getX1() - diff, 1);
  adjust_wsize.x2_ref() -= diff;
}

//----------------------------------------------------------------------
inline void FWidget::moveUpIfNotEnoughSpace()
{
  int diff = getTermY() + int(getHeight()) - padding.bottom - (woffset.getY2() + 2);

  if ( diff <= 0 )
    return;

  adjust_wsize.y1_ref() = std::max(adjust_wsize.getY1() - diff, 1);
  adjust_wsize.y2_ref() -= diff;
}

//----------------------------------------------------------------------
inline void FWidget::reduceWidthIfNotEnoughSpace()
{
  int diff = woffset.getX1() + int(getWidth()) - 1 - woffset.getX2();
  adjust_wsize.x2_ref() = std::min ( adjust_wsize.getX2() - diff
                                   , adjust_wsize.getX2() );

  // Handle the minimum hint value
  adjust_wsize.x2_ref() = adjust_wsize.getX1()
                        + int(std::max(getWidth(), size_hints.min_width)) - 1;

  // The minimum with is 1
  adjust_wsize.x2_ref() = adjust_wsize.getX1() + std::max(int(getWidth()), 1) - 1;
}

//----------------------------------------------------------------------
inline void FWidget::reduceHeightIfNotEnoughSpace()
{
  int diff = woffset.getY1() + int(getHeight()) - 1 - woffset.getY2();
  adjust_wsize.y2_ref() = std::min ( adjust_wsize.getY2() - diff
                                   , adjust_wsize.getY2() );

  // Handle the minimum hint value
  adjust_wsize.y2_ref() = adjust_wsize.getY1()
                        + int(std::max(getHeight(), size_hints.min_height)) - 1;

  // The minimum with is 1
  adjust_wsize.y2_ref() = adjust_wsize.getY1() + std::max(int(getHeight()), 1) - 1;
}

//----------------------------------------------------------------------
inline void FWidget::insufficientSpaceAdjust()
{
  // Move and shrink widget if there is not enough space available

  if ( isWindowWidget() )
    return;

  moveLeftIfNotEnoughSpace();      // move left if not enough space
  moveUpIfNotEnoughSpace();        // move up if not enough space
  reduceWidthIfNotEnoughSpace();   // reduce the width if not enough space
  reduceHeightIfNotEnoughSpace();  // reduce the height if not enough space
}

//----------------------------------------------------------------------
inline void FWidget::adjustWidget()
{
  if ( isRootWidget() )
    return;

  const auto& p = getParentWidget();

  if ( isWindowWidget() )
    setWindowOffset();
  else
    setWidgetOffset(p);

  adjust_wsize = wsize;
}

//----------------------------------------------------------------------
inline void FWidget::adjustSizeWithinRegion (FRect& box) const
{
  const FRect uninitialized(FPoint{0, 0}, FPoint{-1, -1});

  if ( ! init_desktop
    || ! init_terminal
    || isWindowWidget()
    || box == uninitialized )
    return;

  const auto w = box.getWidth();
  const auto h = box.getHeight();

  // A width or a height can never be narrower than 1 character
  // and wider than the client width or height of its parent
  box.setSize( std::max(std::min(w, woffset.getWidth()), std::size_t(1u)),
               std::max(std::min(h, woffset.getHeight()), std::size_t(1u)) );
}

//----------------------------------------------------------------------
inline void FWidget::adjustChildWidgetSizes()
{
  // This method is called only by adjustSize() and recursively adjusts
  // the sizes of child widgets if they are not window widgets

  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    auto widget = static_cast<FWidget*>(child);

    if ( child->isWidget() && ! widget->isWindowWidget() )
      widget->adjustSize();
  }
}

//----------------------------------------------------------------------
inline void FWidget::setWindowOffset()
{
  if ( flags.feature.ignore_padding && ! isDialogWidget() )
    setTermOffset();
  else
    woffset = getGlobalWidget()->wclient_offset;
}

//----------------------------------------------------------------------
inline void FWidget::setWidgetOffset (const FWidget* parent)
{
  // Set the widget offset

  if ( ! parent )
    return;

  if ( flags.feature.ignore_padding )
  {
    woffset.setCoordinates
    (
      parent->getTermX() - 1,
      parent->getTermY() - 1,
      parent->getTermX() + int(parent->getWidth()) - 2,
      parent->getTermY() + int(parent->getHeight()) - 2
    );
  }
  else
    woffset = parent->wclient_offset;
}

//----------------------------------------------------------------------
inline void FWidget::setClientOffset()
{
  // Set the offset of the widget client region

  wclient_offset.setCoordinates
  (
    getTermX() - 1 + padding.left,
    getTermY() - 1 + padding.top,
    getTermX() - 2 + int(getWidth()) - padding.right,
    getTermY() - 2 + int(getHeight()) - padding.bottom
  );
}

}  // namespace finalcut

/***********************************************************************
* fwidget_draw.cpp - FWidget drawing helper functions                  *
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

#include <array>

#include "final/core/fwidgetcolors.h"
#include "final/core/fwidget_draw.h"
#include "final/core/fwidget.h"

namespace finalcut
{

namespace internal
{

constexpr auto getPrintTransMask() noexcept -> uInt32
{
  FCharAttribute mask{};
  mask.transparent = true;
  mask.color_overlay = true;
  mask.inherit_background = true;
  mask.no_changes = true;
  mask.printed = true;
  return FCharAttribute_to_uInt32(mask);
}

struct var
{
  static constexpr auto print_trans_mask = getPrintTransMask();
};

constexpr uInt32 var::print_trans_mask;

}  // namespace internal

struct TransparentShadowData
{
  // Using-declaration
  using FTermRegion = FVTerm::FTermRegion;

  // Data members
  FTermRegion& region;
  uInt         width{};
  uInt         height{};
  uInt         shadow_width{};
  uInt         shadow_height{};
  FChar        transparent_char{};
  FChar        color_overlay_char{};
  FChar*       region_ptr{};
};


// Function forward declarations
//----------------------------------------------------------------------
void drawRightShadow (TransparentShadowData&);
void drawBottomShadow (TransparentShadowData&);


// FWidget non-member drawing functions
//----------------------------------------------------------------------
void drawShadow (FWidget* w)
{
  if ( FVTerm::getFOutput()->isMonochrome() && ! w->flags.shadow.trans_shadow )
    return;

  if ( (FVTerm::getFOutput()->getEncoding() == Encoding::VT100 && ! w->flags.shadow.trans_shadow)
    || (FVTerm::getFOutput()->getEncoding() == Encoding::ASCII && ! w->flags.shadow.trans_shadow) )
  {
    clearBlockShadow(w);
    return;
  }

  if ( w->flags.shadow.trans_shadow )
    drawTransparentShadow (w);  // transparent shadow
  else if ( w->flags.shadow.shadow )
    drawBlockShadow (w);        // non-transparent shadow
}

//----------------------------------------------------------------------
void drawTransparentShadow (FWidget* w)
{
  // transparent shadow

  if ( ! w || ! w->getPrintRegion() )
    return;

  auto& region = *w->getPrintRegion();
  const auto& wc_shadow = FWidget::getColorTheme()->shadow;

  TransparentShadowData data
  {
    region,
    uInt(region.size.width),
    uInt(region.size.height),
    uInt(region.shadow.width),
    uInt(region.shadow.height),
    {
      { L'\0',  L'\0', L'\0', L'\0', L'\0' },
      default_color_pair,
      { 0x00002000U }  // transparent
    },
    {
      { L'\0', L'\0', L'\0', L'\0', L'\0' },
      { wc_shadow.fg, wc_shadow.bg },
      { 0x00004000U }  // color_overlay
    },
    &region.getFChar(region.size.width, 0)
  };

  drawRightShadow(data);
  drawBottomShadow(data);
  FVTerm::setDirty(&region);
  // Update row changes
  auto last_row = uInt(data.height + data.shadow_height - 1);
  region.changes_in_row = {uInt(0), last_row};

  if ( FVTerm::getFOutput()->isMonochrome() )
    w->setReverse(false);
}

//----------------------------------------------------------------------
inline void drawRightShadow (TransparentShadowData& d)
{
  if ( d.shadow_width == 0 )
    return;

  // Draw right shadow
  const auto s_width = d.shadow_width;
  const auto width = d.width;
  const auto height = d.height;
  auto* ptr = d.region_ptr;
  auto& changes_in_line = d.region.changes_in_line;
  auto& changes_in_1st_line = changes_in_line[0];

  std::fill (ptr, std::next(ptr, s_width), d.transparent_char);
  changes_in_1st_line.xmin = std::min(changes_in_1st_line.xmin, width);
  changes_in_1st_line.xmax = width + s_width - 1;
  changes_in_1st_line.trans_count += s_width;
  const auto total_width = width + s_width;

  for (std::size_t y{1}; y < height; y++)
  {
    ptr = std::next(ptr, total_width);
    auto& changes = changes_in_line[y];
    changes.xmin = std::min(d.region.changes_in_line[y].xmin, width);
    changes.xmax = width + s_width - 1;
    changes.trans_count += s_width;
    std::fill (ptr, std::next(ptr, s_width), d.color_overlay_char);
  }

  d.region_ptr = std::next(ptr, s_width);
}

//----------------------------------------------------------------------
inline void drawBottomShadow (TransparentShadowData& d)
{
  if ( d.shadow_height == 0 )
    return;

  // Draw bottom shadow
  const auto s_width = d.shadow_width;
  const auto width = d.width;
  const auto total_width = width + s_width;
  const auto xmax = total_width - 1;
  const auto s_height = d.shadow_height;
  const auto start_y = d.height;
  auto& changes_in_line = d.region.changes_in_line;
  auto* ptr = d.region_ptr;

  for (std::size_t i{0}; i < s_height; i++)
  {
    const auto y = start_y + i;
    auto& changes = changes_in_line[y];
    changes.xmin = 0;
    changes.xmax = xmax;
    changes.trans_count += total_width;
    std::fill (ptr, std::next(ptr, s_width), d.transparent_char);
    ptr = std::next(ptr, s_width);
    std::fill (ptr, std::next(ptr, width), d.color_overlay_char);
    ptr = std::next(ptr, width);
  }
}

//----------------------------------------------------------------------
void drawBlockShadow (FWidget* w)
{
  // non-transparent shadow

  if ( ! w || ! FVTerm::getFOutput()->hasShadowCharacter() )
    return;

  const auto& wc_shadow = FWidget::getColorTheme()->shadow;

  std::array<FChar, 4> shadow_char
  {{
    {
      { wchar_t(UniChar::LowerHalfBlock),  L'\0', L'\0', L'\0', L'\0' },  // ▄
      { wc_shadow.bg, FColor::Default },
      { 0x00080000U }  // char_width = 1
    },
    {
      { wchar_t(UniChar::FullBlock),  L'\0', L'\0', L'\0', L'\0' },  // █
      { wc_shadow.bg, FColor::Default },
      { 0x00080000U }  // char_width = 1
    },
    {
      { L' ',  L'\0', L'\0', L'\0', L'\0' },  // ' '
      default_color_pair,
      { 0x00080000U }  // char_width = 1
    },
    {
      { wchar_t(UniChar::UpperHalfBlock),  L'\0', L'\0', L'\0', L'\0' },  // ▄
      { wc_shadow.bg, FColor::Default },
      { 0x00080000U }  // char_width = 1
    }
  }};

  if ( w->isWindowWidget() )
  {
    shadow_char[0].setBit(FAttribute::set::inherit_background);
    shadow_char[1].setBit(FAttribute::set::inherit_background);
    shadow_char[2].setBit(FAttribute::set::transparent);
    shadow_char[3].setBit(FAttribute::set::inherit_background);
  }
  else if ( auto p = w->getParentWidget() )
  {
    auto bg = p->getBackgroundColor();
    shadow_char[0].color.setBgColor(bg);
    shadow_char[1].color.setBgColor(bg);
    shadow_char[2].color.setBgColor(bg);
    shadow_char[3].color.setBgColor(bg);
  }

  drawGenericBlockShadow (w, shadow_char);
}

//----------------------------------------------------------------------
void clearBlockShadow (FWidget* w)
{
  if ( ! w || ! FVTerm::getFOutput()->hasShadowCharacter() )
    return;

  FChar spacer_char
  {
    { L' ',  L'\0', L'\0', L'\0', L'\0' },  // ' '
    default_color_pair,
    { 0x00080000U }  // char_width = 1
  };

  if ( w->isWindowWidget() )
    spacer_char.setBit(FAttribute::set::transparent);
  else if ( auto p = w->getParentWidget() )
    spacer_char.color.setBgColor(p->getBackgroundColor());

  const std::array<FChar, 4> shadow_char
  {
    {spacer_char, spacer_char, spacer_char, spacer_char}
  };

  drawGenericBlockShadow (w, shadow_char);
}

//----------------------------------------------------------------------
struct GenericBlockShadowData
{
  // Constructor
  GenericBlockShadowData (FWidget* w, const std::array<FChar, 4>& chars)
    : shadow_char{chars}
    , region{*w->getPrintRegion()}
    , is_window{w->isWindowWidget()}
    , width{is_window ? uInt(region.size.width) : uInt(w->getWidth())}
    , height{is_window ? uInt(region.size.height) : uInt(w->getHeight())}
    , shadow_width{uInt(region.shadow.width)}
    , shadow_height{uInt(region.shadow.height)}
    , x_offset{uInt(w->woffset.getX1() + w->getX() - region.position.x - 1)}
    , y_offset{uInt(w->woffset.getY1() + w->getY() - region.position.y - 1)}
    , shadow_x{x_offset + width}
    , shadow_y{y_offset + height}
  { }

  inline void updateChanges (uInt y, uInt xmin, uInt xmax, uInt tc = 0)
  {
    auto& changes = region.changes_in_line[y];
    changes.xmin = std::min(changes.xmin, xmin);
    changes.xmax = std::max(changes.xmax, xmax);
    changes.trans_count += tc + 1;
  }

  // Data members
  const std::array<FChar, 4>& shadow_char{};
  FVTerm::FTermRegion& region;
  const bool is_window{false};
  const uInt width{0};
  const uInt height{0};
  const uInt shadow_width{0};
  const uInt shadow_height{0};
  const uInt x_offset{0};
  const uInt y_offset{0};
  const uInt shadow_x{0};  // Shadow column (right)
  const uInt shadow_y{0};  // Shadow row (bottom)
};

//----------------------------------------------------------------------
void drawGenericBlockShadow ( FWidget* w
                            , const std::array<FChar, 4>& shadow_char )
{
  if ( ! w
    || ! w->getPrintRegion()
    || ! FVTerm::getFOutput()->hasShadowCharacter() )
    return;

  GenericBlockShadowData bsd(w, shadow_char);

  if ( bsd.is_window && (bsd.shadow_width < 1 || bsd.shadow_height < 1) )
    return;

  // Draw the top-right shadow
  auto region_iter = bsd.region.getFCharIterator(int(bsd.shadow_x), int(bsd.y_offset));
  *region_iter = bsd.shadow_char[0];  // ▄ (top-right corner)
  bsd.updateChanges(bsd.y_offset, bsd.shadow_x, bsd.shadow_x);

  // Draw the right-side shadow
  for (uInt y = bsd.y_offset + 1; y < bsd.shadow_y; y++)
  {
    region_iter = bsd.region.getFCharIterator(int(bsd.shadow_x), int(y));
    *region_iter = bsd.shadow_char[1];  // █
    bsd.updateChanges(y, bsd.shadow_x, bsd.shadow_x);
  }

  // Draw the bottom shadow
  region_iter = bsd.region.getFCharIterator(int(bsd.x_offset), int(bsd.shadow_y));
  *region_iter = bsd.shadow_char[2];  // ' ' (bottom-left corner)
  ++region_iter;
  // Fill the horizontal shadow
  std::fill (region_iter, region_iter + bsd.width, bsd.shadow_char[3]);  // ▀
  bsd.updateChanges(bsd.shadow_y, bsd.x_offset, bsd.shadow_x, bsd.width);
  // Update row changes
  auto& changes_in_row = bsd.region.changes_in_row;
  changes_in_row.ymin = std::min(changes_in_row.ymin, bsd.y_offset);
  changes_in_row.ymax = std::max(changes_in_row.ymax, bsd.shadow_y);
}

//----------------------------------------------------------------------
inline void setWidgetColors (const FWidget* w)
{
  const auto& wc_dialog = FWidget::getColorTheme()->dialog;

  if ( auto p = w->getParentWidget() )
    w->setColor (wc_dialog.fg, p->getBackgroundColor());
  else
    w->setColor (wc_dialog.fg, wc_dialog.bg);
}

//----------------------------------------------------------------------
inline void drawVerticalFlatBorder (FWidget* w)
{
  const std::size_t width = w->getWidth();
  const std::size_t height = w->getHeight();

  for (std::size_t y{0}; y < height; y++)
  {
    w->print() << FPoint {0, int(y) + 1};

    if ( w->merging_border_mask.left[uLong(y)] )
      // left+right line (on left side)
      w->print (UniChar::NF_rev_border_line_right_and_left);
    else
      // right line (on left side)
      w->print (UniChar::NF_rev_border_line_right);

    w->print() << FPoint {int(width) + 1, int(y) + 1};

    if ( w->merging_border_mask.right[y] )
      // left+right line (on right side)
      w->print (UniChar::NF_rev_border_line_right_and_left);
    else
      // left line (on right side)
      w->print (UniChar::NF_border_line_left);
  }
}

//----------------------------------------------------------------------
inline void drawHorizontalFlatBorder (FWidget* w)
{
  const std::size_t width = w->getWidth();
  const std::size_t height = w->getHeight();
  w->print() << FPoint {1, 0};

  for (std::size_t x{0}; x < width; x++)
  {
    if ( w->merging_border_mask.top[x] )
      // top+bottom line (at top)
      w->print (UniChar::NF_border_line_up_and_down);
    else
      // bottom line (at top)
      w->print (UniChar::NF_border_line_bottom);
  }

  w->print() << FPoint {1, int(height) + 1};

  for (std::size_t x{0}; x < width; x++)
  {
    if ( w->merging_border_mask.bottom[x] )
      // top+bottom line (at bottom)
      w->print (UniChar::NF_border_line_up_and_down);
    else
      // top line (at bottom)
      w->print (UniChar::NF_border_line_upper);
  }
}

//----------------------------------------------------------------------
void drawFlatBorder (FWidget* w)
{
  if ( ! FVTerm::getFOutput()->isNewFont() )
    return;

  setWidgetColors(w);
  drawVerticalFlatBorder(w);
  drawHorizontalFlatBorder(w);
}

//----------------------------------------------------------------------
inline void clearVerticalFlatBorder (FWidget* w)
{
  const std::size_t width = w->getWidth();
  const std::size_t height = w->getHeight();

  for (std::size_t y{0}; y < height; y++)
  {
    // clear on left side
    w->print() << FPoint {0, int(y) + 1};

    if ( w->merging_border_mask.left[y] )
      w->print (UniChar::NF_border_line_left);
    else
      w->print (' ');

    // clear on right side
    w->print() << FPoint {int(width) + 1, int(y) + 1};

    if ( w->merging_border_mask.right[y] )
      w->print (UniChar::NF_rev_border_line_right);
    else
      w->print (' ');
  }
}

//----------------------------------------------------------------------
inline void clearHorizontalFlatBorder (FWidget* w)
{
  const std::size_t width = w->getWidth();
  const std::size_t height = w->getHeight();

  // Clear at top
  w->print() << FPoint {1, 0};

  for (std::size_t x{0}; x < width; x++)
  {
    if ( w->merging_border_mask.top[x] )
      w->print (UniChar::NF_border_line_upper);
    else
      w->print (' ');
  }

  // Clear at bottom
  w->print() << FPoint {1, int(height) + 1};

  for (std::size_t x{0}; x < width; x++)
  {
    if ( w->merging_border_mask.bottom[x] )
      w->print (UniChar::NF_border_line_bottom);
    else
      w->print (' ');
  }
}

//----------------------------------------------------------------------
void clearFlatBorder (FWidget* w)
{
  if ( ! FVTerm::getFOutput()->isNewFont() )
    return;

  setWidgetColors(w);
  clearVerticalFlatBorder(w);
  clearHorizontalFlatBorder(w);
}

//----------------------------------------------------------------------
inline void checkBorder (const FWidget* w, FRect& r)
{
  if ( r.x1_ref() > r.x2_ref() )
    std::swap (r.x1_ref(), r.x2_ref());

  if ( r.y1_ref() > r.y2_ref() )
    std::swap (r.y1_ref(), r.y2_ref());

  r.x1_ref() = std::max(r.x1_ref(), 1);
  r.y1_ref() = std::max(r.y1_ref(), 1);
  r.x2_ref() = std::min(r.x2_ref(), r.x1_ref() + int(w->getWidth()) - 1);
  r.y2_ref() = std::min(r.y2_ref(), r.y1_ref() + int(w->getHeight()) - 1);
}

//----------------------------------------------------------------------
void drawBorder (FWidget* w, const FRect& r)
{
  FRect rect = r;
  const auto width = r.getWidth();
  checkBorder (w, rect);

  if ( width < 3 )
    return;

  if ( FVTerm::getFOutput()->isNewFont() )
    drawNewFontBox (w, rect);
  else
    drawBox (w, rect);
}

//----------------------------------------------------------------------
void drawListBorder (FWidget* w, const FRect& r)
{
  FRect rect = r;
  const auto width = r.getWidth();
  checkBorder (w, rect);

  if ( width < 3 )
    return;

  if ( FVTerm::getFOutput()->isNewFont() )
    drawNewFontListBox (w, rect);
  else
    drawBox (w, rect);
}

//----------------------------------------------------------------------
inline void drawBox (FWidget* w, const FRect& r)
{
  // Use box-drawing characters to draw a border

  static constexpr std::array<wchar_t, 8> box_char
  {{
    static_cast<wchar_t>(UniChar::BoxDrawingsDownAndRight),  // ┌
    static_cast<wchar_t>(UniChar::BoxDrawingsHorizontal),    // ─
    static_cast<wchar_t>(UniChar::BoxDrawingsDownAndLeft),   // ┐
    static_cast<wchar_t>(UniChar::BoxDrawingsVertical),      // │
    static_cast<wchar_t>(UniChar::BoxDrawingsVertical),      // │
    static_cast<wchar_t>(UniChar::BoxDrawingsUpAndRight),    // └
    static_cast<wchar_t>(UniChar::BoxDrawingsHorizontal),    // ─
    static_cast<wchar_t>(UniChar::BoxDrawingsUpAndLeft)      // ┘
  }};

  drawGenericBox (w, r, box_char);
}

//----------------------------------------------------------------------
inline void drawNewFontBox (FWidget* w, const FRect& r)
{
  // Use new graphical font characters to draw a border

  static constexpr std::array<wchar_t, 8> box_char
  {{
    static_cast<wchar_t>(UniChar::NF_border_corner_middle_upper_left),   // ┌
    static_cast<wchar_t>(UniChar::NF_border_line_horizontal),            // ─
    static_cast<wchar_t>(UniChar::NF_border_corner_middle_upper_right),  // ┐
    static_cast<wchar_t>(UniChar::NF_border_line_vertical),              // │
    static_cast<wchar_t>(UniChar::NF_border_line_vertical),              // │
    static_cast<wchar_t>(UniChar::NF_border_corner_middle_lower_left),   // └
    static_cast<wchar_t>(UniChar::NF_border_line_horizontal),            // ─
    static_cast<wchar_t>(UniChar::NF_border_corner_middle_lower_right)   // ┘
  }};

  drawGenericBox (w, r, box_char);
}

//----------------------------------------------------------------------
void drawNewFontUShapedBox (FWidget* w, const FRect& r)
{
  // Draw a new graphical font U-shaped frame

  static constexpr std::array<wchar_t, 8> box_char
  {{
    static_cast<wchar_t>(UniChar::NF_border_line_left),              // border left ⎸
    L' ',                                                            // space ' '
    static_cast<wchar_t>(UniChar::NF_rev_border_line_right),         // border right⎹
    static_cast<wchar_t>(UniChar::NF_border_line_left),              // border left ⎸
    static_cast<wchar_t>(UniChar::NF_rev_border_line_right),         // border right⎹
    static_cast<wchar_t>(UniChar::NF_border_corner_lower_left),      // ⎣
    static_cast<wchar_t>(UniChar::NF_border_line_bottom),            // _
    static_cast<wchar_t>(UniChar::NF_rev_border_corner_lower_right)  // ⎦
  }};

  drawGenericBox (w, r, box_char);
}

//----------------------------------------------------------------------
inline void drawNewFontListBox (FWidget* w, const FRect& r)
{
  static constexpr std::array<wchar_t, 8> box_char
  {{
    static_cast<wchar_t>(UniChar::NF_border_line_middle_left_down),  // ┌
    static_cast<wchar_t>(UniChar::NF_border_line_horizontal),        // ─
    static_cast<wchar_t>(UniChar::NF_border_line_left_down),         // ╷
    static_cast<wchar_t>(UniChar::NF_border_line_left),              // border left ⎸
    static_cast<wchar_t>(UniChar::NF_border_line_left),              // border left ⎸
    static_cast<wchar_t>(UniChar::NF_border_line_middle_right_up),   // └
    static_cast<wchar_t>(UniChar::NF_border_line_horizontal),        // ─
    static_cast<wchar_t>(UniChar::NF_border_line_left_up)            // ╵
  }};

  drawGenericBox (w, r, box_char);
}

//----------------------------------------------------------------------
struct GenericBoxData
{
  // Constructor
  GenericBoxData ( FWidget* w, const FRect& r
                 , const std::array<wchar_t, 8>& chars )
    : box_char{chars}
    , region{*w->getPrintRegion()}
    , x_offset{w->woffset.getX1() + w->getX() - region.position.x - 1}
    , y_offset{w->woffset.getY1() + w->getY() - region.position.y - 1}
    , x1{int(x_offset) + r.getX1() - 1}
    , y1{int(y_offset) + r.getY1() - 1}
    , x2{int(x_offset) + r.getX2() - 1}
    , y2{int(y_offset) + r.getY2() - 1}
    , max_width{uInt(region.size.width + region.shadow.width - 1)}
    , width{uInt(r.getWidth())}
    , line_length{width > 2 ? width - 2 : 0}
    , is_transparent{fchar.isBitSet(internal::var::print_trans_mask)}
    , trans_count_increment{uInt(is_transparent) * width}
  {
    // Prepare the first character to draw the box
    fchar.setCharWidth(1);
    fchar.ch[1] = L'\0';
  }

  inline void updateChanges (uInt y, uInt xmin, uInt xmax)
  {
    auto& changes = region.changes_in_line[y];
    changes.xmin = std::min(changes.xmin, xmin);
    changes.xmax = std::min(max_width, std::max(changes.xmax, xmax));
    changes.trans_count += trans_count_increment;
  }

  // Data members
  const std::array<wchar_t, 8>& box_char{};
  FChar& fchar{FVTermAttribute::getAttribute()};
  FVTerm::FTermRegion& region;
  const int  x_offset{0};
  const int  y_offset{0};
  const int  x1{0};
  const int  y1{0};
  const int  x2{-1};
  const int  y2{-1};
  const uInt max_width{0};
  const uInt width{0};
  const uInt line_length{0};
  const bool is_transparent{false};
  const uInt trans_count_increment{0};
};

//----------------------------------------------------------------------
inline void drawBoxTopLine (GenericBoxData& bd)
{
  // Draw the horizontal top line of the box

  auto region_iter = bd.region.getFCharIterator(bd.x1, bd.y1);

  bd.fchar.ch[0] = bd.box_char[0];  // Upper left corner
  *region_iter = bd.fchar;

  bd.fchar.ch[0] = bd.box_char[1];  // Upper line
  region_iter = std::fill_n(region_iter + 1, bd.line_length, bd.fchar);

  bd.fchar.ch[0] = bd.box_char[2];  // Upper right corner
  *region_iter = bd.fchar;

  // Update region_changes for the top line
  bd.updateChanges(uInt(bd.y1), uInt(bd.x1), uInt(bd.x2));
}

//----------------------------------------------------------------------
inline void drawBoxSides (GenericBoxData& bd)
{
  // Draw the vertical sides of the box

  for (auto y = bd.y1 + 1; y < bd.y2; y++)
  {
    auto left_iter = bd.region.getFCharIterator(bd.x1, y);
    auto right_iter = left_iter + bd.width - 1;

    bd.fchar.ch[0] = bd.box_char[3];  // Left line
    *left_iter = bd.fchar;

    bd.fchar.ch[0] = bd.box_char[4];  // Right line
    *right_iter = bd.fchar;

    // Update region_changes for the sides
    bd.updateChanges(uInt(y), uInt(bd.x1), uInt(bd.x2));
  }
}

//----------------------------------------------------------------------
inline void drawBoxBottomLine (GenericBoxData& bd)
{
  // Draw the horizontal bottom line of the box

  auto region_iter = bd.region.getFCharIterator(bd.x1, bd.y2);

  bd.fchar.ch[0] = bd.box_char[5];  // Upper left corner
  *region_iter = bd.fchar;

  bd.fchar.ch[0] = bd.box_char[6];  // Bottom line
  region_iter = std::fill_n(region_iter + 1, bd.line_length, bd.fchar);

  bd.fchar.ch[0] = bd.box_char[7];  // Bottom left corner
  *region_iter = bd.fchar;

  // Update region_changes for the bottom line
  bd.updateChanges(uInt(bd.y2), uInt(bd.x1), uInt(bd.x2));
}

//----------------------------------------------------------------------
void drawGenericBox ( FWidget* w, const FRect& r
                    , const std::array<wchar_t, 8>& box_char )
{
  const auto width = r.getWidth();

  if ( ! w || ! w->getPrintRegion() ||  width < 3 )
    return;

  GenericBoxData box_data(w, r, box_char);

  drawBoxTopLine (box_data);
  drawBoxSides (box_data);
  drawBoxBottomLine (box_data);
  FVTerm::setDirty(&box_data.region);  // Mark region as having changes
  // Update row changes
  auto& changes_in_row = box_data.region.changes_in_row;
  changes_in_row.ymin = std::min(changes_in_row.ymin, uInt(box_data.y1));
  changes_in_row.ymax = std::max(changes_in_row.ymax, uInt(box_data.y2));
}

}  // namespace finalcut

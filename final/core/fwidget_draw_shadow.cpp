/***********************************************************************
* fwidget_draw_shadow.cpp - FWidget shadow drawing helper functions    *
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
#include "final/core/fwidget_draw_shadow.h"
#include "final/core/fwidget.h"

namespace finalcut
{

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

}  // namespace finalcut

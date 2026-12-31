/***********************************************************************
* fvterm_functions.h - FVTerm helper functions                         *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2021-2026 Markus Gans                                      *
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

#ifndef FVTERM_FUNCTIONS_H
#define FVTERM_FUNCTIONS_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <unordered_set>

#include "final/core/fc.h"
#include "final/output/tty/ftermoutput.h"
#include "final/vterm/fvterm.h"

namespace finalcut
{

namespace internal
{

constexpr auto getTransparentMask() noexcept -> uInt32
{
  FCharAttribute mask{};
  mask.transparent = true;
  mask.color_overlay = true;
  mask.inherit_background = true;
  return FCharAttribute_to_uInt32(mask);
}

constexpr auto getPrintTransparentMask() noexcept -> uInt32
{
  FCharAttribute mask{};
  mask.transparent = true;
  mask.color_overlay = true;
  mask.inherit_background = true;
  mask.no_changes = true;
  mask.printed = true;
  return FCharAttribute_to_uInt32(mask);
}

constexpr auto getResetMask() noexcept -> uInt32
{
  FCharAttribute mask{};
  mask.no_changes = true;
  mask.printed = true;
  return ~FCharAttribute_to_uInt32(mask);
}

constexpr auto getColorOverlayResetMask() noexcept -> uInt32
{
  FCharAttribute mask{};
  mask.color_overlay = true;
  mask.reverse = true;
  mask.standout = true;
  mask.no_changes = true;
  mask.printed = true;
  return ~FCharAttribute_to_uInt32(mask);
}

struct var
{
  static bool fvterm_initialized;  // Global init state
  static constexpr auto transparent_mask = getTransparentMask();
  static constexpr auto print_transparent_mask = getPrintTransparentMask();
  static constexpr auto print_reset_mask = getResetMask();
  static constexpr auto color_overlay_reset_mask = getColorOverlayResetMask();
};

}  // namespace internal


using TransparentInvisibleLookupMap = std::unordered_set<wchar_t>;

//----------------------------------------------------------------------
static auto getTransparentInvisibleLookupMap() -> TransparentInvisibleLookupMap
{
  // Encapsulate global unordered_map object
  static const auto& trans_inv_lookup = std::make_unique<TransparentInvisibleLookupMap>
  (
    std::initializer_list<wchar_t>
    ({
      wchar_t(UniChar::LowerHalfBlock),
      wchar_t(UniChar::UpperHalfBlock),
      wchar_t(UniChar::LeftHalfBlock),
      wchar_t(UniChar::RightHalfBlock),
      wchar_t(UniChar::MediumShade),
      wchar_t(UniChar::FullBlock)
    })
  );

  return *trans_inv_lookup;
}


//----------------------------------------------------------------------
// Helper functions without access to FVTerm instance data
//----------------------------------------------------------------------

using FTermRegion = FVTerm::FTermRegion;
using FChar_iterator = std::vector<FChar>::iterator;
using FChar_const_iterator = std::vector<FChar>::const_iterator;

constexpr int DEFAULT_MINIMIZED_HEIGHT = 1;

constexpr auto getFullRegionWidth (const FTermRegion* region) noexcept -> int
{
  return region->size.width + region->shadow.width;
}

//----------------------------------------------------------------------
constexpr auto getFullRegionHeight (const FTermRegion* region) noexcept -> int
{
  return region->size.height + region->shadow.height;
}

//----------------------------------------------------------------------
constexpr auto needsWidthResize ( const FTermRegion* region
                                , const std::size_t full_width ) noexcept -> bool
{
  return getFullRegionWidth(region) != int(full_width);
}

//----------------------------------------------------------------------
constexpr auto needsHeightResize ( const FTermRegion* region
                                 , const std::size_t full_height ) noexcept -> bool
{
  return getFullRegionHeight(region) != int(full_height);
}

//----------------------------------------------------------------------
inline auto resizeTextRegion (FTermRegion* region, std::size_t size) -> bool
{
  // Resize text region to "size" FChar elements

  region->data.resize(size);
  return true;
}

//----------------------------------------------------------------------
inline auto resizeTextRegion ( FTermRegion* region
                             , std::size_t height
                             , std::size_t size ) -> bool
{
  // Set the number of lines for changes to "height"
  // and resize the text region to "size" elements

  region->changes_in_line.resize(height);
  resizeTextRegion (region, size);
  return true;
}

//----------------------------------------------------------------------
inline auto tryResizeRegion ( FTermRegion* region
                            , const std::size_t width
                            , const std::size_t height ) -> bool
{
  if ( needsHeightResize(region, height) )
    return resizeTextRegion(region, height, width * height);

  if ( needsWidthResize(region, width) )
    return resizeTextRegion(region, width * height);

  return false;
}

//----------------------------------------------------------------------
inline void resetTextRegionToDefault ( FTermRegion* region
                                     , const FSize& size ) noexcept
{
  static constexpr FChar default_char
  {
    { L' ',  L'\0', L'\0', L'\0', L'\0' },
    default_color_pair,
    { 0x00080000U }  // char_width = 1
  };
  std::fill (region->data.begin(), region->data.end(), default_char);

  const FTermRegion::FLineChanges unchanged { uInt(size.getWidth())
                                            , 0, 0, false };
  std::fill (region->changes_in_line.begin(), region->changes_in_line.end(), unchanged);
  region->changes_in_row = { uInt(size.getHeight()), 0};
}

//----------------------------------------------------------------------
inline auto isRegionValid (const FRect& box) noexcept -> bool
{
  return box.getY() >= 0
      && box.getWidth() > 0
      && box.getHeight() > 0;
}

//----------------------------------------------------------------------
inline auto isSizeEqual ( const FTermRegion* region
                        , const FRect& box
                        , const FSize& shadow ) noexcept -> bool
{
  return region->size.width == int(box.getWidth())
      && region->size.height == int(box.getHeight())
      && region->shadow.width == int(shadow.getWidth())
      && region->shadow.height == int(shadow.getHeight());
}

//----------------------------------------------------------------------
inline void updateRegionProperties ( FTermRegion* region
                                   , const FRect& box
                                   , const FSize& shadow ) noexcept
{
  region->position.x      = box.getX();
  region->position.y      = box.getY();
  region->size.width      = int(box.getWidth());
  region->size.height     = int(box.getHeight());
  region->min_size.width  = region->size.width;
  region->min_size.height = DEFAULT_MINIMIZED_HEIGHT;
  region->shadow.width    = int(shadow.getWidth());
  region->shadow.height   = int(shadow.getHeight());
  FVTerm::setDirty (region, false);
}

//----------------------------------------------------------------------
inline auto calculateStartCoordinate (int region_min, int win_min) noexcept -> int
{
  return std::max({0, region_min, win_min}) - win_min;
}

//----------------------------------------------------------------------
inline auto calculateEndCoordinate ( int vterm_max, int region_max
                                   , int win_min, int win_max ) noexcept -> int
{
  return std::min({vterm_max, region_max, win_max}) - win_min;
}

//----------------------------------------------------------------------
constexpr auto isInsideRegion ( const FPoint& pos
                              , const FTermRegion* region ) noexcept -> bool
{
  // Check whether the coordinates are within the region

  const int x = pos.getX();
  const int y = pos.getY();
  return x >= 0 && x < region->size.width
      && y >= 0 && y < region->size.height;
}

//----------------------------------------------------------------------
inline auto hasPendingUpdates (const FTermRegion* region) noexcept -> bool
{
  return (region && region->has_changes);
}

//----------------------------------------------------------------------
inline void resetLineCoveredState (FTermRegion* src)
{
  auto changes = src->changes_in_line.begin();
  const auto changes_end = src->changes_in_line.end();

  // Unrolled loop for better performance
  while ( changes + 4 < changes_end )
  {
    changes[0].covered = false;
    changes[1].covered = false;
    changes[2].covered = false;
    changes[3].covered = false;
    changes += 4;
  }

  while ( changes < changes_end )  // Handle remaining lines
  {
    changes->covered = false;
    ++changes;
  }
}

//----------------------------------------------------------------------
inline void determineLineCoveredState ( const FTermRegion* const win
                                      , FTermRegion* src ) noexcept
{
  // Requirements: The two regions have been checked for overlap

  const int win_height = win->minimized ? win->min_size.height
                                        : getFullRegionHeight(win);
  const int src_height = src->minimized ? src->min_size.height
                                        : getFullRegionHeight(src);
  const int win_y_min = win->position.y;
  const int win_y_max = win_y_min + win_height;
  const int src_y_min = src->position.y;
  const int src_y_max = src_y_min + src_height;
  const int overlap_start = std::max(win_y_min, src_y_min);
  const int overlap_end = std::min(win_y_max, src_y_max);
  const auto start = overlap_start - src_y_min;
  const auto end = overlap_end - src_y_min;
  auto changes_base = src->changes_in_line.begin();
  auto changes = changes_base + start;
  const auto changes_end = changes_base + end;

  // Unrolled loop for better performance
  while ( changes + 4 <= changes_end )
  {
    changes[0].covered = true;
    changes[1].covered = true;
    changes[2].covered = true;
    changes[3].covered = true;
    changes += 4;
  }

  while ( changes < changes_end )  // Handle remaining lines
  {
    changes->covered = true;
    ++changes;
  }
}

//----------------------------------------------------------------------
constexpr auto isFCharTransparent (const FChar& fchar) noexcept -> bool
{
  return fchar.isBitSet(internal::var::transparent_mask);
}

//----------------------------------------------------------------------
inline auto isTransparentInvisible (const FChar& fchar) noexcept -> bool
{
  static const auto& trans_inv_chars = getTransparentInvisibleLookupMap();
  const auto& fist_char = fchar.ch.unicode_data[0];
  return trans_inv_chars.find(fist_char) != trans_inv_chars.end();
}

//----------------------------------------------------------------------
inline void putRegionLine ( const FChar& src_char
                          , FChar& dst_char
                          , const int length ) noexcept
{
  // copy "length" characters from region to terminal

  std::memcpy (&dst_char, &src_char, std::size_t(length) * sizeof(dst_char));
}

//----------------------------------------------------------------------
inline void applyColorOverlay (const FChar& src_char, FChar& dst_char)
{
  dst_char.ch = src_char.ch;  // Get covered character
  dst_char.unsetBit(internal::var::color_overlay_reset_mask);

  if ( isTransparentInvisible(dst_char) )
    dst_char.ch[0] = L' ';
}

//----------------------------------------------------------------------
inline void inheritBackground (const FChar& src_char, FChar& dst_char)
{
  // Add the covered background to this character
  copyBgColor(src_char.color, dst_char.color);
}

//----------------------------------------------------------------------
inline void addTransparentRegionChar (const FChar& src_char, FChar& dst_char)
{
  if ( src_char.isBitSet(FAttribute::set::transparent) )  // Transparent
    return;  // Leave character on vterm untouched

  if ( src_char.isBitSet(FAttribute::set::color_overlay) )  // Color overlay
  {
    // Get covered character + add the current color
    dst_char.color.data = src_char.color.data;
    dst_char.attr.data = src_char.attr.data & internal::var::color_overlay_reset_mask;

    if ( isTransparentInvisible(dst_char) )
      dst_char.ch[0] = L' ';

    return;
  }

  if ( src_char.isBitSet(FAttribute::set::inherit_background) )
  {
    // Add the covered background to this character
    auto bg_color = dst_char.color.getBgColor();
    dst_char = src_char;
    dst_char.color.setBgColor(bg_color);
    dst_char.unsetBit(internal::var::print_reset_mask);
    return;
  }

  // Default
  dst_char = src_char;
}

//----------------------------------------------------------------------
inline void addTransparentRegionLine ( const FChar_const_iterator& src_char
                                     , const FChar_iterator& dst_char
                                     , const int length )
{
  auto src = src_char;
  auto dst = dst_char;
  auto end = src + length;

  while ( src < end )  // column loop
  {
    addTransparentRegionChar (*src, *dst);
    ++src;  // src character
    ++dst;  // dst character
  }
}

//----------------------------------------------------------------------
inline void putNonTransparent ( FChar_const_iterator start_char
                              , FChar_iterator& dst_char
                              , int& non_trans_count )
{
  if ( non_trans_count == 0 )
    return;

  putRegionLine(*start_char, *dst_char, non_trans_count);
  dst_char += non_trans_count;  // dst character
  non_trans_count = 0;
}

//----------------------------------------------------------------------
inline void addTransparent ( FChar_const_iterator start_char
                           , FChar_iterator& dst_char
                           , int& trans_count )
{
  if ( trans_count == 0 )
    return;

  addTransparentRegionLine (start_char, dst_char, trans_count);
  dst_char += trans_count;  // dst character
  trans_count = 0;
}

//----------------------------------------------------------------------
inline void addRegionLineWithTransparency ( FChar_const_iterator src_char
                                          , FChar_iterator dst_char
                                          , const int length )
{
  if ( length == 0 )
    return;

  const auto handle_region = \
      [&dst_char] ( bool transparent
                        , int count
                        , FChar_const_iterator start )
  {
    if ( transparent )
      addTransparent (start, dst_char, count);
    else
      putNonTransparent (start, dst_char, count);
  };

  const auto end_char = src_char + length;
  auto region_start = src_char;
  int region_count{1};
  bool is_region_transparent{isFCharTransparent(*src_char)};

  for (auto current_char = src_char + 1; current_char < end_char; ++current_char)
  {
    const bool is_current_char_transparent = isFCharTransparent(*current_char);

    if ( is_current_char_transparent == is_region_transparent )
      ++region_count;
    else
    {
      handle_region (is_region_transparent, region_count, region_start);
      // Reset for the next region
      is_region_transparent = is_current_char_transparent;
      region_start = current_char;
      region_count = 1;
    }
  }

  // Handle the final region
  handle_region (is_region_transparent, region_count, region_start);
}

//----------------------------------------------------------------------
inline auto isComplexChar (const FChar& fchar) -> bool
{
  const auto ch0 = fchar.ch.unicode_data[0];
  return fchar.getCharWidth() != 1
      || fchar.isBitSet(FAttribute::set::fullwidth_padding)
      || ch0 == L'\n' || ch0 == L'\r' || ch0 == L'\t'
      || ch0 == L'\b' || ch0 == L'\a';
}

//----------------------------------------------------------------------
inline auto printPlain ( FTermRegion* region
                       , const FString& string ) noexcept -> int
{
  if ( ! region )
    return -1;

  constexpr auto mask = getCompareBitMask();
  const auto len = int(string.getLength());
  const int region_width  = getFullRegionWidth(region);
  const int region_height = getFullRegionHeight(region);
  const int x = region->cursor.x;
  const int y = region->cursor.y;
  const int room = region_width - x + 1;  // Characters left in this row, including column x

  if ( len <= 0 || x < 1 || y < 1 || y > region_height || len > room )
    return -1;

  static const auto& next_attribute = FVTermAttribute::getAttribute();
  FChar fchar{};
  fchar.color.data = next_attribute.color.data;
  fchar.attr.data  = next_attribute.attr.data & internal::fvtermbuf_var::attr_mask;
  fchar.setCharWidth(1);

  const bool trans_new = int(fchar.isBitSet(internal::var::print_transparent_mask));
  const auto ax = unsigned(x - 1);
  const auto ay = unsigned(y - 1);
  auto rc = region->getFCharIterator(x - 1, y - 1);
  const auto* src = string.wc_str();

  uInt cmin{~0U};
  uInt cmax{0};
  int  trans_added{0};
  int  n{0};
  bool ok{true};

  for (; n < len; ++n, ++rc)
  {
    const auto c = src[n];

    if ( c < 0x20 || c > 0x7e )  // Control, DEL or non-ASCII
    {
      ok = false;
      break;
    }

    if ( rc->ch.unicode_data[0] == c
      && rc->ch.unicode_data[1] == L'\0'
      && rc->color.data == fchar.color.data
      && (rc->attr.data & mask) == (fchar.attr.data & mask) )
    {
      continue;
    }

    const auto trans_old = int(rc->isBitSet(internal::var::print_transparent_mask));
    trans_added += trans_new - trans_old;

    // Copy invariant template first (kept in XMM registers), then set char
    *rc = fchar;
    rc->ch.unicode_data[0] = c;

    if ( cmin == ~0U )
      cmin = ax + uInt(n);

    cmax = ax + uInt(n);  // Columns increase, so the last write is the max
  }

  if ( n > 0 )
  {
    auto& line = region->changes_in_line[ay];
    line.trans_count += uInt(trans_added);

    if ( cmin != ~0U )  // At least one character changed
    {
      FVTerm::setDirty (region);
      line.xmin = std::min(line.xmin, cmin);
      line.xmax = std::max(line.xmax, cmax);
      region->changes_in_row.ymin = std::min(region->changes_in_row.ymin, ay);
      region->changes_in_row.ymax = std::max(region->changes_in_row.ymax, ay);
    }
  }

  if ( ! ok )
    return -1;

  if ( x + len > region_width )  // Line break at right margin
  {
    region->cursor.x = 1;
    region->cursor.y = ( y >= region_height ) ? y : y + 1;  // Prevent up scrolling
  }
  else
    region->cursor.x = x + len;

  return len;  // Number of printed characters, or -1 if the caller must use the general path
}

//----------------------------------------------------------------------
inline auto printWrap (FTermRegion* region, FChar_iterator& rc) -> bool
{
  bool end_of_region{false};
  const int& width  = region->size.width;
  const int& height = region->size.height;
  const int& rsh    = region->shadow.width;
  const int& bsh    = region->shadow.height;

  // Line break at right margin
  if ( region->cursor.x > width + rsh )
  {
    region->cursor.x = 1;
    region->cursor.y++;
    rc = region->getFCharIterator(region->cursor.x - 1, region->cursor.y - 1);
  }

  // Prevent up scrolling
  if ( region->cursor.y > height + bsh )
  {
    region->cursor.y--;
    rc = region->getFCharIterator(region->cursor.x - 1, region->cursor.y - 1);
    end_of_region = true;
  }

  return end_of_region;
}

//----------------------------------------------------------------------
#if defined(__GNUC__)
__attribute__((noinline))
#endif
inline auto printRegionRange ( FTermRegion* region
                             , FChar_iterator& rc
                             , FVTermBuffer::const_iterator first
                             , FVTermBuffer::const_iterator last ) noexcept -> int
{
  const int region_width = getFullRegionWidth(region);
  const int region_height = getFullRegionHeight(region);
  const int x = region->cursor.x;
  const int y = region->cursor.y;

  // Fast path covers columns x .. region_width - 1; the last column (which wraps)
  if ( x < 1 || y < 1 || x >= region_width || y > region_height )
    return 0;

  const auto max_n = std::min(region_width - x, int(last - first));
  const auto ax = unsigned(x - 1);
  const auto ay = unsigned(y - 1);
  uInt cmin{~0U};  // first changed column
  uInt cmax{0};    // last changed column
  uInt trans_added{0};
  int  n{0};

  for (; n < max_n; ++n)
  {
    const FChar& ch = first[FVTermBuffer::difference_type(n)];

    if ( isComplexChar(ch) || (*rc == ch && rc->getCharWidth() != 1) )
      break;  // Let printComplexChar() handle it

    if ( *rc != ch )
    {
      const bool trans_old = rc->isBitSet(internal::var::print_transparent_mask);
      const bool trans_new = ch.isBitSet(internal::var::print_transparent_mask);
      trans_added += uInt(int(trans_new) - int(trans_old));
      *rc = ch;
      cmin = std::min(cmin, ax + uInt(n));
      cmax = ax + uInt(n);   // Columns increase, so the last write is the max
    }

    ++rc;
  }

  if ( n == 0 )
    return 0;

  region->cursor.x = x + n;
  auto& line = region->changes_in_line[ay];
  line.trans_count += trans_added;

  if ( cmin != ~0U )  // At least one cell actually changed
  {
    FVTerm::setDirty (region);
    line.xmin = std::min(line.xmin, cmin);
    line.xmax = std::max(line.xmax, cmax);
    region->changes_in_row.ymin = std::min(region->changes_in_row.ymin, ay);
    region->changes_in_row.ymax = std::max(region->changes_in_row.ymax, ay);
  }

  return n;
}

//----------------------------------------------------------------------
inline auto printCharacterOnCoordinate ( FTermRegion* region
                                       , const FChar_iterator& rc
                                       , const FChar& ch ) noexcept -> std::size_t
{
  const auto ax = unsigned(region->cursor.x - 1);
  const auto ay = unsigned(region->cursor.y - 1);

  if ( *rc == ch )  // compare with an overloaded operator
    return rc->getCharWidth();

  const bool trans_old = rc->isBitSet(internal::var::print_transparent_mask);
  const bool trans_new = ch.isBitSet(internal::var::print_transparent_mask);
  const auto trans_changed = int(trans_new) - int(trans_old);

  if ( trans_changed != 0 )
    region->changes_in_line[ay].trans_count += uInt(trans_changed);

  // copy character to region
  *rc = ch;

  auto current_width = uInt8(rc->getCharWidth());

  if ( current_width == 0 )
  {
    const auto new_char_width = getColumnWidth(rc->ch[0]);

    if ( new_char_width == 0 )
      return 0;

    addColumnWidth(*rc, new_char_width);  // Add column width
    current_width = uInt8(new_char_width);
  }

  region->updateRegionChanges (ax, ay, current_width);
  return current_width;
}

//----------------------------------------------------------------------
inline void clearRegionWithShadow (FTermRegion* region, const FChar& fillchar) noexcept
{
  FChar t_char = fillchar;
  t_char.ch[0] = L'\0';
  t_char.setBit(FAttribute::set::transparent);
  t_char.setCharWidth(0);
  const auto total_width = getFullRegionWidth(region);
  auto region_pos = region->data.begin();
  auto shadow_begin = region->data.begin() + region->size.width;

  for (auto y{0}; y < region->size.height; y++)
  {
    // Clear region
    std::fill (region_pos, region_pos + region->size.width, fillchar);
    // Make right shadow transparent
    std::fill (shadow_begin, shadow_begin + region->shadow.width, t_char);
    region_pos += total_width;
    shadow_begin += total_width;
  }

  // Make bottom shadow transparent
  region_pos = region->data.begin() + (total_width * region->size.height);

  for (auto y{0}; y < region->shadow.height; y++)
  {
    std::fill (region_pos, region_pos + total_width, t_char);
    region_pos += total_width;
  }
}

}  // namespace finalcut

#endif  // FVTERM_FUNCTIONS_H

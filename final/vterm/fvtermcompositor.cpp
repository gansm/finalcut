/***********************************************************************
* fvtermcompositor.cpp - Composes regions into the virtual terminal    *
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

#include <algorithm>

#include "final/vterm/fvtermcompositor.h"
#include "final/vterm/fvterm_functions.h"
#include "final/vterm/fvterm.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FVTermCompositor
//----------------------------------------------------------------------

auto FVTermCompositor::isCovered ( const FPoint& pos
                                 , const FTermRegion* region ) const noexcept -> CoveredState
{
  // Determines the covered state for the given position

  const auto* vterm_win_list{FVTerm::getWindowList ()};

  if ( ! region || ! vterm_win_list || vterm_win_list->empty()
    || vterm_win_list->back()->getVWin() == region )  // Top window can't be covered
    return CoveredState::None;

  const auto pos_x = pos.getX();
  const auto pos_y = pos.getY();

  auto is_covered{CoveredState::None};  // Initial state: no coverage
  bool found{ region == owner.vdesktop.get() };

  for (const auto& vterm_obj : *vterm_win_list)  // Iteration through window list
  {
    const auto* win = vterm_obj->getVWin();

    if ( ! win || ! win->visible )
      continue;

    if ( ! found )  // Check if we've found the target region yet
    {
      found = ( region == win );
      continue;
    }

    const int win_x_min = win->position.x;
    const int win_y_min = win->position.y;

    if ( pos_x < win_x_min || pos_y < win_y_min )
      continue;

    const int current_height = win->minimized ? win->min_size.height
                                              : getFullRegionHeight(win);
    const int win_x_max = win_x_min + getFullRegionWidth(win);
    const int win_y_max = win_y_min + current_height;

    if ( pos_x >= win_x_max || pos_y >= win_y_max )
      continue;

    // Position is covered by this window - check for transparency
    const auto delta_x = pos_x - win->position.x;
    const auto delta_y = pos_y - win->position.y;
    const auto width = getFullRegionWidth(win);
    const auto index = unsigned(delta_y) * unsigned(width) + unsigned(delta_x);
    const auto& character = win->data[index];

    if ( character.isBitSet(FAttribute::set::transparent) )
      continue;

    if ( character.isBitSet(FAttribute::set::color_overlay) )  // Color overlay = half covered
      is_covered = CoveredState::Half;  // Mark as partially covered
    else
      return CoveredState::Full;  // Fully covered
  }

  return is_covered;
}

//----------------------------------------------------------------------
void FVTermCompositor::passChangesToOverlap (const FTermRegion* region) const
{
  const auto* vterm_win_list = FVTerm::getWindowList ();

  if ( ! region || ! vterm_win_list || vterm_win_list->empty() )
    return;

  processOverlappingWindows (region, *vterm_win_list);
}

//----------------------------------------------------------------------
inline void FVTermCompositor::processOverlappingWindows ( const FTermRegion* region
                                                        , const FVTermList& vterm_win_list ) const
{
  bool found{false};

  if ( ! region )
    return;

  for (const auto& vterm_obj : vterm_win_list)
  {
    auto* win = vterm_obj->getVWin();

    if ( found && win && win->visible && win->isOverlapped(region) )
    {
      // Pass changes to the found window
      passChangesToOverlappingWindow (win, region);
    }

    if ( region == win )
      found = true;
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::passChangesToOverlappingWindow ( FTermRegion* win
                                                             , const FTermRegion* region ) const noexcept
{
  FVTerm::setDirty (win);

  // Boundaries
  const int win_y_min = win->position.y;
  const int win_height = win->minimized ? win->min_size.height : getFullRegionHeight(win);
  const int win_y_max = win_y_min + win_height - 1;
  const int region_y_min = region->position.y;
  const int region_height = region->minimized ? region->min_size.height : getFullRegionHeight(region);
  const int region_y_max = region_y_min + region_height - 1;
  const int vterm_y_max = owner.vterm->size.height - 1;

  // Calculate start and end line
  const int y_start = calculateStartCoordinate (region_y_min, win_y_min);
  const int y_end = calculateEndCoordinate (vterm_y_max, region_y_max, win_y_min, win_y_max);

  for (auto y{y_start}; y <= y_end; y++)  // Line loop
  {
    passChangesToOverlappingWindowLine (win, y, region);
  }

  win->changes_in_row = {uInt(y_start), uInt(y_end)};
}

//----------------------------------------------------------------------
inline void FVTermCompositor::passChangesToOverlappingWindowLine ( FTermRegion* win
                                                                 , int y
                                                                 , const FTermRegion* region ) const noexcept
{
  // Boundaries
  const int win_x_min = win->position.x;
  const int win_x_max = win_x_min + getFullRegionWidth(win) - 1;
  const int region_x_min = region->position.x;
  const int region_x_max = region_x_min + getFullRegionWidth(region) - 1;
  const int vterm_x_max = owner.vterm->size.width - 1;

  // Calculate start and end position
  const int x_start = calculateStartCoordinate (region_x_min, win_x_min);
  const int x_end = calculateEndCoordinate (vterm_x_max, region_x_max, win_x_min, win_x_max);

  // Sets the new change boundaries
  auto& line_changes = win->changes_in_line[unsigned(y)];
  line_changes.xmin = uInt(std::min(int(line_changes.xmin), x_start));
  line_changes.xmax = uInt(std::max(int(line_changes.xmax), x_end));
}

//----------------------------------------------------------------------
void FVTermCompositor::updateVTerm() const
{
  // Updates the character data from all regions to VTerm

  static const auto& init_object = FVTerm::getGlobalFVTermInstance ();

  if ( init_object->active_changes_count == 0 )
    return;

  updateVTermDesktop();

  if ( ! owner.vterm_window_list || owner.vterm_window_list->empty() )
    return;

  for (const auto& vterm_obj : *owner.vterm_window_list)  // List from bottom to top
  {
    auto v_win = vterm_obj->getVWin();

    if ( ! (v_win && v_win->visible && v_win->layer > 0) )
      continue;

    updateVTermWindow(v_win);
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::updateVTermDesktop() const
{
  if ( ! hasPendingUpdates(owner.vdesktop.get()) )
    return;

  addLayer(owner.vdesktop.get());  // Add vdesktop changes to vterm
  FVTerm::setDirty (owner.vdesktop.get(), false);
}

//----------------------------------------------------------------------
inline void FVTermCompositor::updateVTermWindow (FTermRegion* v_win) const
{
  if ( hasPendingUpdates(v_win) )
  {
    passChangesToOverlap(v_win);
    addLayer(v_win);  // Add v_win changes to vterm
    FVTerm::setDirty (v_win, false);
  }
  else if ( hasChildRegionChanges(v_win) )
  {
    passChangesToOverlap(v_win);
    addLayer(v_win);  // and call the child region processing handler there
    clearChildRegionChanges(v_win);
  }
}

//----------------------------------------------------------------------
inline auto FVTermCompositor::computeLayerGeometry (const FTermRegion* region) const noexcept -> LayerGeometry
{
  // Compute the geometry values used throughout the rendering process

  const auto region_x = region->position.x;
  const auto region_y = region->position.y;
  const auto vterm_width = owner.vterm->size.width;
  const auto vterm_height = owner.vterm->size.height;
  const auto height = region->minimized ? region->min_size.height : getFullRegionHeight(region);

  return LayerGeometry
  {
    region_x,
    region_y,
    std::max(0, -region_x),
    vterm_width,
    vterm_height,
    std::max(region_x, 0),
    getFullRegionWidth(region),
    height,
    vterm_width - region_x - 1,
    // Calculate actual rendering range (clipped to vterm)
    std::max(0, -region_y),
    std::min(vterm_height - region_y, height)
  };
}

//----------------------------------------------------------------------
inline auto FVTermCompositor::isLayerOutsideVTerm (const LayerGeometry& geo) const noexcept -> bool
{
  if ( geo.region_y >= geo.vterm_height )
    return false;

  if ( geo.ax >= geo.vterm_width )
    return false;

  if ( geo.region_y + geo.height <= 0 )
    return false;

  return true;
}

//----------------------------------------------------------------------
inline void FVTermCompositor::buildLineChangeBatch ( const FTermRegion* region
                                                   , const LayerGeometry& geo
                                                   , FLineChangesBatch& batch ) const noexcept
{
  int prev_xmin{-1};
  int prev_xmax{-1};
  NoTrans prev_has_no_trans{NoTrans::Undefined};

  auto line_changes = region->changes_in_line.begin() + geo.y_start;

  for (auto y{geo.y_start}; y < geo.y_end; y++)  // Line loop
  {
    const auto line_xmin_raw = int(line_changes->xmin);
    const auto line_xmax_raw = int(line_changes->xmax);

    if ( line_xmin_raw > line_xmax_raw )
    {
      ++line_changes;
      prev_xmin = -1;
      prev_xmax = -1;
      prev_has_no_trans = NoTrans::Undefined;
      continue;
    }

    const auto line_xmin = std::max(line_xmin_raw, geo.ol);
    const auto line_xmax = std::min(line_xmax_raw, geo.xmax_inside_vterm);

    if ( line_xmin > line_xmax )
    {
      ++line_changes;
      prev_xmin = -1;
      prev_xmax = -1;
      prev_has_no_trans = NoTrans::Undefined;
      continue;
    }

    const auto has_no_trans = line_changes->trans_count == 0
                            ? NoTrans::Set
                            : NoTrans::Unset;
    ++line_changes;

    if ( prev_xmin == line_xmin
      && prev_xmax == line_xmax
      && prev_has_no_trans == has_no_trans )
    {
      batch.back().count++;
      continue;
    }

    batch.push_back({1, y, line_xmin, line_xmax, has_no_trans});
    prev_xmin = line_xmin;
    prev_xmax = line_xmax;
    prev_has_no_trans = has_no_trans;
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::applyLineBatch ( FTermRegion* region
                                             , const LayerGeometry& geo
                                             , const FLineChangesBatch& batch ) const noexcept
{
  for (const auto& line : batch)
  {
    const auto line_xmin = line.xmin;
    const auto line_xmax = line.xmax;
    const auto has_no_trans = line.has_no_transparency == NoTrans::Set;
    const auto tx = geo.region_x + line_xmin;  // Global terminal x-position
    const int length = line_xmax - line_xmin + 1;

    // Process all lines in batch with same operation
    for (int i = 0; i < line.count; ++i)
    {
      const auto y = line.ypos + i;
      auto line_changes = region->changes_in_line.begin() + y;
      const auto ty = geo.region_y + y;  // Global terminal y-position
      const auto region_line_offset = y * geo.width + line_xmin;
      const auto vterm_line_offset = ty * geo.vterm_width + tx;
      auto rc = region->data.begin() + region_line_offset;      // Region character
      auto tc = owner.vterm->data.begin() + vterm_line_offset;  // Terminal character

      if ( has_no_trans )
      {
        // Line has only covered characters
        putRegionLine (*rc, *tc, length);
      }
      else
      {
        // Line with hidden and transparent characters
        addRegionLineWithTransparency (rc, tc, length);
      }

      auto vterm_changes = owner.vterm->changes_in_line.begin() + ty;
      const auto tx_start = uInt(tx);
      const auto tx_end   = uInt(std::min( geo.ax + line_xmax
                                         , geo.vterm_width - 1 ));
      vterm_changes->xmin = std::min(vterm_changes->xmin, tx_start);
      vterm_changes->xmax = std::max(vterm_changes->xmax, tx_end);

      line_changes->xmin = uInt(geo.width);
      line_changes->xmax = 0;
      ++line_changes;
    }
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::updateVTermChangesFromBatch ( const LayerGeometry& geo
                                                          , FLineChangesBatch& batch ) const noexcept
{
  const auto& first = batch.front();
  const auto& last  = batch.back();
  const auto begin = uInt(geo.region_y + first.ypos - geo.y_start);
  const auto end = uInt(geo.region_y + last.ypos + last.count - 1 - geo.y_start);

  auto& changes_in_row = owner.vterm->changes_in_row;
  changes_in_row.ymin = std::min(changes_in_row.ymin, begin);
  changes_in_row.ymax = std::max(changes_in_row.ymax, end);
  FVTerm::setDirty (owner.vterm.get());
}

//----------------------------------------------------------------------
void FVTermCompositor::callPreprocessingHandler (const FTermRegion* region) const
{
  // Call preprocessing handler

  if ( ! region || region->preproc_list.empty() )
    return;

  for (const auto& pcall : region->preproc_list)
  {
    // call the preprocessing handler
    const auto& preprocessingHandler = pcall->function;
    preprocessingHandler();
  }
}

//----------------------------------------------------------------------
auto FVTermCompositor::hasChildRegionChanges (const FTermRegion* region) const -> bool
{
  if ( ! region || region->preproc_list.empty() )
    return false;

  return std::any_of ( region->preproc_list.cbegin()
                     , region->preproc_list.cend()
                     , [] (const auto& pcall) noexcept
                       {
                         return pcall->instance
                             && pcall->instance->child_print_region
                             && pcall->instance->child_print_region->has_changes;
                       }
                     );
}

//----------------------------------------------------------------------
void FVTermCompositor::clearChildRegionChanges (const FTermRegion* region) const
{
  if ( ! region || region->preproc_list.empty() )
    return;

  for (const auto& pcall : region->preproc_list)
  {
    if ( pcall->instance && pcall->instance->child_print_region )
      FVTerm::setDirty (pcall->instance->child_print_region, false);
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::putMultiLayerRegionLine ( FChar_iterator dst_char
                                                      , const int length
                                                      , const FPoint& pos ) const noexcept
{
  // This function requires buffer_mutex. The caller must lock it

  if ( length == 0 )
    return;

  if ( owner.overlay_search_buffer.size() < std::size_t(length) )  // Resize only if needed
    owner.overlay_search_buffer.resize(std::size_t(length));

  auto search_buffer = owner.overlay_search_buffer.begin();
  std::fill_n(search_buffer, length, SearchState::start);

  const auto term_x = pos.getX();
  const auto term_y = pos.getY();

  owner.overlay_line_buffer.clear();  // Clear buffer

  for (const auto* win : owner.covered_regions_buffer)
  {
    // Precalculate window boundaries
    const int current_height = win->minimized ? win->min_size.height
                                              : getFullRegionHeight(win);
    const int x_min = win->position.x;
    const int x_max = x_min + getFullRegionWidth(win);
    const int y_min = win->position.y;
    const int y_max = y_min + current_height;

    // Early rejection if the line is completely outside the window
    if ( term_y < y_min
      || term_y >= y_max
      || term_x >= x_max
      || term_x + length <= x_min )
      continue;

    // Precalculate array indexing values for getFChar
    const auto x = term_x - x_min;
    const auto y = term_y - y_min;
    const auto width = getFullRegionWidth(win);
    const auto index = y * width + x;

    // Calculate the intersection of the line with the window
    const auto start_idx = std::max(0, x_min - term_x);
    const auto end_idx = std::min(length, x_max - term_x);

    // Store pre-calculated region line data
    owner.overlay_line_buffer.push_back
    (
      { win->data.begin(), index, start_idx, end_idx }
    );
  }

  for (const auto& line : owner.overlay_line_buffer)
  {
    auto offset = line.start_idx + line.offset;
    auto win_char = line.iter + offset;
    auto dst = dst_char + line.start_idx;

    // Process only the intersecting part of the line
    for ( std::ptrdiff_t idx{line.start_idx};
          idx < line.end_idx;
          ++idx, ++win_char, ++dst )
    {
      processCharState (*(search_buffer + idx), *win_char, *dst);
    }
  }
}

//----------------------------------------------------------------------
inline void FVTermCompositor::processCharState ( SearchState& char_search
                                               , const FChar& win_char
                                               , FChar& dst) const noexcept
{
  if ( char_search == SearchState::ready )
    return;

  const auto transparency = win_char.attr.data
                          & internal::var::transparent_mask;

  if ( transparency == FAttribute::set::transparent )  // Transparent
  {
    if ( char_search == SearchState::start )
      char_search = SearchState::printable;

    return;
  }

  if ( transparency == FAttribute::set::color_overlay )  // Color overlay
  {
    if ( char_search == SearchState::background )
    {
      inheritBackground(win_char, dst);
      char_search = SearchState::ready;
    }
    else if ( char_search != SearchState::overlay )
    {
      std::memcpy (&dst, &win_char, sizeof(FChar));
      char_search = SearchState::overlay;
    }

    return;
  }

  if ( transparency == FAttribute::set::inherit_background )  // Inherit background color
  {
    if ( char_search == SearchState::overlay )
    {
      applyColorOverlay(win_char, dst);
      char_search = SearchState::ready;
    }
    else if ( char_search != SearchState::background )
    {
      std::memcpy (&dst, &win_char, sizeof(FChar));
      char_search = SearchState::background;
    }

    return;
  }

  // transparency = 0
  if ( char_search == SearchState::overlay )  // Color overlay
  {
    applyColorOverlay(win_char, dst);
  }
  else if ( char_search == SearchState::background )  // Inherit background color
  {
    inheritBackground(win_char, dst);
  }
  else  // Non-transparent
  {
    std::memcpy (&dst, &win_char, sizeof(FChar));
  }

  char_search = SearchState::ready;
}

//----------------------------------------------------------------------
inline auto hasUniformTransparency ( const std::array<bool, 4>& trans_data
                                   , const bool expected ) noexcept -> bool
{
  return trans_data[0] == expected
      && trans_data[1] == expected
      && trans_data[2] == expected
      && trans_data[3] == expected;
}

//----------------------------------------------------------------------
inline void FVTermCompositor::advanceRegionChar ( RegionRenderContext& ctx
                                                , const bool is_transparent
                                                , FChar_const_iterator& current_char ) const
{
  if ( is_transparent == ctx.is_region_transparent )
    ++ctx.region_count;
  else
    processAndFlushRegion(ctx, is_transparent, current_char);

  ++current_char;
}

//----------------------------------------------------------------------
inline void FVTermCompositor::putRegionLineWithTransparency ( RegionRenderContext& ctx
                                                            , const int length ) const
{
  // This function requires buffer_mutex. The caller must lock it

  if ( length < 1 )
    return;

  ctx.is_region_transparent = isFCharTransparent(*ctx.region_start);
  ctx.region_count = 1;

  const auto end_char = ctx.region_start + length;
  auto current_char = ctx.region_start + 1;
  const auto unroll_end = end_char - 3;

  while ( current_char < unroll_end )  // Main unrolled loop
  {
    const std::array<bool, 4> trans_data
    {{
      isFCharTransparent(*current_char),
      isFCharTransparent(*(current_char + 1)),
      isFCharTransparent(*(current_char + 2)),
      isFCharTransparent(*(current_char + 3))
    }};

    if ( hasUniformTransparency(trans_data, ctx.is_region_transparent) )
    {
      ctx.region_count += 4;
      current_char += 4;
      continue;
    }

    for (uInt i = 0; i < 4; ++i)
      advanceRegionChar(ctx, trans_data[i], current_char);
  }

  while ( current_char < end_char )  // Process remaining characters (tail)
  {
    advanceRegionChar(ctx, isFCharTransparent(*current_char), current_char);
  }

  // Handle the final region
  if ( ctx.is_region_transparent || ctx.line_covered )
    putMultiLayerRegionLine (ctx.dst_char, ctx.region_count, ctx.pos);
  else
    putRegionLine (*ctx.region_start, *ctx.dst_char, ctx.region_count);
}

//----------------------------------------------------------------------
inline void FVTermCompositor::processAndFlushRegion ( RegionRenderContext& ctx
                                                    , bool next_char_transparent
                                                    , FChar_const_iterator current_char ) const
{
  // Process completed region
  if ( ctx.is_region_transparent || ctx.line_covered )
  {
    putMultiLayerRegionLine(ctx.dst_char, ctx.region_count, ctx.pos);
  }
  else
  {
    putRegionLine(*ctx.region_start, *ctx.dst_char, ctx.region_count);
  }

  ctx.pos.x_ref() += ctx.region_count;
  ctx.dst_char += ctx.region_count;

  // Reset for the next region
  ctx.is_region_transparent = next_char_transparent;
  ctx.region_start = current_char;
  ctx.region_count = 1;
}

//----------------------------------------------------------------------
inline void FVTermCompositor::addVDesktopToListIfExists (FTermRegionList& list) const
{
  // Adds the virtual desktop region, if it exists

  if ( owner.vdesktop )
    list.push_back(owner.vdesktop.get());
}

//----------------------------------------------------------------------
inline void FVTermCompositor::determineCoveredRegions (FTermRegion* src) const
{
  // This function requires buffer_mutex. The caller must lock it

  const auto* vterm_win_list = FVTerm::getWindowList ();
  owner.covered_regions_buffer.clear();
  resetLineCoveredState(src);

  if ( ! vterm_win_list || vterm_win_list->empty() )
  {
    addVDesktopToListIfExists(owner.covered_regions_buffer);
    return;
  }

  const auto end = vterm_win_list->crend();
  const auto src_layer = src->layer;

  // Regions from top to bottom
  for (auto iter = vterm_win_list->crbegin(); iter < end; ++iter)
  {
    const auto& vterm_obj = *iter;

    if ( ! vterm_obj )
      continue;

    const auto* win = vterm_obj->getVWin();

    if ( ! win || ! win->visible || win->layer < 1
      || ! win->isOverlapped(src) )
      continue;

    owner.covered_regions_buffer.push_back(win);

    if ( win->layer <= src_layer )
      continue;

    determineLineCoveredState(win, src);
  }

  addVDesktopToListIfExists(owner.covered_regions_buffer);
}

//----------------------------------------------------------------------
void FVTermCompositor::addLayer (FTermRegion* region) const noexcept
{
  // Transmit changes in region to the virtual terminal (add layer to vterm)

  if ( ! region || ! region->visible )
    return;

  // Compute geometry and decide early whether to render
  LayerGeometry geometry = computeLayerGeometry(region);

  // Early exit if region is completely outside vterm
  if ( ! isLayerOutsideVTerm(geometry) )
    return;

  // Call the preprocessing handler methods (child region change handling)
  callPreprocessingHandler(region);

  // Create a stack by combining identical rows in sequence
  std::lock_guard<std::mutex> line_changes_batch_lock(owner.line_changes_batch_mutex);
  owner.line_changes_batch.clear();  // Clear buffer
  buildLineChangeBatch(region, geometry, owner.line_changes_batch);

  if ( ! owner.line_changes_batch.empty() )
  {
    // Apply the batches to vterm data
    applyLineBatch(region, geometry, owner.line_changes_batch);

    // Update the range of changed rows and the cursor on vterm
    updateVTermChangesFromBatch(geometry, owner.line_changes_batch);
  }

  owner.updateVTermCursor (region);
  FVTerm::setDirty (region, false);
}

//----------------------------------------------------------------------
void FVTermCompositor::copyRegion ( FTermRegion* dst, const FPoint& pos
                                  , FTermRegion* src ) const noexcept
{
  // Copies the src region to the dst region position

  if ( ! dst || ! src )
    return;

  const auto dst_is_vterm = bool( dst == owner.vterm.get() );
  const int src_width = getFullRegionWidth(src);
  const int dst_width = getFullRegionWidth(dst);
  const int src_height = src->minimized
                       ? src->min_size.height
                       : getFullRegionHeight(src);
  const int pos_x = pos.getX();
  const int pos_y = pos.getY();
  const int ax = std::max(1, pos_x) - 1;
  const int ay = std::max(1, pos_y) - 1;
  const int ol = std::max(0, 1 - pos_x);  // outside left
  const int ot = std::max(0, 1 - pos_y);  // outside top
  const int y_end = std::min(dst->size.height - ay, src_height - ot);
  const int length = std::min(dst->size.width - ax, src_width - ol);

  if ( length < 1 || y_end < 1 )
    return;

  auto src_changes = src->changes_in_line.cbegin();
  auto dst_changes = dst->changes_in_line.begin() + ay;
  auto sc = src->data.cbegin() + (src_width * ot) + ol;  // src character ptr
  auto dc = dst->data.begin() + (dst_width * ay) + ax;  // dst character ptr

  // Protect: covered_regions_buffer, overlay_search_buffer,
  //          and overlay_line_buffer
  std::lock_guard<std::mutex> buffers_lock(owner.buffer_mutex);

  if ( dst_is_vterm )  // dst is the virtual terminal
    determineCoveredRegions(src);

  const auto x_max = uInt(ax + length - 1);
  const auto y_max = uInt(ay + y_end - 1);

  for (int y{0}; y < y_end; y++)  // line loop
  {
    if ( dst_is_vterm && src_changes->trans_count > 0 )
    {
      // Line with hidden and transparent characters
      RegionRenderContext ctx{ sc, dc, 1, {ax, ay + y}, false
                             , src_changes->covered };
      putRegionLineWithTransparency(ctx, length);
    }
    else
    {
      // Line has only covered characters
      putRegionLine (*sc, *dc, length);
    }

    dst_changes->xmin = std::min(dst_changes->xmin, uInt(ax));
    dst_changes->xmax = std::max(dst_changes->xmax, x_max);
    ++src_changes;
    ++dst_changes;
    sc += src_width;
    dc += dst_width;
  }

  dst->changes_in_row.ymin = std::min(dst->changes_in_row.ymin, uInt(ay));
  dst->changes_in_row.ymax = std::max(dst->changes_in_row.ymax, y_max);
  FVTerm::setDirty (dst);
}

}  // namespace finalcut

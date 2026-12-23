/***********************************************************************
* fvterm_region.cpp - Region management and layering                   *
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

#include "final/output/tty/ftermoutput.h"
#include "final/vterm/fvtermcompositor.h"
#include "final/vterm/fvterm_functions.h"
#include "final/vterm/fvterm.h"
#include "final/vterm/fvtermpainter.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FVTerm
//----------------------------------------------------------------------

// public methods of FVTerm
//----------------------------------------------------------------------
void FVTerm::clearRegion (wchar_t fillchar)
{
  clearRegion (vwin.get(), fillchar);
}

//----------------------------------------------------------------------
void FVTerm::createVDesktop (const FSize& size) noexcept
{
  // Initialize virtual desktop region

  const FRect box{0, 0, size.getWidth(), size.getHeight()};
  vdesktop = createRegion(box);
  vdesktop->visible = true;
}

//----------------------------------------------------------------------
void FVTerm::createVTerm (const FSize& size) noexcept
{
  // Initialize virtual terminal

  const FRect box{0, 0, size.getWidth(), size.getHeight()};
  vterm = createRegion(box);
  vterm_old = createRegion(box);
}

//----------------------------------------------------------------------
void FVTerm::resizeVTerm (const FSize& size) const noexcept
{
  // Resize virtual terminal

  const FRect box{0, 0, size.getWidth(), size.getHeight()};
  resizeRegion (box, vterm.get());
  resizeRegion (box, vterm_old.get());
}


// protected methods of FVTerm
//----------------------------------------------------------------------
auto FVTerm::createRegion (const FShadowBox& shadowbox) -> std::unique_ptr<FTermRegion>
{
  // initialize virtual window

  auto region = std::make_unique<FTermRegion>();
  region->setOwner<FVTerm*>(this);
  region->encoding = foutput->getEncoding();
  resizeRegion (shadowbox, region.get());
  return region;
}

//----------------------------------------------------------------------
auto FVTerm::createRegion (const FRect& box) -> std::unique_ptr<FTermRegion>
{
  // initialize virtual window

  const auto no_shadow = FSize(0, 0);
  return createRegion ({box, no_shadow});
}

//----------------------------------------------------------------------
void FVTerm::resizeRegion ( const FShadowBox& shadowbox
                          , FTermRegion* region ) const
{
  // Resize the virtual window to a new size

  const bool region_valid = isRegionValid(shadowbox.box);
  assert ( region_valid );
  static_cast<void>(region_valid);

  if ( ! region )
    return;

  if ( isSizeEqual(region, shadowbox.box, shadowbox.shadow) )
  {
    region->position.x = shadowbox.box.getX();
    region->position.y = shadowbox.box.getY();
    return;  // Move only
  }

  const auto full_width  = shadowbox.box.getWidth()
                         + shadowbox.shadow.getWidth();
  const auto full_height = shadowbox.box.getHeight()
                         + shadowbox.shadow.getHeight();

  if ( ! tryResizeRegion(region, full_width, full_height) )
    return;

  updateRegionProperties (region, shadowbox.box, shadowbox.shadow);
  // Set default FChar in region
  resetTextRegionToDefault (region, { FSize{full_width, full_height} });
}

//----------------------------------------------------------------------
void FVTerm::resizeRegion (const FRect& box, FTermRegion* region) const
{
  // Resize the virtual window to a new size

  const auto no_shadow = FSize(0, 0);
  resizeRegion ({box, no_shadow}, region);
}

//----------------------------------------------------------------------
void FVTerm::restoreVTerm (const FRect& box) const noexcept
{
  if ( ! vterm || box.getWidth() == 0 || box.getHeight() == 0 )
    return;

  const auto* vterm_win_list = getWindowList();

  if ( ! vterm_win_list || vterm_win_list->empty() )
    return;

  const FSize vterm_size{ static_cast<std::size_t>(vterm->size.width)
                        , static_cast<std::size_t>(vterm->size.height) };

  if ( vdesktop && vdesktop->reprint(box, vterm_size) )
    addLayer(vdesktop.get());

  for (const auto& vterm_obj : *vterm_win_list)
  {
    if ( ! vterm_obj )
      continue;

    auto* win = vterm_obj->getVWin();

    if ( win && win->visible && win->layer > 0 && win->reprint(box, vterm_size) )
      addLayer(win);
  }
}

//----------------------------------------------------------------------
void FVTerm::getRegion (const FPoint& pos, FTermRegion* region) const noexcept
{
  // Copies a block from the virtual terminal position to the given region

  if ( ! region )
    return;

  const int ax = pos.getX() - 1;
  const int ay = pos.getY() - 1;

  if ( ax < 0 || ay < 0 )
    return;

  const int y_end  = std::min(vterm->size.height - ay, region->size.height);
  const int length = std::min(vterm->size.width - ax, region->size.width);
  const auto region_width = getFullRegionWidth(region);
  const auto vterm_width = getFullRegionWidth(vterm.get());
  auto line_changes = region->changes_in_line.begin();
  auto rc = region->data.begin();  // Region character
  auto tc = vterm->data.cbegin() + (ay * vterm_width);  // Terminal character

  for (auto y{0}; y < y_end; y++)  // line loop
  {
    putRegionLine (*(tc + unsigned(ax)), *rc, length);
    line_changes->xmin = 0;
    line_changes->xmax = uInt(length - 1);
    ++line_changes;
    rc += region_width;
    tc += vterm_width;
  }

  auto& changes_in_row = region->changes_in_row;
  changes_in_row.ymin = 0;
  changes_in_row.ymax = std::max(changes_in_row.ymax, uInt(y_end - 1));
}

//----------------------------------------------------------------------
void FVTerm::getRegion (const FRect& box, FTermRegion* region) const noexcept
{
  // Copies a block from the virtual terminal rectangle to the given region

  if ( ! region )
    return;

  int x = box.getX() - 1;
  int y = box.getY() - 1;
  int dx = x - region->position.x;
  int dy = y - region->position.y;
  auto w = std::min(region->size.width - dx, int(box.getWidth()));
  auto h = std::min(region->size.height - dy, int(box.getHeight()));

  if ( x < 0 || y < 0 )
    return;

  if ( dx < 0 ) { w += dx; x -= dx; dx = 0; }
  if ( dy < 0 ) { h += dy; y -= dy; dy = 0; }
  const int y_end = std::min(vterm->size.height - y, h);
  const int length = std::min(vterm->size.width - x, w);
  const auto region_width = getFullRegionWidth(region);
  const auto vterm_width = getFullRegionWidth(vterm.get());
  auto rc = region->data.begin() + (dy * region_width);  // Region character
  auto tc = vterm->data.cbegin() + (y * vterm_width);  // Terminal character

  if ( length < 1 )
    return;

  auto line_changes = region->changes_in_line.begin() + dy;

  for (auto line{0}; line < y_end; line++)  // line loop
  {
    putRegionLine (*(tc + x), *(rc + dx), length);
    line_changes->xmin = std::min(line_changes->xmin, uInt(dx));
    line_changes->xmax = std::max(line_changes->xmax, uInt(dx + length - 1));
    ++line_changes;
    rc += region_width;
    tc += vterm_width;
  }

  auto& changes_in_row = region->changes_in_row;
  changes_in_row.ymin = 0;
  changes_in_row.ymax = std::max(changes_in_row.ymax, uInt(y_end - 1));
}

//----------------------------------------------------------------------
void FVTerm::addLayer (FTermRegion* region) const noexcept
{
  const FVTermCompositor compositor{*this};
  compositor.addLayer (region);
}

//----------------------------------------------------------------------
void FVTerm::putRegion (const FPoint& pos, FTermRegion* region) const noexcept
{
  // Copies the given region block to the virtual terminal position

  if ( ! region || ! region->visible )
    return;

  copyRegion (vterm.get(), pos, region);
}

//----------------------------------------------------------------------
void FVTerm::copyRegion ( FTermRegion* dst, const FPoint& pos
                        , FTermRegion* src ) const noexcept
{
  const FVTermCompositor compositor{*this};
  compositor.copyRegion (dst, pos, src);
}

//----------------------------------------------------------------------
void FVTerm::determineWindowLayers() noexcept
{
  // Determination of the window layer for all virtual windows

  const auto* vterm_win_list = getWindowList();

  if ( ! vterm_win_list || vterm_win_list->empty() )
    return;

  const auto& begin = vterm_win_list->cbegin();
  const auto& end = vterm_win_list->cend();
  auto iter = begin;

  while ( iter != end )
  {
    (*iter)->getPrintRegion()->layer = int(std::distance(begin, iter) + 1);
    ++iter;
  }
}

//----------------------------------------------------------------------
void FVTerm::scrollRegionForward (FTermRegion* region)
{
  // Scrolls the entire region on line up

  if ( ! region || region->size.height <= 1 )
    return;

  const int y_max = region->size.height - 1;
  const int x_max = region->size.width - 1;
  auto line_changes = region->changes_in_line.begin();
  const auto region_width = getFullRegionWidth(region);
  auto sc = region->data.cbegin() + region_width;  // source character
  auto dc = region->data.begin();  // destination character

  for (auto y{0}; y < y_max; y++)
  {
    putRegionLine (*sc, *dc, region->size.width);
    line_changes->xmin = 0;
    line_changes->xmax = uInt(x_max);
    ++line_changes;
    sc += region_width;
    dc += region_width;
  }

  // insert a new line below
  const auto& lc = region->getFChar(x_max, region->size.height - 2);  // last character
  nc.color.data = lc.color.data;
  nc.attr = lc.attr;
  nc.ch[0] = L' ';
  nc.ch[1] = L'\0';
  dc = region->data.begin() + (region_width * y_max);  // destination character
  std::fill (dc, dc + region->size.width, nc);
  auto new_line_changes = region->changes_in_line.begin() + y_max;
  new_line_changes->xmin = 0;
  new_line_changes->xmax = uInt(x_max);
  region->changes_in_row = {0, uInt(y_max)};
  setDirty(region);

  if ( region == vdesktop.get() )
    scrollTerminalForward();  // Scrolls the terminal up one line
}

//----------------------------------------------------------------------
void FVTerm::scrollRegionReverse (FTermRegion* region)
{
  // Scrolls the entire region one line down

  if ( ! region || region->size.height <= 1 )
    return;

  const int y_max = region->size.height - 1;
  const int x_max = region->size.width - 1;
  auto line_changes = region->changes_in_line.begin() + y_max;
  const auto region_width = getFullRegionWidth(region);
  auto sc = region->data.cbegin() + (region_width * (y_max - 1));  // source character
  auto dc = region->data.begin() + (region_width * y_max);  // destination character

  for (auto y = y_max; y > 0; y--)
  {
    putRegionLine (*sc, *dc, region->size.width);
    line_changes->xmin = 0;
    line_changes->xmax = uInt(x_max);
    --line_changes;
    sc -= region_width;
    dc -= region_width;
  }

  // insert a new line above
  const auto& lc = region->getFChar(0, 1);  // last character
  nc.color.data = lc.color.data;
  nc.attr = lc.attr;
  nc.ch[0] = L' ';
  nc.ch[1] = L'\0';
  dc = region->data.begin();  // destination character
  std::fill (dc, dc + region->size.width, nc);
  auto new_line_changes = region->changes_in_line.begin() + y_max;
  new_line_changes->xmin = 0;
  new_line_changes->xmax = uInt(x_max);
  region->changes_in_row = {0, uInt(y_max)};
  setDirty(region);

  if ( region == vdesktop.get() )
    scrollTerminalReverse();  // Scrolls the terminal down one line
}

//----------------------------------------------------------------------
void FVTerm::clearRegion (FTermRegion* region, wchar_t fillchar) noexcept
{
  // Clear the region with the current attributes

  static const auto& next_attr = getAttribute();
  nc.color.data = next_attr.color.data;
  nc.attr = next_attr.attr;
  nc.ch[0] = fillchar;  // Current attributes with the fill character
  nc.ch[1] = L'\0';
  nc.setCharWidth(uInt32(getColumnWidth(nc.ch[0])));

  if ( ! region || region->data.empty() )
  {
    foutput->clearTerminal (fillchar);
    return;
  }

  const auto width = uInt(getFullRegionWidth(region));

  if ( region->shadow.width == 0 )
  {
    if ( FVTermPainter{*this}.clearFullRegion(region, nc) )
      return;
  }
  else
    clearRegionWithShadow(region, nc);

  auto line_changes = region->changes_in_line.begin();

  for (auto i{0}; i < region->size.height; i++)
  {
    line_changes->xmin = 0;
    line_changes->xmax = width - 1;

    if ( nc.isBitSet(FAttribute::set::transparent)
      || nc.isBitSet(FAttribute::set::color_overlay)
      || nc.isBitSet(FAttribute::set::inherit_background) )
      line_changes->trans_count = width;
    else if ( region->shadow.width != 0 )
      line_changes->trans_count = uInt(region->shadow.width);
    else
      line_changes->trans_count = 0;

    ++line_changes;
  }

  line_changes = region->changes_in_line.begin() + region->size.height;

  for (auto i{0}; i < region->shadow.height; i++)
  {
    line_changes->xmin = 0;
    line_changes->xmax = width - 1;
    line_changes->trans_count = width;
    ++line_changes;
  }

  region->changes_in_row = {0, uInt(getFullRegionHeight(region) - 1)};
  setDirty(region);
}

// private methods of FVTerm
//----------------------------------------------------------------------
void FVTerm::resetRegionEncoding() const
{
  auto encoding = foutput->getEncoding();
  vdesktop->encoding = encoding;
  vterm->encoding = encoding;

  for (auto&& vterm_obj : *vterm_window_list)
  {
    auto v_win = vterm_obj->getVWin();

    if ( ! v_win )
      continue;

    v_win->encoding = encoding;

    for (const auto& pcall : v_win->preproc_list)
    {
      if ( pcall->instance && pcall->instance->child_print_region )
        pcall->instance->child_print_region->encoding = encoding;
    }
  }
}

}  // namespace finalcut

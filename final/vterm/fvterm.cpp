/***********************************************************************
* fvterm.cpp - Virtual terminal implementation                         *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2016-2026 Markus Gans                                      *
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
#include <numeric>
#include <string>
#include <unordered_set>
#include <vector>

#include "final/core/fapplication.h"
#include "final/core/fc.h"
#include "final/core/ftypes.h"
#include "final/output/tty/ftermoutput.h"
#include "final/util/flog.h"
#include "final/util/fpoint.h"
#include "final/util/frect.h"
#include "final/util/fsize.h"
#include "final/util/fsystem.h"
#include "final/vterm/fcolorpair.h"
#include "final/vterm/fstyle.h"
#include "final/vterm/fvtermcompositor.h"
#include "final/vterm/fvterm_functions.h"
#include "final/vterm/fvterm.h"
#include "final/vterm/fvtermpainter.h"

namespace finalcut
{

namespace internal
{

bool             var::fvterm_initialized{false};
constexpr uInt32 var::transparent_mask;
constexpr uInt32 var::print_transparent_mask;
constexpr uInt32 var::print_reset_mask;
constexpr uInt32 var::color_overlay_reset_mask;

}  // namespace internal

// static class attributes
bool                 FVTerm::draw_completed{false};
bool                 FVTerm::no_terminal_updates{false};
bool                 FVTerm::force_terminal_update{false};
FVTerm::FTermRegion* FVTerm::active_region{nullptr};
int                  FVTerm::tabstop{8};


//----------------------------------------------------------------------
// class FVTerm
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FVTerm::FVTerm()
{
  init<FTermOutput>();
}

//----------------------------------------------------------------------
FVTerm::~FVTerm()  // destructor
{
  if ( getGlobalFVTermInstance() == this )
    finish();

  auto init_object = getGlobalFVTermInstance();

  if ( init_object && vwin && vwin->has_changes )
    init_object->decrementChangeCount();
}

//----------------------------------------------------------------------
auto FVTerm::operator << (FVTermBuffer& buffer) noexcept -> FVTerm&
{
  print (buffer);
  return *this;
}

//----------------------------------------------------------------------
auto FVTerm::operator << (const FVTermBuffer& buffer) noexcept -> FVTerm&
{
  print (buffer);
  return *this;
}


// public methods of FVTerm
//----------------------------------------------------------------------
auto FVTerm::getFOutput() -> std::shared_ptr<FOutput>
{
  static const auto& init_object = getGlobalFVTermInstance();
  return init_object->foutput;
}

//----------------------------------------------------------------------
auto FVTerm::getPrintCursor() -> FPoint
{
  const auto* win = getPrintRegion();

  if ( win )
    return { win->position.x + win->cursor.x
           , win->position.y + win->cursor.y };

  return {0, 0};  // Fallback coordinates
}

//----------------------------------------------------------------------
void FVTerm::setTerminalUpdates (TerminalUpdate refresh_state) const
{
  if ( refresh_state == TerminalUpdate::Stop )
  {
    no_terminal_updates = true;
  }
  else if ( refresh_state == TerminalUpdate::Continue
         || refresh_state == TerminalUpdate::Start )
  {
    no_terminal_updates = false;
  }

  if ( refresh_state == TerminalUpdate::Start )
    updateTerminalBuffer();
}

//----------------------------------------------------------------------
void FVTerm::setCursor (const FPoint& pos) noexcept
{
  if ( auto* win = getPrintRegion() )
  {
    win->setCursorPos ( pos.getX() - win->position.x
                      , pos.getY() - win->position.y );
  }
}

//----------------------------------------------------------------------
void FVTerm::setDirty (FTermRegion* dst, bool state)
{
  if ( dst->has_changes == state )
    return;

  dst->has_changes = state;
  static const auto& init_object = getGlobalFVTermInstance();

  if ( state )
    init_object->incrementChangeCount();
  else
    init_object->decrementChangeCount();
}

//----------------------------------------------------------------------
void FVTerm::setNonBlockingRead (bool state)
{
  static const auto& init_object = getGlobalFVTermInstance();
  init_object->foutput->setNonBlockingRead(state);
}

//----------------------------------------------------------------------
auto FVTerm::hasPreprocessingHandler (const FVTerm* instance) noexcept -> bool
{
  if ( ! print_region )
    getPrintRegion();

  if ( ! instance || ! print_region || print_region->preproc_list.empty() )
    return false;

  auto iter = print_region->preproc_list.cbegin();

  while ( iter != print_region->preproc_list.cend() )
  {
    if ( iter->get()->instance.get() == instance )
      return true;

    ++iter;
  }

  return false;
}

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

//----------------------------------------------------------------------
void FVTerm::putVTerm() const
{
  // Update the entire terminal screen

  auto xmax = uInt(vterm->size.width - 1);
  auto ymax = uInt(vterm->size.height - 1);
  auto vterm_changes = vterm->changes_in_line.begin();
  std::for_each ( vterm_changes
                , vterm_changes + vterm->size.height
                , [&xmax] (auto& vterm_changes_line) noexcept
                  {
                    vterm_changes_line.xmin = 0;
                    vterm_changes_line.xmax = xmax;
                  } );
  vterm->changes_in_row = {0, ymax};
  updateTerminalBuffer();
}

//----------------------------------------------------------------------
auto FVTerm::updateTerminalBuffer() const -> bool
{
  // Update terminal output buffer when modified

  if ( ! canUpdateTerminalNow() )
    return false;

  // Save the first and last rows before the output resets them
  const auto first_row = vterm->changes_in_row.ymin;
  const auto last_row  = vterm->changes_in_row.ymax;

  // Update the terminal buffer with the VTerm changes
  auto updated = foutput->updateTerminalBuffer();

  if ( updated )
    saveCurrentVTerm(first_row, last_row);

  return updated;
}

//----------------------------------------------------------------------
void FVTerm::reduceTerminalLineUpdates (uInt y)
{
  static const auto& init_object = getGlobalFVTermInstance();
  static const auto& vterm = init_object->vterm;
  static const auto& vterm_old = init_object->vterm_old;
  auto& vterm_changes = vterm->changes_in_line[unsigned(y)];
  uInt& xmin = vterm_changes.xmin;
  uInt& xmax = vterm_changes.xmax;

  if ( xmin > xmax )  // No changes
    return;

  auto first = vterm->getFCharIterator(int(xmin), int(y));
  auto first_old = vterm_old->getFCharIterator(int(xmin), int(y));
  auto last = vterm->getFCharIterator(int(xmax), int(y));
  auto last_old = vterm_old->getFCharIterator(int(xmax), int(y));

  while ( xmin < xmax && *first == *first_old )
  {
    xmin++;
    ++first;
    ++first_old;
  }

  while ( last >= first && *last == *last_old )
  {
    xmax--;
    --last;
    --last_old;
  }

  while ( last > first )
  {
    if ( *last == *last_old )
      last->setBit(FAttribute::set::no_changes);

    --last;
    --last_old;
  }
}

//----------------------------------------------------------------------
void FVTerm::addPreprocessingHandler ( const FVTerm* instance
                                     , FPreprocessingFunction&& function )
{
  if ( ! print_region )
    getPrintRegion();

  if ( ! instance || ! print_region )
    return;

  delPreprocessingHandler (instance);
  auto obj = std::make_unique<FVTermPreprocessing> \
      (instance, std::move(function));
  print_region->preproc_list.emplace_back(std::move(obj));
}

//----------------------------------------------------------------------
void FVTerm::delPreprocessingHandler (const FVTerm* instance)
{
  if ( ! print_region )
    getPrintRegion();

  if ( ! instance || ! print_region || print_region->preproc_list.empty() )
    return;

  auto iter = print_region->preproc_list.cbegin();

  while ( iter != print_region->preproc_list.cend() )
  {
    if ( iter->get()->instance.get() == instance )
      iter = print_region->preproc_list.erase(iter);
    else
      ++iter;
  }
}

//----------------------------------------------------------------------
auto FVTerm::print (const FString& string) noexcept -> int
{
  if ( string.isEmpty() )
    return -1;

  auto* region = getPrintRegion();

  if ( ! region )
    return -1;

  if ( vterm_buffer.isEmpty() )
  {
    const auto len = printPlain(region, string);

    if ( len >= 0 )
      return len;
  }

  vterm_buffer.print(string);
  return print (region, vterm_buffer);
}

//----------------------------------------------------------------------
auto FVTerm::print (FTermRegion* region, const FString& string) noexcept -> int
{
  if ( ! region || string.isEmpty() )
    return -1;

  if ( vterm_buffer.isEmpty() )
  {
    const auto len = printPlain(region, string);

    if ( len >= 0 )
      return len;
  }

  vterm_buffer.print(string);
  return print (region, vterm_buffer);
}

//----------------------------------------------------------------------
auto FVTerm::print (const std::vector<FChar>& term_string) noexcept -> int
{
  if ( term_string.empty() )
    return -1;

  vterm_buffer.assign(term_string.cbegin(), term_string.cend());
  return print (vterm_buffer);
}

//----------------------------------------------------------------------
auto FVTerm::print ( FTermRegion* region
                   , const std::vector<FChar>& term_string ) noexcept -> int
{
  if ( ! region || term_string.empty() )
    return -1;

  vterm_buffer.assign(term_string.cbegin(), term_string.cend());
  return print (region, vterm_buffer);
}

//----------------------------------------------------------------------
auto FVTerm::print (FVTermBuffer& buffer) noexcept -> int
{
  if ( buffer.isEmpty() )
    return -1;

  auto* region = getPrintRegion();
  return region ? print (region, buffer) : -1;
}

//----------------------------------------------------------------------
auto FVTerm::print (const FVTermBuffer& buffer) noexcept -> int
{
  if ( buffer.isEmpty() )
    return -1;

  auto* region = getPrintRegion();
  return region ? print (region, buffer) : -1;
}

//----------------------------------------------------------------------
auto FVTerm::print ( FTermRegion* region
                   , FVTermBuffer& buffer ) const noexcept -> int
{
  auto len = print (region, static_cast<const FVTermBuffer&>(buffer));
  buffer.clear();  // Clear FVTermBuffer after printing
  return len;
}

//----------------------------------------------------------------------
auto FVTerm::print ( FTermRegion* region
                   , const FVTermBuffer& buffer ) const noexcept -> int
{
  const FVTermPainter painter{*this};
  return painter.print (region, buffer);
}

//----------------------------------------------------------------------
auto FVTerm::print (wchar_t c) noexcept -> int
{
  auto* region = getPrintRegion();
  return region ? print (region, c) : -1;
}

//----------------------------------------------------------------------
auto FVTerm::print (FTermRegion* region, wchar_t c) noexcept -> int
{
  if ( ! region )
    return -1;

  static const auto& next_attr = getAttribute();
  nc.color.data = next_attr.color.data;
  static constexpr auto mask = 0x0000ffffU;
  nc.attr.data = next_attr.attr.data & mask;
  nc.ch[0] = c;
  nc.ch[1] = L'\0';
  return print (region, nc);
}

//----------------------------------------------------------------------
auto FVTerm::print (const FChar& term_char) noexcept -> int
{
  auto* region = getPrintRegion();
  return region ? print (region, term_char) : -1;
}

//----------------------------------------------------------------------
auto FVTerm::print ( FTermRegion* region
                   , const FChar& term_char ) const noexcept -> int
{
  const FVTermPainter painter{*this};
  return painter.print (region, term_char);
}
//----------------------------------------------------------------------
void FVTerm::flush() const
{
  foutput->flush();
}


// protected methods of FVTerm
//----------------------------------------------------------------------
auto FVTerm::getPrintRegion() -> FTermRegion*
{
  // returns the print region of this object

  if ( print_region )
    return print_region;

  if ( vwin )
  {
    print_region = vwin.get();
    return print_region;
  }

  if ( child_print_region )
  {
    print_region = child_print_region;
    return print_region;
  }

  return vdesktop.get();
}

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
auto FVTerm::updateVTermCursor (const FTermRegion* region) const noexcept -> bool
{
  if ( ! (region && isActive(region) && region->visible) )
    return false;

  if ( region->input_cursor_visible )
  {
    // Region cursor position
    const int cx = region->input_cursor.x;
    const int cy = region->input_cursor.y;
    // Terminal position = region position + region cursor position
    const int x  = region->position.x + cx;
    const int y  = region->position.y + cy;

    if ( isInsideRegion (FPoint{cx, cy}, region)
      && isInsideTerminal (FPoint{x, y})
      && FVTermCompositor{*this}.isCovered (FPoint{x, y}, region)
          == CoveredState::None )
    {
      vterm->setInputCursorPos(x, y);
      vterm->input_cursor_visible = true;
      setDirty(vterm.get());
      return true;
    }
  }

  vterm->input_cursor_visible = false;
  return false;
}

//----------------------------------------------------------------------
auto FVTerm::isCursorHideable() const noexcept -> bool
{
  return foutput->isCursorHideable();
}

//----------------------------------------------------------------------
void FVTerm::setRegionCursor ( const FPoint& pos
                             , bool visible
                             , FTermRegion* region ) const noexcept
{
  if ( ! region )
    return;

  region->setInputCursorPos (pos.getX() - 1, pos.getY() - 1);
  region->input_cursor_visible = visible;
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

//----------------------------------------------------------------------
void FVTerm::forceTerminalUpdate() const
{
  force_terminal_update = true;
  processTerminalUpdate();
  flush();
  force_terminal_update = false;
}

//----------------------------------------------------------------------
auto FVTerm::processTerminalUpdate() const -> bool
{
  // Checks if the resizing of the terminal is not finished

  if ( foutput->hasTerminalResized() )
    return false;

  // Update data on the virtual terminal (VTerm)
  FVTermCompositor{*this}.updateVTerm();

  // Update the terminal output buffer
  return updateTerminalBuffer();
}

//----------------------------------------------------------------------
void FVTerm::startDrawing() noexcept
{
  // Pauses the terminal updates for the printing phase
  draw_completed = false;
}

//----------------------------------------------------------------------
void FVTerm::finishDrawing() noexcept
{
  // After the printing phase is completed, the terminal will be updated
  draw_completed = true;
}

//----------------------------------------------------------------------
void FVTerm::initTerminal()
{
  foutput->initTerminal(vterm.get());
  tabstop = foutput->getTabstop();
  resetRegionEncoding();
}


// private methods of FVTerm
//----------------------------------------------------------------------
void FVTerm::setGlobalFVTermInstance (FVTerm* ptr) noexcept
{
  getGlobalFVTermInstance() = ptr;
}

//----------------------------------------------------------------------
auto FVTerm::getGlobalFVTermInstance() noexcept -> FVTerm*&
{
  static FVTerm* init_object{nullptr};
  return init_object;
}

//----------------------------------------------------------------------
auto FVTerm::isInitialized() noexcept -> bool
{
  return internal::var::fvterm_initialized;
}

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

//----------------------------------------------------------------------
inline void FVTerm::scrollTerminalForward() const
{
  // Scrolls the terminal up one line

  foutput->flush();  // Empty buffer before scrolling

  if ( ! foutput->scrollTerminalForward() )
    return;

  // Avoid update lines from 0 to (height - 2)
  auto vdesktop_changes = vdesktop->changes_in_line.begin();
  const auto vdesktop_changes_end = vdesktop_changes
                                  + vdesktop->size.height - 1;

  while ( vdesktop_changes < vdesktop_changes_end )
  {
    vdesktop_changes->xmin = uInt(vdesktop->size.width - 1);
    vdesktop_changes->xmax = 0;
    ++vdesktop_changes;
  }

  vdesktop->changes_in_row = {0, uInt(vdesktop->size.height - 2)};
  putRegion (FPoint{1, 1}, vdesktop.get());
  // Save the first and last rows before the output resets them
  const auto first_row = vterm->changes_in_row.ymin;
  const auto last_row  = vterm->changes_in_row.ymax;
  // Ensure that the current terminal is comparable
  saveCurrentVTerm(first_row, last_row);
  forceTerminalUpdate();
}

//----------------------------------------------------------------------
inline void FVTerm::scrollTerminalReverse() const
{
  // Scrolls the terminal down one line

  foutput->flush();  // Empty buffer before scrolling

  if ( ! foutput->scrollTerminalReverse() )
    return;

  // avoid update lines from 1 to (height - 1)
  auto vdesktop_changes = vdesktop->changes_in_line.begin() + 1;
  const auto vdesktop_changes_end = vdesktop_changes
                                  + vdesktop->size.height;

  while ( vdesktop_changes < vdesktop_changes_end )
  {
    vdesktop_changes->xmin = uInt(vdesktop->size.width - 1);
    vdesktop_changes->xmax = 0;
    ++vdesktop_changes;
  }

  vdesktop->changes_in_row = {1, uInt(vdesktop->size.height - 1)};
  putRegion (FPoint{1, 1}, vdesktop.get());
  // Save the first and last rows before the output resets them
  const auto first_row = vterm->changes_in_row.ymin;
  const auto last_row  = vterm->changes_in_row.ymax;
  // Ensure that the current terminal is comparable
  saveCurrentVTerm(first_row, last_row);
  forceTerminalUpdate();
}

//----------------------------------------------------------------------
inline auto FVTerm::isInsideTerminal (const FPoint& pos) const noexcept -> bool
{
  // Check whether the coordinates are within the virtual terminal

  const auto x = pos.getX();
  const auto y = pos.getY();
  return x >= 0 && x < int(foutput->getColumnNumber())
      && y >= 0 && y < int(foutput->getLineNumber());
}

//----------------------------------------------------------------------
void FVTerm::initSettings()
{
  // Presetting of the current locale for full-width character support.
  // The final setting is made later in FTerm::init_locale().
  std::setlocale (LC_ALL, "");

  // Initialize the printing attribute
  FVTermAttribute::initAttribute();

  // Create virtual terminal
  FSize term_size {foutput->getColumnNumber(), foutput->getLineNumber()};
  createVTerm (term_size);

  // Create virtual desktop region
  createVDesktop (term_size);
  active_region = vdesktop.get();

  std::lock_guard<std::mutex> buffers_lock(buffer_mutex);

  // Reserving a typical number of changes
  {
    std::lock_guard<std::mutex> line_changes_batch_lock(line_changes_batch_mutex);
    line_changes_batch.reserve(32);
  }

  // Reservation of capacity for at least 16 regions
  covered_regions_buffer.reserve(16);

  // fvterm is now initialized
  internal::var::fvterm_initialized = true;
}

//----------------------------------------------------------------------
void FVTerm::finish() const
{
  // Reset the FINAL CUT terminal settings and
  // return to the normal terminal mode
  setNormal();
  foutput->finishTerminal();
  forceTerminalUpdate();
  internal::var::fvterm_initialized = false;
  setGlobalFVTermInstance(nullptr);
}

//----------------------------------------------------------------------
inline void FVTerm::saveCurrentVTerm (uInt first_row, uInt last_row) const noexcept
{
  // Save the content of the virtual terminal
  // (copy only the rows that were dirty)

  const auto vterm_width = std::size_t(getFullRegionWidth(vterm.get()));

  if ( vterm_width == 0 )
    return;

  const auto rows = vterm->data.size() / vterm_width;

  if ( first_row > last_row || first_row >= rows )
    return;  // cursor-only update: nothing dirty

  last_row = std::min(last_row, uInt(rows - 1));
  const auto offset = std::size_t(first_row) * vterm_width;
  const auto count  = (std::size_t(last_row) - first_row + 1) * vterm_width;

  std::memcpy ( vterm_old->data.data() + offset
              , vterm->data.data() + offset
              , count * sizeof(FChar) );
}

//----------------------------------------------------------------------
auto FVTerm::canUpdateTerminalNow() const -> bool
{
  // Check if terminal updates were stopped, application is stopping,
  // VTerm has no changes, or the drawing is not completed

  return  ! FVTerm::areTerminalUpdatesPaused()
       && ! FApplication::isQuit()
       && ( foutput->isFlushTimeout() || FVTerm::isTerminalUpdateForced() )
       && FVTerm::hasPendingTerminalUpdates()
       && FVTerm::isDrawingFinished();
}

}  // namespace finalcut

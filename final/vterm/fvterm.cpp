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

  if ( vterm->input_cursor_visible )
  {
    vterm->input_cursor_visible = false;
    setDirty(vterm.get());
  }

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

  const auto new_x = pos.getX() - 1;
  const auto new_y = pos.getY() - 1;
  const bool has_changed = region->input_cursor.x != new_x
                        || region->input_cursor.y != new_y
                        || region->input_cursor_visible != visible;

  if ( has_changed )
  {
    region->setInputCursorPos (new_x, new_y);
    region->input_cursor_visible = visible;
    setDirty (region);
  }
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
void FVTerm::scrollTerminalForward() const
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
void FVTerm::scrollTerminalReverse() const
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
void FVTerm::saveCurrentVTerm (uInt first_row, uInt last_row) const noexcept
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

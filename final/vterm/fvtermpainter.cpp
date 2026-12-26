/***********************************************************************
* fvtermpainter.cpp - Prints characters into regions                   *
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

#include "final/vterm/fvterm_functions.h"
#include "final/vterm/fvterm.h"
#include "final/vterm/fvtermpainter.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FVTermPainter
//----------------------------------------------------------------------

inline auto FVTermPainter::interpretControlCodes ( FTermRegion* region
                                                 , FChar_iterator& rc
                                                 , const FChar& term_char ) const noexcept -> bool
{
  switch ( term_char.ch.unicode_data[0] )
  {
    case L'\n':
      region->cursor.y++;
      // fall through
    case L'\r':
      region->cursor.x = 1;
      break;

    case L'\t':
      region->cursor.x += FVTerm::tabstop - ((region->cursor.x - 1) % FVTerm::tabstop);
      break;

    case L'\b':
      region->cursor.x--;
      break;

    case L'\a':
      owner.foutput->beep();
      break;

    default:
      return false;
  }

  rc = region->getFCharIterator(region->cursor.x - 1, region->cursor.y - 1);
  return true;
}

//----------------------------------------------------------------------
inline auto FVTermPainter::printComplexChar ( FTermRegion* region
                                            , FChar_iterator& rc
                                            , const FChar& term_char ) const noexcept -> int
{
  if ( ! region )
    return -1;  // No region

  if ( interpretControlCodes(region, rc, term_char) )
    return 0;  // No printable character

  if ( ! region->isPrintPositionInsideRegion() || printWrap(region, rc) )
    return -1;  // Cursor position out of range or end of region reached

  // Check if the character actually differs before overwriting *rc
  const bool has_changed = ( *rc != term_char );

  // Printing term_char on region at the current cursor position
  auto char_width = printCharacterOnCoordinate (region, rc, term_char);

  if ( char_width == 0
    && ! term_char.isBitSet(FAttribute::set::fullwidth_padding) )
    return 0;

  region->cursor.x++;
  ++rc;

  if ( has_changed )
    FVTerm::setDirty (region);

  // Line break at right margin
  if ( region->cursor.x > getFullRegionWidth(region) )
  {
    region->cursor.x = 1;
    region->cursor.y++;
  }
  else if ( char_width == 2 )
  {
    printPaddingCharacter (region, term_char);
    ++rc;
  }

  // Prevent up scrolling
  if ( region->cursor.y > getFullRegionHeight(region) )
    region->cursor.y--;

  return 1;
}

//----------------------------------------------------------------------
inline void FVTermPainter::printPaddingCharacter ( FTermRegion* region
                                                 , const FChar& term_char ) const
{
  // Creates a padding-character from the current character (term_char)
  // and prints it. It is a placeholder for the column after
  // a full-width character.

  FChar pc{term_char};  // Copy character to padding character

  if ( region->encoding == Encoding::UTF8 )
  {
    pc.ch[0] = L'\0';
    pc.setBit(FAttribute::set::fullwidth_padding);
    pc.setCharWidth(0);
  }
  else
  {
    pc.ch[0] = L'.';
    pc.ch[1] = L'\0';
    pc.setCharWidth(1);
  }

  // Print the padding-character
  print (region, pc);
}

//----------------------------------------------------------------------
auto FVTermPainter::clearFullRegion ( FTermRegion* region
                                    , FChar& fillchar ) const -> bool
{
  // Clear region
  std::fill (region->data.begin(), region->data.end(), fillchar);

  if ( region != owner.vdesktop.get() )  // Is the region identical to the desktop?
    return false;

  // Try to clear the terminal rapidly with a control sequence
  if ( owner.foutput->clearTerminal (fillchar.ch[0]) )
  {
    fillchar.setBit(FAttribute::set::printed);
    std::fill (owner.vterm->data.begin(), owner.vterm->data.end(), fillchar);
    // Save the first and last rows before the output resets them
    const auto first_row = owner.vterm->changes_in_row.ymin;
    const auto last_row  = owner.vterm->changes_in_row.ymax;
    owner.saveCurrentVTerm (first_row, last_row);
  }
  else
  {
    auto vdesktop_changes = owner.vdesktop->changes_in_line.begin();
    const auto vdesktop_changes_end = vdesktop_changes
                                    + owner.vdesktop->size.height;

    while ( vdesktop_changes < vdesktop_changes_end )
    {
      vdesktop_changes->xmin = 0;
      vdesktop_changes->xmax = uInt(owner.vdesktop->size.width) - 1;
      vdesktop_changes->trans_count = 0;
      ++vdesktop_changes;
    }

    owner.vdesktop->changes_in_row = {0, uInt(owner.vdesktop->size.height - 1)};
    FVTerm::setDirty (owner.vdesktop.get());
  }

  return true;
}

//----------------------------------------------------------------------
auto FVTermPainter::print ( FTermRegion* region
                          , const FVTermBuffer& buffer ) const noexcept -> int
{
  if ( ! region || buffer.isEmpty() )
    return -1;

  int len{0};
  auto rc = region->getFCharIterator( region->cursor.x - 1
                                    , region->cursor.y - 1 );  // Region character iterator
  auto iter = buffer.begin();
  const auto last = buffer.end();

  while ( iter != last )
  {
    const auto n = printRegionRange(region, rc, iter, last);  // Fast path
    len += n;
    iter += FVTermBuffer::difference_type(n);

    if ( iter == last
      || printComplexChar(region, rc, *iter) == -1 )  // Print next character
      break;  // No region or end of region reached

    ++len;
    ++iter;
  }

  return len;
}

//----------------------------------------------------------------------
auto FVTermPainter::print ( FTermRegion* region
                          , const FChar& term_char ) const noexcept -> int
{
  if ( ! region )
    return -1;  // No region

  auto rc = region->getFCharIterator( region->cursor.x - 1
                                    , region->cursor.y - 1 );  // Region character iterator
  return printComplexChar(region, rc, term_char);
}

}  // namespace finalcut

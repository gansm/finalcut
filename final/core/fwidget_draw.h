/***********************************************************************
* fwidget_draw.h - FWidget drawing helper functions                    *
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

#ifndef FWIDGET_DRAW_H
#define FWIDGET_DRAW_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <array>

#include "final/core/fc.h"
#include "final/core/ftypes.h"

namespace finalcut
{

// class forward declaration
class FRect;
class FWidget;

// non-member function forward declarations
void drawShadow (FWidget*);
void drawTransparentShadow (FWidget*);
void drawBlockShadow (FWidget*);
void clearBlockShadow (FWidget*);
void drawGenericBlockShadow (FWidget*, const std::array<FChar, 4>&);
void drawFlatBorder (FWidget*);
void clearFlatBorder (FWidget*);
void checkBorder (const FWidget*, FRect&);
void drawBorder (FWidget*, const FRect&);
void drawListBorder (FWidget*, const FRect&);
void drawBox (FWidget*, const FRect&);
void drawNewFontBox (FWidget*, const FRect&);
void drawNewFontUShapedBox (FWidget*, const FRect&);
void drawNewFontListBox (FWidget*, const FRect&);
void drawGenericBox (FWidget*, const FRect&, std::array<wchar_t, 8>&&);

}  // namespace finalcut

#endif  // FWIDGET_DRAW_H

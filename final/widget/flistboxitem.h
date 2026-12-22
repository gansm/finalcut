/***********************************************************************
* flistboxitem.h - FListBoxItem                                        *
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

/*  Inheritance diagram
 *  ═══════════════════
 *
 * ▕▔▔▔▔▔▔▔▔▔▏ ▕▔▔▔▔▔▔▔▔▔▏
 * ▕ FVTerm  ▏ ▕ FObject ▏
 * ▕▁▁▁▁▁▁▁▁▁▏ ▕▁▁▁▁▁▁▁▁▁▏
 *      ▲           ▲
 *      │           │
 *      └─────┬─────┘
 *            │
 *       ▕▔▔▔▔▔▔▔▔▔▏
 *       ▕ FWidget ▏
 *       ▕▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *       ▕▔▔▔▔▔▔▔▔▔▔▏1     *▕▔▔▔▔▔▔▔▔▔▔▔▔▔▔▏1     1▕▔▔▔▔▔▔▔▏
 *       ▕ FListBox ▏- - - -▕ FListBoxItem ▏- - - -▕ FData ▏
 *       ▕▁▁▁▁▁▁▁▁▁▁▏       ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▁▏       ▕▁▁▁▁▁▁▁▏
 *
 */

#ifndef FLISTBOXITEM_H
#define FLISTBOXITEM_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <memory>
#include <utility>

#include "final/core/ftypes.h"
#include "final/output/foutput.h"
#include "final/util/fdata.h"
#include "final/util/fstring.h"

namespace finalcut
{

// class forward declaration
class FListBoxItem;
class FString;

namespace internal
{

// Using-declaration
template <typename T>
using enable_if_not_FListBoxItem_t =
    enable_if_not_same_t<T, FListBoxItem>;

}  // namespace internal


//----------------------------------------------------------------------
// class FListBoxItem
//----------------------------------------------------------------------

class FListBoxItem
{
  public:
    // Constructors
    template <typename DT = std::nullptr_t>
    explicit FListBoxItem (const FString& = FString{}, DT&& = DT() );

    // Accessors
    auto getClassName() const -> FString;
    auto getText() const -> FString;
    template <typename DT>
    auto getData() const -> clean_fdata_t<DT>&;

    // Mutators
    void setText (const FString&);
    template <typename DT>
    void setData (DT&&);
    void setBrackets (BracketType);

    // Predicate
    auto isSelected() const -> bool;

    // Methods
    void clear();

  private:
    // Using-declaration
    using FDataAccessPtr = std::shared_ptr<FDataAccess>;

    // Methods
    static auto stringFilter (const FString&) -> FString;

    // Data members
    FString         text{};
    FDataAccessPtr  data_pointer{};
    BracketType     brackets{BracketType::None};
    bool            selected{false};

    // Friend classes
    friend class FListBox;
};


// FListBoxItem inline functions
//----------------------------------------------------------------------
template <typename DT>
inline FListBoxItem::FListBoxItem (const FString& txt, DT&& data)
  : text{stringFilter(txt)}
  , data_pointer{makeFData(std::forward<DT>(data))}
{ }

//----------------------------------------------------------------------
inline auto FListBoxItem::getClassName() const -> FString
{ return "FListBoxItem"; }

//----------------------------------------------------------------------
inline auto FListBoxItem::getText() const -> FString
{ return text; }

//----------------------------------------------------------------------
template <typename DT>
inline auto FListBoxItem::getData() const -> clean_fdata_t<DT>&
{
  return static_cast<FData<clean_fdata_t<DT>>&>(*data_pointer).get();
}

//----------------------------------------------------------------------
inline void FListBoxItem::setText (const FString& txt)
{
  text.setString(stringFilter(txt));
}

//----------------------------------------------------------------------
template <typename DT>
inline void FListBoxItem::setData (DT&& data)
{
  auto data_obj = makeFData(std::forward<DT>(data));
  data_pointer = std::move(data_obj);
}

//----------------------------------------------------------------------
inline void FListBoxItem::setBrackets (BracketType b)
{
  brackets = b;
}

//----------------------------------------------------------------------
inline auto FListBoxItem::isSelected() const -> bool
{ return selected; }

//----------------------------------------------------------------------
inline void FListBoxItem::clear()
{ text.clear(); }

//----------------------------------------------------------------------
inline auto FListBoxItem::stringFilter (const FString& txt) -> FString
{
  return txt.rtrim()
            .expandTabs(FVTerm::getFOutput()->getTabstop())
            .removeBackspaces()
            .removeDel()
            .replaceControlCodes();
}

}  // namespace finalcut

#endif  // FLISTBOXITEM_H

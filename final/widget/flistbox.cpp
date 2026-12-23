/***********************************************************************
* flistbox.cpp - Widget FListBox and FListBoxItem                      *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2014-2026 Markus Gans                                      *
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
#include <memory>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fwidgetcolors.h"
#include "final/util/fstring.h"
#include "final/vterm/fcolorpair.h"
#include "final/widget/flistbox.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListBox
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FListBox::FListBox (FWidget* parent)
  : FWidget{parent}
{
  init();
}

//----------------------------------------------------------------------
FListBox::~FListBox()  // destructor
{
  delete data.source_container;  // for lazy conversion
  data.source_container = nullptr;
  delOwnTimers();
}


// public methods of FListBox
//----------------------------------------------------------------------
void FListBox::setCurrentItem (std::size_t index)
{
  if ( index == selection.current )
    return;

  const std::size_t element_count = getCount();

  if ( index > element_count )
    selection.current = element_count;
  else if ( index < 1 )
    selection.current = 1;
  else
    selection.current = index;

  scroll.xoffset = 0;
  scroll.yoffset = 0;
  adjustSize();
  scroll.vbar->setValue(scroll.yoffset);
  redraw();
}

//----------------------------------------------------------------------
void FListBox::setCurrentItem (FListBoxItems::iterator iter)
{
  const auto index = std::size_t(std::distance(data.itemlist.begin(), iter)) + 1;
  setCurrentItem(index);
}

//----------------------------------------------------------------------
void FListBox::showInsideBrackets ( const std::size_t index
                                  , BracketType b )
{
  auto iter = index2iterator(index - 1);
  iter->brackets = b;

  if ( b == BracketType::None )
    return;

  const auto column_width = getColumnWidth(iter->getText()) + 2;

  if ( column_width <= max_line_width )
    return;

  max_line_width = column_width;

  if ( column_width >= getWidth() - nf_offset - 3 )
  {
    scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
    scroll.hbar->setPageSize (int(max_line_width), int(getMaxWidth()));
    scroll.hbar->setValue (scroll.xoffset);

    if ( ! scroll.hbar->isShown() )
      scroll.hbar->show();
  }
}

//----------------------------------------------------------------------
void FListBox::setSize (const FSize& size, bool adjust)
{
  FWidget::setSize (size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListBox::setGeometry ( const FPoint& pos, const FSize& size
                           , bool adjust )
{
  FWidget::setGeometry (pos, size, adjust);
  changeOnResize();
}

//----------------------------------------------------------------------
void FListBox::setText (const FString& txt)
{
  data.text.setString(txt);
}

//----------------------------------------------------------------------
void FListBox::hide()
{
  FWidget::hide();
  hideRegion (getSize());
}

//----------------------------------------------------------------------
void FListBox::insert (const FListBoxItem& listItem)
{
  insert (FListBoxItem{listItem});
}

//----------------------------------------------------------------------
void FListBox::insert (FListBoxItem&& listItem)
{
  const auto column_width = getColumnWidth(listItem.text);
  const bool has_brackets(listItem.brackets != BracketType::None);
  recalculateHorizontalBar (column_width, has_brackets);

  data.itemlist.push_back (std::move(listItem));

  if ( selection.current == 0 )
    selection.current = 1;

  recalculateVerticalBar (getCount());
  processChanged();
}

//----------------------------------------------------------------------
void FListBox::remove (std::size_t item)
{
  if ( item > getCount() )
    return;

  data.itemlist.erase (data.itemlist.cbegin() + int(item) - 1);

  recalculateMaximumLineWidth();
  updateScrollBarAfterRemoval (item);
  processChanged();
}

//----------------------------------------------------------------------
auto FListBox::findItem (const FString& search_text) -> FListBoxItems::iterator
{
  auto iter = data.itemlist.begin();

  while ( iter != data.itemlist.end() )
  {
    if ( search_text == iter->getText() )
      break;

    ++iter;
  }

  return iter;
}

//----------------------------------------------------------------------
void FListBox::clear()
{
  data.itemlist.clear();
  data.itemlist.shrink_to_fit();
  selection.current = 0;
  scroll.xoffset = 0;
  scroll.yoffset = 0;
  max_line_width = 0;
  selection.last_current = -1;
  scroll.last_yoffset = -1;

  scroll.vbar->setMinimum(0);
  scroll.vbar->setValue(0);
  scroll.vbar->hide();

  scroll.hbar->setMinimum(0);
  scroll.hbar->setValue(0);
  scroll.hbar->hide();

  // clear list from screen
  const auto& wc_list = getColorTheme()->list;
  setColor (wc_list.fg, wc_list.bg);
  const std::size_t size = std::max(std::size_t(2), getWidth()) - 2;
  const auto height = int(getHeight());
  drawBorder();
  drawHeadline();

  if ( size == 0 || height <= 0 )
    return;

  const FString spaces{size, L' '};

  for (auto y{2}; y < height; y++)
  {
    print() << FPoint{2, y} << spaces;
  }

  processChanged();
}


// protected methods of FListBox
//----------------------------------------------------------------------
void FListBox::initLayout()
{
  nf_offset = FVTerm::getFOutput()->isNewFont() ? 1 : 0;
  setTopPadding(1);
  setLeftPadding(1);
  setBottomPadding(1);
  setRightPadding(1);
}

//----------------------------------------------------------------------
void FListBox::adjustYOffset (std::size_t element_count)
{
  const std::size_t height = getClientHeight();

  if ( height == 0 || element_count == 0 )
    return;

  if ( scroll.yoffset > int(element_count - height) )
    scroll.yoffset = int(element_count - height);

  if ( scroll.yoffset < 0 )
    scroll.yoffset = 0;

  if ( selection.current < std::size_t(scroll.yoffset) )
    selection.current = std::size_t(scroll.yoffset);

  if ( scroll.yoffset < int(selection.current - height) )
    scroll.yoffset = int(selection.current - height);
}

//----------------------------------------------------------------------
void FListBox::adjustSize()
{
  FWidget::adjustSize();
  const std::size_t element_count = getCount();
  const std::size_t width = getClientWidth();
  const std::size_t height = getClientHeight();
  adjustYOffset (element_count);
  scroll.vbar->setMaximum (getScrollBarMaxVertical());
  scroll.vbar->setPageSize (int(element_count), int(height));
  scroll.vbar->setX (int(getWidth()));
  scroll.vbar->setHeight (height, false);
  scroll.vbar->resize();
  scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
  scroll.hbar->setPageSize (int(max_line_width), int(width) - 2);
  scroll.hbar->setY (int(getHeight()));
  scroll.hbar->setWidth (width, false);
  scroll.hbar->resize();

  if ( isHorizontallyScrollable() )
    scroll.hbar->show();
  else
    scroll.hbar->hide();

  if ( isVerticallyScrollable() )
    scroll.vbar->show();
  else
    scroll.vbar->hide();
}


// private methods of FListBox
//----------------------------------------------------------------------
auto FListBox::getString (FListBoxItems::iterator iter) -> FString
{
  return iter->getText();
}

//----------------------------------------------------------------------
void FListBox::init()
{
  initScrollBar (scroll.vbar, Orientation::Vertical, this, &FListBox::cb_vbarChange);
  initScrollBar (scroll.hbar, Orientation::Horizontal, this, &FListBox::cb_hbarChange);
  FListBox::setGeometry (FPoint{1, 1}, FSize{5, 4}, false);  // initialize geometry values
  mapKeyFunctions();
}

//----------------------------------------------------------------------
void FListBox::processClick() const
{
  emitCallback("clicked");
}

//----------------------------------------------------------------------
void FListBox::processSelect() const
{
  emitCallback("row-selected");
}

//----------------------------------------------------------------------
void FListBox::processRowChanged() const
{
  emitCallback("row-changed");
}

//----------------------------------------------------------------------
void FListBox::processChanged() const
{
  emitCallback("changed");
}

//----------------------------------------------------------------------
void FListBox::changeOnResize() const
{
  if ( FVTerm::getFOutput()->isNewFont() )
  {
    scroll.vbar->setGeometry (FPoint{int(getWidth()), 2}, FSize{2, getHeight() - 2});
    scroll.hbar->setGeometry (FPoint{1, int(getHeight())}, FSize{getWidth() - 2, 1});
  }
  else
  {
    scroll.vbar->setGeometry (FPoint{int(getWidth()), 2}, FSize{1, getHeight() - 2});
    scroll.hbar->setGeometry (FPoint{2, int(getHeight())}, FSize{getWidth() - 2, 1});
  }
}

//----------------------------------------------------------------------
inline void FListBox::updateScrollBarAfterRemoval (std::size_t item)
{
  scroll.hbar->setMaximum (getScrollBarMaxHorizontal());
  scroll.hbar->setPageSize (int(max_line_width), int(getMaxWidth()));

  if ( scroll.hbar->isShown() && isHorizontallyScrollable() )
    scroll.hbar->hide();

  const std::size_t element_count = getCount();
  scroll.vbar->setMaximum (getScrollBarMaxVertical());
  scroll.vbar->setPageSize (int(element_count), int(getHeight()) - 2);

  if ( scroll.vbar->isShown() && isVerticallyScrollable() )
    scroll.vbar->hide();

  if ( selection.current >= item && selection.current > 1 )
    selection.current--;

  selection.current = std::min(selection.current, element_count);
  scroll.yoffset = std::min(scroll.yoffset, int(element_count - getHeight()) + 2);
  scroll.yoffset = std::max(scroll.yoffset, 0);
}

//----------------------------------------------------------------------
auto FListBox::getScrollBarMaxHorizontal() const noexcept -> int
{
  return max_line_width > getMaxWidth()
         ? int(max_line_width - getMaxWidth())
         : 0;
}

//----------------------------------------------------------------------
auto FListBox::getScrollBarMaxVertical() const noexcept -> int
{
  const auto element_count = getCount();
  return element_count + 2 > getHeight()
         ? int(element_count - getHeight()) + 2
         : 0;
}

//----------------------------------------------------------------------
inline void FListBox::recalculateMaximumLineWidth()
{
  max_line_width = 0;

  for (const auto& listbox_item : data.itemlist)
  {
    const auto column_width = getColumnWidth(listbox_item.getText());
    max_line_width = std::max(column_width, max_line_width);
  }
}

//----------------------------------------------------------------------
void FListBox::lazyConvert(FListBoxItems::iterator iter, std::size_t y)
{
  if ( conv_type != ConvertType::Lazy || ! iter->getText().isEmpty() )
    return;

  lazy_inserter (*iter, data.source_container, y + std::size_t(scroll.yoffset));
  const auto column_width = getColumnWidth(iter->text);
  recalculateHorizontalBar (column_width, hasBrackets(iter));

  if ( scroll.hbar->isShown() )
    scroll.hbar->redraw();
}

}  // namespace finalcut

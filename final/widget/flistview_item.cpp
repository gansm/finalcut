/***********************************************************************
* flistview_item.cpp - FListViewItem and FListViewIterator             *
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

#include "final/util/emptyfstring.h"
#include "final/widget/flistview.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FListViewItem
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FListViewItem::FListViewItem (const FListViewItem& item)
  : FObject{item.getParent()}
  , column_list{item.column_list}
  , data_pointer{item.data_pointer}
{
  auto parent = getParent();

  if ( ! parent )
    return;

  if ( parent->isInstanceOf("FListView") )
  {
    static_cast<FListView*>(parent)->insert (this);
  }
  else if ( parent->isInstanceOf("FListViewItem") )
  {
    static_cast<FListViewItem*>(parent)->insert (this);
  }
}

//----------------------------------------------------------------------
FListViewItem::FListViewItem (iterator parent_iter)
  : FObject{(*parent_iter)->getParent()}
{
  insert (this, parent_iter);
}

//----------------------------------------------------------------------
FListViewItem::~FListViewItem()  // destructor
{
  // Remove from parent itemlist

  auto parent = getParent();

  if ( ! parent )
    return;

  try
  {
    if ( parent->isInstanceOf("FListView") )
    {
      static_cast<FListView*>(parent)->remove (this);
    }
    else if ( parent->isInstanceOf("FListViewItem") )
    {
      static_cast<FListViewItem*>(parent)->remove (this);
    }
  }
  catch (const std::exception& ex)
  {
    try
    {
      std::clog << FLog::LogLevel::Error
                << "Exception on removing this element: " << ex.what();
    }
    catch (const std::exception& ex_clog)
    {
      static_cast<void>(ex_clog);  // Ignore exceptions from std::clog
    }
  }
}


// public methods of FListViewItem
//----------------------------------------------------------------------
auto FListViewItem::getSortColumn() const -> int
{
  if ( ! *root )
    return -1;

  const auto& root_obj = static_cast<FListView*>(*root);
  return root_obj->getSortColumn();
}

//----------------------------------------------------------------------
auto FListViewItem::getText (int column) const -> FString
{
  if ( column < 1
    || column_list.empty()
    || column > int(column_list.size()) )
    return fc::emptyFString::get();

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  return column_list[index];
}

//----------------------------------------------------------------------
auto FListViewItem::getTreeDepth() const -> uInt
{
  const auto& parent = getParent();

  if ( parent && parent->isInstanceOf("FListViewItem") )
  {
    const auto& parent_item = static_cast<FListViewItem*>(parent);
    return parent_item->getTreeDepth() + 1;
  }

  return 0;
}

//----------------------------------------------------------------------
void FListViewItem::setText (int column, const FString& text)
{
  if ( column < 1
    || column_list.empty()
    || column > int(column_list.size()) )
    return;

  // Convert column position to address offset (index)
  const auto index = std::size_t(column - 1);
  auto parent = getParent();

  if ( parent && parent->isInstanceOf("FListView") )
  {
    auto listview = static_cast<FListView*>(parent);

    if ( ! listview->data.header[index].fixed_width )
    {
      const auto column_width = int(getColumnWidth(text));

      if ( column_width > listview->data.header[index].width )
        listview->data.header[index].width = column_width;
    }
  }

  column_list[index] = text;
}

//----------------------------------------------------------------------
auto FListViewItem::insert (FListViewItem* child) -> FObject::iterator
{
  // Add a FListViewItem as child element
  if ( ! child )
  {
    auto listview_obj = getFListViewOwner();
    return listview_obj ? listview_obj->getNullIterator() : FObject::iterator{};
  }

  return appendItem(child);
}

//----------------------------------------------------------------------
auto FListViewItem::insert ( FListViewItem* child
                           , iterator parent_iter ) const -> FObject::iterator
{
  if ( parent_iter == FObject::iterator{} )
    return FObject::iterator{};

  auto listview_obj = getFListViewOwner();

  if ( listview_obj && parent_iter == listview_obj->getNullIterator() )
    return listview_obj->getNullIterator();

  if ( *parent_iter )
  {
    if ( (*parent_iter)->isInstanceOf("FListView") )
    {
      // Add FListViewItem to a FListView parent
      auto parent = static_cast<FListView*>(*parent_iter);
      return parent->insert (child);
    }

    if ( (*parent_iter)->isInstanceOf("FListViewItem") )
    {
      // Add FListViewItem to a FListViewItem parent
      auto parent = static_cast<FListViewItem*>(*parent_iter);
      return parent->insert (child);
    }
  }

  return listview_obj
       ? listview_obj->getNullIterator()
       : FObject::iterator{};
}

//----------------------------------------------------------------------
void FListViewItem::remove (FListViewItem* item) const
{
  auto listview_obj = getFListViewOwner();

  if ( item == nullptr
    || (listview_obj && item == *listview_obj->getNullIterator()) )
    return;

  auto parent = item->getParent();

  // Search for a FListView parent in my object tree
  while ( parent && ! parent->isInstanceOf("FListView") )
  {
    parent = parent->getParent();
  }

  if ( parent == nullptr )
    return;

  if ( parent->isInstanceOf("FListView") )
  {
    auto listview = static_cast<FListView*>(parent);
    listview->remove(item);
  }
  else
  {
    parent = item->getParent();
    parent->delChild(item);
    auto parent_item = static_cast<FListViewItem*>(parent);
    parent_item->visible_lines--;

    if ( ! parent_item->hasChildren() )
    {
      parent_item->expandable = false;
      parent_item->is_expand = false;
    }
  }
}

//----------------------------------------------------------------------
void FListViewItem::expand()
{
  if ( isExpand() || ! hasChildren() )
    return;

  resetVisibleLineCounter();
  is_expand = true;
}

//----------------------------------------------------------------------
void FListViewItem::collapse()
{
  if ( ! isExpand() )
    return;

  resetVisibleLineCounter();
  is_expand = false;
}

// private methods of FListView
//----------------------------------------------------------------------
auto FListViewItem::appendItem (FListViewItem* child) -> FObject::iterator
{
  expandable = true;
  resetVisibleLineCounter();
  child->root = root;
  addChild (child);
  // Return iterator to child/last element
  return --FObject::end();
}

//----------------------------------------------------------------------
auto FListViewItem::getFListViewOwner() const -> FListView*
{
  auto obj = getParent();

  while ( obj )
  {
    if ( obj->isInstanceOf("FListView") )
      return static_cast<FListView*>(obj);

    obj = obj->getParent();
  }

  return nullptr;
}

//----------------------------------------------------------------------
void FListViewItem::replaceControlCodes()
{
  // Replace the control codes characters
  auto iter = column_list.begin();

  while ( iter != column_list.end() )
  {
    *iter = iter->replaceControlCodes();
    ++iter;
  }
}

//----------------------------------------------------------------------
auto FListViewItem::getVisibleLines() -> std::size_t
{
  if ( visible_lines > 1 )
    return visible_lines;

  visible_lines = 1;

  if ( ! isExpand() || ! hasChildren() )
    return visible_lines;

  auto iter = FObject::cbegin();

  while ( iter != FObject::cend() )
  {
    const auto& child = static_cast<FListViewItem*>(*iter);
    visible_lines += child->getVisibleLines();
    ++iter;
  }

  return visible_lines;
}

//----------------------------------------------------------------------
void FListViewItem::setCheckable (bool state)
{
  checkable = state;

  if ( *root )
  {
    auto root_obj = static_cast<FListView*>(*root);

    if ( ! root_obj->hasCheckableItems() && isCheckable() )
      root_obj->has_checkable_items = true;
  }
}

//----------------------------------------------------------------------
void FListViewItem::resetVisibleLineCounter()
{
  visible_lines = 0;
  auto parent = getParent();

  if ( parent && parent->isInstanceOf("FListViewItem") )
  {
    auto parent_item = static_cast<FListViewItem*>(parent);
    return parent_item->resetVisibleLineCounter();
  }
}


//----------------------------------------------------------------------
// class FListViewIterator
//----------------------------------------------------------------------

// constructor and destructor
//----------------------------------------------------------------------
FListViewIterator::FListViewIterator (Iterator iter)
  : node{iter}
{ }

// FListViewIterator operators
//----------------------------------------------------------------------
auto FListViewIterator::operator = (Iterator iter) -> FListViewIterator&
{
  iter_path = IteratorStack{};
  node = iter;
  position = 0;
  return *this;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator ++ () -> FListViewIterator&  // prefix
{
  nextElement(node);
  return *this;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator ++ (int) -> FListViewIterator  // postfix
{
  FListViewIterator tmp = *this;
  ++(*this);
  return tmp;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator -- () -> FListViewIterator&  // prefix
{
  prevElement(node);
  return *this;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator -- (int) -> FListViewIterator  // postfix
{
  FListViewIterator tmp = *this;
  --(*this);
  return tmp;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator += (int n) -> FListViewIterator&
{
  for (int i = n; i > 0 ; i--)
    nextElement(node);

  return *this;
}

//----------------------------------------------------------------------
auto FListViewIterator::operator -= (int n) -> FListViewIterator&
{
  for (int i = n; i > 0 ; i--)
    prevElement(node);

  return *this;
}

// private methods of FListViewIterator
//----------------------------------------------------------------------
void FListViewIterator::nextElement (Iterator& iter)
{
  const auto& item = static_cast<FListViewItem*>(*iter);

  if ( ! item )
    return;

  if ( item->isExpandable() && item->isExpand() )
  {
    iter_path.push(iter);
    iter = item->begin();
    position++;
    return;
  }

  position++;
  bool forward{};

  do
  {
    forward = false;  // Reset forward
    ++iter;

    if ( isRootLevel() )
      continue;

    const auto& parent_iter = iter_path.top();

    if ( iter == (*parent_iter)->cend() )
    {
      iter = parent_iter;
      iter_path.pop();
      forward = true;
    }
  }
  while ( forward );
}

//----------------------------------------------------------------------
void FListViewIterator::prevElement (Iterator& iter)
{
  auto start_iter = iter;

  if ( ! isRootLevel() )
  {
    const auto& parent_iter = iter_path.top();

    if ( start_iter == (*parent_iter)->cbegin() )  // First sub-item
    {
      iter = parent_iter;
      position--;
      iter_path.pop();
      return;
    }
  }

  --iter;
  auto item = static_cast<FListViewItem*>(*iter);

  if ( iter == start_iter )  // No changes
    return;

  position--;

  while ( item->isExpandable() && item->isExpand() )
  {
    iter_path.push(iter);
    iter = item->end();
    --iter;
    item = static_cast<FListViewItem*>(*iter);
  }
}

//----------------------------------------------------------------------
void FListViewIterator::parentElement()
{
  if ( isRootLevel() )
    return;

  const auto& parent_iter = iter_path.top();

  while ( node != parent_iter )
    prevElement(node);
}

}  // namespace finalcut

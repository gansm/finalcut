/***********************************************************************
* fwidget_events.cpp - Event mapping and standard event handlers       *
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

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fwidget.h"
#include "final/widget/fstatusbar.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

//----------------------------------------------------------------------
// class FWidget
//----------------------------------------------------------------------

// public methods of FWidget
//----------------------------------------------------------------------
auto FWidget::close() -> bool
{
  // Sends a close event and quits the application on acceptance

  FCloseEvent ev(Event::Close);
  FApplication::sendEvent(this, &ev);

  if ( ! ev.isAccepted() )
    return false;

  if ( this == getMainWidget() )
    quit();
  else
  {
    hide();
    auto app_object = FApplication::getApplicationObject();

    if ( app_object && ! flags.visibility.modal )
      app_object->addClose(this);
  }

  return true;
}

//----------------------------------------------------------------------
void FWidget::addAccelerator (FKey key, FWidget* obj) &
{
  // Adding a keyboard accelerator for the given widget

  auto widget = static_cast<FWidget*>(FWindow::getWindowWidget(obj));
  FAccelerator accel = { key, obj };

  if ( ! widget || widget == status_bar
    || (menu_bar && widget == menu_bar->asWidget()) )
    widget = getRootWidget();

  if ( widget )
    widget->accelerator_list.push_back(accel);
}

//----------------------------------------------------------------------
void FWidget::delAccelerator (FWidget* obj) &
{
  // Deletes all accelerators of the given widget

  auto widget = static_cast<FWidget*>(FWindow::getWindowWidget(this));

  if ( ! widget || widget == status_bar
    || (menu_bar && widget == menu_bar->asWidget()) )
    widget = getRootWidget();

  if ( ! widget || widget->accelerator_list.empty() )
    return;

  auto iter = widget->accelerator_list.cbegin();

  while ( iter != widget->accelerator_list.cend() )
  {
    if ( iter->object == obj )
      iter = widget->accelerator_list.erase(iter);
    else
      ++iter;
  }
}

//----------------------------------------------------------------------
auto FWidget::event (FEvent* ev) -> bool
{
  auto iter = event_map.find(ev->getType());

  // If the event type is not found,
  // call the base class event handler
  if ( iter == event_map.end() )
    return FObject::event(ev);

  iter->second(ev);
  return true;
}

//----------------------------------------------------------------------
void FWidget::onKeyPress (FKeyEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive key press events for the widget
}

//----------------------------------------------------------------------
void FWidget::onKeyUp (FKeyEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive key up events for the widget
}

//----------------------------------------------------------------------
void FWidget::onKeyDown (FKeyEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive key down events for the widget
}

//----------------------------------------------------------------------
void FWidget::onMouseDown (FMouseEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive mouse down events for the widget
}

//----------------------------------------------------------------------
void FWidget::onMouseUp (FMouseEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive mouse up events for the widget
}

//----------------------------------------------------------------------
void FWidget::onMouseDoubleClick (FMouseEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive mouse double clicks events for the widget
}

//----------------------------------------------------------------------
void FWidget::onWheel (FWheelEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive mouse wheel events for the widget
}

//----------------------------------------------------------------------
void FWidget::onMouseMove (FMouseEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive mouse move events for the widget
}

//----------------------------------------------------------------------
void FWidget::onFocusIn (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a widget focus event (get focus)

  redraw();  // Redraw widget when it gets the focus
}

//----------------------------------------------------------------------
void FWidget::onFocusOut (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a widget focus event (lost focus)

  redraw();  // Redraw widget when focus is lost
}

//----------------------------------------------------------------------
void FWidget::onChildFocusIn (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a child widget focus event (get focus)
}

//----------------------------------------------------------------------
void FWidget::onChildFocusOut (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a child widget focus event (lost focus)
}

//----------------------------------------------------------------------
void FWidget::onFailAtChildFocus (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a child widget focus event (focus failure)
}

//----------------------------------------------------------------------
void FWidget::onTermFocusIn (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a terminal focus-in event (terminal get focus)
}

//----------------------------------------------------------------------
void FWidget::onTermFocusOut (FFocusEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a terminal focus-out event (terminal lost focus)
}

//----------------------------------------------------------------------
void FWidget::onAccel (FAccelEvent*)
{
  // This event handler can be reimplemented in a subclass to receive
  // an event when an acceleration key is pressed for this widget
}

//----------------------------------------------------------------------
void FWidget::onResize (FResizeEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a resized event
}

//----------------------------------------------------------------------
void FWidget::onShow (FShowEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a widget show event
}

//----------------------------------------------------------------------
void FWidget::onHide (FHideEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive a widget hide event
}

//----------------------------------------------------------------------
void FWidget::onClose (FCloseEvent* ev)
{
  // This event handler can be reimplemented in a subclass
  // to receive a widget close event
  ev->accept();
}


// private methods of FWidget
//----------------------------------------------------------------------
void FWidget::mapEventFunctions()
{
  mapKeyEvents();
  mapMouseEvents();
  mapFocusEvents();
  mapWidgetEvents();
}

//----------------------------------------------------------------------
void FWidget::mapKeyEvents()
{
  // Key events

  event_map.insert (
  {
    { Event::KeyPress,
      [this] (FEvent* ev)
      {
        KeyPressEvent (static_cast<FKeyEvent*>(ev));
      }
    },
    { Event::KeyUp,
      [this] (FEvent* ev)
      {
        onKeyUp (static_cast<FKeyEvent*>(ev));
      }
    },
    { Event::KeyDown,
      [this] (FEvent* ev)
      {
        KeyDownEvent (static_cast<FKeyEvent*>(ev));
      }
    }
  } );
}

//----------------------------------------------------------------------
void FWidget::mapMouseEvents()
{
  // Mouse events

  event_map.insert (
  {
    { Event::MouseDown,
      [this] (FEvent* ev)
      {
        emitCallback("mouse-press");
        onMouseDown (static_cast<FMouseEvent*>(ev));
      }
    },
    { Event::MouseUp,
      [this] (FEvent* ev)
      {
        emitCallback("mouse-release");
        onMouseUp (static_cast<FMouseEvent*>(ev));
      }
    },
    { Event::MouseDoubleClick,
      [this] (FEvent* ev)
      {
        onMouseDoubleClick (static_cast<FMouseEvent*>(ev));
      }
    },
    { Event::MouseWheel,
      [this] (FEvent* ev)
      {
        emitWheelCallback(static_cast<FWheelEvent*>(ev));
        onWheel (static_cast<FWheelEvent*>(ev));
      }
    },
    { Event::MouseMove,
      [this] (FEvent* ev)
      {
        emitCallback("mouse-move");
        onMouseMove (static_cast<FMouseEvent*>(ev));
      }
    }
  } );
}

//----------------------------------------------------------------------
void FWidget::mapFocusEvents()
{
  // Focus events

  event_map.insert (
  {
    { Event::FocusIn,
      [this] (FEvent* ev)
      {
        emitCallback("focus-in");
        onFocusIn (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::FocusOut,
      [this] (FEvent* ev)
      {
        emitCallback("focus-out");
        onFocusOut (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::ChildFocusIn,
      [this] (FEvent* ev)
      {
        onChildFocusIn (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::ChildFocusOut,
      [this] (FEvent* ev)
      {
        onChildFocusOut (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::FailAtChildFocus,
      [this] (FEvent* ev)
      {
        onFailAtChildFocus (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::TerminalFocusOut,
      [this] (FEvent* ev)
      {
        onTermFocusOut (static_cast<FFocusEvent*>(ev));
      }
    },
    { Event::TerminalFocusIn,
      [this] (FEvent* ev)
      {
        onTermFocusIn (static_cast<FFocusEvent*>(ev));
      }
    }
  } );
}

//----------------------------------------------------------------------
void FWidget::mapWidgetEvents()
{
  // Widget events

  event_map.insert (
  {
    { Event::Accelerator,
      [this] (FEvent* ev)
      {
        onAccel (static_cast<FAccelEvent*>(ev));
      }
    },
    { Event::Resize,
      [this] (FEvent* ev)
      {
        onResize (static_cast<FResizeEvent*>(ev));
      }
    },
    { Event::Show,
      [this] (FEvent* ev)
      {
        onShow (static_cast<FShowEvent*>(ev));
      }
    },
    { Event::Hide,
      [this] (FEvent* ev)
      {
        onHide (static_cast<FHideEvent*>(ev));
      }
    },
    { Event::Close,
      [this] (FEvent* ev)
      {
        onClose (static_cast<FCloseEvent*>(ev));
      }
    }
  } );
}

//----------------------------------------------------------------------
void FWidget::KeyPressEvent (FKeyEvent* kev)
{
  auto change_focus = [this] (const auto& key)
  {
    if ( isFocusNextKey(key) )
      return focusNextChild();

    if ( isFocusPrevKey(key) )
      return focusPrevChild();

    return false;
  };

  FWidget* widget(this);

  while ( widget )
  {
    widget->onKeyPress(kev);

    if ( ! kev->isAccepted() && change_focus(kev->key()) )
      return;

    if ( kev->isAccepted()
      || widget->isRootWidget()
      || widget->getFlags().visibility.modal )
      return;

    widget = widget->getParentWidget();
  }
}

//----------------------------------------------------------------------
void FWidget::KeyDownEvent (FKeyEvent* kev)
{
  FWidget* widget(this);

  while ( widget )
  {
    widget->onKeyDown(kev);

    if ( kev->isAccepted() || widget->isRootWidget() )
      break;

    widget = widget->getParentWidget();
  }
}

//----------------------------------------------------------------------
void FWidget::emitWheelCallback (const FWheelEvent* ev) const
{
  const auto& wheel = ev->getWheel();

  if ( wheel == MouseWheel::Up )
    emitCallback("mouse-wheel-up");
  else if ( wheel == MouseWheel::Down )
    emitCallback("mouse-wheel-down");
}

//----------------------------------------------------------------------
void FWidget::processDestroy() const
{
  emitCallback("destroy");
}

//----------------------------------------------------------------------
void FWidget::removeQueuedEvent() const
{
  auto app_object = FApplication::getApplicationObject();

  if ( app_object )
    app_object->removeQueuedEvent(this);
}

//----------------------------------------------------------------------
void FWidget::removeQueuedDraw() const
{
  auto app_object = FApplication::getApplicationObject();

  if ( app_object )
    app_object->removeQueuedDraw(this);
}

}  // namespace finalcut

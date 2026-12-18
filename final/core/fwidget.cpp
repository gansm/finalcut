/***********************************************************************
* fwidget.cpp - Intermediate base class for all widget objects         *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2015-2026 Markus Gans                                      *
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
#include <vector>

#include "final/core/fapplication.h"
#include "final/core/fstartoptions.h"
#include "final/core/fwidgetcolors.h"
#include "final/core/fwidget.h"
#include "final/menu/fmenubar.h"
#include "final/output/tty/ftermdata.h"
#include "final/util/flog.h"
#include "final/util/fstring.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

namespace internal
{

struct var
{
  static FWidget* root_widget;  // global FWidget object
};

FWidget* var::root_widget{nullptr};

}  // namespace internal

// static class attributes
FStatusBar*           FWidget::status_bar{nullptr};
FMenuBarInterface*    FWidget::menu_bar{nullptr};
FWidget*              FWidget::first_shown_widget{nullptr};
FWidget::FWidgetList* FWidget::dialog_list{nullptr};
FWidget::FWidgetList* FWidget::always_on_top_list{nullptr};
bool                  FWidget::dont_raise_window{false};
bool                  FWidget::init_terminal{false};
bool                  FWidget::init_desktop{false};
uInt                  FWidget::modal_dialog_counter{};

//----------------------------------------------------------------------
// class FWidget
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FWidget::FWidget (FWidget* parent)
  : FObject{parent}
{
  // init bit field with 0
  memset (&flags.feature, 0, sizeof(flags.feature));
  memset (&flags.visibility, 0, sizeof(flags.visibility));
  memset (&flags.focus, 0, sizeof(flags.focus));
  memset (&flags.shadow, 0, sizeof(flags.shadow));
  memset (&flags.type, 0, sizeof(flags.type));

  flags.feature.active = true;             // Enable widget by default
  flags.visibility.visible = true;         // A widget is visible by default
  flags.focus.focusable = true;            // A widget is focusable by default
  flags.visibility.visible_cursor = true;  // A widget has a visible cursor by default
  setWidgetProperty (true);                // This FObject is a widget

  if ( ! parent )
  {
    if ( internal::var::root_widget )
    {
      setExitMessage("FWidget: No parent defined! "
                     "There should be only one root object");
      FApplication::exit(EXIT_FAILURE);
      return;
    }

    initRootWidget();
  }
  else
  {
    woffset = parent->wclient_offset;
  }

  mapEventFunctions();
  flags.visibility.visible_cursor = false;
  merging_border_mask.setSize (getWidth(), getHeight());
}

//----------------------------------------------------------------------
FWidget::~FWidget()  // destructor
{
  processDestroy();
  delCallback();
  removeQueuedEvent();
  removeQueuedDraw();

  // unset clicked widget
  if ( this == getClickedWidget() )
    setClickedWidget(nullptr);

  // unset keyboard widget
  if ( this == FApplication::getKeyboardWidget() )
    FApplication::setKeyboardWidget(nullptr);

  // unset the local window widget focus
  if ( flags.focus.focus && getMainWidget() != this )
  {
    auto window = FWindow::getWindowWidget(this);

    if ( window && window != this )
      window->setWindowFocusWidget(nullptr);
  }

  // unset the global widget focus
  if ( this == FWidget::getFocusWidget() )
    FWidget::setFocusWidget(nullptr);

  // unset main widget
  if ( this == getMainWidget() )
  {
    setMainWidget(nullptr);
    quit();
  }

  accelerator_list.clear();

  // finish the program
  if ( internal::var::root_widget == this )
    finish();
}


// public methods of FWidget
//----------------------------------------------------------------------
auto FWidget::getRootWidget() const -> FWidget*
{
  auto obj = static_cast<FWidget*>(getSelf());
  auto p_obj = getParentWidget();

  while ( ! obj->isRootWidget() && p_obj )
  {
    obj = p_obj;
    p_obj = p_obj->getParentWidget();
  }

  return obj;
}

//----------------------------------------------------------------------
auto FWidget::getParentWidget() const -> FWidget*
{
  auto p_obj = getParent();

  if ( p_obj && p_obj->isWidget() )
    return static_cast<FWidget*>(p_obj);

  return nullptr;
}

//----------------------------------------------------------------------
auto FWidget::getColorTheme() -> std::shared_ptr<FWidgetColors>&
{
  static const auto& color_theme = std::make_unique<std::shared_ptr<FWidgetColors>>();
  return *color_theme;
}

//----------------------------------------------------------------------
void FWidget::setMainWidget (FWidget* obj)
{
  main_widget = obj;
  auto app_object = FApplication::getApplicationObject();

  if ( obj && app_object && ! getFocusWidget() )
  {
    dont_raise_window = true;
    app_object->focusFirstChild();
    dont_raise_window = false;
  }
}

//----------------------------------------------------------------------
void FWidget::setStatusBarMessage (const FString& msg)
{
  status_bar_message = msg;
}

//----------------------------------------------------------------------
void FWidget::setVisible (bool state)
{
  flags.visibility.visible = state;
}

//----------------------------------------------------------------------
void FWidget::unsetVisible()
{
  setVisible(false);
}

//----------------------------------------------------------------------
void FWidget::setEnable (bool state)
{
  if ( state )
    emitCallback("enable");
  else
    emitCallback("disable");

  flags.feature.active = state;
}

//----------------------------------------------------------------------
void FWidget::unsetEnable()
{
  setEnable(false);
}

//----------------------------------------------------------------------
void FWidget::setDisable()
{
  setEnable(false);
}

//----------------------------------------------------------------------
void FWidget::setVisibleCursor (bool state)
{
  flags.visibility.visible_cursor = state;
}

//----------------------------------------------------------------------
void FWidget::unsetVisibleCursor()
{
  setVisibleCursor(false);
}

//----------------------------------------------------------------------
auto FWidget::ignorePadding (bool state) -> bool
{
  return (flags.feature.ignore_padding = state);
}

//----------------------------------------------------------------------
auto FWidget::acceptPadding() -> bool
{
  return (flags.feature.ignore_padding = false);
}

//----------------------------------------------------------------------
void FWidget::setForegroundColor (FColor color)
{
  // valid colors -1..255
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    foreground_color = color;
}

//----------------------------------------------------------------------
void FWidget::setBackgroundColor (FColor color)
{
  // valid colors -1..255
  if ( color == FColor::Default || (color >> 8) == FColor::Black )
    background_color = color;
}

//----------------------------------------------------------------------
void FWidget::resetColors()
{
  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    if ( child->isWidget() )
    {
      auto widget = static_cast<FWidget*>(child);
      widget->resetColors();
    }
  }
}

//----------------------------------------------------------------------
void FWidget::useParentWidgetColor()
{
  const auto& parent_widget = getParentWidget();

  if ( parent_widget )
  {
    setForegroundColor (parent_widget->getForegroundColor());
    setBackgroundColor (parent_widget->getBackgroundColor());
  }
  else  // Fallback
  {
    const auto& wc_dialog = getColorTheme()->dialog;
    setForegroundColor (wc_dialog.fg);
    setBackgroundColor (wc_dialog.bg);
  }

  setColor();
}

//----------------------------------------------------------------------
void FWidget::setColor() const
{
  // Changes colors to the widget default colors
  setColor (foreground_color, background_color);
}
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
void FWidget::clearStatusBarMessage()
{
  status_bar_message.clear();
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
void FWidget::flushChanges()
{
  // This method can be reimplemented in a subclass
  // to handle pending changes
}

//----------------------------------------------------------------------
void FWidget::quit()
{
  FApplication::exit(EXIT_SUCCESS);
}


// protected methods of FWidget
//----------------------------------------------------------------------
void FWidget::addPreprocessingHandler ( const FVTerm* instance
                                      , FPreprocessingFunction&& function )
{
  if ( ! getCurrentPrintRegion() )
    FWidget::getPrintRegion();

  FVTerm::addPreprocessingHandler (instance, std::move(function));
}

//----------------------------------------------------------------------
void FWidget::delPreprocessingHandler (const FVTerm* instance)
{
  if ( ! getCurrentPrintRegion() )
    FWidget::getPrintRegion();

  FVTerm::delPreprocessingHandler (instance);
}

//----------------------------------------------------------------------
void FWidget::setStatusBar (FStatusBar* sbar)
{
  if ( status_bar == sbar )
    return;

  if ( sbar )
    delete status_bar;

  status_bar = sbar;
}

//----------------------------------------------------------------------
void FWidget::setMenuBar (FMenuBarInterface* mbar)
{
  if ( menu_bar == mbar )
    return;

  if ( mbar )
    delete menu_bar;

  menu_bar = mbar;
}


// private methods of FWidget
//----------------------------------------------------------------------
auto FWidget::getGlobalWidget() -> FWidget*&
{
  return internal::var::root_widget;
}

//----------------------------------------------------------------------
void FWidget::determineDesktopSize()
{
  // Determine width and height of the terminal

  detectTerminalSize();
  auto width = getDesktopWidth();
  auto height = getDesktopHeight();
  setDesktopWidgetSize(width, height);
}

//----------------------------------------------------------------------
void FWidget::initRootWidget()
{
  try
  {
    // Initialize widget lists
    dialog_list        = new FWidgetList();
    always_on_top_list = new FWidgetList();
  }
  catch (const std::bad_alloc&)
  {
    badAllocOutput ("FWidgetList");
    return;
  }

  // Initialize default widget colors
  // (before terminal detection and internal::var::root_widget is set)
  initColorTheme();

  // Root widget basic initialization
  internal::var::root_widget = this;
  first_shown_widget = nullptr;
  modal_dialog_counter = 0;
  status_bar = nullptr;

  // Determine width and height of the terminal
  determineDesktopSize();
}

//----------------------------------------------------------------------
void FWidget::finish()
{
  delete dialog_list;
  dialog_list = nullptr;
  delete always_on_top_list;
  always_on_top_list = nullptr;
  internal::var::root_widget = nullptr;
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
inline auto FWidget::isDefaultTheme() -> bool
{
  FStringList default_themes
  {
    "default8ColorTheme",
    "default16ColorTheme",
    "default8ColorDarkTheme",
    "default16ColorDarkTheme"
  };

  auto iter = std::find ( default_themes.cbegin()
                        , default_themes.cend()
                        , getColorTheme()->getClassName() );
  return iter != default_themes.cend();  // Default theme found
}

//----------------------------------------------------------------------
void FWidget::initColorTheme()
{
  // Sets the default color theme

  if ( getColorTheme().use_count() > 0 && ! isDefaultTheme() )
    return;  // A user theme is in use

  if ( FStartOptions::getInstance().bits.dark_theme )
  {
    if ( FVTerm::getFOutput()->getMaxColor() < 16 )  // for 8 color mode
      setColorTheme<default8ColorDarkTheme>();
    else
      setColorTheme<default16ColorDarkTheme>();
  }
  else  // Default theme
  {
    if ( FVTerm::getFOutput()->getMaxColor() < 16 )  // for 8 color mode
      setColorTheme<default8ColorTheme>();
    else
      setColorTheme<default16ColorTheme>();
  }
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

//----------------------------------------------------------------------
void FWidget::setStatusBarText (bool state) const
{
  if ( ! isEnabled() || ! getStatusBar() )
    return;

  if ( state )
  {
    const auto& msg = getStatusBarMessage();
    const auto& curMsg = getStatusBar()->getMessage();

    if ( curMsg != msg )
      getStatusBar()->setMessage(msg);
  }
  else
  {
    getStatusBar()->clearMessage();
  }

  getStatusBar()->drawMessage();
}


// non-member functions
//----------------------------------------------------------------------
void detectTerminalSize()
{
  const auto& r = internal::var::root_widget;
  FVTerm::getFOutput()->detectTerminalSize();
  r->adjust_wsize.setRect (1, 1, r->getDesktopWidth(), r->getDesktopHeight());
  r->woffset.setRect (0, 0, r->getDesktopWidth(), r->getDesktopHeight());
  r->wclient_offset.setCoordinates
  (
    r->padding.left,
    r->padding.top,
    int(r->getDesktopWidth()) - 1 - r->padding.right,
    int(r->getDesktopHeight()) - 1 - r->padding.bottom
  );
}

}  // namespace finalcut

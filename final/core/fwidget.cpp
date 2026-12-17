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
auto FWidget::mergingBorder_ref (Side side) -> std::vector<bool>&
{
  auto& mask = merging_border_mask;

  switch ( side )
  {
    case Side::Top:
      return mask.top;

    case Side::Right:
      return mask.right;

    case Side::Bottom:
      return mask.bottom;

    case Side::Left:
      return mask.left;

    default:
      throw std::invalid_argument{"Invalid side"};
  }
}

//----------------------------------------------------------------------
auto FWidget::getPrintPos() -> FPoint
{
  const auto& cur = getPrintCursor();
  return { cur.getX() - woffset.getX1() - getX() + 1
         , cur.getY() - woffset.getY1() - getY() + 1 };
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
auto FWidget::setCursorPos (const FPoint& pos) -> bool
{
  // sets the input cursor position

  widget_cursor_position.setPoint(pos);

  if ( ! flags.focus.focus
    || flags.visibility.hidden
    || isWindowWidget()
    || ! FWindow::getWindowWidget(this) )
    return false;

  const auto& region = getPrintRegion();

  if ( ! region->hasOwner() )
    return false;

  const auto& region_owner = region->getOwner<FVTerm*>();
  const auto& region_widget = static_cast<FWidget*>(region_owner);
  int woffsetX = getTermX() - region_widget->getTermX();
  int woffsetY = getTermY() - region_widget->getTermY();

  if ( isChildPrintRegion() )
  {
    woffsetX += (1 - region_widget->getLeftPadding());
    woffsetY += (1 - region_widget->getTopPadding());
  }

  bool visible = ! isCursorHideable() || flags.visibility.visible_cursor;
  setRegionCursor ( { woffsetX + pos.getX()
                    , woffsetY + pos.getY() }
                  , visible
                  , region );
  return true;
}

//----------------------------------------------------------------------
void FWidget::unsetCursorPos()
{
  setCursorPos ({-1, -1});
}

//----------------------------------------------------------------------
void FWidget::setPrintPos (const FPoint& pos)
{
  const FPoint p{ woffset.getX1() + getX() + pos.getX() - 1,
                  woffset.getY1() + getY() + pos.getY() - 1 };
  setCursor(p);
}

//----------------------------------------------------------------------
void FWidget::print (const FPoint& pos)
{
  setPrintPos (pos);
}

//----------------------------------------------------------------------
void FWidget::setMergingBorder (Side side, bool bit)
{
  auto& mask = merging_border_mask;

  switch ( side )
  {
    case Side::Top:
      std::fill(mask.top.begin(), mask.top.end(), bit);
      break;

    case Side::Right:
      std::fill(mask.right.begin(), mask.right.end(), bit);
      break;

    case Side::Bottom:
      std::fill(mask.bottom.begin(), mask.bottom.end(), bit);
      break;

    case Side::Left:
      std::fill(mask.left.begin(), mask.left.end(), bit);
      break;

    default:
      throw std::invalid_argument{"Invalid side"};
  }
}

//----------------------------------------------------------------------
void FWidget::unsetMergingBorder (Side side)
{
  setMergingBorder(side, false);
}

//----------------------------------------------------------------------
void FWidget::setMergingBorder (Side side, int pos, bool bit)
{
  if ( pos < 1 )
    return;

  const auto index = uLong(pos - 1);
  auto& mask = merging_border_mask;

  auto& side_line = [&mask, side] () -> std::vector<bool>&
  {
    switch ( side )
    {
      case Side::Top:
        return mask.top;

      case Side::Right:
        return mask.right;

      case Side::Bottom:
        return mask.bottom;

      case Side::Left:
        return mask.left;

      default:
        throw std::invalid_argument{"Invalid side"};
    }
  }();

  if ( index < side_line.size() )
    side_line[index] = bit;
}

//----------------------------------------------------------------------
void FWidget::unsetMergingBorder (Side side, int pos)
{
  setMergingBorder(side, pos, false);
}

//----------------------------------------------------------------------
auto FWidget::childWidgetAt (const FPoint& pos) & -> FWidget*
{
  if ( ! hasChildren() )
    return nullptr;

  for (auto* child : getChildren())
  {
    if ( ! child->isWidget() )
      continue;

    auto widget = static_cast<FWidget*>(child);

    if ( widget->isEnabled()
      && widget->isShown()
      && ! widget->isWindowWidget()
      && widget->getTermGeometry().contains(pos) )
    {
      auto sub_child = widget->childWidgetAt(pos);
      return ( sub_child != nullptr ) ? sub_child : widget;
    }
  }

  return nullptr;
}

//----------------------------------------------------------------------
auto FWidget::numOfFocusableChildren() & -> int
{
  if ( ! hasChildren() )
    return 0;

  int num{0};

  for (const auto* child : getChildren())
  {
    if ( child->isWidget() )
    {
      const auto& widget = static_cast<const FWidget*>(child);

      if ( widget->isEnabled()
        && widget->isShown()
        && widget->acceptFocus()
        && ! widget->isWindowWidget() )
        num++;
    }
  }

  return num;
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
void FWidget::redraw (RedrawMode redraw_mode)
{
  if ( ! isShown() )
    return;

  if ( redraw_mode == RedrawMode::Synchronous )
  {
    recursiveDraw();
    flags.visibility.needs_redraw = false;
    return;
  }

  if ( needsRedraw() )
    return;

  flags.visibility.needs_redraw = true;
  auto app_object = FApplication::getApplicationObject();

  if ( app_object )
    app_object->queueDraw(this);
}

//----------------------------------------------------------------------
void FWidget::resize()
{
  adjustSize();

  // Resize the four merging border masks
  merging_border_mask.setSize (getWidth(), getHeight());
}

//----------------------------------------------------------------------
void FWidget::show()
{
  // Make the widget visible and draw it

  if ( ! isViewable() )
    return;

  initDesktopOnShown();  // Initialize desktop on first call
  startShow();
  initWidgetLayout();    // Makes initial layout settings
  adjustSize();          // Alignment before drawing
  draw();                // Draw the widget
  flags.visibility.hidden = false;
  flags.visibility.shown = true;
  showChildWidgets();
  finalizeShow();

  FShowEvent show_ev (Event::Show);
  FApplication::sendEvent(this, &show_ev);
}

//----------------------------------------------------------------------
void FWidget::hide()
{
  // Hide the widget

  flags.visibility.hidden = true;

  if ( ! isVisible() )
    return;

  flags.visibility.shown = false;

  if ( flags.visibility.visible_cursor && FWidget::getFocusWidget() == this )
  {
    getPrintRegion()->input_cursor_visible = false;
  }

  if ( ! isDialogWidget()
    && FWidget::getFocusWidget() == this
    && ! focusPrevChild() )
  {
    if ( FWidget::getFocusWidget() )
      FWidget::getFocusWidget()->unsetFocus();

    FWidget::setFocusWidget(getParentWidget());
  }

  FHideEvent hide_ev (Event::Hide);
  FApplication::sendEvent(this, &hide_ev);
}

//----------------------------------------------------------------------
void FWidget::move (const FPoint& pos)
{
  wsize.move(pos);
  adjust_wsize.move(pos);
}

//----------------------------------------------------------------------
void FWidget::drawBorder()
{
  finalcut::drawBorder (this, FRect(FPoint{1, 1}, getSize()));
}

//----------------------------------------------------------------------
void FWidget::quit()
{
  FApplication::exit(EXIT_SUCCESS);
}


// protected methods of FWidget
//----------------------------------------------------------------------
auto FWidget::getPrintRegion() -> FVTerm::FTermRegion*
{
  // returns the print region of this object

  if ( getCurrentPrintRegion() )
    return getCurrentPrintRegion();

  FWidget* obj{};
  FWidget* p_obj = this;

  do
  {
    obj = p_obj;
    p_obj = static_cast<FWidget*>(obj->getParent());
  }
  while ( ! obj->getVWin() && ! obj->getChildPrintRegion() && p_obj );

  if ( obj->getVWin() )
  {
    setPrintRegion (obj->getVWin());
    return getCurrentPrintRegion();
  }

  if ( obj->getChildPrintRegion() )
  {
    setPrintRegion (obj->getChildPrintRegion());
    return getCurrentPrintRegion();
  }

  return getVirtualDesktop();
}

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
auto FWidget::isChildPrintRegion() const -> bool
{
  const auto& p_obj = static_cast<FWidget*>(getParent());
  return ( p_obj
        && p_obj->getChildPrintRegion()
        && p_obj->getChildPrintRegion() == getCurrentPrintRegion() );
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

//----------------------------------------------------------------------
void FWidget::hideRegion (const FSize& size)
{
  if ( size.isEmpty() )
    return;

  const auto& parent_widget = getParentWidget();

  if ( parent_widget )
  {
    FColor fg = parent_widget->getForegroundColor();
    FColor bg = parent_widget->getBackgroundColor();
    setColor (fg, bg);
  }
  else
  {
    auto color_theme_dialog = getColorTheme()->dialog;
    FColor fg = color_theme_dialog.fg;
    FColor bg = color_theme_dialog.bg;
    setColor (fg, bg);
  }

  if ( size.getWidth() == 0 )
    return;

  for (auto y{0}; y < int(size.getHeight()); y++)
  {
    print() << FPoint{1, 1 + y} << FString{size.getWidth(), L' '};
  }

  flush();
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
void FWidget::initWidgetLayout()
{
  initLayout();

  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    if ( child->isWidget() )
    {
      auto widget = static_cast<FWidget*>(child);
      widget->initWidgetLayout();
    }
  }

  flags.visibility.initialize_layout = true;
}

//----------------------------------------------------------------------
inline void FWidget::initDesktopOnShown() const
{
  // Initialize desktop on first call

  if ( init_desktop || ! internal::var::root_widget )
    return;

  internal::var::root_widget->initDesktop();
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
inline void FWidget::drawDesktop()
{
  auto color_theme_term = getColorTheme()->term;
  setColor (color_theme_term.fg, color_theme_term.bg);
  clearRegion (getVirtualDesktop());
}

//----------------------------------------------------------------------
inline void FWidget::startShow()
{
  if ( first_shown_widget )
    return;

  FVTerm::startDrawing();
  first_shown_widget = this;
}

//----------------------------------------------------------------------
inline void FWidget::finalizeShow() const
{
  if ( ! first_shown_widget || first_shown_widget != this )
    return ;

  FVTerm::finishDrawing();
  forceTerminalUpdate();
  first_shown_widget = nullptr;
}

//----------------------------------------------------------------------
inline void FWidget::showChildWidgets()
{
  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    auto child_widget = static_cast<FWidget*>(child);

    if ( child->isWidget() && ! child_widget->flags.visibility.hidden )
      child_widget->show();
  }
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
void FWidget::draw()
{
  // This method must be reimplemented in a subclass
  // for drawing the widget

  if ( isRootWidget() )
    drawDesktop();
}

//----------------------------------------------------------------------
void FWidget::recursiveDraw()
{
  // Redraw the widgets recursively unless they are hidden.

  draw();
  flags.visibility.needs_redraw = false;  // Reset flag
  drawChildren();
}

//----------------------------------------------------------------------
inline void FWidget::drawChildren()
{
  // Draw child elements

  if ( ! hasChildren() )
    return;

  for (auto* child : getChildren())
  {
    if ( ! child->isWidget() )
      continue;

    auto child_widget = static_cast<FWidget*>(child);
    child_widget->recursiveDraw();
  }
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

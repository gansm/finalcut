/***********************************************************************
* fapplication.cpp - Manages the application events                    *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2013-2026 Markus Gans                                      *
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

#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <ostream>
#include <string>
#include <thread>

#include "final/core/fapplication.h"
#include "final/core/fevent.h"
#include "final/core/fstartoptions.h"
#include "final/core/fwidgetcolors.h"
#include "final/dialog/fmessagebox.h"
#include "final/eventloop/eventloop.h"
#include "final/eventloop/timer_monitor.h"
#include "final/input/fmouse.h"
#include "final/menu/fmenu.h"
#include "final/menu/fmenubar.h"
#include "final/output/tty/ftermdata.h"
#include "final/output/tty/ftermios.h"
#include "final/output/tty/ftermxterminal.h"
#include "final/util/flog.h"
#include "final/util/flogger.h"
#include "final/widget/fstatusbar.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

namespace internal
{

static auto hasModalWindowAsParent (FWidget* widget) -> bool
{
  FWidgetFlags search_flags{};
  search_flags.visibility.modal = true;
  return FWindow::getWindowWidget(widget, search_flags);
}

struct var
{
  static FApplication* app_object;  // Global application object
  static bool          exit_loop;   // Flag to exit the local event loop
};

FApplication*  var::app_object {nullptr};
bool           var::exit_loop  {false};

}  // namespace internal

// Static attributes
FWidget*        FWidget::main_widget             {nullptr};  // main application widget
FWidget*        FWidget::active_window           {nullptr};  // the active window
FWidget*        FWidget::focus_widget            {nullptr};  // has keyboard input focus
FWidget*        FWidget::clicked_widget          {nullptr};  // is focused by click
FWidget*        FApplication::clicked_widget     {nullptr};  // is focused by click
FWidget*        FApplication::wheel_widget       {nullptr};  // is focused on wheel
FWidget*        FWidget::open_menu               {nullptr};  // currently open menu
FMenuInterface* FWidget::open_menu_interface     {nullptr};  // currently open menu interface
FWidget*        FWidget::move_resize_widget      {nullptr};  // move or resize by keyboard
FWidget*        FApplication::keyboard_widget    {nullptr};  // has the keyboard focus
int             FApplication::loop_level         {0};        // event loop level
int             FApplication::quit_code          {EXIT_SUCCESS};
bool            FApplication::quit_now           {false};
uInt64          FApplication::next_event_wait    {5000};     // 5 ms (200 Hz)
TimeValue       FApplication::time_last_event    {};
std::streambuf* FApplication::default_clog_rdbuf {nullptr};

// FEvent friend function forward declaration
void setSend (FEvent&, bool = true);
void setQueued (FEvent&, bool = true);


//----------------------------------------------------------------------
// class FApplication
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FApplication::FApplication (const int& arg_c, char* arg_v[])
  : FWidget{processParameters(Args(arg_v, arg_v + arg_c))}
  , app_args{arg_v, arg_v + arg_c}
{
  if ( quit_now )
    return;

  if ( internal::var::app_object )
  {
    setExitMessage("FApplication: There should be "
                   "only one application object");
    FApplication::exit(EXIT_FAILURE);
    return;
  }

  // First define the application object
  internal::var::app_object = this;

  init();
}

//----------------------------------------------------------------------
FApplication::~FApplication()  // destructor
{
  internal::var::app_object = nullptr;

  if ( eventInQueue() )
    event_queue.clear();

  // Unset the resize handler
  FTermData::getInstance().setResizeHandler(nullptr);

  resetLog();
}


// public methods of FApplication
//----------------------------------------------------------------------
auto FApplication::getMainLoop() -> EventLoop&
{
  return *main_loop;
}

//----------------------------------------------------------------------
auto FApplication::getApplicationObject() -> FApplication*
{
  return internal::var::app_object;
}

//----------------------------------------------------------------------
auto FApplication::getKeyboardWidget() -> FWidget*
{
  return keyboard_widget;
}

//----------------------------------------------------------------------
auto FApplication::getLog() -> FLogPtr&
{
  // Global logger object
  static const auto& logger = std::make_unique<FLogPtr>();

  if ( logger && *logger == nullptr
    && ( ! isQuit() || getStartOptions().bits.is_being_initialized) )
  {
    *logger = std::make_shared<FLogger>();

    // Set the logger as rdbuf of clog
    std::clog.rdbuf(logger->get());
  }

  return *logger;
}

//----------------------------------------------------------------------
void FApplication::setLog (const FLogPtr& log)
{
  FLogPtr& logger = getLog();
  logger.reset();
  logger = log;

  if ( ! logger )
    return;

  // Register callback
  logger->setLogCallback( [] ()
                          {
                            if ( internal::var::app_object )
                              internal::var::app_object->queueLog();
                          } );

  // Set the logger as rdbuf of clog
  std::clog.rdbuf(logger.get());
}

//----------------------------------------------------------------------
auto FApplication::isQuit() -> bool
{
  return internal::var::app_object ? quit_now : true;
}

//----------------------------------------------------------------------
#if defined(UNIT_TEST)
void FApplication::start()  // Simulates application start
{
  quit_now = false;
}
#endif  // defined(UNIT_TEST)

//----------------------------------------------------------------------
auto FApplication::exec() -> int  // run
{
  if ( quit_now )
  {
    quit_now = false;
    return quit_code;
  }

  quit_code = EXIT_SUCCESS;
  enterLoop();
  return quit_code;
}

//----------------------------------------------------------------------
auto FApplication::enterLoop() -> int  // event loop
{
  loop_level++;
  quit_now = false;

  const bool old_app_exit_loop = internal::var::exit_loop;
  internal::var::exit_loop = false;

  runEventLoop();  // Enter the loop

  internal::var::exit_loop = old_app_exit_loop;
  loop_level--;
  scheduleDrawEvent();  // Redraw requests whose draw event was dropped
  return 0;
}

//----------------------------------------------------------------------
void FApplication::exitLoop() const
{
  internal::var::exit_loop = true;
}

//----------------------------------------------------------------------
void FApplication::exit (int retcode)
{
  quit_now  = true;
  quit_code = retcode;
}

//----------------------------------------------------------------------
void FApplication::quit() const
{
  FApplication::exit(EXIT_SUCCESS);
}

//----------------------------------------------------------------------
auto FApplication::sendEvent (FObject* receiver, FEvent* event ) -> bool
{
  if ( quit_now
    || internal::var::exit_loop
    || ! (bool(receiver) && bool(event))
    || ! isEventProcessable (receiver, event) )
    return false;

  // Sends the event event directly to receiver
  const auto& ret = receiver->event(event);
  setSend(*event);
  return ret;
}

//----------------------------------------------------------------------
void FApplication::queueEvent (FObject* receiver, std::unique_ptr<FEvent>&& event)
{
  if ( ! (bool(receiver) && bool(event.get())) )
    return;

  // queue this event
  setQueued(*event);
  event_queue.emplace_back (receiver, std::move(event));
}

//----------------------------------------------------------------------
void FApplication::sendQueuedEvents()
{
  while ( eventInQueue() )
  {
    // Take the event out of the queue BEFORE dispatching it
    auto event_pair = std::move(event_queue.front());
    event_queue.pop_front();

    auto& receiver = event_pair.first;
    auto& event = event_pair.second;
    const auto event_type = event->getType();
    setQueued(*event, false);
    sendEvent(receiver, event.get());

    // A dropped draw event must not leave the flag set
    if ( event_type == Event::Draw )
      need_widget_redraw = false;
  }
}

//----------------------------------------------------------------------
auto FApplication::eventInQueue() const -> bool
{
  if ( internal::var::app_object )
    return ( ! event_queue.empty() );

  return false;
}

//----------------------------------------------------------------------
auto FApplication::removeQueuedEvent (const FObject* receiver) -> bool
{
  if ( ! receiver || ! eventInQueue() )
    return false;

  bool retval{false};
  auto iter = event_queue.cbegin();

  while ( iter != event_queue.cend() )
  {
    if ( iter->first == receiver )
    {
      iter = event_queue.erase(iter);
      retval = true;
    }
    else
      ++iter;
  }

  return retval;
}

//----------------------------------------------------------------------
void FApplication::queueDraw (FWidget* widget)
{
  // Queue the widget for redrawing
  draw_list.push_back(widget);
  scheduleDrawEvent();
}

//----------------------------------------------------------------------
auto FApplication::removeQueuedDraw (const FWidget* widget) -> bool
{
  if ( ! widget || draw_list.empty() )
    return false;

  const auto list_end = draw_list.end();
  const auto last = std::remove (draw_list.begin(), list_end, widget);
  draw_list.erase(last, list_end);

  if ( draw_list.empty() )
    need_widget_redraw = false;

  return true;
}

//----------------------------------------------------------------------
void FApplication::addClose (FWidget* widget)
{
  // Add a widget to close

  if ( isInFWidgetList(&close_widget_list, widget) )
    return;

  close_widget_list.push_back(widget);

  // We only need one close event to close all the widgets in the list
  if ( need_widget_close )
    return;

  need_widget_close = true;

  auto ev = std::make_unique<FCloseEvent>(Event::Close);
  FApplication::queueEvent(this, std::move(ev));
}

//----------------------------------------------------------------------
void FApplication::registerMouseHandler (const FMouseHandler& fn)
{
  // Restister mouse handler callbacks
  mouse_handler_list.push_back(fn);
}

//----------------------------------------------------------------------
void FApplication::initTerminal()
{
  if ( ! isQuit() )
    FWidget::initTerminal();
}

//----------------------------------------------------------------------
void FApplication::setDefaultTheme()
{
  auto foutput = FVTerm::getFOutput();

  if ( foutput->getMaxColor() < 16 )  // for 8 color mode
  {
    if ( getStartOptions().bits.color_change )
      foutput->setColorPaletteTheme<default8ColorPalette>();

    setColorTheme<default8ColorTheme>();
  }
  else
  {
    if ( getStartOptions().bits.color_change )
      foutput->setColorPaletteTheme<default16ColorPalette>();

    setColorTheme<default16ColorTheme>();
  }
}

//----------------------------------------------------------------------
void FApplication::setDarkTheme()
{
  auto foutput = FVTerm::getFOutput();

  if ( getStartOptions().bits.color_change )
    foutput->setColorPaletteTheme<default16DarkColorPalette>();

  if ( foutput->getMaxColor() < 16 )  // for 8 color mode
    setColorTheme<default8ColorDarkTheme>();
  else
    setColorTheme<default16ColorDarkTheme>();
}

//----------------------------------------------------------------------
void FApplication::setLogFile (const FString& file_name)
{
  auto& log_stream = getStartOptions().logfile_stream;
  log_stream.open(file_name.toString(), std::ofstream::out);

  if ( log_stream.is_open() )
  {
    // Get the global logger object
    const auto& logger = FApplication::getLog();

    if ( ! logger )
      return;

    logger->setOutputStream(log_stream);
    logger->enableTimestamp();
    logger->setLineEnding (FLog::LineEnding::LF);

    // Register callback
    logger->setLogCallback( [] ()
                            {
                              if ( internal::var::app_object )
                                internal::var::app_object->queueLog();
                            } );

    // Set the logger as rdbuf of clog
    std::clog.rdbuf(logger.get());
  }
  else
  {
    setExitMessage ("Could not open log file \"" + file_name + "\"");
    exit(EXIT_FAILURE);
  }
}

//----------------------------------------------------------------------
void FApplication::setKeyboardWidget (FWidget* widget)
{
  keyboard_widget = widget;
}

//----------------------------------------------------------------------
void FApplication::closeConfirmationDialog (FWidget* w, FCloseEvent* ev)
{
  FApplication::unsetMoveResizeMode(FMouseData{});
  const auto& ret = \
      FMessageBox::info ( w, "Quit"
                        , "Do you really want\n"
                          "to quit the program ?"
                        , FMessageBox::ButtonType::No
                        , FMessageBox::ButtonType::Yes );

  if ( ret == FMessageBox::ButtonType::Yes )
    ev->accept();
  else
  {
    ev->ignore();

    // Status bar restore after closing the FMessageBox
    drawStatusBarMessage();
  }
}


// protected methods of FApplication
//----------------------------------------------------------------------
void FApplication::processExternalUserEvent()
{
  // This method can be overloaded and replaced by own code
}

//----------------------------------------------------------------------
void FApplication::resize()
{
  auto foutput_ptr = FVTerm::getFOutput();
  static auto& mouse = FMouseControl::getInstance();

  // Detect and save the current terminal size
  foutput_ptr->detectTerminalSize();
  auto width = getDesktopWidth();
  auto height = getDesktopHeight();
  mouse.setMaxWidth (uInt16(width));
  mouse.setMaxHeight (uInt16(height));

  // The screen content is now unknown
  foutput_ptr->clearTerminalState();
  foutput_ptr->clearTerminalAttributes();

  // Determine the new terminal size
  const FRect old_term_geometry {getTermGeometry()};
  setDesktopWidgetSize (width, height);
  FRect term_geometry {getTermGeometry()};
  term_geometry.move (-1, -1);

  if ( old_term_geometry.getSize() == term_geometry.getSize() )
    return;

  resizeVTerm (term_geometry.getSize());
  resizeRegion ({term_geometry, getShadow()}, getVirtualDesktop());
  FVTerm::startDrawing();  // Avoid flickering - no update during adjustment
  adjustSizeGlobal();
  FVTerm::finishDrawing();
}

//----------------------------------------------------------------------
auto FApplication::event (FEvent* ev) -> bool
{
  const auto event_type = ev->getType();

  if ( event_type == Event::Draw )
  {
    onDraw (ev);
    return true;
  }

  if ( event_type == Event::Log )
  {
    onLog (ev);
    return true;
  }

  if ( event_type == Event::Close )
  {
    onClose (static_cast<FCloseEvent*>(ev));
    return true;
  }

  return FWidget::event(ev);
}

//----------------------------------------------------------------------
void FApplication::onDraw (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive draw events

  processRedraw();
  need_widget_redraw = false;
}

//----------------------------------------------------------------------
void FApplication::onLog (FEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive log events

  processLogger();
  has_log_data = false;
}

//----------------------------------------------------------------------
void FApplication::onResize (FResizeEvent* ev)
{
  // This event handler can be reimplemented in a subclass
  // to receive resize events

  processResizeEvent();
  ev->accept();
}

//----------------------------------------------------------------------
void FApplication::onClose (FCloseEvent*)
{
  // This event handler can be reimplemented in a subclass
  // to receive close events

  processCloseWidget();
  need_widget_close = false;
}


// private methods of FApplication
//----------------------------------------------------------------------
void FApplication::init()
{
  // FApplication cannot have a second child widget
  setMaxChildren(1);

  // Initialize the last event time
  time_last_event = TimeValue{};

  // Initialize keyboard
  static auto& keyboard = FKeyboard::getInstance();
  auto cmd1 = [this] () { this->keyPressed(); };
  auto cmd2 = [this] () { this->keyReleased(); };
  auto cmd3 = [this] () { this->escapeKeyPressed(); };
  auto cmd4 = [this] () { this->mouseTracking(); };
  FKeyboardCommand key_cmd1 (cmd1);
  FKeyboardCommand key_cmd2 (cmd2);
  FKeyboardCommand key_cmd3 (cmd3);
  FKeyboardCommand key_cmd4 (cmd4);
  keyboard.setPressCommand (key_cmd1);
  keyboard.setReleaseCommand (key_cmd2);
  keyboard.setEscPressedCommand (key_cmd3);
  keyboard.setMouseTrackingCommand (key_cmd4);
  // Set the keyboard keypress timeout
  keyboard.setKeypressTimeout (key_timeout);

  // Initialize mouse control
  static auto& mouse = FMouseControl::getInstance();
  static auto& xterm = FTermXTerminal::getInstance();
  auto cmd5 = [this] (const auto& md) { this->mouseEvent(md); };
  auto cmd6 = [] () { xterm.setMouseSupport(true); };
  auto cmd7 = [] () { xterm.setMouseSupport(false); };
  FMouseCommand mouse_event_cmd (cmd5);
  FMouseCommand enable_xterm_mouse_cmd (cmd6);
  FMouseCommand disable_xterm_mouse_cmd (cmd7);
  mouse.setEventCommand (mouse_event_cmd);
  mouse.setEnableXTermMouseCommand (enable_xterm_mouse_cmd);
  mouse.setDisableXTermMouseCommand (disable_xterm_mouse_cmd);
  // Set stdin number for a gpm-mouse
  mouse.setStdinNo (FTermios::getStdIn());
  // Set the default double click interval
  mouse.setDblclickInterval (dblclick_interval);

  // Restister mouse handler callbacks
  registerMouseHandler (FApplication::determineClickedWidget);
  registerMouseHandler (FApplication::determineWheelWidget);
  registerMouseHandler (FApplication::unsetMoveResizeMode);

  // Initialize logging
  if ( ! getStartOptions().logfile_stream.is_open() )
    getLog()->setLineEnding(FLog::LineEnding::CRLF);

  // Set the resize handler
  FTermData::getInstance().setResizeHandler( [this] () { queueResize(); } );

  // Initialize the main event loop and the main timer
  main_loop = std::make_unique<EventLoop>();
  main_timer = std::make_unique<TimerMonitor>(main_loop.get());
}

//----------------------------------------------------------------------
void FApplication::setTerminalEncoding (const FString& enc_str)
{
  const auto& enc = enc_str.toLower();

  if ( enc.includes("utf8") )
    getStartOptions().encoding = Encoding::UTF8;
  else if ( enc.includes("vt100") )
    getStartOptions().encoding = Encoding::VT100;
  else if ( enc.includes("pc") )
    getStartOptions().encoding = Encoding::PC;
  else if ( enc.includes("ascii") )
    getStartOptions().encoding = Encoding::ASCII;
  else if ( enc.includes("help") )
    showParameterUsage();
  else
  {
    setExitMessage ( "Unknown encoding \"" + enc_str
                   + "\"\n(Valid encodings are utf8, "
                   + "vt100, pc and ascii)" );
    exit(EXIT_FAILURE);
  }
}

//----------------------------------------------------------------------
inline auto FApplication::getLongOptions() -> const std::vector<CmdOption>&
{
  static const std::vector<CmdOption>& long_options =
  {
    {"encoding",                 required_argument, nullptr,  'e' },
    {"log-file",                 required_argument, nullptr,  'l' },
    {"no-mouse",                 no_argument,       nullptr,  'm' },
    {"no-optimized-cursor",      no_argument,       nullptr,  'o' },
    {"no-terminal-detection",    no_argument,       nullptr,  'd' },
    {"no-terminal-data-request", no_argument,       nullptr,  'r' },
    {"no-terminal-focus-events", no_argument,       nullptr,  'f' },
    {"no-color-change",          no_argument,       nullptr,  'c' },
    {"no-sgr-optimizer",         no_argument,       nullptr,  's' },
    {"vgafont",                  no_argument,       nullptr,  'v' },
    {"newfont",                  no_argument,       nullptr,  'n' },
    {"dark-theme",               no_argument,       nullptr,  't' },

  #if defined(__FreeBSD__) || defined(__DragonFly__)
    {"no-esc-for-alt-meta",      no_argument,       nullptr,  'E' },
    {"no-cursorstyle-change",    no_argument,       nullptr,  'C' },
  #elif defined(__NetBSD__) || defined(__OpenBSD__)
    {"no-esc-for-alt-meta",      no_argument,       nullptr,  'E' },
  #endif

    {nullptr,                    0,                 nullptr,  0   }
  };
  return long_options;
}

//----------------------------------------------------------------------
inline void FApplication::setCmdOptionsMap (CmdMap& cmd_map)
{
  auto enc = [] (const auto& s) { FApplication::setTerminalEncoding(s); };
  auto log = [] (const auto& s) { FApplication::setLogFile(s); };
  auto opt = &FApplication::getStartOptions;

  // --encoding
  cmd_map['e'] = [enc] (const auto& arg) { enc(FString(arg)); };
  // --log-file
  cmd_map['l'] = [log] (const auto& arg) { log(FString(arg)); };
  // --no-mouse
  cmd_map['m'] = [opt] (const auto&) { opt().bits.mouse_support = false; };
  // --no-optimized-cursor
  cmd_map['o'] = [opt] (const auto&) { opt().bits.cursor_optimisation = false; };
  // --no-terminal-detection
  cmd_map['d'] = [opt] (const auto&) { opt().bits.terminal_detection = false; };
  // --no-terminal-data-request
  cmd_map['r'] = [opt] (const auto&) { opt().bits.terminal_data_request = false; };
  // --no-terminal-focus-events
  cmd_map['f'] = [opt] (const auto&) { opt().bits.terminal_focus_events = false; };
  // --no-color-change
  cmd_map['c'] = [opt] (const auto&) { opt().bits.color_change = false; };
  // --no-sgr-optimizer
  cmd_map['s'] = [opt] (const auto&) { opt().bits.sgr_optimizer = false; };
  // --vgafont
  cmd_map['v'] = [opt] (const auto&) { opt().bits.vgafont = true; };
  // --newfont
  cmd_map['n'] = [opt] (const auto&) { opt().bits.newfont = true; };
  // --dark-theme
  cmd_map['t'] = [opt] (const auto&) { opt().bits.dark_theme = true; };
#if defined(__FreeBSD__) || defined(__DragonFly__)
  // --no-esc-for-alt-meta
  cmd_map['E'] = [opt] (const auto&) { opt().bits.meta_sends_escape = false; };
  // --no-cursorstyle-change
  cmd_map['C'] = [opt] (const auto&) { opt().bits.change_cursorstyle = false; };
#elif defined(__NetBSD__) || defined(__OpenBSD__)
  // --no-esc-for-alt-meta
  cmd_map['E'] = [opt] (const auto&) { opt().bits.meta_sends_escape = false; };
#endif
}

//----------------------------------------------------------------------
void FApplication::cmdOptions (const Args& args)
{
  // Interpret the command line options

  CmdMap cmd_map{};
  setCmdOptionsMap(cmd_map);
  auto argc = args.size();
  std::vector<const char*> argv(argc);
  std::transform ( args.cbegin()
                 , args.cend()
                 , argv.begin()
                 , [] (const auto& str)
                   {
                     return str.data();
                   }
                 );

  while ( true )
  {
    opterr = 0;
    int idx{0};
    const auto& long_options = getLongOptions();
    const struct option* p = long_options.data();
    auto argv_data = const_cast<char* const*>(argv.data());
    const int opt = getopt_long (int(argc), argv_data, "", p, &idx);

    if ( opt == -1 )
      break;

    const auto& iter = cmd_map.find(opt);

    if ( iter != cmd_map.end() )
      iter->second(optarg);
  }

  cmd_map.clear();
}

//----------------------------------------------------------------------
inline auto FApplication::getStartOptions() -> FStartOptions&
{
  static auto& start_options = FStartOptions::getInstance();
  return start_options;
}

//----------------------------------------------------------------------
auto FApplication::getEmptyList() -> FWidgetList&
{
  static const auto& empty_list = std::make_unique<FWidgetList>();
  return *empty_list;
}

//----------------------------------------------------------------------
void FApplication::showParameterUsage()
{
  std::cout \
    << "Generic options:\n"
    << "  -h, --help                "
    << "    Display this help and exit\n"
    << "\n"
    << "FINAL CUT options:\n"
    << "  --encoding=<MODE>         "
    << "    Sets the character encoding mode\n"
    << "                            "
    << "    {utf8, vt100, pc, ascii}\n"
    << "  --log-file=<FILE>         "
    << "    Writes log output to FILE\n"
    << "  --no-mouse                "
    << "    Disable mouse support\n"
    << "  --no-optimized-cursor     "
    << "    Disable cursor optimization\n"
    << "  --no-terminal-detection   "
    << "    Disable terminal detection\n"
    << "  --no-terminal-data-request"
    << "    Do not determine terminal font and title\n"
    << "  --no-terminal-focus-events"
    << "    Do not send focus-in and focus-out events\n"
    << "  --no-color-change         "
    << "    Do not redefine the color palette\n"
    << "  --no-sgr-optimizer        "
    << "    Do not optimize SGR sequences\n"
    << "  --vgafont                 "
    << "    Set standard vga 8x16 font\n"
    << "  --newfont                 "
    << "    Enables graphical font\n"
    << "  --dark-theme              "
    << "    Enables dark theme\n"

#if defined(__FreeBSD__) || defined(__DragonFly__)
    << "\n"
    << "FreeBSD console options:\n"
    << "  --no-esc-for-alt-meta     "
    << "    Do not send a ESC prefix for the alt/meta key\n"
    << "  --no-cursorstyle-change   "
    << "    Do not change the current cursor style\n"
#elif defined(__NetBSD__) || defined(__OpenBSD__)
    << "\n"
    << "NetBSD/OpenBSD console options:\n"
    << "  --no-esc-for-alt-meta     "
    << "    Do not send a ESC prefix for the alt/meta key\n"
#endif

    << std::endl;  // newline character + flushes the output stream
}

//----------------------------------------------------------------------
inline void FApplication::resetLog() const
{
  // Reset the rdbuf of clog
  std::clog << std::flush;
  std::clog.rdbuf(default_clog_rdbuf);
}

//----------------------------------------------------------------------
inline void FApplication::findKeyboardWidget() const
{
  // Find the widget that has the keyboard focus

  FWidget* widget{nullptr};
  auto focus = getFocusWidget();
  auto move_size = getMoveResizeWidget();

  if ( focus )
  {
    widget = move_size ? move_size : focus;
  }
  else
  {
    widget = getMainWidget();

    if ( widget && widget->numOfFocusableChildren() >= 1 )
      widget->focusFirstChild();
  }

  keyboard_widget = widget;
}

//----------------------------------------------------------------------
inline auto FApplication::isKeyPressed (uInt64 ms) const -> bool
{
  static auto& mouse = FMouseControl::getInstance();
  static auto& keyboard = FKeyboard::getInstance();
  const auto blocking_time = (ms != 0U) ? ms : keyboard.getReadBlockingTime();

  if ( mouse.isGpmMouseEnabled() )
    return mouse.getGpmKeyPressed(keyboard.hasUnprocessedInput());

  return (keyboard.isKeyPressed(blocking_time) || keyboard.hasPendingInput());
}

//----------------------------------------------------------------------
void FApplication::keyPressed()
{
  performKeyboardAction();
}

//----------------------------------------------------------------------
void FApplication::keyReleased() const
{
  sendKeyUpEvent (keyboard_widget);
}

//----------------------------------------------------------------------
void FApplication::escapeKeyPressed() const
{
  sendEscapeKeyPressEvent();
}

//----------------------------------------------------------------------
void FApplication::mouseTracking() const
{
  performMouseAction();
}

//----------------------------------------------------------------------
inline void FApplication::performKeyboardAction()
{
  static const auto& keyboard = FKeyboard::getInstance();

  if ( keyboard.getKey() == FKey::Ctrl_l )  // Ctrl-L (redraw the screen)
  {
    redraw();
  }
  else if ( keyboard.getKey() == FKey::Term_Focus_In
         || keyboard.getKey() == FKey::Term_Focus_Out )
  {
    processTerminalFocus (keyboard.getKey());  // Term focus-in/focus-out
  }
  else
  {
    const bool acceptKeyDown = sendKeyDownEvent (keyboard_widget);
    const bool acceptKeyPress = sendKeyPressEvent (keyboard_widget);

    if ( ! (acceptKeyDown || acceptKeyPress) )
      sendKeyboardAccelerator();
  }
}

//----------------------------------------------------------------------
inline void FApplication::performMouseAction() const
{
  static auto& mouse = FMouseControl::getInstance();
  static auto& keyboard = FKeyboard::getInstance();
  const auto key = keyboard.getKey();
  auto& buffer = keyboard.getKeyBuffer();

  if ( key == FKey::X11mouse )
  {
    mouse.setRawData (FMouse::MouseType::X11, buffer);
  }
  else if ( key == FKey::Extended_mouse )
  {
    mouse.setRawData (FMouse::MouseType::Sgr, buffer);
  }
  else if ( key == FKey::Urxvt_mouse )
  {
    mouse.setRawData (FMouse::MouseType::Urxvt, buffer);
  }

  queuingMouseInput();
}

//----------------------------------------------------------------------
void FApplication::mouseEvent (const FMouseData& md) const
{
  for (const auto& mouse_handler : mouse_handler_list)
    mouse_handler(md);  // Execute mouse handler

  sendMouseEvent (md);
  sendMouseWheelEvent (md);
}

//----------------------------------------------------------------------
inline void FApplication::sendEscapeKeyPressEvent() const
{
  // Send an escape key press event
  FKeyEvent k_press_ev (Event::KeyPress, FKey::Escape);
  sendEvent (keyboard_widget, &k_press_ev);
}

//----------------------------------------------------------------------
inline auto FApplication::sendKeyDownEvent (FWidget* widget) const -> bool
{
  // Send key down event
  static const auto& keyboard = FKeyboard::getInstance();
  FKeyEvent k_down_ev (Event::KeyDown, keyboard.getKey());
  sendEvent (widget, &k_down_ev);
  return k_down_ev.isAccepted();
}

//----------------------------------------------------------------------
inline auto FApplication::sendKeyPressEvent (FWidget* widget) const -> bool
{
  // Send key press event
  static const auto& keyboard = FKeyboard::getInstance();
  FKeyEvent k_press_ev (Event::KeyPress, keyboard.getKey());
  sendEvent (widget, &k_press_ev);
  return k_press_ev.isAccepted();
}

//----------------------------------------------------------------------
inline auto FApplication::sendKeyUpEvent (FWidget* widget) const -> bool
{
  // Send key up event
  static const auto& keyboard = FKeyboard::getInstance();
  FKeyEvent k_up_ev (Event::KeyUp, keyboard.getKey());
  sendEvent (widget, &k_up_ev);
  return k_up_ev.isAccepted();
}

//----------------------------------------------------------------------
inline void FApplication::sendKeyboardAccelerator() const
{
  if ( FWidget::getOpenMenu() )
    return;

  // Switch to a specific dialog with Meta + 1..9
  bool accpt = processDialogSwitchAccelerator();

  // Windows keyboard accelerator
  if ( ! accpt )
  {
    auto window = static_cast<const FWidget*>(getActiveWindow());

    if ( window )
      accpt = processAccelerator(*window);
  }

  // Global keyboard accelerator
  if ( ! accpt )
  {
    auto root_widget = getRootWidget();

    if ( root_widget )
      processAccelerator(*root_widget);
  }
}

//----------------------------------------------------------------------
inline auto FApplication::hasDataInQueue() const -> bool
{
  static const auto& keyboard = FKeyboard::getInstance();
  static const auto& mouse = FMouseControl::getInstance();
  return ( keyboard.hasDataInQueue() || mouse.hasDataInQueue() );
}

//----------------------------------------------------------------------
void FApplication::queuingKeyboardInput() const
{
  findKeyboardWidget();
  static auto& keyboard = FKeyboard::getInstance();
  keyboard.escapeKeyHandling();  // special case: Esc key
  keyboard.clearKeyBufferOnTimeout();

  if ( isKeyPressed() )
    keyboard.fetchKeyCode();
}

//----------------------------------------------------------------------
void FApplication::queuingMouseInput() const
{
  static auto& mouse = FMouseControl::getInstance();

  if ( ! mouse.hasData() )
    return;

  static const auto& keyboard = FKeyboard::getInstance();
  auto time_keypressed = keyboard.getKeyPressedTime();
  mouse.processEvent (time_keypressed);
  mouse.clearEvent();
}

//----------------------------------------------------------------------
void FApplication::processKeyboardEvent() const
{
  static auto& keyboard = FKeyboard::getInstance();
  keyboard.processQueuedInput();
}

//----------------------------------------------------------------------
void FApplication::processMouseEvent() const
{
  static auto& mouse = FMouseControl::getInstance();
  mouse.processQueuedInput();
}

//----------------------------------------------------------------------
inline void FApplication::processInput() const
{
  if ( quit_now || internal::var::exit_loop || has_terminal_resized )
    return;

  // Keyboard and mouse raw data processing
  queuingKeyboardInput();
  queuingMouseInput();

  do
  {
    // Processing of captured keyboard and mouse events
    processKeyboardEvent();
    processMouseEvent();
  }
  while ( ! quit_now && hasDataInQueue() );
  // quit_now is checked again to avoid an infinite loop on exit
}

//----------------------------------------------------------------------
auto FApplication::processDialogSwitchAccelerator() const -> bool
{
  static const auto& keyboard = FKeyboard::getInstance();

  if ( keyboard.getKey() >= FKey::Meta_1
    && keyboard.getKey() <= FKey::Meta_9 )
  {
    const FKey key = keyboard.getKey();
    const auto n = std::size_t(key - FKey::Meta_0);
    const std::size_t s = getDialogList()->size();

    if ( s > 0 && s >= n )
    {
      // unset the move/resize mode
      auto move_size = getMoveResizeWidget();

      if ( move_size )
      {
        auto w = move_size;
        setMoveResizeWidget(nullptr);
        w->redraw();
      }

      FAccelEvent a_ev (Event::Accelerator, getFocusWidget());
      sendEvent (getDialogList()->at(n - 1), &a_ev);
      return true;
    }
  }

  return false;
}

//----------------------------------------------------------------------
auto FApplication::processAccelerator (const FWidget& widget) const -> bool
{
  if ( widget.getAcceleratorList().empty() )
    return false;

  for (auto&& item : widget.getAcceleratorList())
  {
    static const auto& keyboard = FKeyboard::getInstance();

    if ( item.key == keyboard.getKey() )
    {
      // unset the move/size mode
      auto move_size = getMoveResizeWidget();

      if ( move_size )
      {
        setMoveResizeWidget(nullptr);
        move_size->redraw();
      }

      FAccelEvent a_ev (Event::Accelerator, getFocusWidget());
      sendEvent (item.object, &a_ev);
      return a_ev.isAccepted();
    }

    if ( quit_now || internal::var::exit_loop )
      break;
  }

  return false;
}

//----------------------------------------------------------------------
void FApplication::processTerminalFocus (const FKey& key) const
{
  auto root_widget = getRootWidget();

  if ( ! root_widget
    || ( key != FKey::Term_Focus_In && key != FKey::Term_Focus_Out ) )
    return;

  // unset the move/size mode
  auto move_size = getMoveResizeWidget();

  if ( move_size )
  {
    setMoveResizeWidget(nullptr);
    move_size->redraw();
  }

  auto event = ( key == FKey::Term_Focus_In )
              ? Event::TerminalFocusIn
              : Event::TerminalFocusOut;
  FFocusEvent tf_ev (event);
  sendEvent (root_widget, &tf_ev);
}

//----------------------------------------------------------------------
void FApplication::determineClickedWidget (const FMouseData& md)
{
  if ( isWheelEvent(md) )
    return;

  clicked_widget = FWidget::getClickedWidget();

  // Check if the clicked widget has already been found
  // or if the mouse has a non-press or wheel event
  if ( clicked_widget || isNonActivatingMouseEvent(md) )
    return;

  const auto& mouse_position = md.getPos();

  // Determine the window object on the current click position
  auto window = FWindow::getWindowWidgetAt (mouse_position);

  if ( ! window )
    return;

  // Determine the widget at the current click position
  auto child = window->childWidgetAt(mouse_position);
  clicked_widget = ( child != nullptr ) ? child : window;
  setClickedWidget (clicked_widget);
}

//----------------------------------------------------------------------
void FApplication::determineWheelWidget (const FMouseData& md)
{
  if ( ! isWheelEvent(md) )
    return;

  const auto& mouse_position = md.getPos();

  // Determine the window object on the current click position
  auto window = FWindow::getWindowWidgetAt (mouse_position);

  if ( ! window )
    return;

  // Determine the widget at the current click position
  auto child = window->childWidgetAt(mouse_position);
  wheel_widget = ( child != nullptr ) ? child : window;
}

//----------------------------------------------------------------------
auto FApplication::isNonActivatingMouseEvent (const FMouseData& md) -> bool
{
  return md.isLeftButtonReleased()
      || md.isRightButtonReleased()
      || md.isMiddleButtonReleased()
      || md.isShiftKeyPressed()
      || md.isControlKeyPressed()
      || md.isMetaKeyPressed()
      || md.isMoved();
}

//----------------------------------------------------------------------
auto FApplication::isWheelEvent (const FMouseData& md) -> bool
{
  return md.isWheelUp()
      || md.isWheelDown()
      || md.isWheelLeft()
      || md.isWheelRight();
}

//----------------------------------------------------------------------
void FApplication::unsetMoveResizeMode (const FMouseData&)
{
  // Unset the move or resize mode

  auto& move_size = getMoveResizeWidget();

  if ( ! move_size )
    return;

  FWidget* w{nullptr};
  std::swap(w, move_size);  // Clear move_resize_widget
  w->redraw();
}

//----------------------------------------------------------------------
void FApplication::sendMouseEvent (const FMouseData& md) const
{
  if ( ! FWidget::getClickedWidget() || wheel_widget )  // No widget was clicked
    return;

  const auto& mouse_position = md.getPos();
  MouseButton key_state{MouseButton::None};

  if ( md.isShiftKeyPressed() )
    key_state |= MouseButton::Shift;

  if ( md.isControlKeyPressed() )
    key_state |= MouseButton::Control;

  if ( md.isMetaKeyPressed() )
    key_state |= MouseButton::Meta;

  const auto& widget_mouse_pos = clicked_widget->termToWidgetPos(mouse_position);

  if ( md.isMoved() )
  {
    sendMouseMoveEvent (md, widget_mouse_pos, mouse_position, key_state);
  }
  else
  {
    sendMouseLeftClickEvent (md, widget_mouse_pos, mouse_position, key_state);
    sendMouseRightClickEvent (md, widget_mouse_pos, mouse_position, key_state);
    sendMouseMiddleClickEvent (md, widget_mouse_pos, mouse_position, key_state);
  }
}

//----------------------------------------------------------------------
void FApplication::sendMouseWheelEvent (const FMouseData& md)const
{
  if ( ! wheel_widget )  // No widget under the mouse pointer
    return;

  const auto& mouse_position = md.getPos();
  const auto& widget_mouse_pos = wheel_widget->termToWidgetPos(mouse_position);
  sendWheelEvent (md, widget_mouse_pos, mouse_position);
}

//----------------------------------------------------------------------
void FApplication::sendMouseMoveEvent ( const FMouseData& md
                                      , const FPoint& widget_mouse_pos
                                      , const FPoint& mouse_position
                                      , MouseButton key_state ) const
{
  if ( md.isLeftButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseMove
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Left | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }

  if ( md.isRightButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseMove
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Right | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }

  if ( md.isMiddleButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseMove
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Middle | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }
}

//----------------------------------------------------------------------
void FApplication::sendMouseLeftClickEvent ( const FMouseData& md
                                           , const FPoint& widget_mouse_pos
                                           , const FPoint& mouse_position
                                           , MouseButton key_state ) const
{
  if ( md.isLeftButtonDoubleClick() )
  {
    FMouseEvent m_dblclick_ev ( Event::MouseDoubleClick
                              , widget_mouse_pos
                              , mouse_position
                              , MouseButton::Left | key_state );
    sendEvent (clicked_widget, &m_dblclick_ev);
  }
  else if ( md.isLeftButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseDown
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Left | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }
  else if ( md.isLeftButtonReleased() )
  {
    FMouseEvent m_up_ev ( Event::MouseUp
                        , widget_mouse_pos
                        , mouse_position
                        , MouseButton::Left | key_state );
    auto released_widget = clicked_widget;

    if ( ! md.isRightButtonPressed()
      && ! md.isMiddleButtonPressed() )
      setClickedWidget(nullptr);

    sendEvent (released_widget, &m_up_ev);
  }
}

//----------------------------------------------------------------------
void FApplication::sendMouseRightClickEvent ( const FMouseData& md
                                            , const FPoint& widget_mouse_pos
                                            , const FPoint& mouse_position
                                            , MouseButton key_state ) const
{
  if ( md.isRightButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseDown
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Right | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }
  else if ( md.isRightButtonReleased() )
  {
    FMouseEvent m_up_ev ( Event::MouseUp
                        , widget_mouse_pos
                        , mouse_position
                        , MouseButton::Right | key_state );
    auto released_widget = clicked_widget;

    if ( ! md.isLeftButtonPressed()
      && ! md.isMiddleButtonPressed() )
      setClickedWidget(nullptr);

    sendEvent (released_widget, &m_up_ev);
  }
}

//----------------------------------------------------------------------
void FApplication::sendMouseMiddleClickEvent ( const FMouseData& md
                                             , const FPoint& widget_mouse_pos
                                             , const FPoint& mouse_position
                                             , MouseButton key_state ) const
{
  if ( md.isMiddleButtonPressed() )
  {
    FMouseEvent m_down_ev ( Event::MouseDown
                          , widget_mouse_pos
                          , mouse_position
                          , MouseButton::Middle | key_state );
    sendEvent (clicked_widget, &m_down_ev);
  }
  else if ( md.isMiddleButtonReleased() )
  {
    FMouseEvent m_up_ev ( Event::MouseUp
                        , widget_mouse_pos
                        , mouse_position
                        , MouseButton::Middle | key_state );
    auto released_widget = clicked_widget;

    if ( ! md.isLeftButtonPressed()
      && ! md.isRightButtonPressed() )
    {
      setClickedWidget(nullptr);
    }

    sendEvent (released_widget, &m_up_ev);
  }
}

//----------------------------------------------------------------------
void FApplication::sendWheelEvent ( const FMouseData& md
                                  , const FPoint& widget_mouse_pos
                                  , const FPoint& mouse_position ) const
{
  if ( ! isWheelEvent(md) )
    return;

  auto mouse_wheel = [&md] ()
  {
    if ( md.isWheelUp() )
      return MouseWheel::Up;

    if ( md.isWheelDown() )
      return MouseWheel::Down;

    if ( md.isWheelLeft() )
      return MouseWheel::Left;

    if ( md.isWheelRight() )
      return MouseWheel::Right;

    return MouseWheel::None;
  }();

  FWheelEvent wheel_ev ( Event::MouseWheel
                       , widget_mouse_pos
                       , mouse_position
                       , mouse_wheel );
  auto scroll_over_widget = wheel_widget;
  sendEvent (scroll_over_widget, &wheel_ev);
  wheel_widget = nullptr;
}

//----------------------------------------------------------------------
auto FApplication::processParameters (const Args& args) -> FWidget*
{
  // Save the default clog stream buffer
  default_clog_rdbuf = std::clog.rdbuf();

  if ( args.size() > 1 && (args[1] == "--help" || args[1] == "-h") )
  {
    showParameterUsage();
    FApplication::exit(EXIT_SUCCESS);
  }

  getStartOptions().bits.is_being_initialized = true;
  cmdOptions (args);
  getStartOptions().bits.is_being_initialized = false;
  return nullptr;
}

//----------------------------------------------------------------------
void FApplication::processResizeEvent()
{
  // This method will be called when the terminal size changes

  resize();
  redraw();

  has_terminal_resized = false;
  FVTerm::getFOutput()->commitTerminalResize();
}

//----------------------------------------------------------------------
void FApplication::processDialogResizeMove() const
{
  for (auto&& dialog : *FWidget::getDialogList())
    dialog->flushChanges();
}

//----------------------------------------------------------------------
void FApplication::processTerminalScreenUpdate() const
{
  // Process pending changes to the size and position of dialog boxes
  processDialogResizeMove();

  // Processes pending virtual window changes and appends
  // virtual terminal updates to the output buffer
  processTerminalUpdate();

  // Flush output buffer (via an instance of FOutput)
  flush();
}

//----------------------------------------------------------------------
void FApplication::processRedraw()
{
  if ( draw_list.empty() )
    return;

  // Create a local vector and atomically swap the content
  FWidgetList processing_queue{};
  processing_queue.swap(draw_list);
  // Now draw_list is empty and ready for new redraw requests

  // Sort the queue by hierarchy depth
  std::sort ( processing_queue.begin()
            , processing_queue.end()
            , [] (const FWidget* lhs, const FWidget* rhs)
              {
                return lhs->getDepth() < rhs->getDepth();
              } );

  // Draw the queued widgets
  FVTerm::startDrawing();

  for (auto* widget : processing_queue)
  {
    if ( ! widget || ! widget->needsRedraw() || ! widget->isShown() )
      continue;

    widget->recursiveDraw();
  }

  FVTerm::finishDrawing();
}

//----------------------------------------------------------------------
void FApplication::scheduleDrawEvent()
{
  // We only need one draw event to redraw all the widgets in the queue
  if ( need_widget_redraw || draw_list.empty() )
    return;

  need_widget_redraw = true;

  auto ev = std::make_unique<FEvent>(Event::Draw);
  FApplication::queueEvent(this, std::move(ev));
}

//----------------------------------------------------------------------
void FApplication::processCloseWidget()
{
  if ( close_widget_list.empty() )
    return;

  setTerminalUpdates (FVTerm::TerminalUpdate::Stop);
  auto iter = close_widget_list.cbegin();

  while ( iter != close_widget_list.cend() && *iter )
  {
    delete *iter;
    ++iter;
  }

  close_widget_list.clear();
  setTerminalUpdates (FVTerm::TerminalUpdate::Start);
}

//----------------------------------------------------------------------
void FApplication::queueLog()
{
  // Only one log event is needed to flush the buffer log data

  if ( has_log_data )
    return;

  has_log_data = true;

  auto ev = std::make_unique<FEvent>(Event::Log);
  FApplication::queueEvent(this, std::move(ev));
}

//----------------------------------------------------------------------
void FApplication::queueResize()
{
  if ( has_terminal_resized )  // A SIGWINCH signal was received
    return;

  has_terminal_resized = true;

  auto ev = std::make_unique<FEvent>(Event::Resize);
  FApplication::queueEvent(this, std::move(ev));
}

//----------------------------------------------------------------------
void FApplication::runEventLoop()
{
  using namespace std::chrono_literals;

  if ( ! main_timer_initialized )  // Initialize only once
  {
    main_timer->init ( [this] (const Monitor*, short)
                       {
                         onMainTimer();
                       }
                     , nullptr );

    main_timer->setInterval (5ms, 5ms);  // First expiry, period
    main_timer_initialized = true;
  }

  main_timer->resume();  // No action if already active

  if ( main_loop->run() != 0 )
    FApplication::exit(EXIT_FAILURE);  // run() failed

  if ( loop_level == 1 )
    main_timer->suspend();
}

//----------------------------------------------------------------------
void FApplication::onMainTimer()
{
  processNextEvent();

  if ( quit_now || internal::var::exit_loop )
    main_loop->leave();  // It only ends the innermost run().
}

//----------------------------------------------------------------------
void FApplication::processLogger() const
{
  // Synchronizing the stream buffer with the logging output

  const auto& logger = getLog();

  if ( ! logger )
    return;

  if ( ! logger->str().empty() )
    logger->pubsync();

  logger->flush();
}

//----------------------------------------------------------------------
inline auto FApplication::processNextEvent() -> bool
{
  uInt num_events{0};

  if ( hasDataInQueue() || isNextEventTimeout() )
  {
    time_last_event = FObjectTimer::getCurrentTime();
    num_events += processTimerEvent();
    processInput();
    sendQueuedEvents();
    processTerminalScreenUpdate();
  }
  else if ( isKeyPressed(next_event_wait) )
  {
    time_last_event = TimeValue{};
  }

  processExternalUserEvent();
  return ( num_events > 0 );
}

//----------------------------------------------------------------------
void FApplication::performTimerAction (FObject* receiver, FEvent* event)
{
  sendEvent (receiver, event);
}

//----------------------------------------------------------------------
auto FApplication::isEventProcessable ( FObject* receiver
                                      , const FEvent* event ) -> bool
{
  if ( ! receiver->isWidget() )  // No restrictions for non-widgets
    return true;

  auto widget = static_cast<FWidget*>(receiver);

  if ( getModalDialogCounter() > 0 )
  {
    const FWidget* window = FWindow::getWindowWidget(widget);

    // Block events for widgets in non modal windows
    if ( window
      && ! window->getFlags().visibility.modal
      && ! internal::hasModalWindowAsParent(widget)
      && ! window->isMenuWidget() )
    {
      static constexpr std::array<const Event, 13> blocked_events
      {{
        Event::KeyPress,
        Event::KeyUp,
        Event::KeyDown,
        Event::MouseDown,
        Event::MouseUp,
        Event::MouseDoubleClick,
        Event::MouseWheel,
        Event::MouseMove,
        Event::FocusIn,
        Event::FocusOut,
        Event::ChildFocusIn,
        Event::ChildFocusOut,
        Event::Accelerator
      }};

      if ( std::any_of( blocked_events.cbegin()
                      , blocked_events.cend()
                      , [&event](const auto& ev_type)
                        {
                          return ev_type == event->getType();
                        } ) )
      {
        return false;
      }
    }
  }

  // Throw away mouse events for disabled widgets
  return ( event->getType() < Event::MouseDown
        || event->getType() > Event::MouseMove
        || widget->isEnabled() );
}

//----------------------------------------------------------------------
auto FApplication::isNextEventTimeout() -> bool
{
  return FObjectTimer::isTimeout(time_last_event, next_event_wait);
}


// Friend functions definition of FEvent
//----------------------------------------------------------------------
void setSend (FEvent& event, bool state)
{
  event.send = state;
}

//----------------------------------------------------------------------
void setQueued (FEvent& event, bool state)
{
  event.queued = state;
}


// FLog non-member operators
//----------------------------------------------------------------------
auto operator << (std::ostream& outstr, FLog::LogLevel l) -> std::ostream&
{
  const auto& output = FApplication::getLog();

  if ( ! output )
    return outstr;

  try
  {
    *output << l;
  }
  catch (const std::invalid_argument&)
  {
    try
    {
      *output << FLog::LogLevel::Info;
    }
    catch (const std::invalid_argument&)  // Avoid being thrown again
    {
      *output;
    }
  }

  return outstr;
}

}  // namespace finalcut

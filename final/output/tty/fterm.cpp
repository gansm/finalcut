/***********************************************************************
* fterm.cpp - Base class for terminal control                          *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2012-2026 Markus Gans                                      *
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

#if defined(__CYGWIN__)
  #include "final/fconfig.h"  // includes _GNU_SOURCE for strsignal()
#endif

#include <algorithm>
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

#include "final/core/fapplication.h"
#include "final/core/fc.h"
#include "final/core/fstartoptions.h"
#include "final/input/fkeyboard.h"
#include "final/input/fkey_map.h"
#include "final/input/fmouse.h"
#include "final/output/tty/fcharmap.h"
#include "final/output/tty/foptiattr.h"
#include "final/output/tty/foptimove.h"
#include "final/output/tty/ftermcap.h"
#include "final/output/tty/ftermcapquirks.h"
#include "final/output/tty/ftermdebugdata.h"
#include "final/output/tty/ftermdetection.h"
#include "final/output/tty/fterm.h"
#include "final/output/tty/ftermios.h"
#include "final/output/tty/ftermxterminal.h"
#include "final/util/flog.h"
#include "final/util/fstring.h"
#include "final/util/fsystemimpl.h"
#include "final/vterm/fvtermbuffer.h"

#if defined(UNIT_TEST)
  #include "final/output/tty/ftermlinux.h"
  #include "final/output/tty/ftermfreebsd.h"
  #include "final/output/tty/ftermopenbsd.h"
#elif defined(__linux__)
  #include "final/output/tty/ftermlinux.h"
#elif defined(__FreeBSD__) || defined(__DragonFly__)
  #include "final/output/tty/ftermfreebsd.h"
#elif defined(__NetBSD__) || defined(__OpenBSD__)
  #include "final/output/tty/ftermopenbsd.h"
#endif

namespace finalcut
{

namespace internal
{

// Constant
static constexpr std::size_t STDOUT_BUF_SIZE{64 * 1024};

// Function
static auto getStdOutBuffer() noexcept -> char*
{
  static auto stdout_buffer = std::array<char, STDOUT_BUF_SIZE>{};
  return stdout_buffer.data();
}

struct var
{
  static FTerm*      init_term_object;  // Global FTerm object
  static bool        term_initialized;  // Global init state
  static std::size_t object_counter;    // Counts the number of object instances
};

FTerm*      var::init_term_object{nullptr};
bool        var::term_initialized{false};
std::size_t var::object_counter{0};

}  // namespace internal


//----------------------------------------------------------------------
// class FTerm
//----------------------------------------------------------------------

// constructors and destructor
//----------------------------------------------------------------------
FTerm::FTerm()
{
  internal::var::object_counter++;
}

//----------------------------------------------------------------------
FTerm::~FTerm()  // destructor
{
  if ( internal::var::init_term_object == this )
    finish();  // Resetting console settings

  internal::var::object_counter--;

  if ( internal::var::object_counter == 0 )
    printExitMessage();
}


// public methods of FTerm
//----------------------------------------------------------------------
auto FTerm::getLineNumber() -> std::size_t
{
  static auto& fterm_data = FTermData::getInstance();
  const auto& term_geometry = fterm_data.getTerminalGeometry();

  if ( term_geometry.getHeight() == 0 )
    detectTermSize();

  return term_geometry.getHeight();
}

//----------------------------------------------------------------------
auto FTerm::getColumnNumber() -> std::size_t
{
  static auto& fterm_data = FTermData::getInstance();
  const auto& term_geometry = fterm_data.getTerminalGeometry();

  if ( term_geometry.getWidth() == 0 )
    detectTermSize();

  return term_geometry.getWidth();
}

//----------------------------------------------------------------------
auto FTerm::getKeyName (FKey keynum) -> FString
{
  static const auto& keyboard = FKeyboard::getInstance();
  return keyboard.getKeyName (keynum);
}

//----------------------------------------------------------------------
auto FTerm::getCharSubstitutionMap() & -> FCharSubstitution&
{
  static auto& fterm_data = FTermData::getInstance();
  return fterm_data.getCharSubstitutionMap();
}

//----------------------------------------------------------------------
auto FTerm::getTTYFileDescriptor() -> int
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.getTTYFileDescriptor();
}

//----------------------------------------------------------------------
auto FTerm::getTermType() -> std::string
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.getTermType();
}

//----------------------------------------------------------------------
auto FTerm::getTermFileName() -> std::string
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.getTermFileName();
}

//----------------------------------------------------------------------
auto FTerm::getTabstop() -> int
{
  return FTermcap::tabstop;
}

//----------------------------------------------------------------------
auto FTerm::getMaxColor() -> int
{
  return FTermcap::max_color;
}

//----------------------------------------------------------------------
auto FTerm::isRaw() -> bool
{
  return FTermios::isRaw();
}

//----------------------------------------------------------------------
auto FTerm::hasUTF8() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.hasUTF8Console();
}

//----------------------------------------------------------------------
auto FTerm::isMonochrome() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.isMonochrome();
}

//----------------------------------------------------------------------
auto FTerm::isNewFont() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.isNewFont();
}

//----------------------------------------------------------------------
auto FTerm::isInitialized() -> bool
{
  return internal::var::term_initialized;
}

//----------------------------------------------------------------------
auto FTerm::isCursorHideable() -> bool
{
  return disableCursor().data;
}

//----------------------------------------------------------------------
auto FTerm::isEncodable (const wchar_t& c) -> bool
{
  const auto ch = charEncode(c);
  return ch > 0 && ch != c;
}

//----------------------------------------------------------------------
auto FTerm::hasChangedTermSize() -> bool
{
  static auto& fterm_data = FTermData::getInstance();
  return fterm_data.hasTermResized();
}

//----------------------------------------------------------------------
auto FTerm::hasShadowCharacter() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.hasShadowCharacter();
}

//----------------------------------------------------------------------
auto FTerm::hasHalfBlockCharacter() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.hasHalfBlockCharacter();
}

//----------------------------------------------------------------------
auto FTerm::hasAlternateScreen() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();
  return fterm_data.hasAlternateScreen();
}

//----------------------------------------------------------------------
auto FTerm::canChangeColorPalette() -> bool
{
  static const auto& fterm_data = FTermData::getInstance();

  if ( fterm_data.isTermType ( FTermType::cygwin
                             | FTermType::kde_konsole
                             | FTermType::tera_term
                             | FTermType::mlterm
                             | FTermType::netbsd_con
                             | FTermType::openbsd_con
                             | FTermType::sun_con
                             | FTermType::ansi ) )
    return false;

  return FTermcap::can_change_color_palette;
}

//----------------------------------------------------------------------
void FTerm::setFSystem (std::unique_ptr<FSystem>& fsystem)
{
  FSystem::getInstance().swap(fsystem);
}

//----------------------------------------------------------------------
void FTerm::setTermType (const std::string& term_name)
{
  static auto& fterm_data = FTermData::getInstance();
  fterm_data.setTermType(term_name);
}

//----------------------------------------------------------------------
void FTerm::setInsertCursor (bool state)
{
  if ( state )
    setInsertCursorStyle();
  else
    setOverwriteCursorStyle();
}

//----------------------------------------------------------------------
void FTerm::unsetInsertCursor()
{
  setInsertCursor(false);
}

//----------------------------------------------------------------------
void FTerm::redefineDefaultColors (bool state)
{
  if ( isNewFont() )  // NewFont need the reverse-video attribute
    return;

  FTermXTerminal::getInstance().redefineDefaultColors(state);
}

//----------------------------------------------------------------------
void FTerm::setDblclickInterval (const uInt64 timeout)
{
  static const auto& mouse = FMouseControl::getInstance();
  mouse.setDblclickInterval(timeout);
}

//----------------------------------------------------------------------
void FTerm::useAlternateScreen (bool state)
{
  // Sets alternate screen usage

  FTermData::getInstance().useAlternateScreen(state);
}

//----------------------------------------------------------------------
void FTerm::setUTF8 (bool state)  // UTF-8 (Unicode)
{
  static auto& data = FTermData::getInstance();

  if ( data.isUTF8() == state )
    return;

  data.setUTF8(state);

#if defined(__linux__)
  FTermLinux::getInstance().setUTF8(state);
#endif
}

//----------------------------------------------------------------------
void FTerm::unsetUTF8()
{
  setUTF8(false);
}

//----------------------------------------------------------------------
auto FTerm::setVGAFont() -> bool
{
  static auto& data = FTermData::getInstance();

  if ( data.isVGAFont() )
    return data.isVGAFont();

  if ( hasNoFontSettingOption() )
    return false;

  if ( canSetTerminalFont() )
  {
    data.setVGAFont(true);
    // Set font in xterm to vga
    FTermXTerminal::getInstance().setFont("vga");
    data.setTermEncoding (Encoding::PC);
    data.setNewFont(false);
  }
#if defined(__linux__)
  else if ( data.isTermType(FTermType::linux_con) )
  {
    static auto& linux_console = FTermLinux::getInstance();
    data.setVGAFont(linux_console.loadVGAFont());
  }
#endif  // defined(__linux__)
  else
    data.setVGAFont(false);

  if ( data.isVGAFont() )
  {
    data.supportShadowCharacter (true);
    data.supportHalfBlockCharacter (true);
  }

  return data.isVGAFont();
}

//----------------------------------------------------------------------
auto FTerm::setNewFont() -> bool
{
  static auto& data = FTermData::getInstance();

  if ( isNewFont() )
    return true;

  if ( hasNoFontSettingOption() )
    return false;

  if ( canSetTerminalFont() )
  {
    data.setNewFont(true);
    // Set font in xterm to 8x16graph
    FTermXTerminal::getInstance().setFont("8x16graph");
  }
#if defined(__linux__)
  else if ( data.isTermType(FTermType::linux_con) )
  {
    static auto& linux_console = FTermLinux::getInstance();
    data.setNewFont(linux_console.loadNewFont());
  }
#endif  // defined(__linux__)
  else
    data.setNewFont(false);

  if ( isNewFont() )
  {
    data.supportShadowCharacter (true);
    data.supportHalfBlockCharacter (true);
  }

  return isNewFont();
}

//----------------------------------------------------------------------
auto FTerm::resetFont() -> bool
{
  bool retval{false};
  auto& data = FTermData::getInstance();

  if ( ! (data.isNewFont() || data.isVGAFont()) )
    return false;

  data.setNewFont(false);
  data.setVGAFont(false);

  if ( data.isTermType ( FTermType::xterm
                       | FTermType::screen
                       | FTermType::urxvt )
    || FTermcap::osc_support )
  {
    const auto& font = data.getXtermFont();

    if ( font.getLength() > 2 )
    {
      // restore saved xterm font
      FTermXTerminal::getInstance().setFont(font);
    }
    else
    {
      // Set font in xterm to vga
      FTermXTerminal::getInstance().setFont("vga");
    }

    retval = true;
  }
#if defined(__linux__)
  else if ( data.isTermType(FTermType::linux_con) )
  {
    static auto& linux_console = FTermLinux::getInstance();
    retval = linux_console.loadOldFont();
  }
#endif  // defined(__linux__)

  if ( retval )
  {
    data.setVGAFont(false);
    data.setNewFont(false);
  }

  return retval;
}

//----------------------------------------------------------------------
auto FTerm::openConsole() -> int
{
  static auto& data = FTermData::getInstance();
  int fd = data.getTTYFileDescriptor();
  const auto& term_file_name = data.getTermFileName();

  if ( term_file_name.empty() )
    return 0;

  if ( fd >= 0 )  // console is already opened
    return 0;

  static constexpr std::array<const char*, 6> terminal_devices =
  {{
    "/proc/self/fd/0",
    "/dev/tty",
    "/dev/tty0",
    "/dev/vc/0",
    "/dev/systty",
    "/dev/console"
  }};

  for (auto&& entry : terminal_devices)
  {
    static const auto& fsys = FSystem::getInstance();
    fd = fsys->open(entry, O_RDWR, 0);
    data.setTTYFileDescriptor(fd);

    if ( fd >= 0 )
      return 0;
  }

  return -1;  // No file descriptor referring to the console
}

//----------------------------------------------------------------------
auto FTerm::closeConsole() -> int
{
  static auto& data = FTermData::getInstance();
  const int fd = data.getTTYFileDescriptor();
  int ret{-1};

  if ( fd < 0 )  // console is already closed
    return 0;

  static const auto& fsys = FSystem::getInstance();
  ret = fsys->close(fd);  // close console
  data.setTTYFileDescriptor(-1);

  if ( ret == 0 )
    return 0;

  return -1;
}

//----------------------------------------------------------------------
auto FTerm::moveCursor (int xold, int yold, int xnew, int ynew) -> FTermcap::TermcapString
{
  // Returns the cursor move string

  static const auto& data = FTermData::getInstance();

  if ( data.hasCursorOptimisation() )
  {
    static auto& opti_move = FOptiMove::getInstance();
    return opti_move.moveCursor (xold, yold, xnew, ynew);
  }

  const auto& cursor_addr = FTermcap::encodeMotionParameter(TCAP(t_cursor_address), xnew, ynew);
  return cursor_addr;
}

//----------------------------------------------------------------------
auto FTerm::cursorsVisibility (bool state) -> FTermcap::TermcapString
{
  // Hides or shows the input cursor on the terminal

  static auto& data = FTermData::getInstance();

  if ( data.isCursorHidden() == state )
    return {nullptr, 0};

  FTermcap::TermcapString visibility{};

  if ( state )
  {
    visibility = disableCursor();

    if ( visibility.data )
      data.setCursorHidden (true);  // Global state
  }
  else
  {
    visibility = enableCursor();

    if ( visibility.data )
      data.setCursorHidden (false);  // Global state
  }

  return visibility;
}

//----------------------------------------------------------------------
void FTerm::detectTermSize()
{
  // Detect the terminal width and height

  struct winsize win_size{};
  static auto& data = FTermData::getInstance();
  auto& term_geometry = data.getTerminalGeometry();
  int ret{};
  errno = 0;

  do
  {
    static const auto& fsys = FSystem::getInstance();
    ret = fsys->ioctl (FTermios::getStdOut(), TIOCGWINSZ, &win_size);
  }
  while ( errno == EINTR );

  if ( ret != 0 || win_size.ws_col == 0 || win_size.ws_row == 0 )
  {
    term_geometry.setPos (1, 1);
    // Use COLUMNS or fallback to the xterm default width of 80 characters
    const auto& Columns = env2uint ("COLUMNS");
    term_geometry.setWidth( ( Columns == 0) ? 80 : Columns);
    // Use LINES or fallback to the xterm default height of 24 characters
    const auto& Lines = env2uint ("LINES");
    term_geometry.setHeight( ( Lines == 0 ) ? 24 : Lines);
  }
  else
  {
    term_geometry.setRect(1, 1, win_size.ws_col, win_size.ws_row);
  }

  static auto& opti_move = FOptiMove::getInstance();
  opti_move.setTermSize ( term_geometry.getWidth()
                        , term_geometry.getHeight() );
}

//----------------------------------------------------------------------
void FTerm::setTermSize (const FSize& size)
{
  // Set xterm size

  static auto& xterm = FTermXTerminal::getInstance();
  xterm.setTermSize (size);
}

//----------------------------------------------------------------------
void FTerm::setTermTitle (const FString& title)
{
  // Set the xterm window title

  static auto& xterm = FTermXTerminal::getInstance();
  xterm.setTitle (title);
}

//----------------------------------------------------------------------
void FTerm::setKDECursor (KdeKonsoleCursorShape style)
{
  // Set cursor style in KDE konsole

  if ( ! FTermData::getInstance().isTermType(FTermType::kde_konsole) )
    return;

  oscPrefix();
  paddingPrintf (OSC "50;CursorShape=%d" BEL, style);
  oscPostfix();
  std::fflush(stdout);
}

//----------------------------------------------------------------------
void FTerm::saveColorMap()
{
#if defined(__linux__)
  FTermLinux::getInstance().saveColorMap();
#endif
}

//----------------------------------------------------------------------
void FTerm::resetColorMap()
{
  const auto& oc = TCAP(t_orig_colors);
  const bool has_oc = oc.data;
  const auto& op = TCAP(t_orig_pair);
  const bool has_op = op.data;

  if ( has_oc )
    paddingPrint (oc);

#if defined(__linux__)
  else
    FTermLinux::getInstance().resetColorMap();
#endif

  if ( has_op )
    paddingPrint (op);

  std::fflush(stdout);
}

//----------------------------------------------------------------------
void FTerm::clearTerminalAttributes()
{
  const auto& me = TCAP(t_exit_attribute_mode);
  const bool has_me = me.data;

  // Turn off all attributes
  if ( has_me )
  {
    paddingPrint (me);
    std::fflush(stdout);
  }

  const auto& S3 = TCAP(t_exit_pc_charset_mode);
  const bool has_S3 = S3.data;

  // Turn off pc charset mode
  if ( has_S3 )
  {
    paddingPrint (S3);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
void FTerm::setPalette (FColor index, int r, int g, int b)
{
  // Redefine RGB color value for a palette entry

  const auto& Ic = TCAP(t_initialize_color);
  const bool has_Ic = Ic.data;
  const auto& Ip = TCAP(t_initialize_pair);
  const bool has_Ip = Ip.data;
  bool state{false};

  index = FOptiAttr::vga2ansi(index);

  if ( has_Ic || has_Ip )
  {
    const int rr = (r * 1001) / 256;
    const int gg = (g * 1001) / 256;
    const int bb = (b * 1001) / 256;

    const FTermcap::TermcapString& color_str = \
        [index, rr, gg, bb, has_Ic, has_Ip, &Ic, &Ip] ()
        {
          if ( has_Ic )
            return FTermcap::encodeParameter(Ic, uInt16(index), rr, gg, bb);

          if ( has_Ip )
            return FTermcap::encodeParameter(Ip, uInt16(index), 0, 0, 0, rr, gg, bb);

          return FTermcap::TermcapString{nullptr, 0};
        }();

    if ( color_str.data )
    {
      paddingPrint (color_str.data, color_str.length);
      state = true;
    }
  }
#if defined(__linux__)
  else
  {
    state = FTermLinux::getInstance().setPalette(index, r, g, b);
  }
#endif

  if ( state )
    std::fflush(stdout);
}

//----------------------------------------------------------------------
#if defined(__linux__) || defined(UNIT_TEST)
void FTerm::setBeep (int Hz, int ms)
{
  FTermLinux::getInstance().setBeep (Hz, ms);
}
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
void FTerm::setBeep (int Hz, int ms)
{
  FTermFreeBSD::getInstance().setBeep (Hz, ms);
}
#elif defined(__NetBSD__) || defined(__OpenBSD__) || defined(UNIT_TEST)
void FTerm::setBeep (int Hz, int ms)
{
  FTermOpenBSD::getInstance().setBeep (Hz, ms);
}
#else
void FTerm::setBeep (int, int)
{ }
#endif  // defined(__linux__)

//----------------------------------------------------------------------
void FTerm::resetBeep()
{
#if defined(__linux__) || defined(UNIT_TEST)
  FTermLinux::getInstance().resetBeep();
#endif

#if defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  FTermFreeBSD::getInstance().resetBeep();
#endif

#if defined(__NetBSD__) || defined(__OpenBSD__) || defined(UNIT_TEST)
  FTermOpenBSD::getInstance().resetBeep();
#endif
}

//----------------------------------------------------------------------
void FTerm::beep()
{
  const auto& bl = TCAP(t_bell);
  const bool has_bl = bl.data;

  if ( has_bl )
  {
    paddingPrint (bl);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
void FTerm::setEncoding (Encoding enc)
{
  assert ( enc == Encoding::UTF8
        || enc == Encoding::VT100  // VT100 line drawing
        || enc == Encoding::PC     // CP-437
        || enc == Encoding::ASCII
        || enc == Encoding::Unknown
        || enc == Encoding::NUM_OF_ENCODINGS );

  static auto& data = FTermData::getInstance();
  data.setTermEncoding (enc);

  if ( data.isTermType(FTermType::linux_con) )
  {
    static auto& opti_move = FOptiMove::getInstance();

    if ( enc == Encoding::VT100 || enc == Encoding::PC )
    {
      opti_move.set_tabular ({nullptr, 0});
    }
    else
      opti_move.set_tabular (TCAP(t_tab));
  }
}

//----------------------------------------------------------------------
auto FTerm::getEncodingString() -> std::string
{
  static auto& data = FTermData::getInstance();
  const auto& term_encoding = data.getTerminalEncoding();
  const auto& encoding_list = data.getEncodingList();
  const auto& found = \
      std::find_if ( encoding_list.cbegin()
                   , encoding_list.cend()
                   , [&term_encoding] (const auto& entry)
                     {
                       return entry.second == term_encoding;
                     } );
  return ( found != encoding_list.cend() ) ? found->first : "";
}

//----------------------------------------------------------------------
auto FTerm::charEncode (const wchar_t& c) -> uChar
{
  static const auto& data = FTermData::getInstance();
  return charEncode (c, data.getTerminalEncoding());
}

//----------------------------------------------------------------------
auto FTerm::charEncode (const wchar_t& c, const Encoding& enc) -> uChar
{
  const auto& character = FCharMap::getCharEncodeMap();
  const auto& cend = character.cend();
  const auto& found = \
      std::find_if ( character.cbegin(), cend
                   , [&c] (const auto& entry)
                     {
                       return entry.encoding.unicode == c;
                     } );

  if ( found == cend )
    return uChar(c & 0xff);

  const auto& ch_enc = FCharMap::getCharacter(*found, enc);

  if ( enc == Encoding::PC && ch_enc == c )
    return finalcut::unicode_to_cp437(c);

  return uChar(ch_enc & 0xff);
}

//----------------------------------------------------------------------
auto FTerm::scrollTermForward() -> bool
{
  const auto& sf = TCAP(t_scroll_forward);
  const bool has_sf = sf.data;

  if ( has_sf )
  {
    paddingPrint (sf);
    std::fflush(stdout);
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
auto FTerm::scrollTermReverse() -> bool
{
  const auto& sr = TCAP(t_scroll_reverse);
  const bool has_sr = sr.data;

  if ( has_sr )
  {
    paddingPrint (sr);
    std::fflush(stdout);
    return true;
  }

  return false;
}

//----------------------------------------------------------------------
void FTerm::paddingPrint (const FTermcap::TermcapString& str, int affcnt)
{
  auto status = FTermcap::paddingPrint (str.data, str.length, affcnt);

  if ( status == FTermcap::Status::Error )
  {
    // Possible error handling
  }
}

//----------------------------------------------------------------------
void FTerm::paddingPrint (const char* str, uInt32 len, int affcnt)
{
  auto status = FTermcap::paddingPrint (str, len, affcnt);

  if ( status == FTermcap::Status::Error )
  {
    // Possible error handling
  }
}

//----------------------------------------------------------------------
void FTerm::paddingPrint (const char* str, int affcnt)
{
  auto status = FTermcap::paddingPrint (str, uInt32(stringLength(str)), affcnt);

  if ( status == FTermcap::Status::Error )
  {
    // Possible error handling
  }
}

//----------------------------------------------------------------------
void FTerm::stringPrint (const char* str, uInt32 len)
{
  auto status = FTermcap::stringPrint (str, len);

  if ( status == FTermcap::Status::Error )
  {
    // Possible error handling
  }
}

//----------------------------------------------------------------------
void FTerm::initTerminal()
{
  init();
}


// protected methods of FTerm
//----------------------------------------------------------------------
void FTerm::initScreenSettings()
{
#if defined(__linux__)
  // Important: Do not use setNewFont() or setVGAFont() after
  //            the console character mapping has been initialized
  FTermLinux::getInstance().initCharMap();
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  FTermFreeBSD::getInstance().initCharMap();
#endif

  // set xterm underline cursor
  FTermXTerminal::getInstance().setCursorStyle (XTermCursorStyle::BlinkingUnderline);

  // set xterm color settings to defaults
  FTermXTerminal::getInstance().setDefaults();
}

//----------------------------------------------------------------------
void FTerm::changeTermSizeFinished()
{
  static auto& data = FTermData::getInstance();
  data.setTermResized(false);
}


// private methods of FTerm
//----------------------------------------------------------------------
inline auto FTerm::getStartOptions() -> FStartOptions&
{
  static auto& start_options = FStartOptions::getInstance();
  return start_options;
}

//----------------------------------------------------------------------
void FTerm::init_global_values()
{
  // Initialize global values

  FTermData::getInstance().setNewFont(false);  // Preset to false

  if ( ! getStartOptions().bits.terminal_detection )
  {
    FTermDetection::getInstance().setTerminalDetection (false);
  }
}

//----------------------------------------------------------------------
void FTerm::init_terminal_device_path()
{
  std::array<char, 256> term_file_name{};
  const auto& stdout_no = FTermios::getStdOut();

  if ( ttyname_r(stdout_no, term_file_name.data(), term_file_name.size()) )
    term_file_name[0] = '\0';

  FTermData::getInstance().setTermFileName(term_file_name.data());
}

//----------------------------------------------------------------------
void FTerm::oscPrefix()
{
  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::tmux) )
  {
    // tmux device control string
    paddingPrint (ESC "Ptmux;" ESC);
  }
  else if ( data.isTermType(FTermType::screen) )
  {
    // GNU Screen device control string
    paddingPrint (ESC "P");
  }
}

//----------------------------------------------------------------------
void FTerm::oscPostfix()
{
  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::screen)
    || data.isTermType(FTermType::tmux) )
  {
    // GNU Screen/tmux string terminator
    paddingPrint (ESC "\\");
  }
}

//----------------------------------------------------------------------
void FTerm::init_alt_charset()
{
  // Read the used VT100 pairs

  std::unordered_map<uChar, uChar> vt100_alt_char;
  auto& character = FCharMap::getCharEncodeMap();

  if ( const char* acs_ptr = TCAP(t_acs_chars).data )
  {
    std::string acs(acs_ptr);

    for (std::size_t n{0}; n + 1 < acs.size(); n += 2)
    {
      // insert the VT100 key/value pairs into a map
      const auto from_char = uChar(acs[n]);
      const auto to_char   = uChar(acs[n + 1]);
      vt100_alt_char[from_char] = to_char;
    }
  }

  // Update array 'character' with discovered VT100 pairs
  for (auto&& pair : FCharMap::getDECSpecialGraphics())
  {
    const auto& keyChar = uChar(pair.key);
    const auto& altChar = wchar_t(vt100_alt_char[keyChar]);
    const auto& utf8char = wchar_t(pair.unicode);
    const auto& p = std::find_if ( character.cbegin()
                                 , character.cend()
                                 , [&utf8char] (const auto& entry)
                                   { return entry.encoding.unicode == utf8char; } );
    if ( p != character.cend() )  // found in character
    {
      const auto item = std::size_t(std::distance(character.cbegin(), p));

      if ( altChar )                 // update alternate character set
        FCharMap::setCharacter(character[item], Encoding::VT100) = altChar;
      else                           // delete VT100 char in character
        FCharMap::setCharacter(character[item], Encoding::VT100) = L'\0';
    }
  }
}

//----------------------------------------------------------------------
void FTerm::init_pc_charset()
{
  bool reinit{false};
  static auto& opti_attr = FOptiAttr::getInstance();
  static const auto& data = FTermData::getInstance();

  // rxvt does not support pc charset
  if ( data.isTermType(FTermType::rxvt | FTermType::urxvt) )
    return;

  if ( data.isTermType ( FTermType::gnome_terminal
                       | FTermType::linux_con ) )
  {
    reinit |= configEnterPcCharsetMode();
    reinit |= configExitPcCharsetMode();
  }

  if ( reinit )
    opti_attr.initialize();
}

//----------------------------------------------------------------------
inline auto FTerm::configEnterPcCharsetMode() -> bool
{
  // Fallback if tcap "S2" is not found

  auto& S2 = TCAP(t_enter_pc_charset_mode);
  const bool has_S2 = S2.data;

  if ( has_S2 )
    return false;

  static const auto& data = FTermData::getInstance();

  if ( data.hasUTF8Console() )
  {
    // Select iso8859-1 + null mapping
    S2 = {ESC "%@" ESC "(U", 6};
  }
  else
  {
    // Select null mapping
    S2 = {ESC "(U", 3};
  }

  static auto& opti_attr = FOptiAttr::getInstance();
  opti_attr.set_enter_pc_charset_mode(S2);
  return true;
}

//----------------------------------------------------------------------
inline auto FTerm::configExitPcCharsetMode() -> bool
{
  // Fallback if tcap "S3" is not found

  auto& S3 = TCAP(t_exit_pc_charset_mode);
  const bool has_S3 = S3.data;

  if ( has_S3 )
    return false;

  static const auto& data = FTermData::getInstance();

  if ( data.hasUTF8Console() )
  {
    // Select ascii mapping + utf8
    S3 = {ESC "(B" ESC "%G", 6};
  }
  else
  {
    // Select ascii mapping
    S3 = {ESC "(B", 3};
  }

  static auto& opti_attr = FOptiAttr::getInstance();
  opti_attr.set_exit_pc_charset_mode(S3);
  return true;
}

//----------------------------------------------------------------------
void FTerm::init_cygwin_charmap()
{
  // Replace don't printable PC charset characters in a Cygwin terminal

  static const auto& data = FTermData::getInstance();

  if ( ! data.isTermType(FTermType::cygwin) )
    return;

  updatePCEncodingForCygwin();
  updateCharMappingForCygwin();
}

//----------------------------------------------------------------------
namespace
{

constexpr auto isCygwinAsciiFallbackChar (UniChar ch) noexcept -> bool
{
  constexpr UniChar fallback_chars[]
  {
    UniChar::InverseBullet,          // ◘
    UniChar::InverseWhiteCircle,     // ◙
    UniChar::UpDownArrow,            // ↕
    UniChar::LeftRightArrow,         // ↔
    UniChar::DoubleExclamationMark,  // ‼
    UniChar::BlackRectangle,         // ▬
    UniChar::RightwardsArrow,        // →
    UniChar::Section,                // §
    UniChar::SquareRoot              // √
  };

  for (const auto fallback_char : fallback_chars)
  {
    if ( fallback_char == ch )
      return true;
  }

  return false;
}

}  // namespace

//----------------------------------------------------------------------
void FTerm::updatePCEncodingForCygwin()
{
  // PC encoding changes

  for (auto&& entry : FCharMap::getCharEncodeMap())
  {
    const auto unicode_char = UniChar(entry.encoding.unicode);

    if ( unicode_char == UniChar::BlackUpPointingTriangle )        // ▲
      entry.encoding.pc = 0x18;
    else if ( unicode_char == UniChar::BlackDownPointingTriangle ) // ▼
      entry.encoding.pc = 0x19;
    else if ( isCygwinAsciiFallbackChar(unicode_char) )
      entry.encoding.pc = entry.encoding.ascii;
    else
      return;
  }
}

//----------------------------------------------------------------------
void FTerm::updateCharMappingForCygwin()
{
  // General encoding changes

  static auto& data = FTermData::getInstance();
  auto& sub_map = data.getCharSubstitutionMap();
  sub_map.setCharMapping({L'•', L'*'});
  sub_map.setCharMapping({L'●', L'*'});
  sub_map.setCharMapping({L'◘', L'*'});
  sub_map.setCharMapping({L'○', L'*'});
  sub_map.setCharMapping({L'◙', L'*'});
  sub_map.setCharMapping({L'♪', L'♫'});
  sub_map.setCharMapping({L'√', L'x'});
  sub_map.setCharMapping({L'ˣ', L'`'});
  sub_map.sort();
}

//----------------------------------------------------------------------
void FTerm::init_fixed_max_color()
{
  // Initialize maximum number of colors for known terminals

  static const auto& data = FTermData::getInstance();

  if ( data.isTermType ( FTermType::cygwin
                       | FTermType::putty
                       | FTermType::tera_term
                       | FTermType::rxvt ) )
  {
    FTermcap::max_color = 16;
  }
}

//----------------------------------------------------------------------
void FTerm::init_teraterm_charmap()
{
  // Tera Term can't print ascii characters < 0x20

  if ( ! FTermData::getInstance().isTermType(FTermType::tera_term) )
    return;

  for (auto&& entry : FCharMap::getCharEncodeMap())
    if ( entry.encoding.pc < 0x20 )
      entry.encoding.pc = entry.encoding.ascii;
}

//----------------------------------------------------------------------
void FTerm::init_termcap()
{
  // Initialize the terminal capabilities

  FTermcap::init();
}

//----------------------------------------------------------------------
void FTerm::init_quirks()
{
  // Initialize terminal quirks

  FTermcapQuirks::terminalFixup();  // Fix terminal quirks
}

//----------------------------------------------------------------------
void FTerm::init_optiMove()
{
  // Duration precalculation of the cursor movement strings

  const FOptiMove::TermEnv optimove_env =
  {
    {
      TCAP(t_cursor_up),
      TCAP(t_cursor_down),
      TCAP(t_cursor_left),
      TCAP(t_cursor_right),
      TCAP(t_cursor_home),
      TCAP(t_cursor_to_ll),
      TCAP(t_carriage_return),
      TCAP(t_tab),
      TCAP(t_back_tab)
    },
    {
      TCAP(t_parm_up_cursor),
      TCAP(t_parm_down_cursor),
      TCAP(t_parm_left_cursor),
      TCAP(t_parm_right_cursor),
      TCAP(t_cursor_address),
      TCAP(t_column_address),
      TCAP(t_row_address)
    },
    {
      TCAP(t_erase_chars),
      TCAP(t_repeat_char),
      TCAP(t_repeat_last_char),
      TCAP(t_clr_bol),
      TCAP(t_clr_eol)
    },
    FTermcap::tabstop,
    FTermcap::automatic_left_margin,
    FTermcap::eat_nl_glitch
  };

  static auto& opti_move = FOptiMove::getInstance();
  opti_move.setTermEnvironment(optimove_env);
}

//----------------------------------------------------------------------
void FTerm::init_optiAttr()
{
  // Setting video attribute optimization

  const FOptiAttr::TermEnv optiattr_env =
  {
    { TCAP(t_enter_bold_mode)          , TCAP(t_exit_bold_mode) },
    { TCAP(t_enter_dim_mode)           , TCAP(t_exit_dim_mode) },
    { TCAP(t_enter_italics_mode)       , TCAP(t_exit_italics_mode) },
    { TCAP(t_enter_underline_mode)     , TCAP(t_exit_underline_mode) },
    { TCAP(t_enter_blink_mode)         , TCAP(t_exit_blink_mode) },
    { TCAP(t_enter_reverse_mode)       , TCAP(t_exit_reverse_mode) },
    { TCAP(t_enter_standout_mode)      , TCAP(t_exit_standout_mode) },
    { TCAP(t_enter_secure_mode)        , TCAP(t_exit_secure_mode) },
    { TCAP(t_enter_protected_mode)     , TCAP(t_exit_protected_mode) },
    { TCAP(t_enter_crossed_out_mode)   , TCAP(t_exit_crossed_out_mode) },
    { TCAP(t_enter_dbl_underline_mode) , TCAP(t_exit_dbl_underline_mode) },
    { TCAP(t_set_attributes)           , TCAP(t_exit_attribute_mode) },
    { TCAP(t_enter_alt_charset_mode)   , TCAP(t_exit_alt_charset_mode) },
    { TCAP(t_enter_pc_charset_mode)    , TCAP(t_exit_pc_charset_mode) },
    {
      TCAP(t_set_a_foreground),
      TCAP(t_set_a_background),
      TCAP(t_set_foreground),
      TCAP(t_set_background),
      TCAP(t_set_color_pair),
      TCAP(t_orig_pair),
      TCAP(t_orig_colors),
      FTermcap::max_color,
      FTermcap::attr_without_color,
      FTermcap::ansi_default_color
    }
  };

  static auto& opti_attr = FOptiAttr::getInstance();
  opti_attr.setTermEnvironment(optiattr_env);
}

//----------------------------------------------------------------------
auto FTerm::init_font() -> bool
{
  if ( getStartOptions().bits.vgafont && ! setVGAFont() )
  {
    setExitMessage("VGAfont is not supported by this terminal");
    FApplication::exit(EXIT_FAILURE);
  }

  if ( getStartOptions().bits.newfont && ! setNewFont() )
  {
    setExitMessage("Newfont is not supported by this terminal");
    FApplication::exit(EXIT_FAILURE);
  }

  return ! FApplication::isQuit();
}

//----------------------------------------------------------------------
void FTerm::init_locale()
{
  // Initialize current locale

  const char* locale_name = std::setlocale (LC_ALL, "");
  std::setlocale (LC_NUMERIC, "");

  // Initialize special terminal locales
  locale_name = init_xterm_locale (locale_name);
  locale_name = init_tera_term_locale (locale_name);
  locale_name = init_kterm_locale (locale_name);
  locale_name = init_sun_locale (locale_name);
  locale_name = init_locale_if_not_found (locale_name);

  // Fallback to C
  if ( ! locale_name )
    std::setlocale (LC_ALL, "C");
}

//----------------------------------------------------------------------
auto FTerm::init_xterm_locale (const char* locale_name) ->  const char*
{
  // Get XTERM_LOCALE
  const char* locale_xterm = std::getenv("XTERM_LOCALE");

  // set LC_ALL to XTERM_LOCALE
  if ( locale_xterm )
    locale_name = std::setlocale (LC_ALL, locale_xterm);

  return locale_name;
}

//----------------------------------------------------------------------
auto FTerm::init_tera_term_locale (const char* locale_name) ->  const char*
{
  // TeraTerm can not display UTF-8 characters

  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::tera_term)
    && ! std::strcmp(nl_langinfo(CODESET), "UTF-8") )
    locale_name = std::setlocale (LC_ALL, "C");

  return locale_name;
}

//----------------------------------------------------------------------
auto FTerm::init_kterm_locale (const char* locale_name) ->  const char*
{
  // Kterm can not display UTF-8 characters

  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::kterm)
    && ! std::strcmp(nl_langinfo(CODESET), "UTF-8") )
    locale_name = std::setlocale (LC_ALL, "C");

  return locale_name;
}

//----------------------------------------------------------------------
auto FTerm::init_sun_locale (const char* locale_name) ->  const char*
{
  // The Sun (color) workstation console can not display UTF-8 characters

  static const auto& data = FTermData::getInstance();
  const auto& termtype = data.getTermType();

  if ( termtype.substr(0, 3) == "sun"
    && ! std::strcmp(nl_langinfo(CODESET), "UTF-8") )
    locale_name = std::setlocale (LC_ALL, "C");

  return locale_name;
}

//----------------------------------------------------------------------
auto FTerm::init_locale_if_not_found (const char* locale_name) ->  const char*
{
  // Try to found a meaningful content for locale_name

  if ( locale_name )
  {
    locale_name = std::setlocale (LC_CTYPE, nullptr);
    return locale_name;
  }

  locale_name = std::getenv("LC_ALL");

  if ( locale_name )
    return locale_name;

  locale_name = std::getenv("LC_CTYPE");

  if ( ! locale_name )
    locale_name = std::getenv("LANG");

  return locale_name;
}

//----------------------------------------------------------------------
void FTerm::init_encoding()
{
  // Detect encoding

  bool force_vt100{false};  // VT100 line drawing (G1 character set)
  init_encoding_set();
  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::rxvt)
    && ! data.isTermType(FTermType::urxvt) )
    force_vt100 = true;  // This rxvt terminal does not support utf-8

  init_term_encoding();
  init_pc_charset();
  init_individual_term_encoding();

  if ( force_vt100 )
    init_force_vt100_encoding();
  else
    init_utf8_without_alt_charset();

  init_tab_quirks();

  if ( getStartOptions().encoding != Encoding::Unknown )
  {
    setEncoding(getStartOptions().encoding);
  }
}

//----------------------------------------------------------------------
inline void FTerm::init_encoding_set()
{
  // Define the encoding set

  static auto& data = FTermData::getInstance();
  auto& encoding_list = data.getEncodingList();
  encoding_list["UTF8"]  = Encoding::UTF8;
  encoding_list["UTF-8"] = Encoding::UTF8;
  encoding_list["VT100"] = Encoding::VT100;  // VT100 line drawing
  encoding_list["PC"]    = Encoding::PC;     // CP-437
  encoding_list["ASCII"] = Encoding::ASCII;
}

//----------------------------------------------------------------------
void FTerm::init_term_encoding()
{
  const auto& stdout_no = FTermios::getStdOut();
  static auto& data = FTermData::getInstance();
  const auto& termtype = data.getTermType();
  static const auto& fsys = FSystem::getInstance();

  if ( fsys->isTTY(stdout_no)
    && ! std::strcmp(nl_langinfo(CODESET), "UTF-8") )
  {
    data.setUTF8Console(true);
    data.setTermEncoding (Encoding::UTF8);
    data.setUTF8(true);
    setUTF8(true);
    static auto& keyboard = FKeyboard::getInstance();
    keyboard.enableUTF8();
  }
  else if ( fsys->isTTY(stdout_no)
         && (termtype.length() > 0)
         && TCAP(t_exit_alt_charset_mode).data )
  {
    data.setVT100Console (true);
    data.setTermEncoding (Encoding::VT100);
  }
  else
  {
    data.setASCIIConsole (true);
    data.setTermEncoding (Encoding::ASCII);
  }
}

//----------------------------------------------------------------------
void FTerm::init_individual_term_encoding()
{
  static auto& data = FTermData::getInstance();
  const auto is_utf8 = data.isUTF8();
  const auto is_putty = data.isTermType(FTermType::putty);
  const auto is_teraterm = data.isTermType(FTermType::tera_term);
  const auto is_non_utf8_putty = is_putty && ! is_utf8;
  const auto is_non_utf8_teraterm = is_teraterm && ! is_utf8;

  if ( isNewFont() || is_non_utf8_putty || is_non_utf8_teraterm )
  {
    data.setTermEncoding (Encoding::PC);
  }
}

//----------------------------------------------------------------------
void FTerm::init_force_vt100_encoding()
{
  static auto& data = FTermData::getInstance();
  data.setVT100Console(true);
  data.setTermEncoding (Encoding::VT100);
}

//----------------------------------------------------------------------
void FTerm::init_utf8_without_alt_charset()
{
  // Fall back to ascii for utf-8 terminals that
  // do not support VT100 line drawings

  static auto& data = FTermData::getInstance();

  if ( FTermcap::no_utf8_acs_chars && data.isUTF8()
    && data.getTerminalEncoding() == Encoding::VT100 )
  {
    data.setASCIIConsole(true);
    data.setTermEncoding (Encoding::ASCII);
  }
}

//----------------------------------------------------------------------
void FTerm::init_tab_quirks()
{
  // In some alternative character sets, a tab character prints a '○'
  // on the terminal and does not move the cursor to the next tab stop
  // position

  const auto& enc = FTermData::getInstance().getTerminalEncoding();

  if ( enc == Encoding::VT100 || enc == Encoding::PC )
  {
    static auto& opti_move = FOptiMove::getInstance();
    opti_move.set_tabular ({nullptr, 0});
  }
}

//----------------------------------------------------------------------
void FTerm::init_captureFontAndTitle()
{
  // Save the used xterm font and window title

  if ( ! getStartOptions().bits.terminal_data_request )
    return;

  static auto& data = FTermData::getInstance();
  static auto& xterm = FTermXTerminal::getInstance();
  xterm.captureFontAndTitle();
  const auto& font = xterm.getFont();
  const auto& title = xterm.getTitle();

  if ( ! font.isEmpty() )
    data.setXtermFont(font);

  if ( ! title.isEmpty() )
    data.setXtermTitle(title);
}

//----------------------------------------------------------------------
inline auto FTerm::hasNoFontSettingOption() -> bool
{
  static const auto& data = FTermData::getInstance();
  return ( data.isTermType ( FTermType::gnome_terminal
                           | FTermType::kde_konsole
                           | FTermType::putty
                           | FTermType::tera_term
                           | FTermType::cygwin
                           | FTermType::mintty ) );
}

//----------------------------------------------------------------------
inline auto FTerm::canSetTerminalFont() -> bool
{
  static const auto& data = FTermData::getInstance();
  return FTermcap::osc_support
      || data.isTermType ( FTermType::xterm
                         | FTermType::screen
                         | FTermType::urxvt );
}

//----------------------------------------------------------------------
void FTerm::setInsertCursorStyle()
{
  FTermXTerminal::getInstance().setCursorStyle (XTermCursorStyle::BlinkingUnderline);
  setKDECursor(KdeKonsoleCursorShape::Underline);

#if defined(__linux__)
  static auto& linux_console = FTermLinux::getInstance();
  linux_console.setCursorStyle (LinuxConsoleCursorStyle::Underscore);
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  static auto& freebsd_console = FTermFreeBSD::getInstance();
  freebsd_console.setCursorStyle (FreeBSDConsoleCursorStyle::Destructive);
#endif

  if ( FTermData::getInstance().isTermType(FTermType::urxvt) )
    FTermXTerminal::getInstance().setCursorColor ("rgb:ffff/ffff/ffff");
}

//----------------------------------------------------------------------
void FTerm::setOverwriteCursorStyle()
{
  FTermXTerminal::getInstance().setCursorStyle (XTermCursorStyle::SteadyBlock);
  setKDECursor(KdeKonsoleCursorShape::Block);

#if defined(__linux__)
  static auto& linux_console = FTermLinux::getInstance();
  linux_console.setCursorStyle (LinuxConsoleCursorStyle::FullBlock);
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  static auto& freebsd_console = FTermFreeBSD::getInstance();
  freebsd_console.setCursorStyle (FreeBSDConsoleCursorStyle::Normal);
#endif

  if ( FTermData::getInstance().isTermType(FTermType::urxvt) )
    FTermXTerminal::getInstance().setCursorColor ("rgb:eeee/0000/0000");
}

//----------------------------------------------------------------------
auto FTerm::enableCursor() -> FTermcap::TermcapString
{
  // Returns the cursor enable string

  static const auto& vs = TCAP(t_cursor_visible);
  static const auto& ve = TCAP(t_cursor_normal);
  static const auto* const ctrl = [] () -> const FTermcap::TermcapString*
  {
    if ( ve.data ) return &ve;
    if ( vs.data ) return &vs;
    return nullptr;
  }();
  static std::array<char, 32> buf{};
  uInt32 length{0};

  if ( ctrl && ctrl->length < buf.size() )
  {
    std::memcpy(buf.data(), ctrl->data, ctrl->length);
    length = ctrl->length;
  }

#if defined(__linux__)
  static const bool is_linux_con = \
      FTermData::getInstance().isTermType(FTermType::linux_con);

  if ( is_linux_con )
  {
    // Restore the last used Linux console cursor style
    const static auto& linux_console = FTermLinux::getInstance();
    const auto& cstyle = linux_console.getCursorStyleCtrl();

    // Append data
    if ( length + cstyle.length < buf.size() )
    {
      std::memcpy(buf.data() + length, cstyle.data, cstyle.length);
      length += cstyle.length;
    }
  }
#endif  // defined(__linux__)

#if defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  static const bool is_freebsd_con = \
      FTermData::getInstance().isTermType(FTermType::freebsd_con);

  if ( is_freebsd_con )
  {
    // Restore the last used FreeBSD console cursor style
    static auto& freebsd_console = FTermFreeBSD::getInstance();
    freebsd_console.setCursorStyle (freebsd_console.getCursorStyle());
  }
#endif  // defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)

  return {buf.data(), length};
}

//----------------------------------------------------------------------
auto FTerm::disableCursor() -> FTermcap::TermcapString
{
  // Returns the cursor disable string

  static const auto& vi = TCAP(t_cursor_invisible);

  if ( vi.data )
    return vi;

  return {nullptr, 0};
}

//----------------------------------------------------------------------
void FTerm::enableMouse()
{
  // Enable the terminal mouse support

  if ( ! getStartOptions().bits.mouse_support )
    return;

  bool gpm_mouse{false};
  bool xterm_mouse{false};

#if defined(__linux__)
  if ( FTermData::getInstance().isTermType(FTermType::linux_con)
    && openConsole() == 0 )
  {
    if ( FTermLinux::isLinuxConsole() )
      gpm_mouse = true;

    closeConsole();
  }
#endif  // defined(__linux__)

  if ( TCAP(t_key_mouse).data
    && ! FTermData::getInstance().isTermType(FTermType::linux_con) )
    xterm_mouse = true;

  static auto& keyboard = FKeyboard::getInstance();
  keyboard.enableMouseSequences();
  static auto& mouse = FMouseControl::getInstance();
  mouse.setMaxWidth (uInt16(getColumnNumber()));
  mouse.setMaxHeight (uInt16(getLineNumber()));
  // Enable the linux general purpose mouse (gpm) server
  mouse.useGpmMouse (gpm_mouse);
  // Enable xterm mouse support
  mouse.useXtermMouse (xterm_mouse);
  mouse.enable();
}

//----------------------------------------------------------------------
inline void FTerm::disableMouse()
{
  // Disable the terminal mouse support

  static auto& keyboard = FKeyboard::getInstance();
  keyboard.disableMouseSequences();
  FMouseControl::getInstance().disable();
}

//----------------------------------------------------------------------
inline void FTerm::enableKeypad()
{
  // Enter 'keyboard_transmit' mode

  const auto& ks = TCAP(t_keypad_xmit);
  const bool has_ks = ks.data;

  if ( has_ks )
  {
    paddingPrint (ks);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
inline void FTerm::disableKeypad()
{
  // Leave 'keyboard_transmit' mode

  const auto& ke = TCAP(t_keypad_local);
  const bool has_ke = ke.data;

  if ( has_ke )
  {
    paddingPrint (ke);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
inline void FTerm::enableAlternateCharset()
{
  // Enable alternate charset

  const auto& eA = TCAP(t_enable_acs);
  const bool has_eA = eA.data;

  if ( has_eA )
  {
    paddingPrint (eA);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
inline void FTerm::enableApplicationEscKey()
{
  // switch to application escape key mode

  if ( FTermData::getInstance().isTermType(FTermType::mintty) )
    FTerm::paddingPrint (CSI "?7727h");
}

//----------------------------------------------------------------------
inline void FTerm::disableApplicationEscKey()
{
  // Switch to normal escape key mode

  if ( FTermData::getInstance().isTermType(FTermType::mintty) )
    paddingPrint (CSI "?7727l");
}

//----------------------------------------------------------------------
void FTerm::useAlternateScreenBuffer()
{
  // Switch to the alternate screen

  if ( ! hasAlternateScreen() )
    return;

  // Save current cursor position
  const auto& sc = TCAP(t_save_cursor);
  const bool has_sc = sc.data;

  if ( has_sc )
  {
    paddingPrint (sc);
    std::fflush(stdout);
  }

  // Saves the screen and the cursor position
  const auto& ti = TCAP(t_enter_ca_mode);
  const auto& cl = TCAP(t_clear_screen);
  const bool has_ti_and_cl = ti.data && cl.data;

  if ( has_ti_and_cl )
  {
    paddingPrint (ti);  // Use alternate screen buffer
    paddingPrint (cl);  // Ensure the display is cleared
    std::fflush(stdout);
    FTermData::getInstance().setAlternateScreenInUse(true);
  }
}

//----------------------------------------------------------------------
void FTerm::useNormalScreenBuffer()
{
  // Switch to the normal screen

  if ( ! hasAlternateScreen() )
    return;

  // restores the screen and the cursor position
  const auto& te = TCAP(t_exit_ca_mode);
  const bool has_te = te.data;

  if ( has_te )
  {
    paddingPrint (te);  // Use Normal Screen Buffer
    std::fflush(stdout);
    FTermData::getInstance().setAlternateScreenInUse(false);
  }

  // restore cursor to position of last save_cursor
  const auto& rc = TCAP(t_restore_cursor);
  const bool has_rc = rc.data;

  if ( has_rc )
  {
    paddingPrint (rc);
    std::fflush(stdout);
  }
}

//----------------------------------------------------------------------
void FTerm::init()
{
  internal::var::init_term_object = this;

  // Initialize global values for all objects
  init_global_values();

  // Initialize the terminal
  if ( ! init_terminal() )
    return;

  // Set maximum number of colors for detected terminals
  init_fixed_max_color();

  // Initializes variables for the current terminal
  init_termcap();

  // Initialize terminal quirks
  init_quirks();

  // Initialize cursor movement optimization
  init_optiMove();

  // Initialize video attributes optimization
  init_optiAttr();

  // Initialize vt100 alternate character set
  init_alt_charset();

  // Pass the terminal capabilities to the keyboard object
  FKeyboard::getInstance().setTermcapMap();

  // Initializes locale information
  init_locale();

  // Detect environment and set encoding
  init_encoding();

  // Enable the terminal mouse support
  enableMouse();

  // Activate meta key sends escape + terminal focus event
  if ( FTermData::getInstance().isTermType(FTermType::xterm) )
  {
    FTermXTerminal::getInstance().metaSendsESC(true);

    if ( getStartOptions().bits.terminal_focus_events )
      FTermXTerminal::getInstance().setFocusSupport(true);
  }

  // switch to application escape key mode
  enableApplicationEscKey();

  // Enter 'keyboard_transmit' mode
  enableKeypad();

  // Switch to the alternate screen
  useAlternateScreenBuffer();

  // Enable alternate charset
  enableAlternateCharset();

  // Save the used xterm font and window title
  init_captureFontAndTitle();

  // KDE terminal cursor and cygwin + teraterm charmap correction
  initTermspecifics();

  // Reset all terminal attributes
  clearTerminalAttributes();

  // Set 220 Hz beep (100 ms)
  setBeep(220, 100);

  // Set FTerm signal handler
  setSignalHandler();

  if ( ! getStartOptions().bits.cursor_optimisation )
  {
    FTermData::getInstance().supportCursorOptimisation(false);
  }

  // Activate the VGA or the new graphic font
  // (depending on the initialization values)
  if ( ! init_font() )
    return;

  // Turn off hardware echo
  FTermios::unsetHardwareEcho();

  // Switch to the raw mode
  FTermios::setRawMode();

  // The terminal is now initialized
  internal::var::term_initialized = true;
}

//----------------------------------------------------------------------
auto FTerm::init_terminal() const -> bool
{
  std::fflush (stdout);  // Flush old buffer

  // Optimizes standard output using an internal 64-KB buffer
  auto* stdout_buffer = internal::getStdOutBuffer();
  std::setvbuf (stdout, stdout_buffer, _IOFBF, internal::STDOUT_BUF_SIZE);

  // Initialize termios
  FTermios::init();
  static const auto& fsys = FSystem::getInstance();

  // Check if stdin is a tty
  if ( ! fsys->isTTY(FTermios::getStdIn()) )
  {
    setExitMessage("FTerm: Standard input is not a TTY.");
    FApplication::exit(EXIT_FAILURE);
    return false;
  }

  // Get pathname of the terminal device
  init_terminal_device_path();

  // Initialize Linux or *BSD console
  initOSspecifics();

  // Save termios settings
  try
  {
    FTermios::storeTTYsettings();
  }
  catch (const std::system_error& ex)
  {
    FString msg = "FTerm: " + FString{ex.what()};
    setExitMessage(msg);
    FApplication::exit(EXIT_FAILURE);
    return false;
  }

  // Get output baud rate
  initBaudRate();

  // Terminal detection
  static auto& term_detection = FTermDetection::getInstance();
  term_detection.detect();
  const auto& termtype = term_detection.getTermType();
  setTermType(termtype.toString());

  return true;
}

//----------------------------------------------------------------------
void FTerm::initOSspecifics() const
{
#if defined(__linux__)
  static auto& linux_console = FTermLinux::getInstance();
  linux_console.init();  // Initialize Linux console

#if DEBUG
  static auto& data = FTermData::getInstance();
  data.setFramebufferBpp (linux_console.getFramebufferBpp());
#endif

#endif  // defined(__linux__)

#if defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  static auto& freebsd_console = FTermFreeBSD::getInstance();

  if ( getStartOptions().bits.meta_sends_escape )
    freebsd_console.enableMetaSendsEscape();
  else
    freebsd_console.disableMetaSendsEscape();

  if ( getStartOptions().bits.change_cursorstyle )
    freebsd_console.enableChangeCursorStyle();
  else
    freebsd_console.disableChangeCursorStyle();

  freebsd_console.init();  // Initialize BSD console
#elif defined(__NetBSD__) || defined(__OpenBSD__) || defined(UNIT_TEST)
  static auto& openbsd_console = FTermOpenBSD::getInstance();

  if ( getStartOptions().bits.meta_sends_escape )
    openbsd_console.enableMetaSendsEscape();
  else
    openbsd_console.disableMetaSendsEscape();

  openbsd_console.init();  // Initialize wscons console
#endif
}

//----------------------------------------------------------------------
void FTerm::initTermspecifics() const
{
  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::kde_konsole) )
    setKDECursor(KdeKonsoleCursorShape::Underline);

  if ( data.isTermType(FTermType::cygwin) )
    init_cygwin_charmap();

  if ( data.isTermType(FTermType::tera_term) )
    init_teraterm_charmap();
}

//----------------------------------------------------------------------
void FTerm::initBaudRate() const
{
  const auto& stdout_no = FTermios::getStdOut();
  const auto& baud = FTermios::getBaudRate();
  FTermData::getInstance().setBaudrate(baud);
  static const auto& fsys = FSystem::getInstance();

  if ( fsys->isTTY(stdout_no) )
  {
    static auto& opti_move = FOptiMove::getInstance();
    opti_move.setBaudRate(int(baud));
  }
}

//----------------------------------------------------------------------
void FTerm::finish() const
{
  // Set default signal handler
  resetSignalHandler();

  static const auto& data = FTermData::getInstance();
  static auto& xterm = FTermXTerminal::getInstance();

  if ( data.isTermType(FTermType::xterm)
    && ! data.isTermType(FTermType::rxvt) )
    xterm.resetTitle();

  // Restore the saved termios settings
  FTermios::restoreTTYsettings();

  // Reset all terminal attributes
  clearTerminalAttributes();

  // Reset xterm color settings to default values
  xterm.resetDefaults();

  // Set xterm full block cursor
  xterm.setCursorStyle (XTermCursorStyle::SteadyBlock);

  // Switch to normal escape key mode
  disableApplicationEscKey();

  finishOSspecifics();

  if ( data.isTermType(FTermType::kde_konsole) )
    setKDECursor(KdeKonsoleCursorShape::Block);

  resetBeep();

  // Disable the terminal mouse support
  if ( getStartOptions().bits.mouse_support )
    disableMouse();

  // Deactivate terminal focus event + meta key sends escape
  if ( data.isTermType(FTermType::xterm) )
  {
    if ( getStartOptions().bits.terminal_focus_events )
      xterm.setFocusSupport(false);

    xterm.metaSendsESC(false);
  }

  // Switch to the normal screen
  useNormalScreenBuffer();

  // leave 'keyboard_transmit' mode
  disableKeypad();

  finish_encoding();

  if ( data.isNewFont() || data.isVGAFont() )
    resetFont();
}

//----------------------------------------------------------------------
void FTerm::finishOSspecifics() const
{
#if defined(__linux__)
  FTermLinux::getInstance().finish();
#elif defined(__FreeBSD__) || defined(__DragonFly__) || defined(UNIT_TEST)
  FTermFreeBSD::getInstance().finish();
#elif defined(__NetBSD__) || defined(__OpenBSD__) || defined(UNIT_TEST)
  FTermOpenBSD::getInstance().finish();
#endif
}

//----------------------------------------------------------------------
void FTerm::finish_encoding() const
{
#if defined(__linux__)
  static const auto& data = FTermData::getInstance();

  if ( data.isTermType(FTermType::linux_con)
    && data.hasUTF8Console() )
    setUTF8(true);
#endif
}

//----------------------------------------------------------------------
void FTerm::printExitMessage()
{
  // Print exit message
  auto& exit_message = getExitMessage();

  if ( ! exit_message.empty() )
    std::cerr << "Exit: " << exit_message << std::endl;

  exit_message.clear();
}

//----------------------------------------------------------------------
void FTerm::terminalSizeChange()
{
  // Initialize a resize event to the root element
  static auto& fterm_data = FTermData::getInstance();
  fterm_data.setTermResized(true);
}

//----------------------------------------------------------------------
void FTerm::processTermination (int signum)
{
  if ( internal::var::init_term_object )
    internal::var::init_term_object->finish();

  std::fflush (stderr);
  std::fflush (stdout);
  FStringStream msg{};
  msg << "Program stopped: signal " << signum
      << " (" << strsignal(signum) << ")";
  setExitMessage(msg.str());
  printExitMessage();
  std::terminate();
}

//----------------------------------------------------------------------
void FTerm::setSignalHandler()
{
  signal(SIGTERM,  FTerm::signal_handler);  // Termination signal
  signal(SIGQUIT,  FTerm::signal_handler);  // Quit from keyboard (Ctrl-\)
  signal(SIGINT,   FTerm::signal_handler);  // Keyboard interrupt (Ctrl-C)
  signal(SIGABRT,  FTerm::signal_handler);  // Abort signal from abort(3)
  signal(SIGILL,   FTerm::signal_handler);  // Illegal Instruction
  signal(SIGSEGV,  FTerm::signal_handler);  // Invalid memory reference
  signal(SIGWINCH, FTerm::signal_handler);  // Window resize signal
}

//----------------------------------------------------------------------
void FTerm::resetSignalHandler()
{
  signal(SIGWINCH, SIG_DFL);  // Window resize signal
  signal(SIGSEGV,  SIG_DFL);  // Invalid memory reference
  signal(SIGILL,   SIG_DFL);  // Illegal Instruction
  signal(SIGABRT,  SIG_DFL);  // Abort signal from abort(3)
  signal(SIGINT,   SIG_DFL);  // Keyboard interrupt (Ctrl-C)
  signal(SIGQUIT,  SIG_DFL);  // Quit from keyboard (Ctrl-\)
  signal(SIGTERM,  SIG_DFL);  // Termination signal
}

//----------------------------------------------------------------------
void FTerm::signal_handler (int sig_num)
{
  switch ( sig_num )
  {
    case SIGWINCH:
      terminalSizeChange();
      break;

    case SIGTERM:
    case SIGQUIT:
    case SIGINT:
    case SIGABRT:
    case SIGILL:
    case SIGSEGV:
      processTermination(sig_num);

    default:
      break;  // Unknown signal handler number
  }
}

}  // namespace finalcut

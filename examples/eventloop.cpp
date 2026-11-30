/***********************************************************************
* eventloop.cpp - Example of using the event loop                      *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2023-2026 Andreas Noe                                      *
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

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <iostream>
#include <thread>

#include <final/final.h>


struct Global
{
  static struct termios original_term_io_settings;  // global termios object
  static std::atomic<bool> wait;
};

// static class attribute
struct termios Global::original_term_io_settings{};
std::atomic<bool> Global::wait{true};

// Function prototype
void wait_5_seconds (const finalcut::BackendMonitor*);

//----------------------------------------------------------------------
static void onExit()
{
  // Restore terminal control
  tcsetattr (STDIN_FILENO, TCSAFLUSH, &Global::original_term_io_settings);
  std::cout << "Bye!" << std::endl;
}

//----------------------------------------------------------------------
void wait_5_seconds (const finalcut::BackendMonitor* mon)
{
  int wait = 50;  // Wait 50 times for 100 ms

  while ( wait && Global::wait )
  {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    wait--;
  }

  mon->setEvent();  // Generates the event
}


//----------------------------------------------------------------------
//                               main part
//----------------------------------------------------------------------

auto main() -> int
{
  finalcut::EventLoop loop{};
  finalcut::TimerMonitor timer1{&loop};
  finalcut::TimerMonitor timer2{&loop};
  finalcut::SignalMonitor sig_int_monitor{&loop};
  finalcut::SignalMonitor sig_abrt_monitor{&loop};
  finalcut::IoMonitor stdin_monitor{&loop};
  finalcut::BackendMonitor backend_monitor{&loop};
  finalcut::FTermios::init();
  auto stdin_no = finalcut::FTermios::getStdIn();
  std::thread backend_thread(wait_5_seconds, &backend_monitor);

  // Save terminal setting and set terminal to raw mode
  // (no echo, no line buffering).
  tcgetattr (stdin_no, &Global::original_term_io_settings);
  atexit (onExit);
  struct termios new_term_io_settings{Global::original_term_io_settings};
  new_term_io_settings.c_lflag &= uInt(~(ECHO | ICANON));
  tcsetattr (stdin_no, TCSAFLUSH, &new_term_io_settings);

  // Set file descriptor of stdin to non-blocking mode
  int stdin_flags{fcntl(stdin_no, F_GETFL, 0)};
  static_cast<void>(fcntl(stdin_no, F_SETFL, stdin_flags | O_NONBLOCK));

  // Configure monitors
  timer1.init ( [] (const finalcut::Monitor*, short)
                {
                   std::cout << "Tick" << std::endl;
                }
              , nullptr );

  timer2.init ( [] (const finalcut::Monitor*, short)
                {
                  std::cout << "Tock" << std::endl;
                }
              , nullptr );

  timer1.setInterval ( std::chrono::nanoseconds{ 500'000'000 }
                     , std::chrono::nanoseconds{ 1'000'000'000 } );

  timer2.setInterval ( std::chrono::nanoseconds{ 1'000'000'000 }
                     , std::chrono::nanoseconds{ 1'000'000'000 } );

  sig_int_monitor.init ( SIGINT
                       , [&loop, &backend_thread] (const finalcut::Monitor*, short)
                         {
                           std::cout << "Signal SIGINT received."
                                     << std::endl;
                           loop.leave();
                           Global::wait = false;
                           backend_thread.join();  // Wait for end of thread
                         }
                       , nullptr );

  sig_abrt_monitor.init ( SIGABRT
                        , [&loop, &backend_thread] (const finalcut::Monitor*, short)
                          {
                            std::cout << "Signal SIGABRT received."
                                      << std::endl;
                            loop.leave();
                            Global::wait = false;
                            backend_thread.join();  // Wait for end of thread
                          }
                        , nullptr );

  stdin_monitor.init ( stdin_no
                     , POLLIN
                     , [] (const finalcut::Monitor* monitor, short)
                       {
                         static constexpr char printable_ascii[] =
                             R"( !"#$%&'()*+,-./0123456789:;<=>?@)"
                             R"(ABCDEFGHIJKLMNOPQRSTUVWXYZ[\]^_`)"
                             R"(abcdefghijklmnopqrstuvwxyz{|}~)";

                         char Char{'\0'};
                         const auto bytes = ::read(monitor->getFileDescriptor(), &Char, 1);

                         if ( bytes > 0 && Char >= ' ' && Char <= '~' )
                         {
                           const auto index = static_cast<std::size_t>(Char - ' ');
                           std::cout << "typed in: '"
                                     << printable_ascii[index]
                                     << "'" << std::endl;
                         }
                       }
                     , nullptr );

  backend_monitor.init ( [] (const finalcut::Monitor*, short)
                         {
                           std::cout << "A backend event has occurred."
                                     << std::endl;
                         }
                       , nullptr );

  // Start monitors
  timer1.resume();
  timer2.resume();
  sig_int_monitor.resume();
  sig_abrt_monitor.resume();
  stdin_monitor.resume();
  backend_monitor.resume();

  // Monitoring
  return loop.run();
}

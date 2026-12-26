#----------------------------------------------------------------------
# Makefile.am  -  FINAL CUT library
#----------------------------------------------------------------------

LIBS = @FINAL_LIBS@

AM_CPPFLAGS = -I$(top_srcdir)/final -Wall -Werror -DCOMPILE_FINAL_CUT -std=c++14
AUTOMAKE_OPTIONS = subdir-objects

SUBDIRS = . font

EXTRA_DIST = \
	Makefile.clang \
	Makefile.gcc \
	eventloop/eventloop-class-diagram.txt \
	font/40-finalcut-newfont.conf \
	font/newfont.txt

DISTCLEANFILES = fconfig.h

lib_LTLIBRARIES = libfinal.la

libfinal_la_SOURCES = \
	core/fapplication.cpp \
	core/fevent.cpp \
	core/fmenu_interface.cpp \
	core/fobject.cpp \
	core/fstartoptions.cpp \
	core/ftimer.cpp \
	core/fwidget.cpp \
	core/fwidget_colors.cpp \
	core/fwidget_draw.cpp \
	core/fwidget_draw_border.cpp \
	core/fwidget_draw_shadow.cpp \
	core/fwidget_events.cpp \
	core/fwidget_focus.cpp \
	core/fwidget_functions.cpp \
	core/fwidget_layout.cpp \
	core/fwidgetcolors.cpp \
	dialog/fdatecalendardialog.cpp \
	dialog/fdatedialogbase.cpp \
	dialog/fdatewheeldialog.cpp \
	dialog/fdialog.cpp \
	dialog/fdialog_draw.cpp \
	dialog/fdialog_input.cpp \
	dialog/fdialog_menu.cpp \
	dialog/ffiledialog.cpp \
	dialog/fmessagebox.cpp \
	eventloop/backend_monitor.cpp \
	eventloop/eventloop.cpp \
	eventloop/eventloop_functions.cpp \
	eventloop/io_monitor.cpp \
	eventloop/kqueue_timer.cpp \
	eventloop/monitor.cpp \
	eventloop/pipedata.cpp \
	eventloop/posix_timer.cpp \
	eventloop/signal_monitor.cpp \
	eventloop/timer_monitor.cpp \
	input/fkey_map.cpp \
	input/fkeyboard.cpp \
	input/fmouse.cpp \
	menu/fcheckmenuitem.cpp \
	menu/fdialoglistmenu.cpp \
	menu/fmenu.cpp \
	menu/fmenubar.cpp \
	menu/fmenuitem.cpp \
	menu/fmenulist.cpp \
	menu/fradiomenuitem.cpp \
	output/fcolorpalette.cpp \
	output/foutput.cpp \
	output/tty/fcharmap.cpp \
	output/tty/foptiattr.cpp \
	output/tty/foptimove.cpp \
	output/tty/fterm.cpp \
	output/tty/fterm_functions.cpp \
	output/tty/ftermcap.cpp \
	output/tty/ftermcapquirks.cpp \
	output/tty/ftermdebugdata.cpp \
	output/tty/ftermdetection.cpp \
	output/tty/ftermfreebsd.cpp \
	output/tty/ftermios.cpp \
	output/tty/ftermlinux.cpp \
	output/tty/ftermopenbsd.cpp \
	output/tty/ftermoutput.cpp \
	output/tty/ftermxterminal.cpp \
	output/tty/sgr_optimizer.cpp \
	util/char_ringbuffer.cpp \
	util/fcallback.cpp \
	util/fdata.cpp \
	util/flog.cpp \
	util/flogger.cpp \
	util/fpoint.cpp \
	util/frect.cpp \
	util/fsize.cpp \
	util/fstring.cpp \
	util/fstringstream.cpp \
	util/fsystem.cpp \
	util/fsystemimpl.cpp \
	vterm/fvterm.cpp \
	vterm/fvterm_region.cpp \
	vterm/fvtermattribute.cpp \
	vterm/fvtermbuffer.cpp \
	vterm/fvtermcompositor.cpp \
	vterm/fvtermpainter.cpp \
	widget/fbusyindicator.cpp \
	widget/fbutton.cpp \
	widget/fbuttongroup.cpp \
	widget/fcheckbox.cpp \
	widget/fcombobox.cpp \
	widget/flabel.cpp \
	widget/flineedit.cpp \
	widget/flineedit_draw.cpp \
	widget/flineedit_input.cpp \
	widget/flistbox.cpp \
	widget/flistbox_draw.cpp \
	widget/flistbox_input.cpp \
	widget/flistbox_scroll.cpp \
	widget/flistview.cpp \
	widget/flistview_draw.cpp \
	widget/flistview_item.cpp \
	widget/flistview_scroll.cpp \
	widget/fmenubutton.cpp \
	widget/fprogressbar.cpp \
	widget/fradiobutton.cpp \
	widget/fscrollbar.cpp \
	widget/fscrollview.cpp \
	widget/fspinbox.cpp \
	widget/fstatusbar.cpp \
	widget/fswitch.cpp \
	widget/ftextview.cpp \
	widget/ftogglebutton.cpp \
	widget/ftooltip.cpp \
	widget/fwindow.cpp \
	widget/fwindow_manager.cpp

libfinal_la_LDFLAGS = -no-undefined -version-info @SO_VERSION@

finalcutincludedir = $(includedir)/final
finalcutcoreincludedir = $(includedir)/final/core
finalcutdialogincludedir = $(includedir)/final/dialog
finalcuteventloopincludedir = $(includedir)/final/eventloop
finalcutinputincludedir = $(includedir)/final/input
finalcutmenuincludedir = $(includedir)/final/menu
finalcutoutputincludedir = $(includedir)/final/output
finalcutoutputttyincludedir = $(includedir)/final/output/tty
finalcututilincludedir = $(includedir)/final/util
finalcutvtermincludedir = $(includedir)/final/vterm
finalcutwidgetincludedir = $(includedir)/final/widget

finalcutcoreinclude_HEADERS = \
	core/fapplication.h \
	core/fc.h \
	core/fevent.h \
	core/fmenu_interface.h \
	core/fobject.h \
	core/fstartoptions.h \
	core/ftimer.h \
	core/ftypes.h \
	core/fwidget.h \
	core/fwidget_draw_border.h \
	core/fwidget_draw_shadow.h \
	core/fwidget_flags.h \
	core/fwidget_functions.h \
	core/fwidget_types.h \
	core/fwidgetcolors.h

finalcutdialoginclude_HEADERS = \
	dialog/fdatecalendardialog.h \
	dialog/fdatedialogbase.h \
	dialog/fdatewheeldialog.h \
	dialog/fdialog.h \
	dialog/ffiledialog.h \
	dialog/fmessagebox.h

finalcuteventloopinclude_HEADERS = \
	eventloop/backend_monitor.h \
	eventloop/eventloop.h \
	eventloop/eventloop_functions.h \
	eventloop/io_monitor.h \
	eventloop/monitor.h \
	eventloop/pipedata.h \
	eventloop/signal_monitor.h \
	eventloop/timer_monitor.h

finalcutinputinclude_HEADERS = \
	input/fkeyboard.h \
	input/fkey_hashmap.h \
	input/fkey_map.h \
	input/fmouse.h

finalcutmenuinclude_HEADERS = \
	menu/fcheckmenuitem.h \
	menu/fdialoglistmenu.h \
	menu/fmenubar.h \
	menu/fmenu.h \
	menu/fmenuitem.h \
	menu/fmenulist.h \
	menu/fradiomenuitem.h

finalcutoutputinclude_HEADERS = \
	output/fcolorpalette.h \
	output/foutput.h

finalcutoutputttyinclude_HEADERS = \
	output/tty/fcharmap.h \
	output/tty/foptiattr.h \
	output/tty/foptimove.h \
	output/tty/ftermcap.h \
	output/tty/ftermcapquirks.h \
	output/tty/ftermdata.h \
	output/tty/ftermdebugdata.h \
	output/tty/ftermdetection.h \
	output/tty/ftermfreebsd.h \
	output/tty/fterm_functions.h \
	output/tty/fterm.h \
	output/tty/ftermios.h \
	output/tty/ftermlinux.h \
	output/tty/ftermopenbsd.h \
	output/tty/ftermoutput.h \
	output/tty/ftermxterminal.h \
	output/tty/sgr_optimizer.h

finalcututilinclude_HEADERS = \
	util/emptyfstring.h \
	util/char_ringbuffer.h \
	util/fcallback.h \
	util/fdata.h \
	util/flogger.h \
	util/flog.h \
	util/fpoint.h \
	util/frect.h \
	util/fsize.h \
	util/fstring.h \
	util/fstringstream.h \
	util/fsystem.h \
	util/fsystemimpl.h

finalcutvterminclude_HEADERS = \
	vterm/fcolorpair.h \
	vterm/fstyle.h \
	vterm/fvterm.h \
	vterm/fvtermattribute.h \
	vterm/fvtermbuffer.h \
	vterm/fvtermcompositor.h \
	vterm/fvtermpainter.h

finalcutwidgetinclude_HEADERS = \
	widget/fbusyindicator.h \
	widget/fbuttongroup.h \
	widget/fbutton.h \
	widget/fcheckbox.h \
	widget/fcombobox.h \
	widget/flabel.h \
	widget/flineedit.h \
	widget/flistbox.h \
	widget/flistboxitem.h \
	widget/flistview.h \
	widget/fmenubutton.h \
	widget/fprogressbar.h \
	widget/fradiobutton.h \
	widget/fscrollbar.h \
	widget/fscrollview.h \
	widget/fspinbox.h \
	widget/fstatusbar.h \
	widget/fswitch.h \
	widget/ftextview.h \
	widget/ftogglebutton.h \
	widget/ftooltip.h \
	widget/fwindow.h

finalcutinclude_HEADERS = \
	fconfig.h \
	final.h

clean-local:
	-find . \( -name "*.gcda" -o -name "*.gcno" -o -name "*.gcov" \) -delete
	-rm -rf .deps core/.deps dialog/.deps input/.deps menu/.deps output/.deps output/tty/.deps util/.deps vterm/.deps widget/.deps

uninstall-hook:
	if test -d ${finalcutcoreincludedir}; then rmdir ${finalcutcoreincludedir}; fi
	if test -d ${finalcutdialogincludedir}; then rmdir ${finalcutdialogincludedir}; fi
	if test -d ${finalcuteventloopincludedir}; then rmdir ${finalcuteventloopincludedir}; fi
	if test -d ${finalcutinputincludedir}; then rmdir ${finalcutinputincludedir}; fi
	if test -d ${finalcutmenuincludedir}; then rmdir ${finalcutmenuincludedir}; fi
	if test -d ${finalcutoutputttyincludedir}; then rmdir ${finalcutoutputttyincludedir}; fi
	if test -d ${finalcutoutputincludedir}; then rmdir ${finalcutoutputincludedir}; fi
	if test -d ${finalcututilincludedir}; then rmdir ${finalcututilincludedir}; fi
	if test -d ${finalcutvtermincludedir}; then rmdir ${finalcutvtermincludedir}; fi
	if test -d ${finalcutwidgetincludedir}; then rmdir ${finalcutwidgetincludedir}; fi
	if test -d ${finalcutincludedir}; then rmdir ${finalcutincludedir}; fi

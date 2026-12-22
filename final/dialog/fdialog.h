/***********************************************************************
* fdialog.h - Widget FDialog                                           *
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
 *       ▕▔▔▔▔▔▔▔▔▔▏
 *       ▕ FWindow ▏
 *       ▕▁▁▁▁▁▁▁▁▁▏
 *            ▲
 *            │
 *       ▕▔▔▔▔▔▔▔▔▔▏
 *       ▕ FDialog ▏
 *       ▕▁▁▁▁▁▁▁▁▁▏
 */

#ifndef FDIALOG_H
#define FDIALOG_H
#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#include <unordered_map>

#include "final/menu/fmenu.h"
#include "final/widget/fwindow.h"

namespace finalcut
{

// class forward declaration
class FToolTip;

//----------------------------------------------------------------------
// class FDialog
//----------------------------------------------------------------------

class FDialog : public FWindow
{
  public:
    // Using-declaration
    using FWindow::setResizable;
    using FWindow::setMinimizable;

    // Enumeration
    enum class ResultCode : uInt8
    {
      Reject = 0,
      Accept = 1
    };

    // Constructors
    explicit FDialog (FWidget* = nullptr);
    explicit FDialog (FString&&, FWidget* = nullptr);

    // Disable copy constructor
    FDialog (const FDialog&) = delete;

    // Disable move constructor
    FDialog (FDialog&&) noexcept = delete;

    // Destructor
    ~FDialog() override;

    // Disable copy assignment operator (=)
    auto operator = (const FDialog&) -> FDialog& = delete;

    // Disable move assignment operator (=)
    auto operator = (FDialog&&) noexcept -> FDialog& = delete;

    // Accessors
    auto getClassName() const -> FString override;
    virtual auto getText() const -> FString;

    // Mutators
    void setDialogWidget (bool = true);
    void unsetDialogWidget();
    void setModal (bool = true);
    void unsetModal();
    void setResizable (bool = true) override;
    void setMinimizable (bool = true) override;
    void setTitleBarButtonVisibility (bool = true);
    void unsetTitleBarButtonVisibility();
    void setCloseButtonVisible (bool = true);
    void unsetCloseButtonVisible();
    void setBorder (bool = true);
    void unsetBorder();
    void resetColors() override;
    virtual void setText (const FString&);

    // Predicates
    auto isModal() const -> bool;
    auto hasBorder() const -> bool;

    // Methods
    void show() override;
    void hide() override;
    auto exec() -> ResultCode;
    void setPos (const FPoint&, bool = true) override;
    void move (const FPoint&) override;
    auto moveUp (int) -> bool;
    auto moveDown (int) -> bool;
    auto moveLeft (int) -> bool;
    auto moveRight (int) -> bool;
    void setWidth (std::size_t, bool = true) override;
    void setHeight (std::size_t, bool = true) override;
    void setSize (const FSize&, bool = true) override;
    auto reduceHeight (int) -> bool;
    auto expandHeight (int) -> bool;
    auto reduceWidth (int) -> bool;
    auto expandWidth (int) -> bool;
    auto zoomWindow() -> bool override;
    auto minimizeWindow() -> bool override;
    void flushChanges() override;
    void activateDialog();

    // Event handlers
    void onKeyPress (FKeyEvent*) override;
    void onMouseDown (FMouseEvent*) override;
    void onMouseUp (FMouseEvent*) override;
    void onMouseMove (FMouseEvent*) override;
    void onMouseDoubleClick (FMouseEvent*) override;
    void onAccel (FAccelEvent*) override;
    void onWindowActive (FEvent*) override;
    void onWindowInactive (FEvent*) override;
    void onWindowRaised (FEvent*) override;
    void onWindowLowered (FEvent*) override;

  protected:
    // Methods
    void adjustSize() override;
    void done (ResultCode);
    void draw() override;
    void drawDialogShadow();

    // Event handlers
    void onClose (FCloseEvent*) override;

  private:
    struct MouseStates
    {
      int         mouse_x;
      int         mouse_y;
      FPoint      term_pos;
      std::size_t menu_btn;
      std::size_t minimize_btn;
      std::size_t zoom_btn;
      std::size_t close_btn;
      bool        mouse_over_menu;
    };

    struct TitleBarFlags
    {
      bool buttons{true};
      bool show_close_button{true};
      bool zoom_button_pressed{false};
      bool zoom_button_active{false};
      bool minimize_button_pressed{false};
      bool minimize_button_active{false};
      bool close_button_pressed{false};
      bool close_button_active{false};
    };

    struct ErrorFlags
    {
      bool setPos_error{false};
      bool setSize_error{false};
    };

    struct PositionData
    {
      FPoint title_bar_click_pos{};
      FPoint resize_click_pos{};
      FPoint new_pos{};
    };

    struct scaleGeometry
    {
      int x;
      int y;
      int dw;
      int dh;
      std::size_t old_width;
      std::size_t old_height;
      std::size_t new_width;
      std::size_t new_height;
    };

    struct SizeData
    {
      FSize new_size{};
      FRect save_geometry{};  // required by keyboard move/size
    };

    struct DialogMenu
    {
      FMenu*     menu{nullptr};
      FMenuItem* menuitem{nullptr};
      FMenuItem* move_size_item{nullptr};
      FMenuItem* zoom_item{nullptr};
      FMenuItem* minimize_item{nullptr};
      FMenuItem* close_item{nullptr};
    };

    // Using-declaration
    using KeyMap = std::unordered_map<FKey, std::function<void()>, EnumHash<FKey>>;

    // Constant
    static constexpr bool PRINT_WIN_NUMBER = false;  // Only for debug

    // Methods
    void init();
    void initDialogMenu();
    void initMoveSizeMenuItem (FMenu*);
    void initZoomMenuItem (FMenu*);
    void initMinimizeMenuItem (FMenu*);
    void initCloseMenuItem (FMenu*);
    auto initMouseStates (const FMouseEvent&, bool) const -> MouseStates;
    void mapKeyFunctions();
    void recoverBackgroundAfterMove (const FPoint&, const FRect&);
    void drawBorder() override;
    void drawTitleBar();
    void drawBarButton();
    void drawZoomButton();
    void drawMinimizeButton();
    void drawCloseButton();
    void printRestoreSizeButton();
    void printZoomedButton();
    void printMinimizeButton();
    void printCloseButton();
    void drawTextBar();
    void setTextBarColors() const;
    void printSpace (std::size_t);
    void printTitleBarText (std::size_t&, std::size_t);
    void clearStatusBar() const;
    void redrawStatusBarMessage() const;
    void clearClickedWidget() const;
    void setMenuAsClickedWidget() const;
    void setMenuAsOpen() const;
    void restoreNonCoveredTerminalRegions (const scaleGeometry&) const;
    void setCursorToFocusWidget();
    void leaveMenu();
    void openMenu();
    void selectFirstMenuItem();
    void setMoveSizeItem();
    void setZoomItem();
    void setMinimizeItem();

    auto getMenuButtonWidth() const -> std::size_t;
    auto getZoomButtonWidth() const -> std::size_t;
    auto getMinimizeButtonWidth() const -> std::size_t;
    auto getCloseButtonWidth() const -> std::size_t;

    void activateMinimizeButton (const MouseStates&);
    void deactivateMinimizeButton();
    void leaveMinimizeButton (const MouseStates&);
    void pressMinimizeButton (const MouseStates&);

    void activateZoomButton (const MouseStates&);
    void deactivateZoomButton();
    void leaveZoomButton (const MouseStates&);
    void pressZoomButton (const MouseStates&);

    void activateCloseButton (const MouseStates&);
    void deactivateCloseButton();
    void leaveCloseButton (const MouseStates&);
    void pressCloseButton (const MouseStates&);

    auto isMouseOverMenu (const FPoint&) const -> bool;
    auto isMouseOverMenuButton (const MouseStates&) const -> bool;
    auto isMouseOverMinimizeButton (const MouseStates&) const -> bool;
    auto isMouseOverZoomButton (const MouseStates&) const -> bool;
    auto isMouseOverCloseButton (const MouseStates&) const -> bool;
    auto isMouseOverTitleBar (const MouseStates&) const -> bool;

    void passEventToSubMenu ( const MouseStates&
                            , const FMouseEvent& );
    void handleLeftMouseDown (const MouseStates&);
    auto isClickOnTitleBar (const MouseStates&, int, int) const -> bool;
    void handleRightAndMiddleMouseDown (const MouseButton&, const MouseStates&);
    void moveSizeKey (FKeyEvent*);
    void raiseActivateDialog();
    void lowerActivateDialog();
    auto isOutsideTerminal (const FPoint&) const -> bool;
    auto isLeftOutside() const -> bool;
    auto isBottomOutside() const -> bool;
    auto isLowerRightResizeCorner (const MouseStates&) const -> bool;
    auto noVisibleDialog() const -> bool;
    void handleTitleBarDrag (const MouseStates&, FMouseEvent*);
    void handleTitleBarButtons (const MouseStates&);
    void resizeMouseDown (const MouseStates&);
    void resizeMouseUpMove (const MouseStates&, bool = false);
    auto calculateNewSize (const MouseStates&) const -> FSize;
    void cancelMouseResize();
    void prepareToMove();
    void handleTooltipDisplay();
    void acceptMoveSize();
    void cancelMoveSize();
    void enterModalLoop() const;
    void exitModalLoop() const;
    void notifyLastDialogClosed() const;
    static void addDialog (FWidget*);
    static void delDialog (const FWidget*);

    // Callback methods
    void cb_move();
    void cb_minimize();
    void cb_zoom();
    void cb_close();

    // Data members
    TitleBarFlags title_bar{};
    ErrorFlags    error_flags{false, false};
    PositionData  position_data{};
    SizeData      size_data{};
    DialogMenu    dialog_menu{};
    FToolTip*     tooltip{nullptr};
    KeyMap        key_map{};
    FString       tb_text{};  // title bar text
    ResultCode    result_code{ResultCode::Reject};

    // Friend function from FMenu
    friend void FMenu::hideSuperMenus() const;
};

// FDialog inline functions
//----------------------------------------------------------------------
inline auto FDialog::getClassName() const -> FString
{ return "FDialog"; }

//----------------------------------------------------------------------
inline auto FDialog::getText() const -> FString
{ return tb_text; }

//----------------------------------------------------------------------
inline void FDialog::unsetDialogWidget()
{ setDialogWidget(false); }

//----------------------------------------------------------------------
inline void FDialog::unsetModal()
{ setModal(false); }

//----------------------------------------------------------------------
inline void FDialog::setTitleBarButtonVisibility (bool state)
{ title_bar.buttons = state; }

//----------------------------------------------------------------------
inline void FDialog::unsetTitleBarButtonVisibility()
{ setTitleBarButtonVisibility(false); }

//----------------------------------------------------------------------
inline void FDialog::setCloseButtonVisible (bool state)
{ title_bar.show_close_button = state; }

//----------------------------------------------------------------------
inline void FDialog::unsetCloseButtonVisible()
{ setCloseButtonVisible(false); }

//----------------------------------------------------------------------
inline void FDialog::unsetBorder()
{ setBorder(false); }

//----------------------------------------------------------------------
inline void FDialog::setText (const FString& txt)
{ tb_text.setString(txt); }

//----------------------------------------------------------------------
inline auto FDialog::isModal() const -> bool
{ return getFlags().visibility.modal; }

//----------------------------------------------------------------------
inline auto FDialog::hasBorder() const -> bool
{ return ! getFlags().feature.no_border; }

}  // namespace finalcut

#endif  // FDIALOG_H

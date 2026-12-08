#ifndef FMENU_INTERFACE_H
#define FMENU_INTERFACE_H

#include "final/util/fpoint.h"

namespace finalcut
{

// class forward declaration
class FKeyEvent;
class FMouseEvent;
class FWidget;

struct FPopupMenuCloseResult
{
  bool click_in_menu_structure{false};
  bool is_dialog_menu{false};
};

class FMenuBarInterface
{
  public:
    virtual ~FMenuBarInterface();

    virtual auto hasSelectedItem() const -> bool = 0;
    virtual void resetMenu() = 0;
    virtual auto hotkeyMenu (FKeyEvent*&) -> bool = 0;
    virtual auto asWidget() -> FWidget* = 0;
    virtual auto asWidget() const -> const FWidget* = 0;
};

class FMenuInterface
{
  public:
    virtual ~FMenuInterface();

    virtual auto closePopupMenu (const FPoint&) -> FPopupMenuCloseResult = 0;
    virtual void attachToSuperMenu (FWidget*) = 0;
    virtual void selectItemAndFocus (bool) = 0;
    virtual void unselectMenuItem() = 0;
    virtual void passMouseMoveEvent (const FMouseEvent&) = 0;
    virtual auto asWidget() -> FWidget* = 0;
    virtual auto asWidget() const -> const FWidget* = 0;
};

}  // namespace finalcut

#endif  // FMENU_INTERFACE_H

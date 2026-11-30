/***********************************************************************
* ffiledialog.h - Widget FFileDialog (a file chooser dialog)           *
*                                                                      *
* This file is part of the FINAL CUT widget toolkit                    *
*                                                                      *
* Copyright 2014-2026 Markus Gans                                      *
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
 *            ▲
 *            │
 *     ▕▔▔▔▔▔▔▔▔▔▔▔▔▔▏
 *     ▕ FFileDialog ▏
 *     ▕▁▁▁▁▁▁▁▁▁▁▁▁▁▏
 */

#ifndef FFILEDIALOG_H
#define FFILEDIALOG_H

#if !defined (USE_FINAL_H) && !defined (COMPILE_FINAL_CUT)
  #error "Only <final/final.h> can be included directly."
#endif

#if !defined(_POSIX_C_SOURCE) || _POSIX_C_SOURCE < 200809L
  #undef _POSIX_C_SOURCE
  #define _POSIX_C_SOURCE 200809L  // for dirfd
#endif

#include <sys/param.h>
#include <sys/types.h>

#include <dirent.h>
#include <fnmatch.h>
#include <libgen.h>
#include <unistd.h>

#include <string>
#include <utility>
#include <vector>

#include "final/dialog/fdialog.h"
#include "final/dialog/fmessagebox.h"
#include "final/menu/fmenu.h"
#include "final/output/tty/fterm.h"
#include "final/widget/fbutton.h"
#include "final/widget/fcheckbox.h"
#include "final/widget/flineedit.h"
#include "final/widget/flistbox.h"
#include "final/widget/fmenubutton.h"
#include "final/widget/fstatusbar.h"

namespace finalcut
{

// class forward declaration
class FCheckMenuItem;
class FMenu;
class FMenuItem;
class FRadioMenuItem;

//----------------------------------------------------------------------
// class FFileDialog
//----------------------------------------------------------------------

class FFileDialog : public FDialog
{
  public:
    // Enumeration
    enum class DialogType : uInt8
    {
      Open = 0,
      Save = 1,
      Directory = 2
    };

    // The files in the list are ordered by type
    // (directories always come first)
    enum class FileSortBy : uInt8
    {
      Name = 0,  // Sort by name - case insensitive (A-Z)
      Date = 1,  // Sort by modification time - oldest file first
      Size = 2   // Sort by size - smallest file first
    };

    // Constructors
    explicit FFileDialog (FWidget* = nullptr);

    FFileDialog ( const FString&
                , FString&&
                , DialogType = DialogType::Open
                , FWidget* = nullptr );

    // Destructor
    ~FFileDialog() override;

    // Accessors
    auto getClassName() const -> FString override;
    auto getPath() const -> FString;
    auto getFilter() const -> FString;
    auto getSelectedFile() const -> FString;
    auto getShowHiddenFiles() const noexcept -> bool;
    auto getDialogType() const noexcept -> DialogType;
    auto getFileSortBy() const noexcept -> FileSortBy;
    auto getSortOrder() const noexcept -> SortOrder;

    // Mutators
    void setPath (const FString&);
    void setFilter (const FString&);
    void setShowHiddenFiles (bool = true);
    void setFilename (const FString&);
    void unsetShowHiddenFiles();
    void setFileSortBy (FileSortBy);
    void setSortOrder (SortOrder);

    // Event handler
    void onKeyPress (FKeyEvent*) override;

    // Methods
    static auto fileOpenChooser ( FWidget*
                                , const FString& = FString()
                                , const FString& = FString() ) -> FString;
    static auto fileSaveChooser ( FWidget*
                                , const FString& = FString()
                                , const FString& = FString() ) -> FString;
    static auto directoryChooser ( FWidget*
                                 , const FString& = FString() ) -> FString;

  protected:
    // Method
    void adjustSize() override;

  private:
    // Enumeration
    enum class CloseDir : uInt8 { success, error };

    enum class InputType : uInt8
    {
      Undefined,
      Filter,
      Directory,
      File
    };

    struct FDirEntry
    {
      // Constructor
      FDirEntry()
        : fifo{false}
        , character_device{false}
        , directory{false}
        , block_device{false}
        , regular_file{false}
        , symbolic_link{false}
        , socket{false}
      { }

      // Data members
      std::string  name{};    // File name
      off_t        size{0};   // File size
      std::time_t  mtime{0};  // Modification time

      // Type of file
      uChar fifo             : 1;
      uChar character_device : 1;
      uChar directory        : 1;
      uChar block_device     : 1;
      uChar regular_file     : 1;
      uChar symbolic_link    : 1;
      uChar socket           : 1;
      uChar                  : 1;  // padding bits
    };

    using DirEntries = std::vector<FDirEntry>;

    struct ReadSettings
    {
      // Constructor
      ReadSettings ( const std::string& dir
                   , DIR* directory_stream
                   , std::string flt
                   , bool dir_chooser )
        : filter{std::move(flt)}
        , hidden_filter{"." + filter}
        , dir_fd{dirfd(directory_stream)}
        , is_dir_chooser{dir_chooser}
        , is_root{isRootDirectory(dir)}
      { }

      // Predicate
      inline auto isRootDirectory (const std::string& dir) const noexcept -> bool
      {
        return dir.size() == 1
            && dir[0] == '/';
      }

      // Data members
      std::string filter{};
      std::string hidden_filter{};
      int  dir_fd{0};
      bool is_dir_chooser{false};
      bool is_root{false};
    };

    struct ViewMenu
    {
      FMenu*           menu{nullptr};
      FMenuItem*       menuitem{nullptr};
      FRadioMenuItem*  sort_by_name_item{nullptr};
      FRadioMenuItem*  sort_by_date_item{nullptr};
      FRadioMenuItem*  sort_by_size_item{nullptr};
      FMenuItem*       line1{nullptr};
      FRadioMenuItem*  sort_order_asc_item{nullptr};
      FRadioMenuItem*  sort_order_desc_item{nullptr};
      FMenuItem*       line2{nullptr};
      FCheckMenuItem*  show_hidden_item{nullptr};
    };

    // Methods
    void init();
    void widgetSettings (const FPoint&);
    void initCallbacks();
    auto addRadioItem ( FRadioMenuItem*&, const char*, const char*
                      , std::function<void()> ) -> bool;
    auto addCheckItem ( FCheckMenuItem*&, const char*, const char*
                      , std::function<void()> ) -> bool;
    auto addSeparator (FMenuItem*&) -> bool;
    void initViewMenu();
    auto patternMatch (const char*, const ReadSettings&) const -> bool;
    void clear();

    template <typename SortFunctionT>
    void applySort ( std::vector<FDirEntry>::iterator
                   , std::vector<FDirEntry>::iterator
                   , SortFunctionT ) const;
    void sortDir();
    auto readDir() -> int;
    void getEntry (const struct dirent*, const ReadSettings&);
    auto openDirectory() -> DIR*;
    auto closeDirectory (DIR*) -> CloseDir;
    auto shouldSkipEntry (const struct dirent*, const ReadSettings&) const -> bool;
    void readDirEntries (DIR*);
    auto getSelectedFilename() const -> std::string;
    auto interpretInputType() const -> InputType;
    auto isCurrentDirectory (const struct dirent*) const -> bool;
    auto isParentDirectory (const struct dirent*) const -> bool;
    auto isHiddenEntry (const struct dirent*) const -> bool;
    void dirEntriesToList();
    void selectDirectoryEntry (const std::string&);
    auto getAbsolutePath (const FString&) const -> FString;
    void handleParentDirectoryChange (const FString&, bool);
    void handleDefaultDirectorySelection();
    auto changeDir (const FString&) -> int;
    void updateFileBrowser();
    void printPath (const FString&);
    void setTitelbarText();
    void setCheckedFileSortBy();
    void setCheckedSortOrder();
    void setCheckedHidden();
    auto isFilterInput() const -> bool;
    auto isDirectoryInput() const -> bool;
    void activateNewFilter();
    void activateDefaultFilter();
    void findItem (const FString&);
    void changeIntoSubDir();
    void leaveViewMenu();
    auto confirmOverwrite (const std::string&) -> FMessageBox::ButtonType;
    void processSaveSelection();

    // Callback methods
    void cb_processActivate();
    void cb_processRowChanged();
    void cb_processClicked();
    void cb_processCancel();
    void cb_processOpen();
    void cb_processShowHidden();

    // Data members
    DirEntries   dir_entries{};
    FString      directory{};
    FString      filter_pattern{};
    FLineEdit    file_name{this};
    FListBox     file_browser{this};
    FMenuButton  view_btn{this};
    FButton      cancel_btn{this};
    FButton      open_btn{this};
    ViewMenu     view_menu{};
    DialogType   dlg_type{DialogType::Open};
    SortOrder    sort_order{SortOrder::Ascending};
    FileSortBy   file_sort_by{FileSortBy::Name};
    bool         show_hidden{false};

    // Friend functions
    friend auto sortByName ( const FFileDialog::FDirEntry&
                           , const FFileDialog::FDirEntry& ) -> bool;
    friend auto sortBySize ( const FFileDialog::FDirEntry&
                           , const FFileDialog::FDirEntry& ) -> bool;
    friend auto sortByModifiedTime ( const FFileDialog::FDirEntry&
                                   , const FFileDialog::FDirEntry& ) -> bool;
    friend auto sortDirFirst (const FFileDialog::FDirEntry&) -> bool;
    friend auto isRegularFile (const std::string&) noexcept -> bool;
    friend void setAndSelectFilename (FFileDialog&, const FString&);
    friend auto Chooser ( FWidget*
                        , const FString&
                        , const FString&
                        , FFileDialog::DialogType ) -> FString;
};

// FMessageBox inline functions
//----------------------------------------------------------------------
inline auto FFileDialog::getClassName() const -> FString
{ return "FFileDialog"; }

//----------------------------------------------------------------------
inline auto FFileDialog::getPath() const -> FString
{ return directory; }

//----------------------------------------------------------------------
inline auto FFileDialog::getFilter() const -> FString
{ return filter_pattern; }

//----------------------------------------------------------------------
inline auto FFileDialog::getShowHiddenFiles() const noexcept -> bool
{ return show_hidden; }

//----------------------------------------------------------------------
inline auto FFileDialog::getDialogType() const noexcept -> DialogType
{ return dlg_type; }

//----------------------------------------------------------------------
inline auto FFileDialog::getFileSortBy() const noexcept -> FileSortBy
{ return file_sort_by; }

//----------------------------------------------------------------------
inline auto FFileDialog::getSortOrder() const noexcept -> SortOrder
{ return sort_order; }

//----------------------------------------------------------------------
inline void FFileDialog::unsetShowHiddenFiles()
{ setShowHiddenFiles(false); }

}  // namespace finalcut

#endif  // FFILEDIALOG_H

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set/panel.hpp>
#include <gui/format_tools.hpp>

DECLARE_POINTER_TYPE(SymbolValue);
class wxSplitterWindow;
class wxScrolledWindow;
class wxGridBagSizer;
class FilteredImageCardList;
class DataEditor;
class TextCtrl;
class CardViewer;
class wxSizer;
class wxButton;
class HoverButton;
class CardBackPanel;
class CardLookEditor;
class FindInfo;
class FilterCtrl;

// ----------------------------------------------------------------------------- : CardsPanel

/// A card list and card editor panel
class CardsPanel : public SetWindowPanel {
public:
  CardsPanel(Window* parent, int id);
  ~CardsPanel();
  
  void onChangeSet() override;
  void onPackageListChange() override;

  // --------------------------------------------------- : UI
  
  void initUI   (wxToolBar* tb, wxMenuBar* mb) override;
  void destroyUI(wxToolBar* tb, wxMenuBar* mb) override;
  void onUpdateUI(wxUpdateUIEvent&) override;
  void onCommand(int id) override;
  
  // --------------------------------------------------- : Actions
  
  bool wantsToHandle(const Action&, bool undone) const override;
  
  // --------------------------------------------------- : Clipboard
  bool canCut() const override;
  bool canCopy() const override;
  bool canPaste() const override;
  void doCut() override;
  void doCopy() override;
  void doPaste() override;

  // --------------------------------------------------- : Text selection

  bool canSelectAll() const override;
  void doSelectAll() override;

  // --------------------------------------------------- : Resetting

  bool canDefaultReset() const override;
  void doDefaultReset() override;

  // --------------------------------------------------- : Searching (find/replace)

  bool canFind()    const override { return true; }
  bool canReplace() const override { return true; }
  bool doFind      (wxFindReplaceData&) override;
  bool doReplace   (wxFindReplaceData&) override;
  bool doReplaceAll(wxFindReplaceData&) override;
private:
  /// Do a search or replace action for the given FindInfo in all cards
  bool search(FindInfo& find, bool from_start);
  class SearchFindInfo;
  class ReplaceFindInfo;
  friend class CardsPanel::SearchFindInfo;
  friend class CardsPanel::ReplaceFindInfo;
public:

  // --------------------------------------------------- : Selection
  CardP selectedCard() const override;
  void selectCard(const CardP& card) override;
  void selectFirstCard() override;
  void setCard(const CardP& card, bool event = false);
  void refreshCard(const CardP& card);

  void getCardLists(vector<CardListBase*>& out) override;

  void setFocusedEditor(DataEditor* editor);

  bool isUpdating() const override { return updating_card; }
  wxSize minimumSize() const override;
  /// Card backs can be changed by a window that is going to open, or were changed by it
  void saveCardBack();
  void reloadCardBack();

private:
  // --------------------------------------------------- : Controls
  wxSizer*               s_left, *card_and_link;
  wxSplitterWindow*      splitter;
  DataEditor*            editor, *link_editor, *focused_editor;
  CardLookEditor*        look_editor;      ///< The colors and other choices of the selected card
  wxButton*              look_style;       ///< Go to the frames of the card
  wxButton*              look_symbol;      ///< Choose the icon of the set
  HoverButton*           flip_button;      ///< Show the other side of the card, this is next to it
  HoverButton*           rotate_button;    ///< Turn the card
  CardBackPanel* card_back;        ///< The other side of the card, shown instead of the editors and look_editor
  wxSizer*               look_sizer;       ///< look_editor and the buttons below it
  FilteredImageCardList* card_list;
  wxPanel*               nodes_panel;
  TextCtrl*              notes;
  wxScrolledWindow*      editor_scroller;  ///< Contains the main editor, scrolls when the editor is taller than the panel
  wxSizer*               editor_sizer;     ///< sizer inside editor_scroller, holds only `editor`
  wxScrolledWindow*      link_scroller;    ///< The linked cards area
  wxGridBagSizer*        link_boxes_sizer; ///< 2-column grid inside link_scroller
  vector<wxSizer*>       link_boxes;       ///< one box (wxStaticBoxSizer) per link slot
  vector<CardViewer*>    link_viewers;     ///< one card thumbnail per link slot
  vector<wxStaticText*>  link_relations;   ///< one relation label per link slot
  vector<wxButton*>      link_unlinks;     ///< one unlink button per link slot
  wxButton*              link_select;      ///< "select this card" button, only used for slot 0
  HoverButton*           collapse_notes;
  FilterCtrl*            filter;
  String                 filter_value;     ///< value of filter, need separate variable because the control is destroyed
  wxStaticText*          counts = nullptr;
  bool                   notes_below_editor;
  mutable int front_look_height = 0; ///< See lookHeight
  bool                   updating_card = false;

  /// Update card counts
  void updateCardCounts();
  int selected_cards_count = 0;
  int filtered_cards_count = 0;
  int filtered_back_cards_count = 0;
  int total_cards_count = 0;
  /// Move the notes panel below the editor or below the card list
  void updateNotesPosition();
  /// Is only the label of the notes visible?
  bool notesCollapsed() const;
  /// Number of link boxes shown per row in link_boxes_sizer
  static const int LINK_BOX_COLUMNS = 2;
  /// Cap link_scroller's visible size so it uses a scroll bar if it gets bigger
  void updateLinkScrollerCap();
  /// Make the cards as large as fits in this panel
  void updateCardZoom();
  /// Size editor_scroller to fit the editor, but no taller than this panel; adds room for a scroll bar when needed
  void updateEditorScrollerSize();
  /// Show the other face of the selected card, or the back of all cards if it has only one
  void flipCard();
  /// Height of the controls below the card. While the back is shown this is still that of the front, to give both the same size
  int lookHeight() const;
  /// Turn the selected card. If it has text in another direction, then until that can be read, and otherwise by a quarter
  void rotateCard();
  /// Show the back of the cards, or go back to the front
  void showCardBack(bool show);
  /// Let the user type the name of the selected card
  void editName();
  /// Unlink the card shown in link slot `index` from the currently selected card
  void onUnlink(int index);
  // before Layout, call updateNotesPosition.
  // NOTE: docs say this function returns void, but the code says bool
  bool Layout() override;
  
  // --------------------------------------------------- : Menus & tools
  wxMenu* menuCard, *menuFormat;
  FormatTools format_tools;
  wxToolBar* toolbar = nullptr;  ///< Only while this panel is shown
  size_t first_tool = 0;     ///< Position of the first tool of this panel
  bool has_tokens = false; ///< Can tokens be added to this set?

  /// Make the menu and tools again, because what they contain has changed
  void rebuildUI();
  wxMenu* makeCardMenu() const;
  /// The menu for the button that adds a card
  wxMenu* makeAddMenu() const;
  static wxMenu* makeRotateMenu();
  void addAddItems(wxMenu* menu) const;
  void addScriptItems(wxMenu* menu) const;

  /// The editor that the user is typing in, or null
  DataEditor* activeEditor() const;
  void onIdle(wxIdleEvent&);
};


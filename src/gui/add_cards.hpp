//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/scryfall.hpp>
#include <functional>

DECLARE_POINTER_TYPE(Set);
DECLARE_POINTER_TYPE(Card);
DECLARE_POINTER_TYPE(Action);
class DownloadDirectory;

// ----------------------------------------------------------------------------- : New cards

/// Link the front and back of cards that are not in the set yet
void link_faces(const Set& set, CardP front, CardP back);

/// Is there a card frame for tokens for this set, or do we know where to get one?
bool can_add_tokens(const SetP& set);

/// Make an empty token. Asks to download a frame for it if there is none, returns null if the user doesn't want that
CardP make_token(Window* parent, const SetP& set);

// ----------------------------------------------------------------------------- : Existing Magic cards

/// Can we look up cards for this set?
bool can_look_up_cards(const SetP& set);

/// Makes cards for a set from what was found on scryfall.com, with their frames, pictures and tokens
class FoundCardMaker {
public:
  /// If only_tokens then the cards that were found are not made, only their tokens
  FoundCardMaker(Window* parent, const SetP& set, bool only_tokens = false);
  ~FoundCardMaker();

  /// Find the cards, one for each entry. Returns false if the user cancelled
  bool findCards(const vector<CardListEntry>& entries, bool exact_names = false);
  /// Find the tokens that these cards make. Returns false if the user cancelled
  bool findTokens();
  /// Download what is needed to make the cards. Returns false if the user cancelled
  bool prepare(bool with_images);

  /// Make a card that was found, this gives two cards if it has two sides
  vector<CardP> makeCards(const FoundCard& found);
  /// Make the tokens that a card makes, and link them to it. Tokens that were made before are linked again
  /** If the card is already in the set, then links is used for the changes to that card */
  void makeTokens(const FoundCard& found, const CardP& card, vector<CardP>& out, vector<ActionP>* links = nullptr);

  vector<FoundCard> found;

private:
  Window* parent;
  SetP set;
  bool only_tokens;
  map<String, FoundCard> tokens;     ///< By id
  map<String, CardP> made_tokens;    ///< By FoundCard::same_as
  map<String, String> images;        ///< Files, by url
  unique_ptr<DownloadDirectory> temp;   ///< Contains the images

  /// Do something in the background, and show the progress
  bool withProgress(const String& text, const std::function<bool(const DownloadProgressCallback&)>& action);
  /// Install the card frames that are needed, if the user wants that. Returns false if the user cancelled
  bool installFrames();
  /// Store an image in the set, and use it for a field of the card
  void setImage(Card& card, String field, const Image& img);
  /// The cards, unless we only make tokens, and their tokens
  vector<const FoundCard*> cardsToMake() const;
};

/// Add the tokens that the cards make to the set, and link them. Tells the user if there are none
void add_tokens_of_cards(Window* parent, const SetP& set, const vector<CardP>& cards);

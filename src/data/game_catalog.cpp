//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/game_catalog.hpp>

// ----------------------------------------------------------------------------- : The games

const char* const OTHER_GAMES_REPOSITORY = "MagicSetEditorPacks/Full-Non-Magic-Pack";

const vector<CatalogGame>& game_catalog() {
  static const char* const OTHER_GAMES = OTHER_GAMES_REPOSITORY;
  static const vector<CatalogGame> games = {
    {"Magic: the Gathering", "Modern, 8th edition and old frames", 94,
      "https://github.com/MagicSetEditorPacks/Installer-Pack/raw/refs/heads/main/magic-m15-altered.mse-style.icon.png", "magic.mse-game",
      {{"magic-m15-altered.mse-style"}, {"magic-m15-mainframe-planeswalker.mse-style"}, {"magic-m15-mainframe-tokens.mse-style"},
        {"magic-m15-saga.mse-style"}, {"magic-m15-full-art-basic-land-symbol.mse-style"}, {"magic-m15-textless.mse-style"},
        {"magic-new.mse-style"}, {"magic-old.mse-style"}},
      nullptr, "MagicSetEditorPacks/Font-Pack", "Magic - M15", {}},
    {"Pok\xC3\xA9mon", "Sun & Moon", 124, "card-sample.jpg", "pokemon.mse-game",
      {{"pokemon-r-sunmoon.mse-style", "Sun & Moon", 10, "card-sample.jpg"}},
      OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Pokemon", {
                                                           {"pokemon-t-bwxy.mse-style", "Black & White, XY", 28.2, "card-sample.jpg", nullptr},
                                                           {"pokemon-s-break.mse-style", "XY Break", 2.2, "card-sample.jpg", nullptr},
                                                           {"pokemon-v-hgss.mse-style", "HeartGold & SoulSilver", 7.1, "card-sample.jpg", nullptr},
                                                           {"pokemon-u-legend.mse-style", "HeartGold & SoulSilver Legend", 8.1, "card-sample.jpg", nullptr},
                                                           {"pokemon-w-dpp.mse-style", "Diamond, Pearl & Platinum", 9.9, "card-sample.jpg", nullptr},
                                                           {"pokemon-x-ex.mse-style", "EX series", 18.5, "card-sample.jpg", nullptr},
                                                           {"pokemon-y-e-card.mse-style", "E-Card series", 4.5, "card-sample.jpg", nullptr},
                                                           {"pokemon-z-classic.mse-style", "Classic, Gym & Neo", 6.1, "card-sample.jpg", nullptr},
                                                           {"pokemon-new.mse-style", "Black & White, simple", 9.9, "card-sample.png", nullptr},
                                                           {"pokemon-delta.mse-style", "Delta Species", 9.9, "card-sample.png", nullptr},
                                                           {"pokemon-custom.mse-style", "Custom style", 10.6, "card-sample.png", nullptr},
                                                         }},
    {"Yu-Gi-Oh!", "Series 10", 56, "card-sample.png", "yugioh.mse-game", {{"yugioh-series10.mse-style", "Series 10", 45, "card-sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Yugioh - Series 10", {
                                                                                                                                                                                                              {"yugioh-series10-custom.mse-style", "Series 10, custom", 36.5, "card-sample.png", nullptr},
                                                                                                                                                                                                              {"yugioh-standard.mse-style", "Standard", 15.4, "card-sample.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                              {"yugioh-standard-extra.mse-style", "Standard, extra", 16.4, "card-sample.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                              {"yugioh-standard-hq.mse-style", "Standard, high quality", 2.1, "styleicon.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                              {"yugioh-standard-pendulum.mse-style", "Pendulum", 0.9, "card-sample.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                              {"yugioh-evolution.mse-style", "Evolution", 1.0, "card-sample.png", "Other - Fonts/Yugioh - Evolution"},
                                                                                                                                                                                                              {"yugioh-tvshow.mse-style", "TV show", 16.7, "card-sample.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                              {"yugioh-bandai.mse-style", "Bandai", 0.4, "card-sample.png", "Other - Fonts/Yugioh - Bandai"},
                                                                                                                                                                                                              {"yugioh-comic.mse-style", "Comic", 0.8, "card-sample.png", "Other - Fonts/Yugioh - Comic"},
                                                                                                                                                                                                              {"yugioh-cbg.mse-style", "Comic Book Guy", 2.4, "card-sample.png", "Other - Fonts/Yugioh - CBG"},
                                                                                                                                                                                                              {"yugioh-zotoshi.mse-style", "Zotoshi", 2.0, "card-sample.png", "Other - Fonts/Yugioh - All"},
                                                                                                                                                                                                            }},
    {"Digimon", "New and old frames", 4, "card-sample.png", "digimon.mse-game", {{"digimon-new.mse-style", "New", 1.1, "card-sample.png"}, {"digimon-old.mse-style", "Old", 1.3, "card-sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Digimon", {}},
    {"Cardfight!! Vanguard", "Grade 1-4 and Legion", 4, "icon.png", "cardfight.mse-game", {{"cardfight-style-new.mse-style", "Grade 1-4", 1.8, "icon.png"}, {"cardfight-legion.mse-style", "Legion", 2.3, "icon.png"}}, OTHER_GAMES, nullptr, nullptr, {
                                                                                                                                                                                                                                                         {"cardfight-style-alter.mse-style", "Grade 1-4, alternative", 1.2, "icon.png", nullptr},
                                                                                                                                                                                                                                                         {"cardfight-legion-alter.mse-style", "Legion, alternative", 1.7, "icon.png", nullptr},
                                                                                                                                                                                                                                                         {"cardfight-g-guardian.mse-style", "G Guardian", 0.5, "icon.png", nullptr},
                                                                                                                                                                                                                                                         {"cardfight-g-guardian-alter.mse-style", "G Guardian, alternative", 0.5, "icon.png", nullptr},
                                                                                                                                                                                                                                                         {"cardfight-style.mse-style", "Original version", 0.4, "icon.png", nullptr},
                                                                                                                                                                                                                                                       }},
    {"Force of Will", "Normal and full art", 4, "ruler_icon.png", "forceofwill.mse-game", {{"forceofwill-normal.mse-style", "Normal", 2.7, "ruler_icon.png"}, {"forceofwill-fullart.mse-style", "Full art", 2.6, "ruler_icon.png"}}, OTHER_GAMES, nullptr, nullptr, {}},
    {"World of Warcraft TCG", "Standard frames", 2, "card-sample.png", "wow.mse-game", {{"wow-standard.mse-style", "Standard", 1.5, "card-sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/World of Warcraft", {}},
    {"Legend of the Five Rings", "New and old frames", 9, "icon.png", "l5r.mse-game", {{"l5r-new.mse-style", "New", 2.9, "icon.png"}, {"l5r-standard.mse-style", "Old", 5.7, "icon.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/L5R", {
                                                                                                                                                                                                                                            {"l5r-new-fulltext-spell.mse-style", "New, full text spell", 0.1, "icon.png", nullptr},
                                                                                                                                                                                                                                            {"l5r-standard-fullbleed.mse-style", "Old, full bleed", 0.1, "icon.png", nullptr},
                                                                                                                                                                                                                                          }},
    {"Star Wars TCG", "Vertical and horizontal", 1, "card-sample.png", "swtcg.mse-game", {{"swtcg-vertical.mse-style", "Vertical", 0.1, "card-sample.png"}, {"swtcg-horizontal.mse-style", "Horizontal", 0.1, "card-sample.png"}}, OTHER_GAMES, nullptr, nullptr, {}}, // its title font has broken metrics, text would be invisible on Linux
    {"VS System", "New frames", 2, "card-sample.png", "vs.mse-game", {{"vs-new.mse-style", "New", 1.8, "card-sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/VS - All", {
                                                                                                                                                                                  {"vs-new-ea.mse-style", "New, extended art", 1.4, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-new-extra.mse-style", "New, extra", 0.3, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-new-insanity.mse-style", "New, insanity", 2.0, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-new-invisible.mse-style", "New, invisible", 1.2, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-new-levelers.mse-style", "New, leveler", 0.4, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-new-rulecard.mse-style", "New, rule card", 0.2, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-standard.mse-style", "Standard", 1.1, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-extended-art.mse-style", "Standard, extended art", 0.7, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-alter.mse-style", "Alter Ego", 0.1, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-insanity.mse-style", "Insanity", 0.9, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-invisible.mse-style", "Invisible", 0.1, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-hellboy.mse-style", "Hellboy", 0.9, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-extended-hellboy.mse-style", "Hellboy, extended art", 0.7, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-oversize.mse-style", "Oversize avatar", 0.6, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-battlefield-guglio.mse-style", "Battlefield by Guglio", 0.1, "card-sample.png", nullptr},
                                                                                                                                                                                  {"vs-battlefield-ocb777.mse-style", "Battlefield by Ocb777", 0.3, "card-sample.png", nullptr},
                                                                                                                                                                                }},
    {"Munchkin", "Normal frames", 1, "card-sample.png", "munchkin.mse-game", {{"munchkin-normal.mse-style", "Normal", 0.1, "card-sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Munchkin", {
                                                                                                                                                                                                      {"munchkin-blender.mse-style", "Blender", 0.1, "blender-sample.png", nullptr},
                                                                                                                                                                                                    }},
    {"Wingspan", "Bird cards", 14, "sample.png", "wingspan.mse-game", {{"wingspan-bird.mse-style", "Bird", 1.1, "sample.png"}}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Wingspan", {}},
  };
  return games;
}

// ----------------------------------------------------------------------------- : Finding things

bool CatalogGame::isStarter(const String& frame) const {
  return any_of(starters.begin(), starters.end(), [&](const CatalogFrame& f) { return frame == f.package; });
}

String CatalogGame::previewUrl(const CatalogFrame& frame) const {
  if (!frame.preview || !repository) return String();
  return _("https://raw.githubusercontent.com/") + String(repository) + _("/HEAD/data/") + frame.package + _("/") + frame.preview;
}

String CatalogGame::previewUrl() const {
  if (starts_with(String(preview), _("https:"))) return preview;
  CatalogFrame frame = starters.front();
  frame.preview = preview;
  return previewUrl(frame);
}

const CatalogGame* find_catalog_game(const String& game_package) {
  for (auto const& game : game_catalog()) {
    if (game_package == game.package) return &game;
  }
  return nullptr;
}

String catalog_game_name(const String& game_package) {
  const CatalogGame* game = find_catalog_game(game_package);
  return game ? String::FromUTF8(game->name) : String();
}

String game_package_for(const String& package_name) {
  return package_name.substr(0, min(package_name.find(_('-')), package_name.find(_(".mse-")))) + _(".mse-game");
}

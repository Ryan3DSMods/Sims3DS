/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app — the language of the game (issue #2).
//
// The game's files carry their texts in up to 20 languages side by side (STR#, CTSS and TTAs language sets; the US
// Complete Collection has them all). STR::DefaultLangCode picks one; a line that is missing falls back to English. The
// languages offered are those the port's fonts (Latin-1) can draw. Tr() holds the few texts that are the port's own
// (touch-screen hints and buttons the PC game does not have).
#pragma once
#include <string>
#include <vector>

namespace simapp { namespace Language {

struct Info { int Code; const char* Name; }; // Code = STRLangCode; Name in the language itself, Latin-1
/// Setting values: index 0 = "Automatic" (Code 0), then the languages.
const std::vector<Info>& All();
/// The language for a setting: 0 = the console's (systemLanguage: CFG_Language, -1 unknown), else that STRLangCode.
int Resolve(int setting, int systemLanguage);
/// Sets the language every text loaded from now on is read in (before any text is loaded).
void Apply(int code);
int Current();
/// The port's own text in the current language (the English text when there is no translation).
std::string Tr(const char* english);

}}

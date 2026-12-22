/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app — names and portraits of any person of the neighbourhood, on the lot or not (issues #1, #8).
// The NBRS record only has the character file's name ("user00012"); the Sim's name is CTSS string 0 of that file and its
// pictures are BMP_ 2002 "faces" / 2003 "rel. images" / 2004 "thumbnail". Townies made by the port, imported .FAM members
// and babies have no (or not all) pictures: they are drawn from their body strings like Create-A-Sim does.
#pragma once
#include <cstdint>
#include <string>
#include "app/Canvas.h"

namespace simapp { namespace PersonArt {

/// First name as the game shows it (Latin-1), "" when the character is unknown.
std::string Name(uint32_t guid);
/// Portrait 0 normal, 1 highlighted, 2 selected; nullptr when nothing can be drawn (pets without pictures).
const Canvas* Face(uint32_t guid, int frame);
/// Face on a relationship colour: band 0 (enemy, red) .. 4 (best friend, green).
const Canvas* Relation(uint32_t guid, int band);
bool IsPet(uint32_t guid);
/// Forgets the decoded pictures (a character changed, or the lot is left).
void Clear();

}}

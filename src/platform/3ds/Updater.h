/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims — the 3DS side of "There is a new version" (app/update/Update.h).
#pragma once
#include "app/update/Update.h"

/// Null when it cannot work here: a .3dsx (nothing to install over) or a build without libcurl.
simapp::update::Updater* CreateUpdater();
/// Before the app exits: waits for the check and closes the network.
void UpdaterShutdown();

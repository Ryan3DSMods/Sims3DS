/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app: "There is a new version" at the start. The website (pages.yml) carries update.txt next to the released sims.cia:
//   version=1.1 / size=<bytes> / sha256=<64 hex digits>
// The platform (src/platform/3ds/Updater.cpp) looks for it on a thread while the game loads. The App asks in the
// neighbourhood, before anything is played, and installs only a file whose size and SHA-256 are the ones of update.txt.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace simapp { namespace update {

struct Info {
    std::string Version, Sha256; // lower-case hex
    size_t Size = 0;
    bool Parse(const std::string& text); // false = not a complete update.txt
};

/// "1.10" > "1.9" > "1.9-3-gabc" == "1.9". A build without a number ("test") is never older: no question.
bool IsNewer(const std::string& offered, const std::string& have);
std::string Sha256Hex(const uint8_t* data, size_t size);
/// The downloaded file is the one update.txt describes.
bool Verify(const Info& info, const std::vector<uint8_t>& file);

/// What the platform does. Progress: 0..1, returns false to stop.
class Updater {
public:
    typedef std::function<bool(float)> Progress;
    virtual ~Updater() {}
    virtual std::string CurrentVersion() = 0;
    virtual void StartCheck() = 0;                      // returns at once
    virtual bool CheckDone(std::string& updateTxt) = 0; // true once; empty = offline or nothing there
    virtual bool Download(const Info& info, std::vector<uint8_t>& file, const Progress& p) = 0;
    virtual bool Install(const std::vector<uint8_t>& file, const Progress& p, std::string& error) = 0;
    virtual void RestartOnExit() = 0;                   // the new version starts when the app closes
};

}}

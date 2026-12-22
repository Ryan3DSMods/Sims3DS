/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// ADDED(sims) issue #14: what the family's Sims were doing when the house was saved.
//
// The house file keeps, for every person, the script stack, the running interaction and the queue (written by
// VMTS1LotSaver like the original does). The loader restarts every thread, so Sims got up from bed and forgot their
// queue. This puts it back for the family's Sims, after the family is on the lot and before the first tick:
//  * a sleeping Sim goes on exactly where the script was (stack, locals, bed slot, pyjamas, motive changes);
//  * everything else is queued again as if the player had just tapped it: the running interaction first, then the
//    queue. Only what the object's menu still offers that Sim comes back, so the internal halves of conversations,
//    car pools, ... (which need the other side's state) are not revived.
// Whatever does not check out is left as before: the Sim stands next to the object with nothing to do.
#pragma once
#include <string>
#include <vector>

namespace FSO { namespace Files { namespace Formats { namespace IFF { class IffFile; } } } }
namespace FSO { namespace SimAntics {
class VM;
class VMAvatar;
namespace Utils {

class VMTS1ActionRestorer {
public:
    explicit VMTS1ActionRestorer(FSO::SimAntics::VM* vm) : VM(vm) {}
    /// Returns the number of Sims that got something back.
    int Restore(FSO::Files::Formats::IFF::IffFile* house, const std::vector<VMAvatar*>& family);
    std::vector<std::string> Log;
private:
    FSO::SimAntics::VM* VM;
};

}}}

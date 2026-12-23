#pragma once
#include "PlayerControl.h"
#include "WorldMovement.h"

namespace trilogy::original {
// Read the current cell directly from the mapped level. Doors and destructible
// objects can mutate this data during a projectile update.
inline LevelCell readLevelCell(PlayerControlMemory memory,std::uint32_t x,std::uint32_t z) {
    LevelCell cell{};
    const auto width=memory.w(0xa0c30),height=memory.w(0xa0c32);
    if((x>>9)>=width||(z>>9)>=height)return cell;
    const auto address=memory.d(0xa0c40)+((z>>9)*width+(x>>9))*16;
    for(unsigned i=0;i<cell.bytes.size();++i)cell.bytes[i]=memory.b(address+i);
    return cell;
}
}

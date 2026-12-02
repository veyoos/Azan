#pragma once
// The preview build swaps the real GDI+ for the recording implementation.
#include "../gdiplus_recorder.h"

namespace Gdiplus {
namespace DriverStringOptions {
    const INT CmapLookup = 1;
    const INT Vertical = 2;
    const INT RealizedAdvance = 4;
    const INT LimitSubpixel = 8;
}
// the real header spells the flag as a C style constant
const INT DriverStringOptionsCmapLookup = 1;
const INT DriverStringOptionsVertical = 2;
const INT DriverStringOptionsRealizedAdvance = 4;
}

// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Patch.h"

//
// The 128 patches Mz106 comes with, laid out as a 106 numbers its memory - groups A and B,
// banks 1 to 8, patches 1 to 8. All original, programmed for Mz106; none of them is Roland's.
// Each is an ordinary 106 patch, so the bank saves out as a .syx a real Juno-106 will load.
//
namespace j106
{
    const Bank& factoryBank();
}

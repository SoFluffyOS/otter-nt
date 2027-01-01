// Programs that start with Windows.
#pragma once
#include <windows.h>

namespace startup {

// Once the desktop is there, on a thread of its own: starts what programs have asked for in the registry's Run keys, unless
// programs is false.
void start(bool programs);

}  // namespace startup

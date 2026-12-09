#pragma once
// SPDX-License-Identifier: MIT
//
// Forced in before xOBSE's own prefix when its sources and headers are compiled with today's compiler: the
// standard headers xOBSE expected its old precompiled header to provide.
#include <algorithm>
#include <cmath>
#include <list>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <vector>

#include <windows.h>

#include <mmsystem.h>  // WAVEFORMATEX for dsound.h, which the lean Windows header leaves out

#include <dbghelp.h>

class Script;
// Reported by xOBSE's script helpers; defined by the plugin (src/obse/Stubs.cpp).
void ShowRuntimeError(Script* script, const char* fmt, ...);

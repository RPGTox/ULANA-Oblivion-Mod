// SPDX-License-Identifier: MIT
//
// What xOBSE's own sources need from the xOBSE executable and the plugin does not use.
#include "core/Log.h"

#include <cstdarg>
#include <cstdio>

void ShowRuntimeError(Script*, const char* a_fmt, ...)
{
	char text[512]{};
	va_list args;
	va_start(args, a_fmt);
	std::vsnprintf(text, sizeof(text), a_fmt, args);
	va_end(args);
	core::log::Warn("xOBSE script helper: {}", text);
}

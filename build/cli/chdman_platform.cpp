// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// The Visual Studio build generates build_version; the CMake build provides it here.
#ifndef EMUCOMPRESS_VERSION_STRING
#define EMUCOMPRESS_VERSION_STRING "unknown"
#endif

extern const char build_version[] = EMUCOMPRESS_VERSION_STRING;

#if !defined(_WIN32)
#include <cstdlib>

// Normally provided by osdlib_unix.cpp, which needs SDL for clipboard support.
// chdman only reads environment variables through this function.
const char *osd_getenv(const char *name)
{
	return std::getenv(name);
}
#endif

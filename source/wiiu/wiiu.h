// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Wii U conversions that need no keys: title folders <-> WUA and WUD <-> WUX.
// Shared by the Qt GUI and emucompress-cli. Existing outputs are never overwritten.

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace wiiu
{
// Called with the bytes processed so far; return false to cancel.
using Progress = std::function<bool(uint64_t done, uint64_t total)>;

struct Result
{
	bool ok = false;
	bool canceled = false;
	std::string error; // UTF-8
};

// Packs decrypted title folders (code, content, meta) of one game, for example
// base game, update and DLC, into a WUA archive.
Result PackWua(const std::vector<std::filesystem::path> &title_folders, const std::filesystem::path &output,
	const Progress &progress = {});

// Extracts every title of a WUA archive into <output_folder>/<titleId>_v<version>/.
Result UnpackWua(const std::filesystem::path &input, const std::filesystem::path &output_folder,
	const Progress &progress = {});

// WUD -> WUX (lossless, stores identical sectors once). The result is read back and compared.
Result CompressWud(const std::filesystem::path &input, const std::filesystem::path &output,
	const Progress &progress = {});

// WUX -> WUD.
Result DecompressWux(const std::filesystem::path &input, const std::filesystem::path &output,
	const Progress &progress = {});

// False for names that could escape an extraction folder or name a Windows device.
bool IsSafeArchiveName(std::string_view name);
} // namespace wiiu

// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "wiiu.h"
#include "xdvdfs_ffi.h"

#include <cstdio>
#include <string>
#include <vector>

#ifdef EMUCOMPRESS_WITH_DOLPHIN
#include "DolphinRVZ.h"
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Defined in source\mame\src\tools\chdman_dll.cpp.
extern "C" int chdman_execute(
	int argc,
	const char *const *argv,
	char *error_buffer,
	size_t error_capacity);

namespace
{
constexpr size_t kChdmanDiagnosticCapacity = 256 * 1024;
constexpr size_t kXdvdfsDiagnosticCapacity = 4096;

void PrintUsage(FILE *stream)
{
	std::fprintf(stream,
		"emucompress-cli " EMUCOMPRESS_VERSION_STRING "\n"
		"\n"
		"Usage:\n"
		"  emucompress-cli chdman <command> [options]\n"
		"      Runs chdman, for example:\n"
		"      emucompress-cli chdman createcd -i game.cue -o game.chd\n"
		"      emucompress-cli chdman extractcd -i game.chd -o game.cue\n"
		"  emucompress-cli xdvdfs pack <folder-or-iso> <output.xiso.iso>\n"
		"  emucompress-cli xdvdfs unpack <input.xiso.iso> <destination-folder>\n"
		"  emucompress-cli dolphin <iso|rvz|wia|gcz> <input> <output>\n"
		"      Needs a build with -DEMUCOMPRESS_BUILD_DOLPHIN=ON\n"
		"      \"dolphin iso\" also reads .wbfs, .ciso and hif_000000.nfs\n"
		"  emucompress-cli wiiu pack <output.wua> <title-folder>...\n"
		"      Title folders hold code, content and meta (game, update, DLC)\n"
		"  emucompress-cli wiiu unpack <input.wua> <output-folder>\n"
		"  emucompress-cli wiiu compress <input.wud> <output.wux>\n"
		"  emucompress-cli wiiu decompress <input.wux> <output.wud>\n"
		"  emucompress-cli --version\n");
}

int RunChdman(const std::vector<std::string> &args)
{
	if (args.size() < 3)
	{
		PrintUsage(stderr);
		return 2;
	}

	// chdman_execute expects argv[0] to be the program name.
	std::vector<const char *> argv;
	argv.reserve(args.size() - 1);
	argv.push_back("chdman");
	for (size_t index = 2; index < args.size(); ++index)
	{
		argv.push_back(args[index].c_str());
	}

	std::vector<char> diagnostic(kChdmanDiagnosticCapacity, '\0');
	const int exit_code = chdman_execute(
		static_cast<int>(argv.size()), argv.data(), diagnostic.data(), diagnostic.size());

	std::fputs(diagnostic.data(), exit_code == 0 ? stdout : stderr);
	if (exit_code != 0)
	{
		std::fprintf(stderr, "chdman returned code %d\n", exit_code);
	}
	return exit_code;
}

int RunXdvdfs(const std::vector<std::string> &args)
{
	if (args.size() != 5 || (args[2] != "pack" && args[2] != "unpack"))
	{
		PrintUsage(stderr);
		return 2;
	}

	std::vector<unsigned char> diagnostic(kXdvdfsDiagnosticCapacity, 0);
	const bool pack = args[2] == "pack";
	const int status = pack
		? xdvdfs_pack(args[3].c_str(), args[4].c_str(), diagnostic.data(), diagnostic.size())
		: xdvdfs_unpack(args[3].c_str(), args[4].c_str(), diagnostic.data(), diagnostic.size());

	if (status != XDVDFS_SUCCESS)
	{
		std::fprintf(stderr, "xdvdfs %s failed (status %d): %s\n",
			args[2].c_str(), status, reinterpret_cast<const char *>(diagnostic.data()));
		return 1;
	}

	std::printf("xdvdfs %s completed: %s\n", args[2].c_str(), args[4].c_str());
	return 0;
}

#ifdef EMUCOMPRESS_WITH_DOLPHIN
int PrintDolphinProgress(float percent, void *)
{
	std::fprintf(stderr, "\r%5.1f%%", static_cast<double>(percent));
	std::fflush(stderr);
	return 1; // Non-zero continues the conversion.
}
#endif

int RunDolphin(const std::vector<std::string> &args)
{
#ifndef EMUCOMPRESS_WITH_DOLPHIN
	std::fprintf(stderr, "This build has no Dolphin support. Configure with -DEMUCOMPRESS_BUILD_DOLPHIN=ON.\n");
	return 2;
#else
	if (args.size() != 5)
	{
		PrintUsage(stderr);
		return 2;
	}

	const std::string &format_name = args[2];
	int format = -1;
	if (format_name == "iso")
		format = DOLPHIN_DISC_FORMAT_ISO;
	else if (format_name == "rvz")
		format = DOLPHIN_DISC_FORMAT_RVZ;
	else if (format_name == "wia")
		format = DOLPHIN_DISC_FORMAT_WIA;
	else if (format_name == "gcz")
		format = DOLPHIN_DISC_FORMAT_GCZ;
	else
	{
		PrintUsage(stderr);
		return 2;
	}

	constexpr size_t kDolphinDiagnosticCapacity = 1024;
	std::vector<char> diagnostic(kDolphinDiagnosticCapacity, '\0');
	unsigned int notes = 0;
	const int status = DolphinDiscConvert(
		args[3].c_str(), args[4].c_str(), format, PrintDolphinProgress, nullptr,
		diagnostic.data(), static_cast<unsigned int>(diagnostic.size()), &notes);
	std::fputs("\n", stderr);

	if (status != 0)
	{
		std::fprintf(stderr, "dolphin %s failed (code %d): %s\n",
			format_name.c_str(), status, diagnostic.data());
		return 1;
	}

	if (notes & DOLPHIN_DISC_NOTE_NKIT)
	{
		std::fprintf(stderr, "Note: the input is an NKit image. The output is still NKit and cannot restore the original disc.\n");
	}
	if (notes & DOLPHIN_DISC_NOTE_WII_GCZ)
	{
		std::fprintf(stderr, "Note: GCZ saves very little space for Wii discs.\n");
	}

	std::printf("dolphin %s completed: %s\n", format_name.c_str(), args[4].c_str());
	return 0;
#endif
}

int RunWiiU(const std::vector<std::string> &args)
{
	const auto path = [&args](size_t index) {
		return std::filesystem::path(std::u8string(args[index].begin(), args[index].end()));
	};
	const std::string action = args.size() > 2 ? args[2] : std::string();
	const bool pack = action == "pack";
	if (pack ? args.size() < 5 : args.size() != 5 ||
		(action != "unpack" && action != "compress" && action != "decompress"))
	{
		PrintUsage(stderr);
		return 2;
	}

	int last_percent = -1;
	const wiiu::Progress progress = [&last_percent](uint64_t done, uint64_t total) {
		const int percent = total > 0 ? static_cast<int>(done * 100 / total) : 100;
		if (percent != last_percent)
		{
			last_percent = percent;
			std::fprintf(stderr, "\r%3d%%", percent);
			std::fflush(stderr);
		}
		return true;
	};

	wiiu::Result result;
	if (pack)
	{
		std::vector<std::filesystem::path> folders;
		for (size_t index = 4; index < args.size(); ++index)
			folders.push_back(path(index));
		result = wiiu::PackWua(folders, path(3), progress);
	}
	else if (action == "unpack")
		result = wiiu::UnpackWua(path(3), path(4), progress);
	else if (action == "compress")
		result = wiiu::CompressWud(path(3), path(4), progress);
	else
		result = wiiu::DecompressWux(path(3), path(4), progress);

	if (last_percent >= 0)
		std::fputs("\n", stderr);
	if (!result.ok)
	{
		std::fprintf(stderr, "wiiu %s failed: %s\n", action.c_str(), result.error.c_str());
		return 1;
	}
	std::printf("wiiu %s completed: %s\n", action.c_str(), args[pack ? 3 : 4].c_str());
	return 0;
}

int RunCli(const std::vector<std::string> &args)
{
	if (args.size() < 2)
	{
		PrintUsage(stderr);
		return 2;
	}

	const std::string &command = args[1];
	if (command == "--version" || command == "version")
	{
		std::printf("emucompress-cli " EMUCOMPRESS_VERSION_STRING "\n");
		return 0;
	}
	if (command == "--help" || command == "-h" || command == "help")
	{
		PrintUsage(stdout);
		return 0;
	}
	if (command == "chdman")
	{
		return RunChdman(args);
	}
	if (command == "xdvdfs")
	{
		return RunXdvdfs(args);
	}
	if (command == "dolphin")
	{
		return RunDolphin(args);
	}
	if (command == "wiiu")
	{
		try
		{
			return RunWiiU(args);
		}
		catch (const std::exception &exception)
		{
			std::fprintf(stderr, "wiiu failed: %s\n", exception.what());
			return 1;
		}
	}

	std::fprintf(stderr, "Unknown command: %s\n\n", command.c_str());
	PrintUsage(stderr);
	return 2;
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
{
	// Convert to UTF-8 so non-ASCII paths reach chdman and xdvdfs unchanged.
	std::vector<std::string> args;
	args.reserve(argc);
	for (int index = 0; index < argc; ++index)
	{
		const int length = WideCharToMultiByte(CP_UTF8, 0, argv[index], -1, nullptr, 0, nullptr, nullptr);
		std::string utf8(length > 0 ? length - 1 : 0, '\0');
		if (length > 0)
		{
			WideCharToMultiByte(CP_UTF8, 0, argv[index], -1, utf8.data(), length, nullptr, nullptr);
		}
		args.push_back(utf8);
	}
	return RunCli(args);
}
#else
int main(int argc, char **argv)
{
	return RunCli(std::vector<std::string>(argv, argv + argc));
}
#endif

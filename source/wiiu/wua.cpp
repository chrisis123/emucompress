// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// WUA is a ZArchive with one folder per title, named <16 hex title id>_v<version>
// (the layout Cemu reads and writes).

#include "common.h"

#include <zarchive/zarchivereader.h>
#include <zarchive/zarchivewriter.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>

namespace fs = std::filesystem;

namespace wiiu
{
bool IsSafeArchiveName(std::string_view name)
{
	if (name.empty() || name == "." || name == ".." || name.back() == ' ' || name.back() == '.')
		return false;
	for (const unsigned char c : name)
	{
		if (c < 0x20 || std::strchr("\\/:*?\"<>|", c) != nullptr)
			return false;
	}
	std::string stem(name.substr(0, name.find('.')));
	for (char &c : stem)
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	while (!stem.empty() && stem.back() == ' ')
		stem.pop_back();
	if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL")
		return false;
	return !(stem.size() == 4 && (stem.compare(0, 3, "COM") == 0 || stem.compare(0, 3, "LPT") == 0) &&
		stem[3] >= '1' && stem[3] <= '9');
}

namespace
{
constexpr size_t kBufferSize = 1024 * 1024;
const char *const kTitleParts[] = {"code", "content", "meta"};

struct Title
{
	fs::path folder;
	uint64_t id = 0;
	uint32_t version = 0;
};

struct Item
{
	fs::path source; // empty for folders
	std::string name; // path inside the archive
	uint64_t size = 0;
};

// Reads <tag ...>value</tag> from the small XML files of a title.
bool XmlValue(const std::string &xml, const std::string &tag, std::string &value, bool &hex)
{
	const size_t open = xml.find("<" + tag + " ");
	if (open == std::string::npos)
		return false;
	const size_t begin = xml.find('>', open);
	if (begin == std::string::npos)
		return false;
	const size_t end = xml.find('<', begin);
	if (end == std::string::npos)
		return false;
	hex = xml.substr(open, begin - open).find("hexBinary") != std::string::npos;
	value = xml.substr(begin + 1, end - begin - 1);
	return true;
}

bool ParseNumber(const std::string &text, bool hex, uint64_t &number)
{
	if (text.empty() || text.size() > 16)
		return false;
	number = 0;
	for (const unsigned char c : text)
	{
		if (hex ? !std::isxdigit(c) : !std::isdigit(c))
			return false;
		const int digit = std::isdigit(c) ? c - '0' : std::tolower(c) - 'a' + 10;
		number = number * (hex ? 16 : 10) + static_cast<uint64_t>(digit);
	}
	return true;
}

std::string ReadTitle(const fs::path &folder, Title &title)
{
	title.folder = folder;
	for (const char *file : {"code/app.xml", "meta/meta.xml"})
	{
		std::ifstream stream(folder / file, std::ios::binary);
		if (!stream)
			continue;
		std::string xml(64 * 1024, '\0');
		stream.read(xml.data(), static_cast<std::streamsize>(xml.size()));
		xml.resize(static_cast<size_t>(stream.gcount()));

		std::string id_text, version_text;
		bool id_hex = false, version_hex = false;
		uint64_t version = 0;
		if (XmlValue(xml, "title_id", id_text, id_hex) && id_text.size() == 16 && ParseNumber(id_text, true, title.id) &&
			XmlValue(xml, "title_version", version_text, version_hex) &&
			ParseNumber(version_text, version_hex, version) && version <= 65535)
		{
			title.version = static_cast<uint32_t>(version);
			return {};
		}
		return "Unable to read the title ID and version from " + Utf8(folder / file);
	}
	return "Not a decrypted Wii U title folder (no code/app.xml or meta/meta.xml): " + Utf8(folder);
}

std::string FolderName(const Title &title)
{
	static constexpr char digits[] = "0123456789abcdef";
	std::string id(16, '0');
	for (int i = 0; i < 16; ++i)
		id[15 - i] = digits[(title.id >> (4 * i)) & 0xF];
	return id + "_v" + std::to_string(title.version);
}

bool IsTitleFolderName(std::string_view name)
{
	if (name.size() < 19 || name.substr(16, 2) != "_v")
		return false;
	return std::all_of(name.begin(), name.begin() + 16, [](unsigned char c) { return std::isxdigit(c); }) &&
		std::all_of(name.begin() + 18, name.end(), [](unsigned char c) { return std::isdigit(c); });
}

std::string Collect(const Title &title, std::vector<Item> &items, uint64_t &total)
{
	const std::string root = FolderName(title);
	items.push_back({{}, root, 0});
	for (const char *part : kTitleParts)
	{
		const fs::path directory = title.folder / part;
		std::error_code error;
		if (!fs::is_directory(directory, error))
			continue;
		items.push_back({{}, root + "/" + part, 0});
		fs::recursive_directory_iterator iterator(directory, error), end;
		for (; !error && iterator != end; iterator.increment(error))
		{
			const fs::directory_entry &entry = *iterator;
			const std::string name = root + "/" + Utf8(entry.path().lexically_relative(title.folder).generic_u8string());
			if (entry.is_directory(error))
			{
				if (entry.is_symlink(error))
					return "Links to folders are not supported: " + Utf8(entry.path());
				items.push_back({{}, name, 0});
			}
			else if (entry.is_regular_file(error))
			{
				const uint64_t size = entry.file_size(error);
				items.push_back({entry.path(), name, size});
				total += size;
			}
			else if (!error)
			{
				return "Unsupported file type: " + Utf8(entry.path());
			}
		}
		if (error)
			return "Unable to read " + Utf8(directory) + " (" + error.message() + ")";
	}
	return {};
}

struct Sink
{
	fs::path path;
	std::ofstream stream;
};

void OpenOutput(const int32_t part, void *context)
{
	auto *sink = static_cast<Sink *>(context);
	if (part == -1)
		sink->stream.open(sink->path, std::ios::binary | std::ios::trunc);
}

void WriteOutput(const void *data, size_t length, void *context)
{
	static_cast<Sink *>(context)->stream.write(static_cast<const char *>(data), static_cast<std::streamsize>(length));
}

struct Entry
{
	std::string name; // path inside the archive
	ZArchiveNodeHandle file = ZARCHIVE_INVALID_NODE; // invalid for folders
	uint64_t size = 0;
};

std::string List(ZArchiveReader &reader, const std::string &relative, int depth, std::vector<Entry> &entries)
{
	if (depth > 64)
		return "The archive folders are nested too deeply";
	const ZArchiveNodeHandle directory = reader.LookUp(relative, false, true);
	if (directory == ZARCHIVE_INVALID_NODE)
		return "The archive is damaged (missing folder " + relative + ")";

	const uint32_t count = reader.GetDirEntryCount(directory);
	for (uint32_t index = 0; index < count; ++index)
	{
		ZArchiveReader::DirEntry entry{};
		if (!reader.GetDirEntry(directory, index, entry))
			return "The archive is damaged (unreadable folder entry)";
		if (!IsSafeArchiveName(entry.name))
			return "The archive contains an unsupported file name: " + std::string(entry.name);
		const std::string name = relative.empty() ? std::string(entry.name) : relative + "/" + std::string(entry.name);
		if (entry.isDirectory)
		{
			entries.push_back({name, ZARCHIVE_INVALID_NODE, 0});
			if (std::string error = List(reader, name, depth + 1, entries); !error.empty())
				return error;
		}
		else
		{
			const ZArchiveNodeHandle file = reader.LookUp(name, true, false);
			if (file == ZARCHIVE_INVALID_NODE || !reader.IsFile(file))
				return "The archive is damaged (missing file " + name + ")";
			entries.push_back({name, file, reader.GetFileSize(file)});
		}
		if (entries.size() > 1000000)
			return "The archive has too many entries";
	}
	return {};
}
} // namespace

Result PackWua(const std::vector<fs::path> &title_folders, const fs::path &output, const Progress &progress)
{
	if (title_folders.empty())
		return Failure("No title folders given");

	std::vector<Title> titles;
	std::set<uint64_t> ids;
	for (const fs::path &folder : title_folders)
	{
		Title title;
		if (std::string error = ReadTitle(folder, title); !error.empty())
			return Failure(error);
		if (!ids.insert(title.id).second)
			return Failure("The same title was added twice: " + Utf8(folder));
		// Base game, update and DLC of one game share the lower half of the title ID.
		if (!titles.empty() && static_cast<uint32_t>(title.id) != static_cast<uint32_t>(titles.front().id))
			return Failure("The folders belong to different games: " + Utf8(titles.front().folder) + " and " +
				Utf8(folder));
		titles.push_back(std::move(title));
	}

	std::vector<Item> items;
	uint64_t total = 0;
	for (const Title &title : titles)
	{
		if (std::string error = Collect(title, items, total); !error.empty())
			return Failure(error);
	}

	PendingOutput pending(output);
	if (std::string error = pending.Reserve(); !error.empty())
		return Failure(error);

	Sink sink{pending.path(), {}};
	auto writer = std::make_unique<ZArchiveWriter>(OpenOutput, WriteOutput, &sink);
	const auto write_error = [&] { return Failure("Unable to write " + Utf8(pending.path())); };
	if (!sink.stream)
		return write_error();

	std::vector<char> buffer(kBufferSize);
	uint64_t done = 0;
	for (const Item &item : items)
	{
		if (item.source.empty())
		{
			if (!writer->MakeDir(item.name.c_str(), true))
				return Failure("Unable to add folder " + item.name + " (conflicting name)");
			continue;
		}
		if (!writer->StartNewFile(item.name.c_str()))
			return Failure("Unable to add " + item.name + " (names differing only in case are not supported)");

		std::ifstream input(item.source, std::ios::binary);
		if (!input)
			return Failure("Unable to open " + Utf8(item.source));
		uint64_t remaining = item.size;
		while (remaining > 0)
		{
			const size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, buffer.size()));
			if (!input.read(buffer.data(), static_cast<std::streamsize>(chunk)))
				return Failure("Unable to read " + Utf8(item.source));
			writer->AppendData(buffer.data(), chunk);
			if (!sink.stream)
				return write_error();
			remaining -= chunk;
			done += chunk;
			if (!Report(progress, done, total))
				return Canceled();
		}
	}
	writer->Finalize();
	writer.reset();
	sink.stream.close();
	if (!sink.stream)
		return write_error();
	if (!std::unique_ptr<ZArchiveReader>(ZArchiveReader::OpenFromFile(pending.path())))
		return Failure("The written archive cannot be opened");
	return pending.Commit();
}

Result UnpackWua(const fs::path &input, const fs::path &output_folder, const Progress &progress)
{
	std::unique_ptr<ZArchiveReader> reader(ZArchiveReader::OpenFromFile(input));
	if (!reader)
		return Failure("The file is not a valid WUA archive");

	std::vector<Entry> entries;
	if (std::string error = List(*reader, {}, 0, entries); !error.empty())
		return Failure(error);

	bool has_title = false;
	uint64_t total = 0;
	for (const Entry &entry : entries)
	{
		total += entry.size;
		has_title |= entry.file == ZARCHIVE_INVALID_NODE && entry.name.find('/') == std::string::npos &&
			IsTitleFolderName(entry.name);
	}
	if (!has_title)
		return Failure("The archive contains no Wii U title folder (<title id>_v<version>)");

	PendingOutput pending(output_folder);
	if (std::string error = pending.Reserve(); !error.empty())
		return Failure(error);
	std::error_code error;
	if (!fs::create_directory(pending.path(), error))
		return Failure("Unable to create " + Utf8(pending.path()));

	std::vector<char> buffer(kBufferSize);
	uint64_t done = 0;
	for (const Entry &entry : entries)
	{
		const fs::path target = pending.path() / FromUtf8(entry.name);
		if (entry.file == ZARCHIVE_INVALID_NODE)
		{
			if (!fs::create_directory(target, error))
				return Failure("Unable to create folder " + Utf8(target));
			continue;
		}
		if (fs::exists(target, error))
			return Failure("The archive contains conflicting names: " + entry.name);
		std::ofstream output(target, std::ios::binary);
		uint64_t offset = 0;
		while (output && offset < entry.size)
		{
			const uint64_t chunk = std::min<uint64_t>(buffer.size(), entry.size - offset);
			if (reader->ReadFromFile(entry.file, offset, chunk, buffer.data()) != chunk)
				return Failure("The archive is damaged (unable to read " + entry.name + ")");
			output.write(buffer.data(), static_cast<std::streamsize>(chunk));
			offset += chunk;
			done += chunk;
			if (!Report(progress, done, total))
				return Canceled();
		}
		output.close();
		if (!output)
			return Failure("Unable to write " + Utf8(target));
	}
	return pending.Commit();
}
} // namespace wiiu

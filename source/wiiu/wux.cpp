// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// WUX reading is adapted from Cemu, src/Cafe/Filesystem/WUD/wud.cpp
// (https://github.com/cemu-project/Cemu). Changes for emucompress
// (2026): std::fstream I/O, validation of header and sector table, a WUX
// writer and verification.

#include "common.h"

#include "sha_256.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <map>
#include <vector>

namespace fs = std::filesystem;

namespace wiiu
{
namespace
{
// Header (32 bytes, little endian): magic "WUX0", magic 0x1099D02E, sector size,
// padding, uncompressed size (64 bit), flags, padding. A table with one 32-bit
// index per sector follows; the stored sectors start at the next sector boundary.
constexpr size_t kHeaderSize = 32;
constexpr uint32_t kMagic0 = 0x30585557;
constexpr uint32_t kMagic1 = 0x1099d02e;
constexpr uint32_t kSectorSize = 0x8000;
constexpr uint64_t kMaximumSize = 64ULL << 30; // Wii U discs hold 25 GB
constexpr size_t kBufferSize = 1024 * 1024;

uint32_t Get32(const unsigned char *data)
{
	return data[0] | data[1] << 8 | data[2] << 16 | static_cast<uint32_t>(data[3]) << 24;
}

void Put32(unsigned char *data, uint32_t value)
{
	for (int i = 0; i < 4; ++i)
		data[i] = static_cast<unsigned char>(value >> (8 * i));
}

uint64_t AlignUp(uint64_t value, uint64_t alignment)
{
	return (value + alignment - 1) / alignment * alignment;
}

bool ReadAt(std::ifstream &stream, uint64_t offset, void *buffer, size_t length)
{
	stream.clear();
	stream.seekg(static_cast<std::streamoff>(offset));
	return static_cast<bool>(stream.read(static_cast<char *>(buffer), static_cast<std::streamsize>(length)));
}

class WuxReader
{
public:
	std::string Open(const fs::path &path)
	{
		std::error_code error;
		const uint64_t file_size = fs::file_size(path, error);
		stream_.open(path, std::ios::binary);
		unsigned char header[kHeaderSize];
		if (error || !stream_ || !ReadAt(stream_, 0, header, sizeof(header)) || Get32(header) != kMagic0 ||
			Get32(header + 4) != kMagic1)
		{
			return "The file is not a WUX image";
		}
		sector_size_ = Get32(header + 8);
		size_ = Get32(header + 16) | static_cast<uint64_t>(Get32(header + 20)) << 32;
		if (sector_size_ < 0x100 || sector_size_ >= 0x10000000 || size_ == 0 || size_ > kMaximumSize)
			return "The WUX header is damaged";

		const uint64_t count = (size_ + sector_size_ - 1) / sector_size_;
		if (kHeaderSize + count * 4 > file_size)
			return "The WUX image is truncated";
		std::vector<unsigned char> table(static_cast<size_t>(count * 4));
		if (!ReadAt(stream_, kHeaderSize, table.data(), table.size()))
			return "Unable to read the WUX sector table";
		data_offset_ = AlignUp(kHeaderSize + count * 4, sector_size_);

		index_.resize(static_cast<size_t>(count));
		for (size_t i = 0; i < index_.size(); ++i)
		{
			index_[i] = Get32(table.data() + i * 4);
			const uint64_t needed = std::min<uint64_t>(sector_size_, size_ - static_cast<uint64_t>(i) * sector_size_);
			if (data_offset_ + static_cast<uint64_t>(index_[i]) * sector_size_ + needed > file_size)
				return "The WUX image is truncated or its sector table is damaged";
		}
		return {};
	}

	uint64_t size() const { return size_; }

	// offset + length must not exceed size().
	bool Read(uint64_t offset, char *buffer, size_t length)
	{
		while (length > 0)
		{
			const size_t sector = static_cast<size_t>(offset / sector_size_);
			const uint64_t within = offset % sector_size_;
			size_t chunk = static_cast<size_t>(std::min<uint64_t>(sector_size_ - within, length));
			// Read consecutively stored sectors in one go.
			for (size_t next = sector + 1; chunk < length && index_[next] == index_[next - 1] + 1; ++next)
				chunk += static_cast<size_t>(std::min<uint64_t>(sector_size_, length - chunk));
			if (!ReadAt(stream_, data_offset_ + static_cast<uint64_t>(index_[sector]) * sector_size_ + within,
					buffer, chunk))
			{
				return false;
			}
			buffer += chunk;
			offset += chunk;
			length -= chunk;
		}
		return true;
	}

private:
	std::ifstream stream_;
	std::vector<uint32_t> index_;
	uint64_t size_ = 0;
	uint64_t data_offset_ = 0;
	uint32_t sector_size_ = 0;
};
} // namespace

Result CompressWud(const fs::path &input, const fs::path &output, const Progress &progress)
{
	std::error_code error;
	const uint64_t size = fs::file_size(input, error);
	std::ifstream source(input, std::ios::binary);
	if (error || !source)
		return Failure("Unable to open " + Utf8(input));
	if (size == 0 || size > kMaximumSize)
		return Failure("The file does not have the size of a Wii U disc image");
	unsigned char magic[8] = {};
	source.read(reinterpret_cast<char *>(magic), sizeof(magic));
	if (source.gcount() == sizeof(magic) && Get32(magic) == kMagic0 && Get32(magic + 4) == kMagic1)
		return Failure("The input is already a WUX image");

	PendingOutput pending(output);
	if (std::string message = pending.Reserve(); !message.empty())
		return Failure(message);
	std::ofstream destination(pending.path(), std::ios::binary);
	const auto write_error = [&] { return Failure("Unable to write " + Utf8(pending.path())); };

	const size_t count = static_cast<size_t>((size + kSectorSize - 1) / kSectorSize);
	const uint64_t data_offset = AlignUp(kHeaderSize + static_cast<uint64_t>(count) * 4, kSectorSize);
	std::vector<unsigned char> table(static_cast<size_t>(data_offset), 0);
	Put32(table.data(), kMagic0);
	Put32(table.data() + 4, kMagic1);
	Put32(table.data() + 8, kSectorSize);
	Put32(table.data() + 16, static_cast<uint32_t>(size));
	Put32(table.data() + 20, static_cast<uint32_t>(size >> 32));
	destination.write(reinterpret_cast<const char *>(table.data()), static_cast<std::streamsize>(table.size()));

	// Identical sectors (by SHA-256) are stored once; the verification below compares every byte.
	std::map<std::array<uint8_t, 32>, uint32_t> stored;
	std::vector<char> buffer(kBufferSize);
	source.clear();
	source.seekg(0);
	uint64_t done = 0;
	size_t sector = 0;
	const uint64_t total = size * 2;
	while (done < size)
	{
		const size_t length = static_cast<size_t>(std::min<uint64_t>(buffer.size(), size - done));
		if (!source.read(buffer.data(), static_cast<std::streamsize>(length)))
			return Failure("Unable to read " + Utf8(input));
		for (size_t offset = 0; offset < length; offset += kSectorSize, ++sector)
		{
			char *data = buffer.data() + offset;
			if (length - offset < kSectorSize)
				std::memset(data + (length - offset), 0, kSectorSize - (length - offset));
			std::array<uint8_t, 32> hash{};
			calc_sha_256(hash.data(), data, kSectorSize);
			const auto [position, added] = stored.emplace(hash, static_cast<uint32_t>(stored.size()));
			if (added)
				destination.write(data, kSectorSize);
			Put32(table.data() + kHeaderSize + sector * 4, position->second);
		}
		if (!destination)
			return write_error();
		done += length;
		if (!Report(progress, done, total))
			return Canceled();
	}
	destination.seekp(0);
	destination.write(reinterpret_cast<const char *>(table.data()), static_cast<std::streamsize>(table.size()));
	destination.close();
	if (!destination)
		return write_error();

	std::vector<char> restored(kBufferSize);
	source.clear();
	source.seekg(0);
	{
		// Closed before the rename, which Windows refuses for open files.
		WuxReader reader;
		if (std::string message = reader.Open(pending.path()); !message.empty() || reader.size() != size)
			return Failure("Verification failed: the written WUX cannot be read");
		for (uint64_t offset = 0; offset < size;)
		{
			const size_t length = static_cast<size_t>(std::min<uint64_t>(buffer.size(), size - offset));
			if (!source.read(buffer.data(), static_cast<std::streamsize>(length)) ||
				!reader.Read(offset, restored.data(), length) ||
				std::memcmp(buffer.data(), restored.data(), length) != 0)
			{
				return Failure("Verification failed: the written WUX differs from the input");
			}
			offset += length;
			if (!Report(progress, size + offset, total))
				return Canceled();
		}
	}
	return pending.Commit();
}

Result DecompressWux(const fs::path &input, const fs::path &output, const Progress &progress)
{
	WuxReader reader;
	if (std::string message = reader.Open(input); !message.empty())
		return Failure(message);

	PendingOutput pending(output);
	if (std::string message = pending.Reserve(); !message.empty())
		return Failure(message);
	std::ofstream destination(pending.path(), std::ios::binary);
	std::vector<char> buffer(kBufferSize);
	for (uint64_t offset = 0; destination && offset < reader.size();)
	{
		const size_t length = static_cast<size_t>(std::min<uint64_t>(buffer.size(), reader.size() - offset));
		if (!reader.Read(offset, buffer.data(), length))
			return Failure("Unable to read " + Utf8(input));
		destination.write(buffer.data(), static_cast<std::streamsize>(length));
		offset += length;
		if (!Report(progress, offset, reader.size()))
			return Canceled();
	}
	destination.close();
	if (!destination)
		return Failure("Unable to write " + Utf8(pending.path()));
	return pending.Commit();
}
} // namespace wiiu

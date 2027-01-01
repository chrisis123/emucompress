// Copyright 2025 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DolphinRVZ.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include "DiscIO/Blob.h"
#include "DiscIO/DiscUtils.h"
#include "DiscIO/Enums.h"
#include "DiscIO/Volume.h"
#include "DiscIO/WIABlob.h"

namespace
{
constexpr int RvzChunkSize = 128 * 1024;
constexpr int ZstdCompressionLevel = 5;
// WIA only supports chunk sizes that are a multiple of 2 MiB.
constexpr int WiaChunkSize = 2 * 1024 * 1024;
constexpr int WiaCompressionLevel = 5;
constexpr int GczBlockSize = 128 * 1024;
std::mutex conversion_mutex;
std::unordered_set<std::string> active_output_paths;

void SetError(char* error_message, unsigned int error_capacity, const char* message)
{
  if (error_message && error_capacity > 0)
  {
	std::strncpy(error_message, message, error_capacity - 1);
	error_message[error_capacity - 1] = '\0';
  }
}

// WBFS, CISO and NFS do not record the exact disc size, and DiscIO::ConvertToPlain requires it.
// The ISO gets the standard size of the disc type that holds all stored data.
bool ConvertContainerToIso(DiscIO::BlobReader& reader, const std::string& input_path,
						   const char* output_path, const DiscIO::CompressCB& callback)
{
  constexpr u64 WbfsWiiSize = u64(143432) * 2 * 0x8000; // Dolphin's WII_SECTOR_COUNT
  constexpr u64 GameCubeSize = 1459978240;
  constexpr u64 SingleLayerSize = 4699979776;
  constexpr u64 DualLayerSize = 8511160320;

  u64 used_end = reader.GetDataSize();
  u64 unit = 0x8000;
  std::vector<bool> used_units; // only filled for WBFS, where unused clusters must read as zeros

  std::ifstream file(std::filesystem::path(std::u8string(input_path.begin(), input_path.end())),
					 std::ios::binary);
  const auto read_at = [&file](u64 offset, void* data, size_t size) {
	file.seekg(static_cast<std::streamoff>(offset));
	return static_cast<bool>(file.read(static_cast<char*>(data), static_cast<std::streamsize>(size)));
  };

  if (reader.GetBlobType() == DiscIO::BlobType::WBFS)
  {
	unsigned char header[10];
	if (!read_at(0, header, sizeof(header)))
	  return false;
	const u64 sector_size = u64(1) << header[8];
	unit = u64(1) << header[9];
	std::vector<unsigned char> table(static_cast<size_t>((WbfsWiiSize + unit - 1) / unit * 2));
	if (!read_at(sector_size + 256, table.data(), table.size()))
	  return false;
	used_units.resize(table.size() / 2);
	used_end = 0;
	for (size_t i = 0; i < used_units.size(); ++i)
	{
	  // The first cluster holds the disc header; elsewhere 0 means not stored.
	  used_units[i] = i == 0 || table[i * 2] != 0 || table[i * 2 + 1] != 0;
	  if (used_units[i])
		used_end = (i + 1) * unit;
	}
  }
  else if (reader.GetBlobType() == DiscIO::BlobType::CISO)
  {
	std::vector<unsigned char> header(0x8000);
	if (!read_at(0, header.data(), header.size()))
	  return false;
	unit = header[4] | header[5] << 8 | header[6] << 16 | u64(header[7]) << 24;
	used_end = 0;
	for (size_t i = 8; i < header.size(); ++i)
	{
	  if (header[i] == 1)
		used_end = (i - 7) * unit;
	}
  }
  if (used_end == 0 || unit == 0)
	return false;

  unsigned char disc_header[0x20];
  if (!reader.Read(0, sizeof(disc_header), disc_header))
	return false;
  const auto has_magic = [&disc_header](size_t offset, u32 magic) {
	return (u32(disc_header[offset]) << 24 | disc_header[offset + 1] << 16 |
			disc_header[offset + 2] << 8 | disc_header[offset + 3]) == magic;
  };
  u64 size = used_end;
  // The last stored cluster may extend past the end of the disc.
  if (has_magic(0x18, 0x5d1c9ea3))
	size = used_end <= SingleLayerSize + unit ? SingleLayerSize : std::max(DualLayerSize, used_end);
  else if (has_magic(0x1c, 0xc2339f3d))
	size = std::max(GameCubeSize, used_end <= GameCubeSize + unit ? u64(0) : used_end);

  std::ofstream output(std::filesystem::path(std::u8string(output_path, output_path + std::strlen(output_path))),
					   std::ios::binary | std::ios::trunc);
  std::vector<u8> buffer(2 * 1024 * 1024);
  const u64 data_size = reader.GetDataSize();
  for (u64 offset = 0; output && offset < size;)
  {
	u64 length = std::min<u64>(buffer.size(), size - offset);
	length = std::min(length, unit - offset % unit);
	const bool stored = offset < data_size && (used_units.empty() ||
		(offset / unit < used_units.size() && used_units[static_cast<size_t>(offset / unit)]));
	const u64 readable = stored ? std::min(length, data_size - offset) : 0;
	if (readable > 0 && !reader.Read(offset, readable, buffer.data()))
	  return false;
	std::fill(buffer.begin() + static_cast<size_t>(readable), buffer.begin() + static_cast<size_t>(length), u8(0));
	output.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(length));
	offset += length;
	if (!callback(std::string(), static_cast<float>(offset) / static_cast<float>(size)))
	  return false;
  }
  output.close();
  return static_cast<bool>(output);
}
}

int DolphinDiscConvert(const char* input_path, const char* output_path, int output_format,
					   DolphinRVZProgressCallback progress_callback, void* context,
					   char* error_message, unsigned int error_capacity, unsigned int* notes)
{
  if (notes)
	*notes = 0;

  if (!input_path || !output_path || !*input_path || !*output_path)
  {
	SetError(error_message, error_capacity, "Input and output paths are required.");
	return 1;
  }

  if (output_format < DOLPHIN_DISC_FORMAT_ISO || output_format > DOLPHIN_DISC_FORMAT_GCZ)
  {
	SetError(error_message, error_capacity, "Unsupported output format.");
	return 10;
  }

  try
  {
	std::lock_guard conversion_lock(conversion_mutex);
	if (!active_output_paths.insert(output_path).second)
	{
	  SetError(error_message, error_capacity, "Another Dolphin conversion is already running.");
	  return 9;
	}
	struct OutputPathGuard
	{
	  const std::string& path;
	  ~OutputPathGuard() { active_output_paths.erase(path); }
	} output_path_guard{output_path};

	std::string source = input_path;
	std::string extension = source.substr(source.find_last_of('.') + 1);
	std::transform(extension.begin(), extension.end(), extension.begin(),
				   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
#ifdef _WIN32
	// Dolphin finds the parts of an NFS image only in paths with '/' separators.
	if (extension == "nfs")
	  std::replace(source.begin(), source.end(), '\\', '/');
#endif

	std::unique_ptr<DiscIO::BlobReader> reader = DiscIO::CreateBlobReader(source);
	if (!reader)
	{
	  SetError(error_message, error_capacity, "The input file could not be opened.");
	  return 2;
	}
	// Do not silently copy a file that only carries the extension of a Wii container.
	if ((extension == "wbfs" || extension == "ciso" || extension == "nfs") &&
		reader->GetBlobType() == DiscIO::BlobType::PLAIN)
	{
	  SetError(error_message, error_capacity, "The input is not a valid WBFS, CISO or NFS image.");
	  return 3;
	}

	std::unique_ptr<DiscIO::VolumeDisc> volume = DiscIO::CreateDisc(source);
	if (output_format != DOLPHIN_DISC_FORMAT_ISO)
	{
	  if (!volume)
	  {
		SetError(error_message, error_capacity, "The input is not a valid GameCube/Wii disc image.");
		return 3;
	  }

	  // Compressed formats need to know the exact size of the source to be able to restore it.
	  if (reader->GetDataSizeType() != DiscIO::DataSizeType::Accurate)
	  {
		SetError(error_message, error_capacity,
				 "The input does not store its exact size (for example WBFS or CISO). "
				 "Convert it to a plain ISO first.");
		return 4;
	  }

	  if (notes)
	  {
		if (volume->IsNKit())
		  *notes |= DOLPHIN_DISC_NOTE_NKIT;
		if (output_format == DOLPHIN_DISC_FORMAT_GCZ &&
			volume->GetVolumeType() == DiscIO::Platform::WiiDisc && !volume->IsDatelDisc())
		{
		  *notes |= DOLPHIN_DISC_NOTE_WII_GCZ;
		}
	  }
	}

	const DiscIO::CompressCB callback = [progress_callback, context](const std::string&, float percent) {
	  if (progress_callback)
		return progress_callback(std::clamp(percent * 100.0f, 0.0f, 100.0f), context) != 0;
	  return true;
	};

	bool success = false;
	switch (output_format)
	{
	case DOLPHIN_DISC_FORMAT_ISO:
	  success = reader->GetDataSizeType() == DiscIO::DataSizeType::Accurate
					? DiscIO::ConvertToPlain(reader.get(), source, output_path, callback)
					: ConvertContainerToIso(*reader, input_path, output_path, callback);
	  break;
	case DOLPHIN_DISC_FORMAT_RVZ:
	  success = DiscIO::ConvertToWIAOrRVZ(reader.get(), input_path, output_path, true,
										  DiscIO::WIARVZCompressionType::Zstd,
										  ZstdCompressionLevel, RvzChunkSize, callback);
	  break;
	case DOLPHIN_DISC_FORMAT_WIA:
	  success = DiscIO::ConvertToWIAOrRVZ(reader.get(), input_path, output_path, false,
										  DiscIO::WIARVZCompressionType::LZMA2,
										  WiaCompressionLevel, WiaChunkSize, callback);
	  break;
	case DOLPHIN_DISC_FORMAT_GCZ:
	  success = DiscIO::ConvertToGCZ(
		  reader.get(), input_path, output_path,
		  volume->GetVolumeType() == DiscIO::Platform::WiiDisc ? 1u : 0u, GczBlockSize, callback);
	  break;
	}

	if (!success)
	{
	  SetError(error_message, error_capacity, "Dolphin's disc conversion failed.");
	  return 6;
	}

	if (error_message && error_capacity > 0)
	  error_message[0] = '\0';
	return 0;
  }
  catch (const std::exception& exception)
  {
	SetError(error_message, error_capacity, exception.what());
	return 7;
  }
  catch (...)
  {
	SetError(error_message, error_capacity, "An unknown error occurred during conversion.");
	return 8;
  }
}

int DolphinRVZConvert(const char* input_path, const char* output_path, int to_rvz,
					  DolphinRVZProgressCallback progress_callback, void* context,
					  char* error_message, unsigned int error_capacity)
{
  return DolphinDiscConvert(input_path, output_path,
							to_rvz ? DOLPHIN_DISC_FORMAT_RVZ : DOLPHIN_DISC_FORMAT_ISO,
							progress_callback, context, error_message, error_capacity, nullptr);
}

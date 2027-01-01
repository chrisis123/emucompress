// SPDX-License-Identifier: GPL-2.0-or-later
//
// The few symbols DiscIO takes from the parts of Dolphin that DolphinRVZ does
// not build: the emulator's settings and its log system.

#include <memory>
#include <optional>
#include <string>

#include <fmt/format.h>

#include "Common/Config/Config.h"
#include "Common/Logging/Log.h"
#include "Core/IOS/FS/FileSystem.h"
#include "Core/IOS/FS/FileSystemProxy.h"
#include "Core/IOS/IOS.h"

namespace Config
{
// Same definition as Core/Config/MainSettings.cpp; nothing sets it here.
extern const Info<bool> MAIN_LOAD_GAME_INTO_MEMORY;
const Info<bool> MAIN_LOAD_GAME_INTO_MEMORY{{System::Main, "Core", "LoadGameIntoMemory"}, false};
}  // namespace Config

namespace Common::Log
{
// Dolphin drops messages until its log manager is started, which DolphinRVZ never does.
void GenericLogFmtImpl(LogLevel, LogType, const char*, int, fmt::string_view,
					   const fmt::format_args&)
{
}
}  // namespace Common::Log

// Core/IOS/ES/Formats.cpp also holds the classes that keep content lists on the emulated
// Wii's NAND. DiscIO never uses them, so these file system calls only satisfy the linker.
namespace IOS::HLE
{
std::shared_ptr<FS::FileSystem> Kernel::GetFS()
{
  return nullptr;
}

FSCore::ScopedFd FSCore::Open(FS::Uid, FS::Gid, const std::string&, FS::Mode, std::optional<u32>,
                              Ticks)
{
  return {this, -1};
}

s32 FSCore::Close(u64, Ticks)
{
  return -1;
}

s32 FSCore::Read(u64, u8*, u32, std::optional<u32>, Ticks)
{
  return -1;
}

namespace FS
{
FileHandle::~FileHandle() = default;

Result<u32> FileHandle::Seek(u32, SeekMode) const
{
  return std::unexpected{ResultCode::Invalid};
}

Result<FileHandle> FileSystem::CreateAndOpenFile(Uid, Gid, const std::string&, Modes)
{
  return std::unexpected{ResultCode::Invalid};
}
}  // namespace FS
}  // namespace IOS::HLE

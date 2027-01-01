// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "wiiu.h"

#include <system_error>

namespace wiiu
{
inline std::string Utf8(const std::filesystem::path &path)
{
	const std::u8string text = path.u8string();
	return std::string(text.begin(), text.end());
}

inline std::filesystem::path FromUtf8(std::string_view text)
{
	return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

inline Result Failure(std::string message)
{
	return {false, false, std::move(message)};
}

inline Result Canceled()
{
	return {false, true, "Conversion canceled by user"};
}

inline Result Success()
{
	return {true, false, {}};
}

inline bool Report(const Progress &progress, uint64_t done, uint64_t total)
{
	return !progress || progress(done, total);
}

// The temporary file or folder that becomes the output only when the conversion succeeds.
class PendingOutput
{
public:
	explicit PendingOutput(const std::filesystem::path &output) : output_(output), temporary_(output)
	{
		temporary_ += ".tmp";
	}

	~PendingOutput()
	{
		if (!owned_)
			return;
		std::error_code ignored;
		std::filesystem::remove_all(temporary_, ignored);
	}

	const std::filesystem::path &path() const { return temporary_; }

	// Returns an error message when the output or the temporary name is already taken.
	std::string Reserve()
	{
		std::error_code error;
		for (const std::filesystem::path &path : {output_, temporary_})
		{
			if (std::filesystem::exists(std::filesystem::symlink_status(path, error)))
				return "Output already exists: " + Utf8(path);
		}
		owned_ = true;
		return {};
	}

	Result Commit()
	{
		std::error_code error;
		if (std::filesystem::exists(std::filesystem::symlink_status(output_, error)))
			return Failure("Output already exists: " + Utf8(output_));
		std::filesystem::rename(temporary_, output_, error);
		if (error)
			return Failure("Unable to rename the temporary output to " + Utf8(output_) + " (" + error.message() + ")");
		owned_ = false;
		return Success();
	}

private:
	std::filesystem::path output_;
	std::filesystem::path temporary_;
	bool owned_ = false;
};
} // namespace wiiu

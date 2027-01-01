// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "conversion_jobs.h"

#include "wiiu.h"
#include "xdvdfs_ffi.h"
#include <zarchive/zarchivereader.h>
#include <zarchive/zarchivewriter.h>

#ifdef EMUCOMPRESS_WITH_DOLPHIN
#include "DolphinRVZ.h"
#endif

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStringDecoder>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Defined in source\mame\src\tools\chdman_dll.cpp.
extern "C" int chdman_execute(
	int argc,
	const char *const *argv,
	char *error_buffer,
	size_t error_capacity);

namespace emu
{
namespace
{
constexpr unsigned long long kDualLayerDvdImageSize = 8547991552ULL;
constexpr size_t kDiagnosticCapacity = 4096;

bool EndsWith(const QString &value, const char *suffix)
{
	return value.endsWith(QLatin1String(suffix), Qt::CaseInsensitive);
}

std::string NativeUtf8(const QString &path)
{
	return QDir::toNativeSeparators(path).toStdString();
}

std::filesystem::path ToFsPath(const QString &path)
{
	return std::filesystem::path(path.toStdU16String());
}

// First part of a Wii disc in a Wii U eShop title: <title>/content/hif_000000.nfs
bool IsNfs(const QString &input)
{
	return QFileInfo(input).fileName().compare(QLatin1String("hif_000000.nfs"), Qt::CaseInsensitive) == 0;
}

QString ReplaceExtension(const QString &input, const char *extension)
{
	const qsizetype separator = input.lastIndexOf(QLatin1Char('/'));
	const qsizetype dot = input.lastIndexOf(QLatin1Char('.'));
	const qsizetype stem_end = dot > separator ? dot : input.size();
	return input.left(stem_end) + QLatin1Char('.') + QLatin1String(extension);
}

QString StandardIsoPathForXiso(const QString &input)
{
	return input.chopped(9) + QStringLiteral(".iso");
}

QString InDirectory(const QString &output, const QString &directory)
{
	if (directory.isEmpty())
		return output;
	return QDir(directory).filePath(output.mid(output.lastIndexOf(QLatin1Char('/')) + 1));
}

QString DiagnosticText(const std::vector<unsigned char> &diagnostic)
{
	return QString::fromUtf8(reinterpret_cast<const char *>(diagnostic.data()));
}

bool ExtendImageToSize(const QString &path, unsigned long long minimum_size, QString &error)
{
	QFile file(path);
	bool succeeded = file.open(QIODevice::ReadWrite | QIODevice::ExistingOnly);
	if (succeeded)
	{
		const qint64 final_size = std::max<qint64>(static_cast<qint64>(minimum_size), file.size());
		succeeded = file.resize(final_size);
	}
	if (!succeeded)
	{
		error = QStringLiteral("Unable to extend repacked ISO (%1)").arg(file.errorString());
		file.close();
		QFile::remove(path);
	}
	return succeeded;
}

JobResult RunXdvdfs(const Job &job)
{
	JobResult result;
	std::vector<unsigned char> diagnostic(kDiagnosticCapacity, 0);
	const std::string input = NativeUtf8(job.input);
	const std::string output = NativeUtf8(job.output);
	const unsigned long long input_size = static_cast<unsigned long long>(QFileInfo(job.input).size());

	result.status = job.operation == Operation::UnpackXiso
		? xdvdfs_unpack(input.c_str(), output.c_str(), diagnostic.data(), diagnostic.size())
		: xdvdfs_pack(input.c_str(), output.c_str(), diagnostic.data(), diagnostic.size());

	if (result.status == XDVDFS_SUCCESS && job.operation == Operation::XisoToIso &&
		!ExtendImageToSize(job.output, std::max(kDualLayerDvdImageSize, input_size), result.error))
	{
		result.status = XDVDFS_OPERATION_FAILED;
	}
	if (result.status != XDVDFS_SUCCESS && result.error.isEmpty())
		result.error = DiagnosticText(diagnostic);
	return result;
}

JobResult RunChdman(const Job &job)
{
	const char *command = "extractcd";
	switch (job.operation)
	{
	case Operation::CreateCd: command = "createcd"; break;
	case Operation::CreateDvd: command = "createdvd"; break;
	case Operation::ExtractDvd: command = "extractdvd"; break;
	default: break;
	}

	// CD to ISO extracts through a temporary CUE sheet, which is removed afterwards.
	const bool cd_to_iso = job.operation == Operation::ExtractCdToIso;
	const QString command_output = cd_to_iso ? ReplaceExtension(job.output, "cue") : job.output;

	std::vector<std::string> arguments{
		"chdman", command, "-i", NativeUtf8(job.input), "-o", NativeUtf8(command_output)};
	if (cd_to_iso)
	{
		arguments.emplace_back("-ob");
		arguments.push_back(NativeUtf8(job.output));
	}
	std::vector<const char *> argv;
	argv.reserve(arguments.size());
	for (const std::string &argument : arguments)
		argv.push_back(argument.c_str());

	std::vector<char> diagnostic(kDiagnosticCapacity, '\0');
	const int exit_code = chdman_execute(
		static_cast<int>(argv.size()), argv.data(), diagnostic.data(), diagnostic.size());

	JobResult result;
	result.status = exit_code == 0 ? XDVDFS_SUCCESS : XDVDFS_OPERATION_FAILED;
	if (exit_code != 0)
	{
		result.error = QString::fromUtf8(diagnostic.data());
		if (result.error.isEmpty())
			result.error = QStringLiteral("CHDMAN returned code %1").arg(exit_code);
	}
	else if (cd_to_iso)
	{
		QFile::remove(command_output);
	}
	return result;
}

JobResult RunDolphin(const Job &job, JobState &state)
{
	JobResult result;
#ifdef EMUCOMPRESS_WITH_DOLPHIN
	int format = DOLPHIN_DISC_FORMAT_ISO;
	switch (job.operation)
	{
	case Operation::IsoToRvz: format = DOLPHIN_DISC_FORMAT_RVZ; break;
	case Operation::IsoToWia: format = DOLPHIN_DISC_FORMAT_WIA; break;
	case Operation::IsoToGcz: format = DOLPHIN_DISC_FORMAT_GCZ; break;
	default: break;
	}

	const auto report_progress = [](float percent, void *context) -> int {
		auto *job_state = static_cast<JobState *>(context);
		job_state->dolphin_percent.store(static_cast<int>(std::min(percent, 99.0f)));
		return job_state->cancel_requested.load() ? 0 : 1;
	};
	const std::string input = NativeUtf8(job.input);
	const std::string output = NativeUtf8(job.output);
	std::vector<char> diagnostic(kDiagnosticCapacity, '\0');
	const bool output_existed = QFileInfo::exists(job.output);
	const int status = DolphinDiscConvert(input.c_str(), output.c_str(), format, report_progress, &state,
		diagnostic.data(), static_cast<unsigned int>(diagnostic.size()), &result.dolphin_notes);
	result.status = status == 0 ? XDVDFS_SUCCESS : XDVDFS_OPERATION_FAILED;
	if (status != 0)
	{
		result.error = QString::fromUtf8(diagnostic.data());
		if (result.error.isEmpty())
		{
			result.error = state.cancel_requested.load()
				? QStringLiteral("Conversion canceled by user")
				: QStringLiteral("Dolphin conversion failed with code %1").arg(status);
		}
		if (!output_existed)
			QFile::remove(job.output);
	}
#else
	Q_UNUSED(job);
	Q_UNUSED(state);
	result.error = QStringLiteral("This build has no Dolphin support.");
#endif
	return result;
}

// ---------------------------------------------------------------------------
// ZAR (ZArchive). A ZAR stores the files of an Xbox 360 disc, not the image, so
// ISO -> ZAR -> XISO restores the same files but not a byte-identical image.
// ---------------------------------------------------------------------------

struct ZarSink
{
	QFile file;
	bool opened = false;
	bool created = false;
	bool failed = false;
	QString error;
};

void ZarOpenOutput(const int32_t part_index, void *context)
{
	auto *sink = static_cast<ZarSink *>(context);
	if (part_index != -1 || sink->opened)
		return;
	sink->opened = true;
	if (!sink->file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
	{
		sink->failed = true;
		sink->error = sink->file.errorString();
		return;
	}
	sink->created = true;
}

void ZarWriteOutput(const void *data, size_t length, void *context)
{
	auto *sink = static_cast<ZarSink *>(context);
	const char *bytes = static_cast<const char *>(data);
	while (!sink->failed && length > 0)
	{
		const qint64 chunk = static_cast<qint64>(std::min<size_t>(length, 16u * 1024 * 1024));
		const qint64 written = sink->file.write(bytes, chunk);
		if (written <= 0)
		{
			sink->failed = true;
			sink->error = sink->file.errorString();
			return;
		}
		bytes += written;
		length -= static_cast<size_t>(written);
	}
}

struct ZarPackContext
{
	ZArchiveWriter *writer = nullptr;
	ZarSink *sink = nullptr;
	JobState *state = nullptr;
	std::string failure;
	unsigned long long written = 0;
	bool has_default_xex = false;
};

int ZarShouldStop(const ZarPackContext &context)
{
	return (context.state->cancel_requested.load() || context.sink->failed) ? 1 : 0;
}

int ZarOnStart(uint64_t payload_bytes, uint64_t, void *context)
{
	auto &pack = *static_cast<ZarPackContext *>(context);
	pack.state->total_bytes.store(std::max<unsigned long long>(1, payload_bytes));
	return ZarShouldStop(pack);
}

int ZarOnDirectory(const char *path, void *context)
{
	auto &pack = *static_cast<ZarPackContext *>(context);
	if (!pack.writer->MakeDir(path, true))
	{
		pack.failure = std::string("Unable to add folder \"") + path + "\" to the archive";
		return 1;
	}
	return ZarShouldStop(pack);
}

int ZarOnFileBegin(const char *path, uint64_t, void *context)
{
	auto &pack = *static_cast<ZarPackContext *>(context);
	const std::string_view view(path);
	const size_t slash = view.find_last_of('/');
	if (slash != std::string_view::npos && !pack.writer->MakeDir(std::string(view.substr(0, slash)).c_str(), true))
	{
		pack.failure = std::string("Unable to add the folder of \"") + path + "\" to the archive";
		return 1;
	}
	if (!pack.writer->StartNewFile(path))
	{
		pack.failure = std::string("Unable to add \"") + path + "\" to the archive (duplicate or conflicting name)";
		return 1;
	}
	if (QString::fromUtf8(path).compare(QLatin1String("default.xex"), Qt::CaseInsensitive) == 0)
		pack.has_default_xex = true;
	return ZarShouldStop(pack);
}

int ZarOnFileData(const unsigned char *data, size_t length, void *context)
{
	auto &pack = *static_cast<ZarPackContext *>(context);
	pack.writer->AppendData(data, length);
	pack.written += length;
	pack.state->zar_bytes.store(pack.written);
	return ZarShouldStop(pack);
}

// ZArchive names may be Windows-1252 rather than UTF-8.
QString ArchiveName(std::string_view name)
{
	const QByteArrayView bytes(name.data(), static_cast<qsizetype>(name.size()));
	QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
	QString text = utf8.decode(bytes);
	if (!utf8.hasError())
		return text;

	static constexpr char16_t high[32] = {
		0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152,
		0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122,
		0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
	text = QString::fromLatin1(bytes);
	for (QChar &c : text)
	{
		if (c.unicode() >= 0x80 && c.unicode() <= 0x9F)
			c = QChar(high[c.unicode() - 0x80]);
	}
	return text;
}

struct ZarExtractState
{
	unsigned long long total = 0;
	unsigned long long done = 0;
	bool canceled = false;
	QString error;
	std::vector<char> buffer = std::vector<char>(1024 * 1024);
};

// Walks the archive. With a target folder it extracts every file; without one it only
// validates names and sums the file sizes.
bool ZarVisit(ZArchiveReader &reader, const std::string &relative, const QString &target, int depth,
	ZarExtractState &extract, JobState &state)
{
	if (depth > 64)
	{
		extract.error = QStringLiteral("The archive folders are nested too deeply");
		return false;
	}
	const ZArchiveNodeHandle directory = reader.LookUp(relative, false, true);
	if (directory == ZARCHIVE_INVALID_NODE)
	{
		extract.error = QStringLiteral("The archive is damaged (missing folder \"%1\")")
			.arg(QString::fromStdString(relative));
		return false;
	}

	const uint32_t count = reader.GetDirEntryCount(directory);
	for (uint32_t index = 0; index < count; ++index)
	{
		ZArchiveReader::DirEntry entry{};
		if (!reader.GetDirEntry(directory, index, entry))
		{
			extract.error = QStringLiteral("The archive is damaged (unreadable folder entry)");
			return false;
		}
		if (!wiiu::IsSafeArchiveName(entry.name))
		{
			extract.error = QStringLiteral("The archive contains an unsupported file name: %1")
				.arg(ArchiveName(entry.name));
			return false;
		}

		const std::string child_relative = relative.empty()
			? std::string(entry.name)
			: relative + "/" + std::string(entry.name);
		const QString child_path = target.isEmpty()
			? QString()
			: target + QLatin1Char('/') + ArchiveName(entry.name);

		if (entry.isDirectory)
		{
			if (!child_path.isEmpty() && !QDir().mkdir(child_path))
			{
				extract.error = QStringLiteral("Unable to create a temporary folder: %1").arg(child_path);
				return false;
			}
			if (!ZarVisit(reader, child_relative, child_path, depth + 1, extract, state))
				return false;
			continue;
		}

		const ZArchiveNodeHandle node = reader.LookUp(child_relative, true, false);
		if (node == ZARCHIVE_INVALID_NODE || !reader.IsFile(node))
		{
			extract.error = QStringLiteral("The archive is damaged (missing file \"%1\")")
				.arg(QString::fromStdString(child_relative));
			return false;
		}
		const uint64_t size = reader.GetFileSize(node);
		if (child_path.isEmpty())
		{
			extract.total += size;
			continue;
		}

		QFile file(child_path);
		if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
		{
			extract.error = QStringLiteral("Unable to create a temporary file (%1)").arg(file.errorString());
			return false;
		}
		uint64_t offset = 0;
		while (offset < size)
		{
			const uint64_t chunk = std::min<uint64_t>(extract.buffer.size(), size - offset);
			if (reader.ReadFromFile(node, offset, chunk, extract.buffer.data()) != chunk)
			{
				extract.error = QStringLiteral("The archive is damaged (unable to read \"%1\")")
					.arg(QString::fromStdString(child_relative));
				return false;
			}
			if (file.write(extract.buffer.data(), static_cast<qint64>(chunk)) != static_cast<qint64>(chunk))
			{
				extract.error = QStringLiteral("Unable to write a temporary file (%1)").arg(file.errorString());
				return false;
			}
			offset += chunk;
			extract.done += chunk;
			state.zar_bytes.store(extract.done);
			if (state.cancel_requested.load())
			{
				extract.canceled = true;
				return false;
			}
		}
		if (!file.flush())
		{
			extract.error = QStringLiteral("Unable to write a temporary file (%1)").arg(file.errorString());
			return false;
		}
	}
	return true;
}

JobResult RunIsoToZar(const Job &job, JobState &state)
{
	JobResult result;
	ZarSink sink;
	sink.file.setFileName(job.output);
	ZarPackContext context;
	context.sink = &sink;
	context.state = &state;
	auto writer = std::make_unique<ZArchiveWriter>(ZarOpenOutput, ZarWriteOutput, &sink);
	context.writer = writer.get();

	const auto write_error = [&sink]() {
		return QStringLiteral("Unable to write the output file (%1)").arg(sink.error);
	};
	if (sink.failed)
	{
		result.error = QStringLiteral("Unable to create the output file (%1)").arg(sink.error);
	}
	else
	{
		const xdvdfs_walk_callbacks callbacks{ZarOnStart, ZarOnDirectory, ZarOnFileBegin, ZarOnFileData};
		std::vector<unsigned char> diagnostic(kDiagnosticCapacity, 0);
		const std::string input = NativeUtf8(job.input);
		const int walk_status = xdvdfs_walk(
			input.c_str(), &callbacks, &context, diagnostic.data(), diagnostic.size());
		if (walk_status == XDVDFS_SUCCESS)
		{
			writer->Finalize();
			if (!sink.failed && !sink.file.flush())
			{
				sink.failed = true;
				sink.error = sink.file.errorString();
			}
			if (sink.failed)
			{
				result.error = write_error();
			}
			else
			{
				result.status = XDVDFS_SUCCESS;
				if (!context.has_default_xex)
				{
					result.notice = QStringLiteral("Warning: no default.xex was found at the root of the disc, so "
						"Xenia is unlikely to boot this archive (only Xbox 360 titles are supported, not original "
						"Xbox games).");
				}
			}
		}
		else if (sink.failed)
		{
			result.error = write_error();
		}
		else if (!context.failure.empty())
		{
			result.error = QString::fromStdString(context.failure);
		}
		else if (walk_status == XDVDFS_CANCELLED)
		{
			result.status = XDVDFS_CANCELLED;
			result.error = QStringLiteral("Conversion canceled by user");
		}
		else
		{
			result.error = DiagnosticText(diagnostic);
			if (result.error.isEmpty())
				result.error = QStringLiteral("Unable to read the Xbox disc image (code %1)").arg(walk_status);
		}
	}

	sink.file.close();
	if (result.status != XDVDFS_SUCCESS && sink.created)
		QFile::remove(job.output);
	return result;
}

JobResult RunZarToXiso(const Job &job, JobState &state)
{
	JobResult result;
	const QString temporary = job.output + QStringLiteral(".extract.tmp");
	bool temporary_created = false;
	bool output_created = false;

	ZarExtractState extract;
	std::unique_ptr<ZArchiveReader> reader(ZArchiveReader::OpenFromFile(ToFsPath(job.input)));
	if (!reader)
	{
		result.error = QStringLiteral("The file is not a valid ZAR archive");
	}
	else if (!ZarVisit(*reader, std::string(), QString(), 0, extract, state))
	{
		result.error = extract.error;
	}
	else if (!QDir().mkdir(temporary))
	{
		result.error = QStringLiteral("Unable to create the temporary extraction folder: %1").arg(temporary);
	}
	else
	{
		temporary_created = true;
		state.total_bytes.store(std::max<unsigned long long>(1, extract.total));
		if (!ZarVisit(*reader, std::string(), temporary, 0, extract, state))
		{
			if (extract.canceled)
			{
				result.status = XDVDFS_CANCELLED;
				result.error = QStringLiteral("Conversion canceled by user");
			}
			else
			{
				result.error = extract.error;
			}
		}
		else
		{
			reader.reset();
			state.zar_phase.store(2);
			output_created = true;
			std::vector<unsigned char> diagnostic(kDiagnosticCapacity, 0);
			const std::string source = NativeUtf8(temporary);
			const std::string output = NativeUtf8(job.output);
			const int pack_status = xdvdfs_pack(source.c_str(), output.c_str(), diagnostic.data(), diagnostic.size());
			if (pack_status == XDVDFS_SUCCESS)
			{
				result.status = XDVDFS_SUCCESS;
			}
			else
			{
				result.error = DiagnosticText(diagnostic);
				if (result.error.isEmpty())
					result.error = QStringLiteral("Unable to build the XISO image (code %1)").arg(pack_status);
			}
		}
	}

	if (temporary_created)
	{
		std::error_code ignored;
		std::filesystem::remove_all(ToFsPath(temporary), ignored);
	}
	if (result.status != XDVDFS_SUCCESS && output_created)
		QFile::remove(job.output);
	return result;
}

// The wiiu library never overwrites and removes partial output itself.
JobResult RunWiiU(const Job &job, JobState &state)
{
	const wiiu::Progress progress = [&state](uint64_t done, uint64_t total) {
		state.total_bytes.store(std::max<unsigned long long>(1, total));
		state.zar_bytes.store(done);
		return !state.cancel_requested.load();
	};
	const std::filesystem::path input = ToFsPath(job.input);
	const std::filesystem::path output = ToFsPath(job.output);

	wiiu::Result status;
	switch (job.operation)
	{
	case Operation::WuaPack:
	{
		std::vector<std::filesystem::path> folders{input};
		for (const QString &folder : job.extra_inputs)
			folders.push_back(ToFsPath(folder));
		status = wiiu::PackWua(folders, output, progress);
		break;
	}
	case Operation::WuaUnpack: status = wiiu::UnpackWua(input, output, progress); break;
	case Operation::WudToWux: status = wiiu::CompressWud(input, output, progress); break;
	default: status = wiiu::DecompressWux(input, output, progress); break;
	}

	JobResult result;
	if (status.ok)
	{
		result.status = XDVDFS_SUCCESS;
	}
	else if (status.canceled)
	{
		result.status = XDVDFS_CANCELLED;
		result.error = QStringLiteral("Conversion canceled by user");
	}
	else
	{
		result.error = QString::fromStdString(status.error);
	}
	return result;
}
} // namespace

Tool ToolFor(Operation operation)
{
	switch (operation)
	{
	case Operation::CreateCd:
	case Operation::CreateDvd:
	case Operation::ExtractCd:
	case Operation::ExtractDvd:
	case Operation::ExtractCdToIso:
		return Tool::Chdman;
	case Operation::IsoToRvz:
	case Operation::RvzToIso:
	case Operation::IsoToWia:
	case Operation::WiaToIso:
	case Operation::IsoToGcz:
	case Operation::GczToIso:
	case Operation::WiiToIso:
		return Tool::Dolphin;
	case Operation::WuaPack:
	case Operation::WuaUnpack:
	case Operation::WudToWux:
	case Operation::WuxToWud:
		return Tool::WiiU;
	default:
		return Tool::Xdvdfs;
	}
}

QString OperationLabel(Operation operation)
{
	switch (operation)
	{
	case Operation::PackXiso: return QStringLiteral("ISO to XISO");
	case Operation::XisoToIso: return QStringLiteral("XISO to ISO");
	case Operation::UnpackXiso: return QStringLiteral("XISO to folder");
	case Operation::IsoToZar: return QStringLiteral("ISO to ZAR");
	case Operation::ZarToXiso: return QStringLiteral("ZAR to XISO");
	case Operation::CreateCd: return QStringLiteral("Create CD CHD");
	case Operation::CreateDvd: return QStringLiteral("Create DVD CHD");
	case Operation::ExtractCd: return QStringLiteral("Extract CD");
	case Operation::ExtractDvd: return QStringLiteral("Extract DVD");
	case Operation::ExtractCdToIso: return QStringLiteral("Extract CD to ISO");
	case Operation::IsoToRvz: return QStringLiteral("ISO to RVZ");
	case Operation::RvzToIso: return QStringLiteral("RVZ to ISO");
	case Operation::IsoToWia: return QStringLiteral("ISO to WIA");
	case Operation::WiaToIso: return QStringLiteral("WIA to ISO");
	case Operation::IsoToGcz: return QStringLiteral("ISO to GCZ");
	case Operation::GczToIso: return QStringLiteral("GCZ to ISO");
	case Operation::WiiToIso: return QStringLiteral("WBFS/NFS to ISO");
	case Operation::WuaPack: return QStringLiteral("Folders to WUA");
	case Operation::WuaUnpack: return QStringLiteral("WUA to folders");
	case Operation::WudToWux: return QStringLiteral("WUD to WUX");
	case Operation::WuxToWud: return QStringLiteral("WUX to WUD");
	}
	return QString();
}

QString StartText(Operation operation)
{
	switch (operation)
	{
	case Operation::PackXiso: return QStringLiteral("Creating XISO...");
	case Operation::XisoToIso: return QStringLiteral("Converting XISO to ISO...");
	case Operation::UnpackXiso: return QStringLiteral("Extracting XISO...");
	case Operation::IsoToZar: return QStringLiteral("Compressing Xbox 360 ISO to ZAR...");
	case Operation::ZarToXiso: return QStringLiteral("Converting ZAR to XISO...");
	case Operation::CreateCd: return QStringLiteral("Creating CD CHD...");
	case Operation::CreateDvd: return QStringLiteral("Creating DVD CHD...");
	case Operation::ExtractCd: return QStringLiteral("Extracting CD...");
	case Operation::ExtractDvd: return QStringLiteral("Extracting DVD...");
	case Operation::ExtractCdToIso: return QStringLiteral("Extracting CD to ISO...");
	case Operation::IsoToRvz: return QStringLiteral("Compressing GameCube/Wii ISO to RVZ...");
	case Operation::IsoToWia: return QStringLiteral("Compressing GameCube/Wii ISO to WIA...");
	case Operation::IsoToGcz: return QStringLiteral("Compressing GameCube/Wii ISO to GCZ...");
	case Operation::RvzToIso:
	case Operation::WiaToIso:
	case Operation::GczToIso:
	case Operation::WiiToIso: return QStringLiteral("Converting GameCube/Wii disc image to ISO...");
	case Operation::WuaPack: return QStringLiteral("Packing Wii U title folders into WUA...");
	case Operation::WuaUnpack: return QStringLiteral("Extracting WUA...");
	case Operation::WudToWux: return QStringLiteral("Compressing WUD to WUX...");
	case Operation::WuxToWud: return QStringLiteral("Restoring WUD from WUX...");
	}
	return QString();
}

bool DolphinAvailable()
{
#ifdef EMUCOMPRESS_WITH_DOLPHIN
	return true;
#else
	return false;
#endif
}

QString CheckInput(Operation operation, const QString &input)
{
	const QString label = OperationLabel(operation);
	const bool gamecube = EndsWith(input, ".iso") || EndsWith(input, ".gcm");
	switch (operation)
	{
	case Operation::PackXiso:
		// Folders are accepted. A .xiso.iso input would otherwise be packed into itself again.
		if (EndsWith(input, ".xiso.iso"))
			return label + QStringLiteral(" requires a standard .iso input or a folder.");
		break;
	case Operation::UnpackXiso:
	case Operation::XisoToIso:
		if (!EndsWith(input, ".xiso.iso"))
			return label + QStringLiteral(" requires a .xiso.iso input.");
		break;
	case Operation::CreateCd:
		if (!EndsWith(input, ".cue") && !EndsWith(input, ".gdi") && !EndsWith(input, ".iso"))
			return label + QStringLiteral(" requires a .cue, .gdi, or .iso input.");
		break;
	case Operation::CreateDvd:
		if (!EndsWith(input, ".iso"))
			return label + QStringLiteral(" requires an .iso input.");
		break;
	case Operation::ExtractCd:
	case Operation::ExtractDvd:
	case Operation::ExtractCdToIso:
		if (!EndsWith(input, ".chd"))
			return label + QStringLiteral(" requires a .chd input.");
		break;
	case Operation::IsoToRvz:
	case Operation::IsoToWia:
	case Operation::IsoToGcz:
		if (!gamecube)
			return label + QStringLiteral(" requires a GameCube/Wii .iso or .gcm input.");
		break;
	case Operation::RvzToIso:
		if (!EndsWith(input, ".rvz"))
			return label + QStringLiteral(" requires a .rvz input.");
		break;
	case Operation::WiaToIso:
		if (!EndsWith(input, ".wia"))
			return label + QStringLiteral(" requires a .wia input.");
		break;
	case Operation::GczToIso:
		if (!EndsWith(input, ".gcz"))
			return label + QStringLiteral(" requires a .gcz input.");
		break;
	case Operation::IsoToZar:
		if (!EndsWith(input, ".iso"))
			return label + QStringLiteral(" requires an Xbox 360 .iso input.");
		break;
	case Operation::ZarToXiso:
		if (!EndsWith(input, ".zar"))
			return label + QStringLiteral(" requires a .zar input.");
		break;
	case Operation::WiiToIso:
		if (!EndsWith(input, ".wbfs") && !EndsWith(input, ".ciso") && !IsNfs(input))
			return label + QStringLiteral(" requires a .wbfs, .ciso or hif_000000.nfs input.");
		break;
	case Operation::WuaPack:
		if (!QFileInfo(input).isDir())
			return label + QStringLiteral(" requires title folders with code, content and meta.");
		break;
	case Operation::WuaUnpack:
		if (!EndsWith(input, ".wua"))
			return label + QStringLiteral(" requires a .wua input.");
		break;
	case Operation::WudToWux:
		if (!EndsWith(input, ".wud"))
			return label + QStringLiteral(" requires a .wud input.");
		break;
	case Operation::WuxToWud:
		if (!EndsWith(input, ".wux"))
			return label + QStringLiteral(" requires a .wux input.");
		break;
	}
	return QString();
}

QString OutputFor(Operation operation, const QString &input, const QString &output_directory)
{
	QString output;
	switch (operation)
	{
	case Operation::PackXiso: output = input + QStringLiteral(".xiso.iso"); break;
	case Operation::UnpackXiso: output = input.chopped(9); break;
	case Operation::XisoToIso: output = StandardIsoPathForXiso(input); break;
	case Operation::IsoToZar:
		output = ReplaceExtension(EndsWith(input, ".xiso.iso") ? StandardIsoPathForXiso(input) : input, "zar");
		break;
	case Operation::ZarToXiso: output = ReplaceExtension(input, "xiso.iso"); break;
	case Operation::CreateCd:
	case Operation::CreateDvd: output = ReplaceExtension(input, "chd"); break;
	case Operation::ExtractCd: output = ReplaceExtension(input, "cue"); break;
	case Operation::IsoToRvz: output = ReplaceExtension(input, "rvz"); break;
	case Operation::IsoToWia: output = ReplaceExtension(input, "wia"); break;
	case Operation::IsoToGcz: output = ReplaceExtension(input, "gcz"); break;
	case Operation::ExtractDvd:
	case Operation::ExtractCdToIso:
	case Operation::RvzToIso:
	case Operation::WiaToIso:
	case Operation::GczToIso: output = ReplaceExtension(input, "iso"); break;
	case Operation::WiiToIso:
	{
		if (!IsNfs(input))
		{
			output = ReplaceExtension(input, "iso");
			break;
		}
		// Name the ISO after the title folder that holds the content folder.
		QDir title = QFileInfo(input).absoluteDir();
		title.cdUp();
		output = title.absolutePath() + QStringLiteral(".iso");
		break;
	}
	case Operation::WuaPack: output = input + QStringLiteral(".wua"); break;
	case Operation::WuaUnpack: output = input.chopped(4); break;
	case Operation::WudToWux: output = ReplaceExtension(input, "wux"); break;
	case Operation::WuxToWud: output = ReplaceExtension(input, "wud"); break;
	}
	return InDirectory(output, output_directory);
}

bool OutputMustNotExist(Operation operation)
{
	return ToolFor(operation) == Tool::Dolphin || ToolFor(operation) == Tool::WiiU || operation == Operation::IsoToZar ||
		operation == Operation::ZarToXiso;
}

unsigned long long PathSize(const QString &path)
{
	const QFileInfo info(path);
	if (!info.isDir())
		return info.isFile() ? static_cast<unsigned long long>(info.size()) : 0;

	unsigned long long total = 0;
	QDirIterator files(path, QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
	while (files.hasNext())
	{
		files.next();
		total += static_cast<unsigned long long>(files.fileInfo().size());
	}
	return total;
}

unsigned long long ExpectedTotalBytes(const Job &job)
{
	if (ToolFor(job.operation) == Tool::WiiU)
		return 1; // reported by the conversion itself
	const unsigned long long size = PathSize(job.input);
	if (job.operation == Operation::XisoToIso)
		return std::max(kDualLayerDvdImageSize, size);
	return std::max<unsigned long long>(1, size);
}

JobResult RunJob(const Job &job, JobState &state)
{
	try
	{
		if (job.operation == Operation::IsoToZar)
			return RunIsoToZar(job, state);
		if (job.operation == Operation::ZarToXiso)
			return RunZarToXiso(job, state);
		switch (ToolFor(job.operation))
		{
		case Tool::Chdman: return RunChdman(job);
		case Tool::Dolphin: return RunDolphin(job, state);
		case Tool::WiiU: return RunWiiU(job, state);
		default: return RunXdvdfs(job);
		}
	}
	catch (const std::exception &exception)
	{
		JobResult result;
		result.error = QStringLiteral("Conversion failed: %1").arg(QString::fromLocal8Bit(exception.what()));
		return result;
	}
	catch (...)
	{
		JobResult result;
		result.error = QStringLiteral("Conversion failed with an unexpected error");
		return result;
	}
}
} // namespace emu

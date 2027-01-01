// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Conversion logic of the Qt GUI. It mirrors the Win32 GUI (build\emucompress_gui.cpp)
// and links chdman, xdvdfs, ZArchive and DolphinRVZ directly. No widgets here.

#pragma once

#include <QString>
#include <QStringList>

#include <atomic>

namespace emu
{
enum class Operation
{
	PackXiso,
	XisoToIso,
	UnpackXiso,
	IsoToZar,
	ZarToXiso,
	CreateCd,
	CreateDvd,
	ExtractCd,
	ExtractDvd,
	ExtractCdToIso,
	IsoToRvz,
	RvzToIso,
	IsoToWia,
	WiaToIso,
	IsoToGcz,
	GczToIso,
	WiiToIso, // WBFS, CISO or NFS
	WuaPack,
	WuaUnpack,
	WudToWux,
	WuxToWud
};

enum class Tool
{
	Xdvdfs,
	Chdman,
	Dolphin,
	WiiU
};

// Shared between the worker thread and the UI thread while a job runs.
struct JobState
{
	std::atomic<bool> cancel_requested{false};
	std::atomic<unsigned long long> total_bytes{1};
	std::atomic<unsigned long long> zar_bytes{0};
	std::atomic<int> zar_phase{1};
	std::atomic<int> dolphin_percent{0};
};

struct JobResult
{
	int status = 2; // xdvdfs_status values; 2 is XDVDFS_OPERATION_FAILED
	QString error;
	QString notice;
	unsigned int dolphin_notes = 0;
};

// Paths use '/' separators; they are converted to native form for the libraries.
struct Job
{
	Operation operation = Operation::PackXiso;
	QString input;
	QString output;
	QStringList extra_inputs; // further title folders for WuaPack
};

constexpr unsigned int kDolphinNoteNkit = 1;
constexpr unsigned int kDolphinNoteWiiGcz = 2;

Tool ToolFor(Operation operation);
QString OperationLabel(Operation operation);
QString StartText(Operation operation);
bool DolphinAvailable();

// Returns an empty string when the input suits the operation, otherwise the message to show.
QString CheckInput(Operation operation, const QString &input);
QString OutputFor(Operation operation, const QString &input, const QString &output_directory);
bool OutputMustNotExist(Operation operation);

unsigned long long PathSize(const QString &path);
unsigned long long ExpectedTotalBytes(const Job &job);

// Blocking; run it on a worker thread.
JobResult RunJob(const Job &job, JobState &state);
} // namespace emu

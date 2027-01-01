// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "main_window.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStandardPaths>
#include <QDateTime>
#include <QStyle>
#include <QTimeZone>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using emu::Operation;
using emu::Tool;

namespace
{
const char *kIdleStatus = "Choose or drag a supported file or folder here";

QString Version()
{
	return QStringLiteral(EMUCOMPRESS_VERSION_STRING);
}

// Rich text makes Qt wrap long tooltips.
QString WrappedToolTip(const QString &text)
{
	return QStringLiteral("<p>%1</p>").arg(text.toHtmlEscaped());
}

QString Native(const QString &path)
{
	return QDir::toNativeSeparators(path);
}

QString TooltipFor(Operation operation)
{
	switch (operation)
	{
	case Operation::PackXiso:
		return QStringLiteral("Convert a standard Xbox ISO (or a folder) into a compact XISO. The result is saved as "
			"the input name plus .xiso.iso.");
	case Operation::XisoToIso:
		return QStringLiteral("Convert a .xiso.iso image back into a standard ISO, padded to the size of a "
			"dual-layer DVD.");
	case Operation::UnpackXiso:
		return QStringLiteral("Extract all files from a .xiso.iso image into a folder.");
	case Operation::IsoToZar:
		return QStringLiteral("Compress an Xbox 360 .iso (any XGD layout) into a .zar archive that Xenia can load "
			"directly. ZAR keeps the files, not the image: it can be converted back with ZAR to XISO, but the result "
			"is not byte-identical to the original. This can be cancelled while running.");
	case Operation::ZarToXiso:
		return QStringLiteral("Rebuild a .zar archive as a .xiso.iso image. All files are restored, but the image is "
			"not byte-identical to the ISO the archive was made from. Needs temporary disk space for the extracted "
			"files.");
	case Operation::CreateCd:
		return QStringLiteral("Compress a CD image (.cue, .gdi or .iso) into a CHD file.");
	case Operation::CreateDvd:
		return QStringLiteral("Compress a DVD .iso image into a CHD file.");
	case Operation::ExtractCd:
		return QStringLiteral("Extract a CD .chd file back to a .cue sheet with its data files.");
	case Operation::ExtractDvd:
		return QStringLiteral("Extract a DVD .chd file back to a single .iso image.");
	case Operation::ExtractCdToIso:
		return QStringLiteral("Extract a CD .chd file to a single .iso image. The temporary .cue sheet is removed "
			"afterwards.");
	case Operation::IsoToRvz:
		return QStringLiteral("Compress a GameCube or Wii .iso or .gcm image into a space-saving .rvz file. This can "
			"be cancelled while running.");
	case Operation::RvzToIso:
		return QStringLiteral("Restore a GameCube or Wii .rvz file to a full .iso image.");
	case Operation::IsoToWia:
		return QStringLiteral("Compress a GameCube or Wii .iso or .gcm image into a .wia file (older Dolphin format; "
			"RVZ compresses better). Designed to be lossless, but not guaranteed for scrubbed or NKit images. You are "
			"asked to confirm first.");
	case Operation::WiaToIso:
		return QStringLiteral("Restore a GameCube or Wii .wia file to a full .iso image.");
	case Operation::IsoToGcz:
		return QStringLiteral("Compress a GameCube or Wii .iso or .gcm image into a .gcz file. Works well for "
			"GameCube; saves little on Wii discs. Designed to be lossless, but not guaranteed for scrubbed or NKit "
			"images. You are asked to confirm first.");
	case Operation::GczToIso:
		return QStringLiteral("Restore a GameCube or Wii .gcz file to a full .iso image.");
	case Operation::WiiToIso:
		return QStringLiteral("Convert a Wii .wbfs or .ciso image, or the Wii disc inside a Wii U eShop title "
			"(content\\hif_000000.nfs), to a .iso that can then be compressed to RVZ. NFS needs the title's "
			"code\\htk.bin.");
	case Operation::WuaPack:
		return QStringLiteral("Pack extracted Wii U title folders (game, update and DLC with code, content and meta) "
			"into one compressed .wua file for Cemu.");
	case Operation::WuaUnpack:
		return QStringLiteral("Extract the title folders of a .wua file.");
	case Operation::WudToWux:
		return QStringLiteral("Compress a Wii U disc image (.wud) to .wux. Lossless and verified after writing.");
	case Operation::WuxToWud:
		return QStringLiteral("Restore the original .wud disc image from a .wux file.");
	}
	return QString();
}

QString FormatBytes(unsigned long long bytes)
{
	static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
	double value = static_cast<double>(bytes);
	int unit = 0;
	while (value >= 1024.0 && unit < 4)
	{
		value /= 1024.0;
		++unit;
	}
	return QStringLiteral("%1 %2").arg(value, 0, 'f', unit == 0 ? 0 : 2).arg(QLatin1String(units[unit]));
}

QString FormatEta(unsigned long long completed, unsigned long long total, qint64 elapsed_ms)
{
	if (completed == 0 || total == 0 || elapsed_ms <= 0)
		return QStringLiteral("ETA: calculating...");

	const double bytes_per_second = static_cast<double>(completed) * 1000.0 / static_cast<double>(elapsed_ms);
	const auto remaining = static_cast<unsigned long long>(
		static_cast<double>(total - std::min(completed, total)) / bytes_per_second + 0.5);
	return QStringLiteral("ETA: %1:%2").arg(remaining / 60).arg(remaining % 60, 2, 10, QLatin1Char('0'));
}

QString JsonString(const QString &text)
{
	static constexpr char hex[] = "0123456789abcdef";
	QString quoted = QStringLiteral("\"");
	for (const QChar c : text)
	{
		switch (c.unicode())
		{
		case '"': quoted += QStringLiteral("\\\""); break;
		case '\\': quoted += QStringLiteral("\\\\"); break;
		case '\n': quoted += QStringLiteral("\\n"); break;
		case '\r': quoted += QStringLiteral("\\r"); break;
		case '\t': quoted += QStringLiteral("\\t"); break;
		default:
			if (c.unicode() < 0x20)
			{
				quoted += QStringLiteral("\\u00");
				quoted += QLatin1Char(hex[c.unicode() >> 4]);
				quoted += QLatin1Char(hex[c.unicode() & 0xF]);
			}
			else
			{
				quoted += c;
			}
			break;
		}
	}
	quoted += QLatin1Char('"');
	return quoted;
}

bool AllFolders(const QStringList &paths)
{
	return std::all_of(paths.begin(), paths.end(), [](const QString &path) { return QFileInfo(path).isDir(); });
}

QString UtcTimestamp()
{
	return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
}
} // namespace

void ElidedLabel::SetFullText(const QString &text)
{
	full_text_ = text;
	setToolTip(text);
	Elide();
}

void ElidedLabel::resizeEvent(QResizeEvent *event)
{
	QLabel::resizeEvent(event);
	Elide();
}

void ElidedLabel::Elide()
{
	setText(fontMetrics().elidedText(full_text_, Qt::ElideMiddle, width()));
}

MainWindow::MainWindow(QWidget *parent) : QWidget(parent)
{
	setWindowTitle(QStringLiteral("emucompress ") + Version());
	setAcceptDrops(true);

	auto *content = new QWidget;
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(20, 18, 20, 18);
	layout->setSpacing(14);

	// Header
	auto *header = new QHBoxLayout;
	auto *titles = new QVBoxLayout;
	auto *title = new QLabel(QStringLiteral("emucompress"));
	QFont title_font = title->font();
	title_font.setPointSizeF(title_font.pointSizeF() * 2.0);
	title_font.setBold(true);
	title->setFont(title_font);
	titles->addWidget(title);
	titles->addWidget(new QLabel(QStringLiteral(
		"Convert and extract Xbox, Xbox 360 ZAR, CHD, GameCube/Wii and Wii U images")));
	header->addLayout(titles, 1);
	logging_button_ = CreateButton(QStringLiteral("Logging: off"), QStringLiteral(
		"Append a record of each started and finished operation to emucompress-log.jsonl next to the program "
		"(one JSON object per line, plain UTF-8). Off by default and reset when the program restarts."));
	auto *readme = CreateButton(QStringLiteral("README"),
		QStringLiteral("Open the README with usage notes."));
	auto *about = CreateButton(QStringLiteral("About"), QStringLiteral("Show a short description of emucompress."));
	for (QPushButton *button : {logging_button_, readme, about})
		header->addWidget(button, 0, Qt::AlignVCenter);
	layout->addLayout(header);

	// Drop zone
	drop_zone_ = new QFrame;
	drop_zone_->setObjectName(QStringLiteral("dropZone"));
	auto *drop_layout = new QHBoxLayout(drop_zone_);
	drop_layout->setContentsMargins(20, 14, 20, 14);
	auto *drop_icon = new QLabel;
	drop_icon->setPixmap(style()->standardIcon(QStyle::SP_DriveDVDIcon).pixmap(40, 40));
	drop_layout->addWidget(drop_icon);
	auto *drop_text = new QVBoxLayout;
	drop_title_ = new QLabel;
	drop_title_->setTextFormat(Qt::PlainText);
	QFont card_font = drop_title_->font();
	card_font.setBold(true);
	card_font.setPointSizeF(card_font.pointSizeF() * 1.15);
	drop_title_->setFont(card_font);
	drop_detail_ = new ElidedLabel;
	drop_detail_->setTextFormat(Qt::PlainText);
	drop_text->addWidget(drop_title_);
	drop_text->addWidget(drop_detail_);
	drop_layout->addLayout(drop_text, 1);
	browse_button_ = CreateButton(QStringLiteral("Choose files..."), QStringLiteral(
		"Select one or more disc image files. Choosing several lets you run the same operation on all of them as a "
		"batch. You can also drop a single file onto the window."));
	browse_button_->setDefault(true);
	drop_layout->addWidget(browse_button_);
	folder_button_ = CreateButton(QStringLiteral("Choose folder..."), QStringLiteral(
		"Select a folder as input, for ISO to XISO or Folders to WUA."));
	drop_layout->addWidget(folder_button_);
	layout->addWidget(drop_zone_);

	folders_[static_cast<size_t>(Tool::Xdvdfs)].display_name = QStringLiteral("XDVDFS");
	folders_[static_cast<size_t>(Tool::Chdman)].display_name = QStringLiteral("CHDMAN");
	folders_[static_cast<size_t>(Tool::Dolphin)].display_name = QStringLiteral("GameCube/Wii");
	folders_[static_cast<size_t>(Tool::WiiU)].display_name = QStringLiteral("Wii U");
	AddCard(layout, QStringLiteral("CD / DVD"), QStringLiteral("CHDMAN \u00B7 CHD archives"), Tool::Chdman,
		{Operation::CreateCd, Operation::CreateDvd, Operation::ExtractCd, Operation::ExtractDvd,
			Operation::ExtractCdToIso});
	AddCard(layout, QStringLiteral("GameCube / Wii"), QStringLiteral("Dolphin \u00B7 ISO, RVZ, WIA, GCZ, WBFS and NFS"),
		Tool::Dolphin,
		{Operation::IsoToRvz, Operation::RvzToIso, Operation::IsoToWia, Operation::WiaToIso, Operation::IsoToGcz,
			Operation::GczToIso, Operation::WiiToIso});
	AddCard(layout, QStringLiteral("Wii U"), QStringLiteral("WUA, WUD and WUX \u00B7 no keys needed"), Tool::WiiU,
		{Operation::WuaPack, Operation::WuaUnpack, Operation::WudToWux, Operation::WuxToWud});
	AddCard(layout, QStringLiteral("Xbox"), QStringLiteral("XDVDFS \u00B7 ISO, XISO and ZAR"), Tool::Xdvdfs,
		{Operation::PackXiso, Operation::XisoToIso, Operation::UnpackXiso, Operation::IsoToZar,
			Operation::ZarToXiso});

	// Status footer
	auto *footer = new QGroupBox;
	auto *footer_layout = new QGridLayout(footer);
	status_label_ = new QLabel;
	status_label_->setTextFormat(Qt::PlainText);
	status_label_->setWordWrap(true);
	status_label_->setTextInteractionFlags(Qt::TextSelectableByMouse);
	status_label_->setMinimumHeight(status_label_->fontMetrics().lineSpacing() * 2);
	cancel_button_ = CreateButton(QStringLiteral("Cancel operation"), QStringLiteral(
		"Stop the running job and skip the remaining files of a batch. ISO to ZAR, ZAR extraction, GameCube/Wii "
		"(Dolphin) and Wii U jobs stop right away; other Xbox and CHD jobs finish the current file first."));
	progress_bar_ = new QProgressBar;
	progress_bar_->setRange(0, 100);
	progress_bar_->setValue(0);
	progress_bar_->setTextVisible(false);
	footer_layout->addWidget(status_label_, 0, 0);
	footer_layout->addWidget(cancel_button_, 0, 1, Qt::AlignVCenter);
	footer_layout->addWidget(progress_bar_, 1, 0, 1, 2);
	footer_layout->setColumnStretch(0, 1);
	layout->addWidget(footer);
	layout->addStretch(1);

	auto *scroll = new QScrollArea;
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setWidget(content);
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->addWidget(scroll);

	connect(logging_button_, &QPushButton::clicked, this, &MainWindow::ToggleLogging);
	connect(readme, &QPushButton::clicked, this, &MainWindow::ShowReadme);
	connect(about, &QPushButton::clicked, this, &MainWindow::ShowAbout);
	connect(browse_button_, &QPushButton::clicked, this, &MainWindow::BrowseFiles);
	connect(folder_button_, &QPushButton::clicked, this, &MainWindow::BrowseFolder);
	connect(cancel_button_, &QPushButton::clicked, this, &MainWindow::RequestCancel);
	progress_timer_.setInterval(250);
	connect(&progress_timer_, &QTimer::timeout, this, &MainWindow::UpdateProgress);

	RefreshSelection();
	SetBusy(false);
	SetStatus(QLatin1String(kIdleStatus));

	const QSize wanted(std::max(940, content->sizeHint().width()), content->sizeHint().height() + 2);
	const QSize available = screen()->availableGeometry().size() - QSize(20, 40);
	setMinimumSize(std::min(720, available.width()), std::min(480, available.height()));
	resize(wanted.boundedTo(available));
}

MainWindow::~MainWindow()
{
	if (worker_.joinable())
		worker_.join();
}

QPushButton *MainWindow::CreateButton(const QString &text, const QString &tooltip)
{
	auto *button = new QPushButton(text);
	button->setToolTip(WrappedToolTip(tooltip));
	button->setAutoDefault(false);
	return button;
}

MainWindow::OutputFolder &MainWindow::FolderFor(Tool tool)
{
	return folders_[static_cast<size_t>(tool)];
}

void MainWindow::AddCard(QVBoxLayout *layout, const QString &title, const QString &caption, Tool tool,
	const QList<Operation> &operations)
{
	auto *card = new QGroupBox(title);
	auto *card_layout = new QVBoxLayout(card);

	auto *top = new QHBoxLayout;
	top->addWidget(new QLabel(caption));
	OutputFolder &folder = FolderFor(tool);
	folder.label = new ElidedLabel;
	folder.label->setTextFormat(Qt::PlainText);
	folder.label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	top->addWidget(folder.label, 1);
	const QString folder_tip = QStringLiteral(
		"Choose the folder where results from this tool are saved. By default they are written next to the input "
		"file.");
	folder.change = CreateButton(QStringLiteral("Change..."), folder_tip);
	folder.reset = CreateButton(QStringLiteral("Reset"),
		QStringLiteral("Go back to saving results next to the input file."));
	top->addWidget(folder.change);
	top->addWidget(folder.reset);
	card_layout->addLayout(top);

	auto *buttons = new QHBoxLayout;
	for (const Operation operation : operations)
	{
		QPushButton *button = CreateButton(emu::OperationLabel(operation), TooltipFor(operation));
		button->setObjectName(emu::OperationLabel(operation));
		if (tool == Tool::Dolphin && !emu::DolphinAvailable())
		{
			button->setToolTip(WrappedToolTip(QStringLiteral(
				"This build has no Dolphin support (configure with -DEMUCOMPRESS_BUILD_DOLPHIN=ON).")));
		}
		connect(button, &QPushButton::clicked, this, [this, operation] { BeginOperation(operation); });
		buttons->addWidget(button);
		button->setProperty("needsDolphin", tool == Tool::Dolphin);
		operation_buttons_.append(button);
	}
	buttons->addStretch(1);
	card_layout->addLayout(buttons);
	layout->addWidget(card);

	connect(folder.change, &QPushButton::clicked, this, [this, tool] { PickFolder(tool); });
	connect(folder.reset, &QPushButton::clicked, this, [this, tool] {
		FolderFor(tool).directory.clear();
		RefreshFolders();
		SetStatus(QStringLiteral("Output folder reset: results are written next to the input file."));
	});
}

// ---------------------------------------------------------------------------
// Selection, folders and status
// ---------------------------------------------------------------------------

void MainWindow::SetSelection(const QStringList &files)
{
	selected_files_ = files;
	RefreshSelection();
}

void MainWindow::RefreshSelection()
{
	unsigned long long bytes = 0;
	for (const QString &path : selected_files_)
		bytes += static_cast<unsigned long long>(QFileInfo(path).isFile() ? QFileInfo(path).size() : 0);

	if (selected_files_.isEmpty())
	{
		drop_title_->setText(QStringLiteral("Drop a disc image or folder here"));
		drop_detail_->SetFullText(QStringLiteral("ISO, GCM, XISO, CUE/GDI, CHD, ZAR, RVZ, WIA, GCZ, WBFS, CISO, NFS, "
			"WUA, WUD and WUX are supported. Drop one file, or choose several for a batch."));
	}
	else if (selected_files_.size() > 1 && AllFolders(selected_files_))
	{
		drop_title_->setText(QStringLiteral("%1 folders selected").arg(selected_files_.size()));
		QStringList names;
		for (const QString &path : selected_files_)
			names.append(QFileInfo(path).fileName());
		drop_detail_->SetFullText(names.join(QStringLiteral(", ")));
	}
	else if (selected_files_.size() == 1)
	{
		const QFileInfo info(selected_files_.front());
		drop_title_->setText(info.fileName());
		drop_detail_->SetFullText((info.isDir() ? QStringLiteral("Folder") : FormatBytes(bytes)) +
			QStringLiteral("   \u00B7   ") + Native(info.absolutePath()));
	}
	else
	{
		drop_title_->setText(QStringLiteral("%1 files selected").arg(selected_files_.size()));
		QString detail = FormatBytes(bytes) + QStringLiteral("   \u00B7   ") +
			QFileInfo(selected_files_[0]).fileName() + QStringLiteral(", ") + QFileInfo(selected_files_[1]).fileName();
		if (selected_files_.size() > 2)
			detail += QStringLiteral(" and %1 more").arg(selected_files_.size() - 2);
		drop_detail_->SetFullText(detail);
	}

	drop_zone_->setStyleSheet(QStringLiteral(
		"QFrame#dropZone { border: 2px %1 palette(highlight); border-radius: 10px; }")
		.arg(selected_files_.isEmpty() ? QStringLiteral("dashed") : QStringLiteral("solid")));
}

void MainWindow::RefreshFolders()
{
	const bool busy = job_.has_value() || batch_running_;
	for (OutputFolder &folder : folders_)
	{
		folder.label->SetFullText(folder.directory.isEmpty()
			? QStringLiteral("Output: next to the input file")
			: QStringLiteral("Output: ") + Native(folder.directory));
		folder.change->setEnabled(!busy);
		folder.reset->setEnabled(!busy && !folder.directory.isEmpty());
	}
}

void MainWindow::SetBusy(bool busy)
{
	browse_button_->setEnabled(!busy);
	folder_button_->setEnabled(!busy);
	for (QPushButton *button : operation_buttons_)
		button->setEnabled(!busy && (emu::DolphinAvailable() || !button->property("needsDolphin").toBool()));
	cancel_button_->setEnabled(busy);
	RefreshFolders();
}

void MainWindow::SetStatus(const QString &text)
{
	if (text == last_status_)
		return;
	last_status_ = text;

	const bool dark = palette().color(QPalette::Window).lightness() < 128;
	QString color;
	if (text.startsWith(QLatin1String("Completed")) || text.startsWith(QLatin1String("Batch complete")))
		color = dark ? QStringLiteral("#58cc80") : QStringLiteral("#16803c");
	else if (text.startsWith(QLatin1String("Conversion failed")) || text.startsWith(QLatin1String("Unable")) ||
		text.startsWith(QLatin1String("Output already exists")) || text.contains(QLatin1String(" requires ")))
		color = dark ? QStringLiteral("#ff7878") : QStringLiteral("#c82d2d");
	status_label_->setStyleSheet(color.isEmpty() ? QString() : QStringLiteral("color: %1;").arg(color));
	status_label_->setText(text);
}

void MainWindow::BrowseFiles()
{
	const QString start = selected_files_.isEmpty() ? QString() : QFileInfo(selected_files_.front()).absolutePath();
	const QStringList files = QFileDialog::getOpenFileNames(this, QStringLiteral("Choose files"), start,
		QStringLiteral(
				"Disc images (*.iso *.gcm *.cue *.gdi *.chd *.zar *.rvz *.wia *.gcz *.wbfs *.ciso *.nfs *.wua *.wud *.wux)"
				";;All files (*)"));
	if (files.isEmpty())
		return;
	SetSelection(files);
	SetStatus(QStringLiteral("%1 file(s) selected. Choose an operation.").arg(files.size()));
}

// File dialogs open folders instead of selecting them, so folder inputs need their own dialog.
void MainWindow::BrowseFolder()
{
	const QString start = selected_files_.isEmpty() ? QString() : QFileInfo(selected_files_.front()).absolutePath();
	const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Choose input folder"), start);
	if (folder.isEmpty())
		return;
	SetSelection({folder});
	SetStatus(QStringLiteral("Selected: ") + Native(folder) + QStringLiteral(". Choose an operation."));
}

void MainWindow::PickFolder(Tool tool)
{
	OutputFolder &folder = FolderFor(tool);
	const QString selected = QFileDialog::getExistingDirectory(this, QStringLiteral("Choose output folder"),
		folder.directory);
	if (selected.isEmpty())
		return;
	folder.directory = selected;
	RefreshFolders();
	SetStatus(folder.display_name + QStringLiteral(" output folder: ") + Native(selected));
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
	if (event->mimeData()->hasUrls())
		event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
	const QList<QUrl> urls = event->mimeData()->urls();
	if (urls.isEmpty() || !urls.first().isLocalFile())
		return;
	event->acceptProposedAction();
	if (job_.has_value() || batch_running_)
	{
		SetStatus(QStringLiteral("A conversion is already running."));
		return;
	}
	const QString path = urls.first().toLocalFile();
	QStringList paths;
	for (const QUrl &url : urls)
		paths.append(url.toLocalFile());
	// Several folders (game, update, DLC) can be packed into one WUA.
	if (paths.size() > 1 && AllFolders(paths))
	{
		SetSelection(paths);
		SetStatus(QStringLiteral("%1 folders selected. Choose an operation.").arg(paths.size()));
		return;
	}
	SetSelection({path});
	SetStatus(QStringLiteral("Selected: ") + Native(path) + QStringLiteral(". Choose an operation."));
}

// ---------------------------------------------------------------------------
// Operations and batches
// ---------------------------------------------------------------------------

bool MainWindow::ConfirmFidelity(Operation operation)
{
	QString title;
	QString message;
	if (operation == Operation::IsoToZar || operation == Operation::ZarToXiso)
	{
		const bool to_zar = operation == Operation::IsoToZar;
		title = to_zar ? QStringLiteral("Convert ISO to ZAR") : QStringLiteral("Convert ZAR to XISO");
		message = to_zar
			? QStringLiteral("ZAR keeps the files of the disc, not the disc image itself.\n\n"
				"\u2022 The conversion is reversible: ZAR to XISO restores every file.\n"
				"\u2022 The restored image will NOT be byte-identical to the original ISO "
				"(padding, video partition, sector layout and security data are not kept).\n"
				"\u2022 ZAR is meant for Xbox 360 titles and Xenia; original Xbox games are not supported.\n\n"
				"Continue?")
			: QStringLiteral("This builds a new XISO from the files stored in the ZAR archive.\n\n"
				"\u2022 All files are restored, so the conversion is reversible in content.\n"
				"\u2022 The image will NOT be byte-identical to the original ISO that the ZAR was made from.\n"
				"\u2022 The files are first extracted to a temporary folder next to the output, "
				"so free disk space for the full game is required while it runs.\n\n"
				"Continue?");
	}
	else
	{
		const bool to_wia = operation == Operation::IsoToWia;
		const QString format = to_wia ? QStringLiteral("WIA") : QStringLiteral("GCZ");
		title = QStringLiteral("Convert ISO to ") + format;
		message = QStringLiteral("Converting to %1 is designed to be lossless: converting the file back to ISO "
			"restores the original image bit for bit when the source is an unmodified, full disc dump.\n\n"
			"This is NOT guaranteed in every case:\n"
			"\u2022 Scrubbed or trimmed images, and NKit images, no longer contain the complete original disc. "
			"They are stored as they are and the removed data cannot be brought back.\n"
			"\u2022 WBFS and CISO inputs are not accepted; convert them to a plain ISO first.\n").arg(format);
		message += to_wia
			? QStringLiteral("\u2022 WIA is the older Dolphin format. RVZ compresses better and is the better choice "
				"unless you need WIA for compatibility with other tools.\n")
			: QStringLiteral("\u2022 GCZ saves little space on Wii discs because their data is encrypted. "
				"It is mainly useful for GameCube images.\n"
				"\u2022 Very old Dolphin versions (before 5.0-11893) may refuse some GCZ files.\n");
		message += QStringLiteral("\nThe round trip was verified on a GameCube image only. Continue?");
	}
	return QMessageBox::information(this, title, message, QMessageBox::Ok | QMessageBox::Cancel,
		QMessageBox::Ok) == QMessageBox::Ok;
}

// One WUA holds several title folders, so they are collected in a list first.
bool MainWindow::ChooseTitleFolders()
{
	QDialog dialog(this);
	dialog.setWindowTitle(emu::OperationLabel(Operation::WuaPack));
	auto *layout = new QVBoxLayout(&dialog);
	auto *hint = new QLabel(QStringLiteral(
		"Add the game folder and, if wanted, its update and DLC. Each folder holds code, content and meta."));
	hint->setWordWrap(true);
	layout->addWidget(hint);
	auto *list = new QListWidget;
	list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	for (const QString &path : selected_files_)
	{
		if (QFileInfo(path).isDir())
			list->addItem(Native(path));
	}
	layout->addWidget(list);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	auto *add = buttons->addButton(QStringLiteral("Add folder..."), QDialogButtonBox::ActionRole);
	auto *remove = buttons->addButton(QStringLiteral("Remove"), QDialogButtonBox::ActionRole);
	layout->addWidget(buttons);
	const auto update = [list, buttons] {
		buttons->button(QDialogButtonBox::Ok)->setEnabled(list->count() > 0);
	};
	connect(add, &QPushButton::clicked, &dialog, [&dialog, list, update] {
		const QString start = list->count() > 0
			? QFileInfo(list->item(list->count() - 1)->text()).absolutePath()
			: QString();
		const QString folder = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("Add title folder"), start);
		if (!folder.isEmpty() && list->findItems(Native(folder), Qt::MatchExactly).isEmpty())
			list->addItem(Native(folder));
		update();
	});
	connect(remove, &QPushButton::clicked, &dialog, [list, update] {
		qDeleteAll(list->selectedItems());
		update();
	});
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	update();
	dialog.resize(560, 320);
	if (dialog.exec() != QDialog::Accepted)
		return false;

	QStringList folders;
	for (int i = 0; i < list->count(); ++i)
		folders.append(QDir::fromNativeSeparators(list->item(i)->text()));
	SetSelection(folders);
	return true;
}

void MainWindow::BeginOperation(Operation operation)
{
	if (operation == Operation::WuaPack && !job_.has_value() && !batch_running_)
	{
		if (ChooseTitleFolders())
			DispatchOperation(operation, selected_files_.front());
		return;
	}
	if (selected_files_.isEmpty())
	{
		SetStatus(QStringLiteral("Choose or drop an input file or folder first."));
		return;
	}
	if (job_.has_value() || batch_running_)
	{
		SetStatus(QStringLiteral("A conversion is already running."));
		return;
	}

	const bool zar = operation == Operation::IsoToZar || operation == Operation::ZarToXiso;
	if ((zar || operation == Operation::IsoToWia || operation == Operation::IsoToGcz) && !ConfirmFidelity(operation))
	{
		SetStatus(zar ? QStringLiteral("ZAR conversion canceled.") : QStringLiteral("Conversion canceled."));
		return;
	}

	const QStringList inputs = selected_files_;
	if (inputs.size() == 1)
	{
		DispatchOperation(operation, inputs.front());
		return;
	}

	batch_inputs_ = inputs;
	batch_errors_.clear();
	batch_index_ = 0;
	batch_successes_ = 0;
	batch_stop_requested_ = false;
	batch_operation_ = operation;
	batch_running_ = true;
	StartNextBatchItem();
}

bool MainWindow::DispatchOperation(Operation operation, const QString &input)
{
	if (!StartOperation(operation, input))
		return false;
	LogStart(operation, operation == Operation::WuaPack ? selected_files_.join(QStringLiteral("; ")) : input);
	return true;
}

bool MainWindow::StartOperation(Operation operation, const QString &input)
{
	const QString error = emu::CheckInput(operation, input);
	if (!error.isEmpty())
	{
		SetStatus(error);
		return false;
	}

	emu::Job job;
	job.operation = operation;
	job.input = input;
	if (operation == Operation::WuaPack)
		job.extra_inputs = selected_files_.mid(1);
	job.output = emu::OutputFor(operation, input, FolderFor(emu::ToolFor(operation)).directory);
	if (emu::OutputMustNotExist(operation) && QFileInfo::exists(job.output))
	{
		SetStatus(QStringLiteral(
			"Output already exists; choose a different output folder or rename the existing file."));
		return false;
	}

	if (worker_.joinable())
		worker_.join();

	job_state_.cancel_requested.store(false);
	job_state_.total_bytes.store(emu::ExpectedTotalBytes(job));
	job_state_.zar_bytes.store(0);
	job_state_.zar_phase.store(1);
	job_state_.dolphin_percent.store(0);
	cancel_current_ = false;
	job_ = job;
	job_clock_.start();
	progress_bar_->setValue(0);
	SetStatus(emu::ToolFor(operation) == Tool::Dolphin
		? emu::StartText(operation)
		: emu::StartText(operation) + QStringLiteral(" ETA: calculating..."));
	SetBusy(true);
	progress_timer_.start();

	worker_ = std::thread([this, job] {
		const emu::JobResult result = emu::RunJob(job, job_state_);
		QMetaObject::invokeMethod(this, [this, result] { OnJobFinished(result); }, Qt::QueuedConnection);
	});
	return true;
}

void MainWindow::StartNextBatchItem()
{
	while (batch_running_ && !batch_stop_requested_ && batch_index_ < batch_inputs_.size())
	{
		const QString input = batch_inputs_.at(batch_index_);
		if (DispatchOperation(batch_operation_, input))
		{
			SetStatus(QStringLiteral("Processing file %1 of %2: %3")
				.arg(batch_index_ + 1).arg(batch_inputs_.size()).arg(Native(input)));
			return;
		}
		batch_errors_.append(Native(input) + QStringLiteral(": ") + last_status_);
		++batch_index_;
	}

	if (!batch_running_)
		return;

	batch_running_ = false;
	const bool stopped = batch_stop_requested_;
	const QString result = QStringLiteral("%1: %2 of %3 file(s) converted successfully.")
		.arg(stopped ? QStringLiteral("Batch stopped") : QStringLiteral("Batch complete"))
		.arg(batch_successes_)
		.arg(batch_inputs_.size());
	QString summary = result;
	const QStringList errors = batch_errors_;
	batch_inputs_.clear();
	batch_errors_.clear();
	SetBusy(false);
	SetStatus(result);

	if (!errors.isEmpty())
	{
		summary += QStringLiteral("\n\n");
		const qsizetype shown = std::min<qsizetype>(errors.size(), 8);
		for (qsizetype i = 0; i < shown; ++i)
			summary += errors.at(i) + QLatin1Char('\n');
		if (errors.size() > shown)
			summary += QStringLiteral("... and %1 more.").arg(errors.size() - shown);
	}
	QMessageBox box(errors.isEmpty() ? QMessageBox::Information : QMessageBox::Warning,
		QStringLiteral("Batch conversion"), summary, QMessageBox::Ok, this);
	box.setTextFormat(Qt::PlainText);
	box.exec();
}

// ---------------------------------------------------------------------------
// Progress, completion and cancellation
// ---------------------------------------------------------------------------

void MainWindow::UpdateProgress()
{
	if (!job_.has_value())
		return;

	const emu::Job &job = *job_;
	const qint64 elapsed = job_clock_.elapsed();
	const unsigned long long total_bytes = std::max<unsigned long long>(1, job_state_.total_bytes.load());

	if (emu::ToolFor(job.operation) == Tool::Dolphin)
	{
		const int percentage = job_state_.dolphin_percent.load();
		progress_bar_->setValue(percentage);
		if (!cancel_current_)
		{
			SetStatus(QStringLiteral("%1 %2%  %3").arg(emu::StartText(job.operation)).arg(percentage)
				.arg(FormatEta(total_bytes * static_cast<unsigned long long>(percentage) / 100, total_bytes, elapsed)));
		}
		return;
	}

	QString label = emu::StartText(job.operation);
	unsigned long long completed = 0;
	unsigned long long total = total_bytes;
	if (job.operation == Operation::IsoToZar || emu::ToolFor(job.operation) == Tool::WiiU)
	{
		completed = job_state_.zar_bytes.load();
	}
	else if (job.operation == Operation::ZarToXiso)
	{
		// Two phases of equal weight: extracting the archive, then building the XISO.
		total = total_bytes * 2;
		completed = job_state_.zar_bytes.load();
		if (job_state_.zar_phase.load() == 2)
		{
			completed = total_bytes + std::min(emu::PathSize(job.output), total_bytes);
			label = QStringLiteral("Building XISO from the extracted files...");
		}
		else
		{
			label = QStringLiteral("Extracting ZAR archive...");
		}
	}
	else
	{
		completed = emu::PathSize(job.output);
	}
	const int percentage = static_cast<int>(std::min<unsigned long long>(99, std::min(completed, total) * 100 / total));
	progress_bar_->setValue(percentage);
	// Keep the cancellation message visible while the job winds down.
	if (!cancel_current_)
		SetStatus(QStringLiteral("%1 %2%  %3").arg(label).arg(percentage).arg(FormatEta(completed, total, elapsed)));
}

void MainWindow::OnJobFinished(const emu::JobResult &result)
{
	progress_timer_.stop();
	if (worker_.joinable())
		worker_.join();
	const emu::Job job = *job_;

	const bool canceled = result.status == 4 ||
		(cancel_current_ && emu::ToolFor(job.operation) == Tool::Dolphin && result.status != 0);
	if (result.status == 0)
	{
		if (batch_running_)
			++batch_successes_;
		progress_bar_->setValue(100);
		QString completion = cancel_current_
			? QStringLiteral("Current operation finished after cancellation was requested.")
			: QStringLiteral("Completed: ") + Native(job.output);
		if (!cancel_current_ && (job.operation == Operation::IsoToZar || job.operation == Operation::ZarToXiso))
		{
			completion += job.operation == Operation::IsoToZar
				? QStringLiteral(" - reversible via ZAR to XISO, but not byte-identical to the original ISO.")
				: QStringLiteral(" - all files restored; not byte-identical to the original ISO.");
			if (!result.notice.isEmpty())
				completion += QLatin1Char(' ') + result.notice;
		}
		if (!cancel_current_ && emu::ToolFor(job.operation) == Tool::Dolphin)
		{
			const bool nkit = (result.dolphin_notes & emu::kDolphinNoteNkit) != 0;
			if (job.operation == Operation::IsoToWia || job.operation == Operation::IsoToGcz)
			{
				completion += QStringLiteral(" - converting it back to ISO restores the original image");
				completion += nkit
					? QStringLiteral(", but this source is an NKit image, so the original disc cannot be fully restored.")
					: QStringLiteral(" (scrubbed or trimmed sources are restored as they were stored).");
				if ((result.dolphin_notes & emu::kDolphinNoteWiiGcz) != 0)
					completion += QStringLiteral(" Note: GCZ saves very little space on Wii discs; RVZ compresses better.");
			}
			else if (job.operation == Operation::WiiToIso)
			{
				completion += QStringLiteral(" - WBFS, CISO and NFS do not store the exact size or all unused data, so "
					"the ISO may not be identical to the original disc.");
			}
			else if (nkit)
			{
				completion += QStringLiteral(
					" - note: this is an NKit image, so the output is still NKit and not the original disc.");
			}
		}
		LogComplete("success", QString());
		SetStatus(completion);
	}
	else
	{
		LogComplete(canceled ? "canceled" : "failed", canceled ? QString() : result.error);
		SetStatus(canceled
			? QStringLiteral("Current conversion canceled.")
			: QStringLiteral("Conversion failed (%1): %2").arg(result.status).arg(result.error.trimmed()));
	}

	job_.reset();
	if (batch_running_)
	{
		++batch_index_;
		StartNextBatchItem();
	}
	if (!batch_running_ && !job_.has_value())
	{
		cancel_current_ = false;
		batch_stop_requested_ = false;
		SetBusy(false);
		if (close_after_operation_)
		{
			close_after_operation_ = false;
			close();
		}
	}
}

bool MainWindow::CurrentOperationInterruptible() const
{
	if (!job_.has_value())
		return false;
	if (emu::ToolFor(job_->operation) == Tool::Dolphin || emu::ToolFor(job_->operation) == Tool::WiiU ||
		job_->operation == Operation::IsoToZar)
		return true;
	// Once the XISO is being built there is no way to stop the packer.
	return job_->operation == Operation::ZarToXiso && job_state_.zar_phase.load() == 1;
}

void MainWindow::RequestCancel()
{
	if (!job_.has_value())
	{
		SetStatus(QStringLiteral("No conversion is currently running."));
		return;
	}

	const QString prompt = CurrentOperationInterruptible()
		? QStringLiteral("Cancel the current conversion and stop the remaining batch?")
		: QStringLiteral("This operation cannot interrupt the current file safely. Let it finish and stop any "
			"remaining batch files?");
	if (QMessageBox::warning(this, QStringLiteral("Confirm cancellation"), prompt,
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	if (!job_.has_value())
	{
		SetStatus(QStringLiteral("The operation completed before cancellation was accepted."));
		return;
	}

	const bool interruptible = CurrentOperationInterruptible();
	batch_stop_requested_ = true;
	cancel_current_ = true;
	if (interruptible)
		job_state_.cancel_requested.store(true);
	cancel_button_->setEnabled(false);
	SetStatus(interruptible
		? QStringLiteral("Cancellation requested...")
		: QStringLiteral("The current file is finishing; remaining batch items will be skipped."));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
	if (!job_.has_value() && !batch_running_)
	{
		event->accept();
		return;
	}

	const QString prompt = CurrentOperationInterruptible()
		? QStringLiteral("Cancel the running conversion and close?")
		: QStringLiteral("A conversion is running and cannot be interrupted safely. Close the window after the "
			"current file finishes?");
	if (QMessageBox::warning(this, QStringLiteral("Confirm close"), prompt, QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No) != QMessageBox::Yes)
	{
		event->ignore();
		return;
	}
	if (!job_.has_value() && !batch_running_)
	{
		event->accept();
		return;
	}

	const bool interruptible = CurrentOperationInterruptible();
	close_after_operation_ = true;
	batch_stop_requested_ = true;
	cancel_current_ = true;
	if (interruptible)
		job_state_.cancel_requested.store(true);
	cancel_button_->setEnabled(false);
	SetStatus(interruptible
		? QStringLiteral("Cancellation requested, closing...")
		: QStringLiteral("Closing after the current file finishes..."));
	event->ignore();
}

// ---------------------------------------------------------------------------
// Operation log: one JSON object per line (JSON Lines), UTF-8 without BOM.
// ---------------------------------------------------------------------------

QString MainWindow::LogPath() const
{
	QString directory = QCoreApplication::applicationDirPath();
#ifndef Q_OS_WIN
	// Installed Linux programs and macOS app bundles should not be written to.
	if (directory.contains(QLatin1String(".app/Contents/")) || !QFileInfo(directory).isWritable())
	{
		directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
		QDir().mkpath(directory);
	}
#endif
	return directory + QStringLiteral("/emucompress-log.jsonl");
}

bool MainWindow::WriteLog(const QList<QPair<QString, QString>> &fields, qint64 duration_ms)
{
	QString line = QStringLiteral("{");
	for (const auto &[name, value] : fields)
	{
		if (line.size() > 1)
			line += QLatin1Char(',');
		line += QLatin1Char('"') + name + QStringLiteral("\":") + JsonString(value);
	}
	if (duration_ms >= 0)
		line += QStringLiteral(",\"duration_ms\":") + QString::number(duration_ms);
	line += QStringLiteral("}\n");

	QFile file(LogPath());
	if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
		return false;
	const QByteArray bytes = line.toUtf8();
	return file.write(bytes) == bytes.size() && file.flush();
}

void MainWindow::ToggleLogging()
{
	if (logging_enabled_)
	{
		WriteLog({{QStringLiteral("time"), UtcTimestamp()},
			{QStringLiteral("event"), QStringLiteral("logging_disabled")}});
		logging_enabled_ = false;
		SetStatus(QStringLiteral("Operation logging off."));
	}
	else
	{
		if (!WriteLog({{QStringLiteral("time"), UtcTimestamp()},
				{QStringLiteral("event"), QStringLiteral("logging_enabled")},
				{QStringLiteral("log_file"), Native(LogPath())}}))
		{
			QMessageBox::critical(this, QStringLiteral("emucompress"),
				QStringLiteral("Unable to write the log file:\n") + Native(LogPath()));
			return;
		}
		logging_enabled_ = true;
		SetStatus(QStringLiteral("Operation logging on. Writing to ") + Native(LogPath()));
	}
	logging_button_->setText(logging_enabled_ ? QStringLiteral("Logging: on") : QStringLiteral("Logging: off"));
}

void MainWindow::LogStart(Operation operation, const QString &input)
{
	log_run_active_ = false;
	if (!logging_enabled_)
		return;

	log_operation_ = emu::OperationLabel(operation);
	log_input_ = Native(input);
	log_clock_.start();
	log_run_active_ = WriteLog({{QStringLiteral("time"), UtcTimestamp()},
		{QStringLiteral("event"), QStringLiteral("start")},
		{QStringLiteral("operation"), log_operation_},
		{QStringLiteral("input"), log_input_}});
}

void MainWindow::LogComplete(const char *result, const QString &error)
{
	const bool active = log_run_active_;
	log_run_active_ = false;
	if (!active || !logging_enabled_ || !job_.has_value())
		return;

	WriteLog({{QStringLiteral("time"), UtcTimestamp()},
		{QStringLiteral("event"), QStringLiteral("complete")},
		{QStringLiteral("operation"), log_operation_},
		{QStringLiteral("input"), log_input_},
		{QStringLiteral("output"), Native(job_->output)},
		{QStringLiteral("result"), QLatin1String(result)},
		{QStringLiteral("error"), error}},
		log_clock_.elapsed());
}

// ---------------------------------------------------------------------------
// Help
// ---------------------------------------------------------------------------

void MainWindow::ShowReadme()
{
	#ifdef Q_OS_MACOS
		const QString readme = QCoreApplication::applicationDirPath() + QStringLiteral("/../Resources/README.md");
	#else
		const QString readme = QCoreApplication::applicationDirPath() + QStringLiteral("/README.md");
	#endif
	if (!QFileInfo::exists(readme))
	{
		QMessageBox::warning(this, QStringLiteral("emucompress help"), QStringLiteral(
			"README.md was not found beside the program. Rebuild or copy the README into the application folder."));
		return;
	}
	if (!QDesktopServices::openUrl(QUrl::fromLocalFile(readme)))
	{
		QMessageBox::critical(this, QStringLiteral("emucompress help"), QStringLiteral("Unable to open README.md."));
	}
}

void MainWindow::ShowAbout()
{
	QMessageBox::about(this, QStringLiteral("About emucompress"), QStringLiteral(
		"<p><b>emucompress %1</b><br>A utility for converting and extracting disc images.</p>"
		"<p>It supports Xbox XDVDFS/XISO images, Xbox 360 ISO to ZAR (ZArchive) conversion, CHD creation and "
		"extraction, GameCube/Wii ISO, RVZ, WIA and GCZ conversion (also from WBFS, CISO and NFS), and Wii U WUA, "
		"WUD and WUX handling. Drop a supported file or folder onto the window and choose an operation. Output folders can be "
		"selected for each format.</p>"
		"<p>ZAR conversion is reversible, but the restored image is not byte-identical to the original ISO. WIA and "
		"GCZ are designed to restore the original ISO exactly, but this is not guaranteed for scrubbed or NKit "
		"images.</p>"
		"<p>Copyright (C) 2026-2027 chrisis123 and contributors. Licensed under the GNU GPL, version 2 or later, with "
		"NO WARRANTY. Uses MAME chdman (BSD-3-Clause), xdvdfs (MIT), ZArchive (MIT-0), zstd (BSD-3-Clause), "
		"Dolphin (GPL-2.0-or-later) and Qt %2 (LGPL-3.0, dynamically linked). Full license texts and third-party "
		"notices are in LICENSE, THIRD_PARTY_NOTICES.md and the LICENSES folder shipped with this program.</p>")
		.arg(Version(), QLatin1String(qVersion())));
}

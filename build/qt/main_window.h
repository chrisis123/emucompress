// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "conversion_jobs.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QList>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include <array>
#include <optional>
#include <thread>

class QFrame;
class QProgressBar;
class QPushButton;
class QVBoxLayout;

// A label that shortens long paths in the middle instead of widening the window.
class ElidedLabel final : public QLabel
{
public:
	explicit ElidedLabel(QWidget *parent = nullptr) : QLabel(parent) {}
	void SetFullText(const QString &text);
	QSize minimumSizeHint() const override { return QSize(40, QLabel::minimumSizeHint().height()); }
	QSize sizeHint() const override { return minimumSizeHint(); }

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	void Elide();
	QString full_text_;
};

class MainWindow final : public QWidget
{
	Q_OBJECT

public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow() override;

	void SetSelection(const QStringList &files);

protected:
	void closeEvent(QCloseEvent *event) override;
	void dragEnterEvent(QDragEnterEvent *event) override;
	void dropEvent(QDropEvent *event) override;

private:
	struct OutputFolder
	{
		QString directory;
		QString display_name;
		ElidedLabel *label = nullptr;
		QPushButton *change = nullptr;
		QPushButton *reset = nullptr;
	};

	QPushButton *CreateButton(const QString &text, const QString &tooltip);
	void AddCard(QVBoxLayout *layout, const QString &title, const QString &caption, emu::Tool tool,
		const QList<emu::Operation> &operations);
	OutputFolder &FolderFor(emu::Tool tool);
	void RefreshSelection();
	void RefreshFolders();
	void SetBusy(bool busy);
	void SetStatus(const QString &text);

	void BrowseFiles();
	void BrowseFolder();
	void PickFolder(emu::Tool tool);
	bool ConfirmFidelity(emu::Operation operation);
	bool ChooseTitleFolders();
	void BeginOperation(emu::Operation operation);
	bool DispatchOperation(emu::Operation operation, const QString &input);
	bool StartOperation(emu::Operation operation, const QString &input);
	void StartNextBatchItem();
	void UpdateProgress();
	void OnJobFinished(const emu::JobResult &result);
	bool CurrentOperationInterruptible() const;
	void RequestCancel();

	void ToggleLogging();
	void LogStart(emu::Operation operation, const QString &input);
	void LogComplete(const char *result, const QString &error);
	bool WriteLog(const QList<QPair<QString, QString>> &fields, qint64 duration_ms = -1);
	QString LogPath() const;
	void ShowReadme();
	void ShowAbout();

	QStringList selected_files_;
	std::array<OutputFolder, 4> folders_;
	QList<QPushButton *> operation_buttons_;

	QFrame *drop_zone_ = nullptr;
	QLabel *drop_title_ = nullptr;
	ElidedLabel *drop_detail_ = nullptr;
	QPushButton *browse_button_ = nullptr;
	QPushButton *folder_button_ = nullptr;
	QPushButton *logging_button_ = nullptr;
	QLabel *status_label_ = nullptr;
	QProgressBar *progress_bar_ = nullptr;
	QPushButton *cancel_button_ = nullptr;
	QString last_status_;

	std::thread worker_;
	QTimer progress_timer_;
	QElapsedTimer job_clock_;
	emu::JobState job_state_;
	std::optional<emu::Job> job_;
	bool cancel_current_ = false;
	bool close_after_operation_ = false;

	bool batch_running_ = false;
	bool batch_stop_requested_ = false;
	emu::Operation batch_operation_ = emu::Operation::PackXiso;
	QStringList batch_inputs_;
	qsizetype batch_index_ = 0;
	qsizetype batch_successes_ = 0;
	QStringList batch_errors_;

	bool logging_enabled_ = false;
	bool log_run_active_ = false;
	QString log_operation_;
	QString log_input_;
	QElapsedTimer log_clock_;
};

// Copyright (C) 2026-2027 chrisis123 and emucompress contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "main_window.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
	QApplication application(argc, argv);
	QCoreApplication::setApplicationName(QStringLiteral("emucompress"));
	QCoreApplication::setApplicationVersion(QStringLiteral(EMUCOMPRESS_VERSION_STRING));
	QApplication::setWindowIcon(QIcon(QStringLiteral(":/emucompress_icon.png")));

	MainWindow window;
	window.show();
	return application.exec();
}

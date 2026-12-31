// SPDX-License-Identifier: GPL-2.0-or-later
// CI check that a button of emucompress-qt opens a native macOS file panel.
// Injected with DYLD_INSERT_LIBRARIES; the button text is in EMUCOMPRESS_PROBE_BUTTON.

#import <Cocoa/Cocoa.h>

#ifdef __arm64__
#include <arm_acle.h> // Qt 6.9 uses __yield() without including it.
#endif

#include <QApplication>
#include <QPushButton>
#include <QTimer>

#include <cstdio>
#include <cstdlib>
#include <unistd.h>

namespace
{
void Finish(bool passed, const char *message)
{
	std::fprintf(stderr, "dialog probe: %s: %s (bundle identifier: %s)\n", passed ? "PASS" : "FAIL", message,
		[[[NSBundle mainBundle] bundleIdentifier] UTF8String] ?: "none");
	_exit(passed ? 0 : 1);
}

void CheckPanel()
{
	for (NSWindow *window in [NSApp windows])
	{
		if ([window isKindOfClass:[NSSavePanel class]] && [window isVisible])
			Finish(true, "a native file panel is visible");
	}
	Finish(false, "no native file panel is visible");
}

void ClickButton()
{
	const QString text = QString::fromUtf8(std::getenv("EMUCOMPRESS_PROBE_BUTTON"));
	for (QWidget *widget : QApplication::allWidgets())
	{
		auto *button = qobject_cast<QPushButton *>(widget);
		if (!button || button->text() != text)
			continue;
		QTimer::singleShot(5000, qApp, [] { CheckPanel(); });
		std::fprintf(stderr, "dialog probe: clicking the button\n");
		button->click(); // Returns only when the dialog is closed.
		Finish(false, "the dialog did not stay open");
	}
	Finish(false, "button not found");
}
}

__attribute__((constructor)) static void StartProbe()
{
	if (!std::getenv("EMUCOMPRESS_PROBE_BUTTON"))
		return;
	std::fprintf(stderr, "dialog probe: loaded\n");
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		// Leave the dispatch block first: the file panel needs the main queue.
		QTimer::singleShot(0, qApp, [] { ClickButton(); });
	});
}

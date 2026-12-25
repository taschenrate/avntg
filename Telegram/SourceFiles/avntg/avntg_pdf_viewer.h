/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg::PdfViewer {

[[nodiscard]] bool Supported();
void Show(
	not_null<Window::SessionController*> controller,
	const QString &path,
	const QString &title);

} // namespace AvnTg::PdfViewer

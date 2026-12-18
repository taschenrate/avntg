/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/object_ptr.h"
#include "base/unique_qptr.h"

#include <memory>

class History;

namespace Ui {
class RpWidget;
class Show;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg {

void ShowColdArchive(not_null<Window::SessionController*> controller);

void ToggleHistoryFrozen(
	std::shared_ptr<Ui::Show> show,
	not_null<History*> history,
	bool freeze);

[[nodiscard]] base::unique_qptr<Ui::RpWidget> CreateColdArchivePinnedBar(
	not_null<Ui::RpWidget*> parent,
	not_null<Window::SessionController*> controller);

} // namespace AvnTg

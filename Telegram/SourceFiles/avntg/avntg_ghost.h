/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "avntg/avntg_logic.h"
#include "base/basic_types.h"

#include <memory>

namespace Ui {
class Show;
} // namespace Ui

namespace AvnTg::Ghost {

class ScopedReadBypass final {
public:
	ScopedReadBypass();
	~ScopedReadBypass();
	ScopedReadBypass(const ScopedReadBypass &) = delete;
	ScopedReadBypass &operator=(const ScopedReadBypass &) = delete;

};

[[nodiscard]] bool IsReadBypassActive();
[[nodiscard]] bool ShouldSuppressOnline();
[[nodiscard]] bool ShouldSuppressTyping();
[[nodiscard]] bool ShouldSuppressAutoRead();

void ConfirmAction(
	std::shared_ptr<Ui::Show> show,
	GhostAction action,
	Fn<void()> onConfirm);

void ResetSessionWarnings();

} // namespace AvnTg::Ghost

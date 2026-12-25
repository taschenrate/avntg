/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

namespace Ui {
class InputField;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg::TypingAnim {

[[nodiscard]] bool Enabled();
[[nodiscard]] bool EraseEnabled();
[[nodiscard]] int Style();
[[nodiscard]] int ColorMode();
[[nodiscard]] bool SmoothCaret();
[[nodiscard]] int Speed();
[[nodiscard]] int Intensity();
[[nodiscard]] int EffectSize();
[[nodiscard]] QString SummaryLabel();

void Attach(not_null<Ui::InputField*> field);
void ShowSettingsBox(not_null<Window::SessionController*> controller);

} // namespace AvnTg::TypingAnim

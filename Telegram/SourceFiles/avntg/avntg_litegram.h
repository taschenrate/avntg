/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg::LiteGram {

[[nodiscard]] bool HideWallet();
[[nodiscard]] bool HideStars();
[[nodiscard]] bool HideGifts();
[[nodiscard]] bool HidePremium();
[[nodiscard]] bool HideBusiness();
[[nodiscard]] bool HideCalls();
[[nodiscard]] bool HideContacts();
[[nodiscard]] bool HideCreate();
[[nodiscard]] bool HideEmojiBtn();
[[nodiscard]] bool HideAttachBtn();

void ShowSettingsBox(not_null<Window::SessionController*> controller);

} // namespace AvnTg::LiteGram

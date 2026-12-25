/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"
#include "ui/style/style_core_icon.h"

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <vector>

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg::SideRail {

struct ItemDef {
	QString id;
	QString title;
	const style::icon *icon = nullptr;

};

[[nodiscard]] const std::vector<ItemDef> &AllItems();
[[nodiscard]] const ItemDef *FindItem(const QString &id);
[[nodiscard]] QStringList ActiveIds();

[[nodiscard]] int NavPosition(); // 0 = top, 1 = bottom, 2 = hidden
[[nodiscard]] bool ShowMenuButton();
[[nodiscard]] bool ShowEditButton();
[[nodiscard]] bool Compact();
[[nodiscard]] int ItemHeight();
[[nodiscard]] bool IsItemActive(const QString &id);

void TriggerItem(
	not_null<Window::SessionController*> controller,
	const QString &id);
void ShowSettingsBox(not_null<Window::SessionController*> controller);

} // namespace AvnTg::SideRail

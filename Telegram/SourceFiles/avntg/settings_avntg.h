/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "settings/settings_common_session.h"
#include "settings/settings_type.h"

namespace Settings {
namespace Builder {
class SectionBuilder;
} // namespace Builder

[[nodiscard]] Type AvnTgId();
void AddAvnTgBackgroundControls(Builder::SectionBuilder &builder);
void AddAvnTgGlassControls(Builder::SectionBuilder &builder);

class AvnTg final : public Section<AvnTg> {
public:
	AvnTg(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

} // namespace Settings

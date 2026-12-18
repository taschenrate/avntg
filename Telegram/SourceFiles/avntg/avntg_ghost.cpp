/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_ghost.h"

#include "avntg/avntg_settings.h"
#include "base/flat_set.h"
#include "lang/lang_keys.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/show.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

namespace AvnTg::Ghost {
namespace {

int gReadBypassDepth = 0;

[[nodiscard]] base::flat_set<GhostAction> &SkippedSessionActions() {
	static auto actions = base::flat_set<GhostAction>();
	return actions;
}

} // namespace

ScopedReadBypass::ScopedReadBypass() {
	++gReadBypassDepth;
}

ScopedReadBypass::~ScopedReadBypass() {
	--gReadBypassDepth;
}

bool IsReadBypassActive() {
	return gReadBypassDepth > 0;
}

bool ShouldSuppressOnline() {
	const auto &s = Settings::instance();
	return s.ghostMode() && s.ghostHideOnline();
}

bool ShouldSuppressTyping() {
	const auto &s = Settings::instance();
	return s.ghostMode() && s.ghostHideTyping();
}

bool ShouldSuppressAutoRead() {
	if (IsReadBypassActive()) {
		return false;
	}
	const auto &s = Settings::instance();
	return s.ghostMode() && s.ghostHideRead();
}

void ResetSessionWarnings() {
	SkippedSessionActions().clear();
}

void ConfirmAction(
		std::shared_ptr<Ui::Show> show,
		GhostAction action,
		Fn<void()> onConfirm) {
	if (!onConfirm) {
		return;
	}
	const auto &settings = Settings::instance();
	if (!settings.ghostMode()
		|| !settings.ghostWarnBeforeReveal()
		|| !show
		|| SkippedSessionActions().contains(action)) {
		onConfirm();
		return;
	}
	const auto warning = DescribeGhostReveal(action);
	show->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(QString::fromStdString(warning.title)));
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				QString::fromStdString(warning.body),
				st::boxLabel));
		const auto dontAskAgain = box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				u"Больше не спрашивать в этой сессии"_q,
				false,
				st::defaultBoxCheckbox),
			QMargins(
				st::boxPadding.left(),
				st::boxPadding.top(),
				st::boxPadding.right(),
				0));
		box->addButton(
			rpl::single(QString::fromStdString(warning.confirmLabel)),
			[=] {
				if (dontAskAgain->checked()) {
					SkippedSessionActions().insert(action);
				}
				const auto callback = onConfirm;
				box->closeBox();
				callback();
			});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace AvnTg::Ghost

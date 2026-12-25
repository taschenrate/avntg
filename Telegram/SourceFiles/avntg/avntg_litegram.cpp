/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_litegram.h"

#include "avntg/avntg_settings.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace AvnTg::LiteGram {

bool HideWallet() { return Settings::instance().liteHideWallet(); }
bool HideStars() { return Settings::instance().liteHideStars(); }
bool HideGifts() { return Settings::instance().liteHideGifts(); }
bool HidePremium() { return Settings::instance().liteHidePremium(); }
bool HideBusiness() { return Settings::instance().liteHideBusiness(); }
bool HideCalls() { return Settings::instance().liteHideCalls(); }
bool HideContacts() { return Settings::instance().liteHideContacts(); }
bool HideCreate() { return Settings::instance().liteHideCreate(); }
bool HideEmojiBtn() { return Settings::instance().liteHideEmojiBtn(); }
bool HideAttachBtn() { return Settings::instance().liteHideAttachBtn(); }

void ShowSettingsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"LiteGram — скрытие лишних пунктов"_q));
		box->setWidth(st::boxWideWidth);

		const auto content = box->verticalLayout();
		const auto addToggle = [&](
				const QString &title,
				auto getter,
				auto setter) {
			const auto btn = content->add(object_ptr<Ui::SettingsButton>(
				content,
				rpl::single(title),
				st::settingsButtonNoIcon));
			btn->toggleOn(rpl::single(rpl::empty) | rpl::then(
				Settings::instance().liteGramChanged()
			) | rpl::map([getter] {
				return getter(Settings::instance());
			}) | rpl::distinct_until_changed());
			btn->toggledChanges(
			) | rpl::filter([getter](bool value) {
				return value != getter(Settings::instance());
			}) | rpl::on_next([setter](bool value) {
				setter(Settings::instance(), value);
			}, btn->lifetime());
		};

		const auto hideMoneyBtn = content->add(object_ptr<Ui::SettingsButton>(
			content,
			rpl::single(u"Скрыть монетизацию (всё сразу)"_q),
			st::settingsButtonNoIcon));
		hideMoneyBtn->setClickedCallback([=] {
			auto &s = Settings::instance();
			s.setLiteHideWallet(true);
			s.setLiteHideStars(true);
			s.setLiteHideGifts(true);
			s.setLiteHidePremium(true);
			s.setLiteHideBusiness(true);
		});

		const auto resetBtn = content->add(object_ptr<Ui::SettingsButton>(
			content,
			rpl::single(u"Показать всё обратно"_q),
			st::settingsButtonNoIcon));
		resetBtn->setClickedCallback([=] {
			auto &s = Settings::instance();
			s.setLiteHideWallet(false);
			s.setLiteHideStars(false);
			s.setLiteHideGifts(false);
			s.setLiteHidePremium(false);
			s.setLiteHideBusiness(false);
			s.setLiteHideCalls(false);
			s.setLiteHideContacts(false);
			s.setLiteHideCreate(false);
			s.setLiteHideEmojiBtn(false);
			s.setLiteHideAttachBtn(false);
		});

		Ui::AddSubsectionTitle(content, rpl::single(u"Монетизация и подписки"_q));
		addToggle(
			u"Скрыть Кошелёк / TON"_q,
			[](const Settings &s) { return s.liteHideWallet(); },
			[](Settings &s, bool v) { s.setLiteHideWallet(v); });
		addToggle(
			u"Скрыть Звёзды Telegram"_q,
			[](const Settings &s) { return s.liteHideStars(); },
			[](Settings &s, bool v) { s.setLiteHideStars(v); });
		addToggle(
			u"Скрыть Подарки"_q,
			[](const Settings &s) { return s.liteHideGifts(); },
			[](Settings &s, bool v) { s.setLiteHideGifts(v); });
		addToggle(
			u"Скрыть Telegram Premium"_q,
			[](const Settings &s) { return s.liteHidePremium(); },
			[](Settings &s, bool v) { s.setLiteHidePremium(v); });
		addToggle(
			u"Скрыть Telegram Бизнес"_q,
			[](const Settings &s) { return s.liteHideBusiness(); },
			[](Settings &s, bool v) { s.setLiteHideBusiness(v); });

		Ui::AddSubsectionTitle(content, rpl::single(u"Боковое меню"_q));
		addToggle(
			u"Скрыть Звонки"_q,
			[](const Settings &s) { return s.liteHideCalls(); },
			[](Settings &s, bool v) { s.setLiteHideCalls(v); });
		addToggle(
			u"Скрыть Контакты"_q,
			[](const Settings &s) { return s.liteHideContacts(); },
			[](Settings &s, bool v) { s.setLiteHideContacts(v); });
		addToggle(
			u"Скрыть создание групп и каналов"_q,
			[](const Settings &s) { return s.liteHideCreate(); },
			[](Settings &s, bool v) { s.setLiteHideCreate(v); });

		Ui::AddSubsectionTitle(content, rpl::single(u"Панель ввода"_q));
		addToggle(
			u"Скрыть кнопку эмодзи / стикеров"_q,
			[](const Settings &s) { return s.liteHideEmojiBtn(); },
			[](Settings &s, bool v) { s.setLiteHideEmojiBtn(v); });
		addToggle(
			u"Скрыть кнопку вложений (скрепка)"_q,
			[](const Settings &s) { return s.liteHideAttachBtn(); },
			[](Settings &s, bool v) { s.setLiteHideAttachBtn(v); });

		Ui::AddDividerText(
			content,
			rpl::single(u"Все изменения применяются мгновенно и без перезапуска. Настройки хранятся локально и не влияют на сервер."_q));

		box->addButton(rpl::single(u"Готово"_q), [=] {
			box->closeBox();
		});
	}));
}

} // namespace AvnTg::LiteGram

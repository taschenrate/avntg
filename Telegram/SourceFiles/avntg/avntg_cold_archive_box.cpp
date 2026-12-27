/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_cold_archive_box.h"

#include "apiwrap.h"
#include "avntg/avntg_logic.h"
#include "avntg/avntg_settings.h"
#include "data/notify/data_notify_settings.h"
#include "data/data_chat_filters.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/show.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback_factory.h"
#include "ui/widgets/popup_menu.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_dialogs.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QPainter>

namespace AvnTg {
namespace {

void BuildColdArchiveListBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(u"Суб-архив (Cold Archive)"_q));
	box->setWidth(st::boxWideWidth);

	const auto container = box->verticalLayout();
	const auto rebuild = std::make_shared<Fn<void()>>();
	*rebuild = [=] {
		container->clear();
		const auto &frozen = Settings::instance().frozenPeers();
		if (frozen.empty()) {
			container->add(
				object_ptr<Ui::FlatLabel>(
					container,
					u"Нет замороженных чатов.\nПКМ по чату → «Заморозить в Суб-архив»."_q,
					st::boxLabel),
				st::boxPadding);
		} else {
			for (const auto rawId : frozen) {
				const auto peer = controller->session().data().peer(PeerId(rawId));
				const auto title = peer->name().isEmpty()
					? u"Чат #%1"_q.arg(rawId)
					: peer->name();
				const auto row = container->add(
					object_ptr<Ui::SettingsButton>(
						container,
						rpl::single(title + u"  ·  Заморожен"_q),
						st::settingsButton));
				row->setClickedCallback([=] {
					Settings::instance().setActiveOpenedFrozenPeer(rawId);
					controller->showPeerHistory(peer);
					box->closeBox();
				});

				const auto unfreeze = container->add(
					object_ptr<Ui::RoundButton>(
						container,
						rpl::single(u"Разморозить"_q),
						st::defaultLightButton),
					QMargins(st::boxPadding.left(), 2, st::boxPadding.right(), 8));
				unfreeze->setClickedCallback([=] {
					const auto history = controller->session().data().history(peer);
					ToggleHistoryFrozen(controller->uiShow(), history, false);
					if (rebuild && *rebuild) {
						(*rebuild)();
					}
				});
			}
		}
	};
	(*rebuild)();

	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

class ColdArchivePinnedBar final : public Ui::AbstractButton {
public:
	ColdArchivePinnedBar(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
	: AbstractButton(parent)
	, _controller(controller) {
		resize(parent->width(), st::dialogsImportantBarHeight);
		setClickedCallback([=] {
			ShowColdArchive(_controller);
		});
		Settings::instance().coldArchiveChanged() | rpl::on_next([=] {
			update();
		}, lifetime());
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), isOver() ? st::windowBgOver : st::windowBg);
		const auto iconLeft = 16;
		const auto iconTop = (height() - st::menuIconArchive.height()) / 2;
		st::menuIconArchive.paint(p, iconLeft, iconTop, width());

		const auto textLeft = iconLeft + st::menuIconArchive.width() + 14;
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			QRect(textLeft, 0, width() - textLeft - 64, height()),
			Qt::AlignVCenter | Qt::AlignLeft,
			u"Суб-архив (закреп)"_q);

		const auto count = int(Settings::instance().frozenPeers().size());
		p.setFont(st::normalFont);
		p.setPen(st::windowActiveTextFg);
		p.drawText(
			QRect(width() - 60, 0, 44, height()),
			Qt::AlignVCenter | Qt::AlignRight,
			QString::number(count));
	}

	void contextMenuEvent(QContextMenuEvent *e) override {
		_menu = base::make_unique_q<Ui::PopupMenu>(
			this,
			st::popupMenuWithIcons);
		_menu->addAction(
			u"Скрыть суб-архив"_q,
			[=] {
				Settings::instance().setColdArchiveHidden(true);
				_controller->showToast(
					u"Суб-архив скрыт. Вернуть можно в Настройках AvnGram."_q);
			},
			&st::menuIconStealth);
		_menu->popup(e->globalPos());
	}

private:
	not_null<Window::SessionController*> _controller;
	base::unique_qptr<Ui::PopupMenu> _menu;

};

} // namespace

void ShowColdArchive(not_null<Window::SessionController*> controller) {
	const auto pinHash = Settings::instance().coldArchivePinHash();
	if (pinHash.isEmpty()) {
		controller->show(Box(BuildColdArchiveListBox, controller));
		return;
	}
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"PIN суб-архива"_q));
		const auto &fieldSt = st::defaultInputField;
		const auto row = box->addRow(
			object_ptr<Ui::RpWidget>(box),
			st::boxPadding);
		row->resize(row->width(), fieldSt.heightMin);
		const auto field = Ui::CreateChild<Ui::PasswordInput>(
			row,
			fieldSt,
			rpl::single(u"Введите PIN-код"_q),
			QString());
		row->sizeValue() | rpl::on_next([=](QSize size) {
			field->resize(size.width(), field->height());
		}, row->lifetime());
		const auto errorLabel = box->addRow(
			object_ptr<Ui::FlatLabel>(box, QString(), st::boxLabel),
			QMargins(st::boxPadding.left(), 4, st::boxPadding.right(), 0));

		const auto submit = [=] {
			const auto pin = field->getLastText();
			if (VerifyColdArchivePin(pin.toStdString(), pinHash.toStdString())) {
				box->closeBox();
				controller->show(Box(BuildColdArchiveListBox, controller));
			} else {
				errorLabel->setText(u"Неверный PIN-код."_q);
				field->setFocus();
			}
		};
		QObject::connect(field, &Ui::MaskedInputField::submitted, submit);
		box->addButton(rpl::single(u"Открыть"_q), submit);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		box->setFocusCallback([=] { field->setFocusFast(); });
	}));
}

void ToggleHistoryFrozen(
		std::shared_ptr<Ui::Show> show,
		not_null<History*> history,
		bool freeze) {
	const auto peer = history->peer;
	const auto rawId = peer->id.value;
	auto &settings = Settings::instance();
	if (freeze) {
		settings.freezePeer(rawId);
		history->owner().notifySettings().update(peer, Data::MuteValue{ .forever = true });
		if (!history->folder()) {
			history->session().api().toggleHistoryArchived(history, true, [] {});
		}
		if (show) {
			show->showToast(u"Чат заморожен в Суб-архив"_q);
		}
	} else {
		settings.unfreezePeer(rawId);
		history->owner().notifySettings().resetToDefault(peer);
		if (show) {
			show->showToast(u"Чат разморожен"_q);
		}
	}
	history->owner().chatsFilters().refreshHistory(history);
	history->updateChatListEntry();
}

base::unique_qptr<Ui::RpWidget> CreateColdArchivePinnedBar(
		not_null<Ui::RpWidget*> parent,
		not_null<Window::SessionController*> controller) {
	return base::make_unique_q<ColdArchivePinnedBar>(parent, controller);
}

} // namespace AvnTg

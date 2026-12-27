/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_side_rail.h"

#include "avntg/avntg_ghost.h"
#include "avntg/avntg_settings.h"
#include "avntg/avntg_vps.h"
#include "avntg/settings_avntg.h"
#include "boxes/contacts_box.h"
#include "calls/calls_box_controller.h"
#include "data/data_folder.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtGui/QMouseEvent>

#include <algorithm>
#include <array>

namespace AvnTg::SideRail {
namespace {

void SaveActiveIds(const QStringList &ids) {
	Settings::instance().setSideRailItems(ids.join(','));
}

void ToggleId(const QString &id, bool enabled) {
	auto ids = ActiveIds();
	const auto idx = ids.indexOf(id);
	if (enabled && idx < 0) {
		ids.push_back(id);
		SaveActiveIds(ids);
	} else if (!enabled && idx >= 0) {
		ids.removeAt(idx);
		SaveActiveIds(ids);
	}
}

void MoveId(const QString &id, int delta) {
	auto ids = ActiveIds();
	const auto idx = ids.indexOf(id);
	if (idx < 0) {
		return;
	}
	const auto target = std::clamp(int(idx) + delta, 0, int(ids.size()) - 1);
	if (target != idx) {
		ids.swapItemsAt(idx, target);
		SaveActiveIds(ids);
	}
}

} // namespace

const std::vector<ItemDef> &AllItems() {
	static const auto items = std::vector<ItemDef>{
		{ u"chats"_q, u"Все чаты"_q, &st::menuIconChats },
		{ u"contacts"_q, u"Контакты"_q, &st::menuIconGroups },
		{ u"calls"_q, u"Звонки"_q, &st::menuIconPhone },
		{ u"saved"_q, u"Избранное"_q, &st::menuIconSavedMessages },
		{ u"archive"_q, u"Архив"_q, &st::menuIconArchive },
		{ u"search"_q, u"Поиск"_q, &st::menuIconSearch },
		{ u"ghost"_q, u"Режим призрака"_q, &st::menuIconStealth },
		{ u"streamer"_q, u"Режим стримера"_q, &st::menuIconLock },
		{ u"avntg"_q, u"Настройки AvnGram"_q, &st::menuIconPalette },
		{ u"vps"_q, u"Сеть и VPS"_q, &st::menuIconNetwork },
		{ u"settings"_q, u"Настройки"_q, &st::menuIconSettings },
		{ u"night"_q, u"Ночной режим"_q, &st::menuIconNightMode },
	};
	return items;
}

const ItemDef *FindItem(const QString &id) {
	for (const auto &item : AllItems()) {
		if (item.id == id) {
			return &item;
		}
	}
	return nullptr;
}

QStringList ActiveIds() {
	const auto parts = Settings::instance().sideRailItems().split(',', Qt::SkipEmptyParts);
	QStringList result;
	for (const auto &part : parts) {
		const auto id = part.trimmed();
		if (FindItem(id) && !result.contains(id)) {
			result.push_back(id);
		}
	}
	return result;
}

int NavPosition() {
	return Settings::instance().sideRailNavPos();
}

bool ShowMenuButton() {
	return Settings::instance().sideRailShowMenu();
}

bool ShowEditButton() {
	return Settings::instance().sideRailShowEdit();
}

bool Compact() {
	return Settings::instance().sideRailCompact();
}

int ItemHeight() {
	return Compact() ? 40 : 48;
}

bool IsItemActive(const QString &id) {
	if (id == u"ghost"_q) {
		return Settings::instance().ghostMode();
	}
	if (id == u"streamer"_q) {
		return Settings::instance().streamerMode();
	}
	if (id == u"vps"_q) {
		return Vps::IsTunnelActive();
	}
	return false;
}

void TriggerItem(
		not_null<Window::SessionController*> controller,
		const QString &id) {
	if (id == u"chats"_q) {
		controller->setActiveChatsFilter(FilterId(0));
	} else if (id == u"contacts"_q) {
		controller->show(PrepareContactsBox(controller));
	} else if (id == u"calls"_q) {
		::Calls::ShowCallsBox(controller);
	} else if (id == u"saved"_q) {
		controller->showPeerHistory(controller->session().user());
	} else if (id == u"archive"_q) {
		if (const auto folder = controller->session().data().folderLoaded(Data::Folder::kId)) {
			controller->openFolder(folder);
		}
	} else if (id == u"search"_q) {
		controller->searchMessages(QString(), Dialogs::Key());
	} else if (id == u"ghost"_q) {
		auto &s = Settings::instance();
		const auto next = !s.ghostMode();
		s.setGhostMode(next);
		Ghost::ResetSessionWarnings();
		controller->showToast(next
			? u"Режим призрака: ВКЛ"_q
			: u"Режим призрака: ВЫКЛ"_q);
	} else if (id == u"streamer"_q) {
		auto &s = Settings::instance();
		const auto next = !s.streamerMode();
		s.setStreamerMode(next);
		controller->showToast(next
			? u"Режим стримера: ВКЛ"_q
			: u"Режим стримера: ВЫКЛ"_q);
	} else if (id == u"avntg"_q) {
		controller->showSettings(::Settings::AvnTgId());
	} else if (id == u"vps"_q) {
		Vps::ShowSetupModal(controller);
	} else if (id == u"settings"_q) {
		controller->showSettings();
	} else if (id == u"night"_q) {
		Window::Theme::ToggleNightMode();
	}
}

void ShowSettingsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Настройка боковой панели (Side Rail)"_q));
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
				Settings::instance().sideRailChanged()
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

		Ui::AddSubsectionTitle(content, rpl::single(u"Расположение панели"_q));

		const auto posStrip = content->add(
			object_ptr<Ui::RpWidget>(content),
			st::boxRowPadding);
		posStrip->resize(posStrip->width(), 42);
		posStrip->setCursor(style::cur_pointer);

		const auto posLabels = std::array<QString, 3>{
			u"Сверху"_q,
			u"Снизу"_q,
			u"Скрыть"_q,
		};

		posStrip->paintRequest() | rpl::on_next([=](QRect) {
			QPainter p(posStrip);
			auto hq = PainterHighQualityEnabler(p);
			const auto cur = NavPosition();
			const auto accent = QColor(255, 107, 0);
			const auto gap = 6.;
			const auto cellW = (posStrip->width() - 2. - gap * 2.) / 3.;
			for (auto i = 0; i < 3; ++i) {
				const auto r = QRectF(1. + i * (cellW + gap), 2., cellW, posStrip->height() - 4.);
				const auto active = (i == cur);
				auto bg = active ? accent : st::windowBgOver->c;
				if (active) {
					bg.setAlphaF(0.24);
				}
				p.setPen(active ? QPen(accent, 1.5) : Qt::NoPen);
				p.setBrush(bg);
				p.drawRoundedRect(r, 11., 11.);

				p.setPen(st::windowFg->c);
				p.setFont(st::semiboldFont);
				p.drawText(r, Qt::AlignCenter, posLabels[i]);
			}
		}, posStrip->lifetime());

		posStrip->events() | rpl::on_next([=](not_null<QEvent*> e) {
			if (e->type() == QEvent::MouseButtonPress) {
				const auto me = static_cast<QMouseEvent*>(e.get());
				const auto gap = 6.;
				const auto cellW = (posStrip->width() - gap * 2.) / 3.;
				const auto idx = std::clamp(int(me->position().x() / (cellW + gap)), 0, 2);
				Settings::instance().setSideRailNavPos(idx);
				posStrip->update();
			}
		}, posStrip->lifetime());

		Ui::AddSubsectionTitle(content, rpl::single(u"Системные кнопки"_q));
		addToggle(
			u"Кнопка меню сверху"_q,
			[](const Settings &s) { return s.sideRailShowMenu(); },
			[](Settings &s, bool v) { s.setSideRailShowMenu(v); });
		addToggle(
			u"Кнопка «Ред.» под папками"_q,
			[](const Settings &s) { return s.sideRailShowEdit(); },
			[](Settings &s, bool v) { s.setSideRailShowEdit(v); });
		addToggle(
			u"Компактный размер иконок"_q,
			[](const Settings &s) { return s.sideRailCompact(); },
			[](Settings &s, bool v) { s.setSideRailCompact(v); });

		Ui::AddSubsectionTitle(content, rpl::single(u"Кнопки быстрого доступа"_q));

		const auto listWrap = content->add(object_ptr<Ui::VerticalLayout>(content));
		const auto rebuildList = box->lifetime().make_state<Fn<void()>>();
		*rebuildList = [=] {
			while (listWrap->count() > 0) {
				delete listWrap->widgetAt(0);
			}
			const auto active = ActiveIds();
			std::vector<ItemDef> ordered;
			for (const auto &id : active) {
				if (const auto def = FindItem(id)) {
					ordered.push_back(*def);
				}
			}
			for (const auto &def : AllItems()) {
				if (!active.contains(def.id)) {
					ordered.push_back(def);
				}
			}

			for (const auto &def : ordered) {
				const auto id = def.id;
				const auto isOn = active.contains(id);
				const auto activeIdx = active.indexOf(id);

				const auto row = listWrap->add(object_ptr<Ui::RpWidget>(listWrap));
				row->resize(row->width(), 44);
				row->show();

				const auto btn = Ui::CreateChild<Ui::SettingsButton>(
					row,
					rpl::single(def.title),
					st::settingsButtonNoIcon);
				btn->show();
				btn->toggleOn(rpl::single(isOn));
				btn->toggledChanges(
				) | rpl::filter([=](bool on) {
					return (on != isOn);
				}) | rpl::on_next([=](bool on) {
					ToggleId(id, on);
					crl::on_main(row, *rebuildList);
				}, btn->lifetime());

				Ui::IconButton *upBtn = nullptr;
				Ui::IconButton *downBtn = nullptr;
				if (isOn) {
					upBtn = Ui::CreateChild<Ui::IconButton>(row, st::defaultIconButton);
					upBtn->setAccessibleName(u"Вверх"_q);
					upBtn->setClickedCallback([=] {
						MoveId(id, -1);
						crl::on_main(row, *rebuildList);
					});
					upBtn->setVisible(activeIdx > 0);
					upBtn->paintRequest() | rpl::on_next([=](QRect) {
						QPainter p(upBtn);
						p.setPen(QPen(st::windowSubTextFg->c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
						const auto c = upBtn->rect().center();
						p.drawLine(QPoint(c.x() - 4, c.y() + 2), QPoint(c.x(), c.y() - 2));
						p.drawLine(QPoint(c.x(), c.y() - 2), QPoint(c.x() + 4, c.y() + 2));
					}, upBtn->lifetime());

					downBtn = Ui::CreateChild<Ui::IconButton>(row, st::defaultIconButton);
					downBtn->setAccessibleName(u"Вниз"_q);
					downBtn->setClickedCallback([=] {
						MoveId(id, 1);
						crl::on_main(row, *rebuildList);
					});
					downBtn->setVisible(activeIdx + 1 < int(active.size()));
					downBtn->paintRequest() | rpl::on_next([=](QRect) {
						QPainter p(downBtn);
						p.setPen(QPen(st::windowSubTextFg->c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
						const auto c = downBtn->rect().center();
						p.drawLine(QPoint(c.x() - 4, c.y() - 2), QPoint(c.x(), c.y() + 2));
						p.drawLine(QPoint(c.x(), c.y() + 2), QPoint(c.x() + 4, c.y() - 2));
					}, downBtn->lifetime());
				}

				row->sizeValue() | rpl::on_next([=](QSize s) {
					const auto rightPad = 64;
					btn->setGeometry(0, 0, std::max(0, s.width() - rightPad), s.height());
					if (upBtn) {
						upBtn->setGeometry(s.width() - 62, (s.height() - 30) / 2, 28, 30);
					}
					if (downBtn) {
						downBtn->setGeometry(s.width() - 32, (s.height() - 30) / 2, 28, 30);
					}
				}, row->lifetime());
			}
			listWrap->resizeToWidth(box->width());
			content->resizeToWidth(box->width());
		};
		(*rebuildList)();

		const auto resetBtn = content->add(object_ptr<Ui::SettingsButton>(
			content,
			rpl::single(u"Сбросить панель по умолчанию"_q),
			st::settingsButtonNoIcon));
		resetBtn->setClickedCallback([=] {
			auto &s = Settings::instance();
			s.setSideRailItems(u"saved,archive,ghost,avntg,settings"_q);
			s.setSideRailNavPos(0);
			s.setSideRailShowMenu(true);
			s.setSideRailShowEdit(true);
			s.setSideRailCompact(false);
			posStrip->update();
			(*rebuildList)();
		});

		Ui::AddDividerText(
			content,
			rpl::single(u"Правый клик по боковой панели папок открывает эти настройки. Панель отображается, когда папки включены сбоку."_q));

		box->addButton(rpl::single(u"Готово"_q), [=] {
			box->closeBox();
		});
	}));
}

} // namespace AvnTg::SideRail

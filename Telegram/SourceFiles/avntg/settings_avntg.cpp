/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/settings_avntg.h"

#include "avntg/avntg_ai_client.h"
#include "avntg/avntg_cold_archive_box.h"
#include "avntg/avntg_ghost.h"
#include "avntg/avntg_litegram.h"
#include "avntg/avntg_live_wallpapers.h"
#include "avntg/avntg_memory.h"
#include "avntg/avntg_settings.h"
#include "avntg/avntg_side_rail.h"
#include "avntg/avntg_typing_anim.h"
#include "avntg/avntg_vps.h"
#include "avntg/avntg_wallpapers.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "ui/boxes/confirm_box.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <algorithm>
#include <array>
#include <vector>

namespace Settings {
namespace {

using namespace Builder;

not_null<Ui::PasswordInput*> AddPasswordRow(
		not_null<Ui::GenericBox*> box,
		rpl::producer<QString> placeholder,
		const QString &value) {
	const auto &fieldSt = st::defaultInputField;
	const auto row = box->addRow(
		object_ptr<Ui::RpWidget>(box),
		st::boxPadding);
	row->resize(row->width(), fieldSt.heightMin);
	const auto field = Ui::CreateChild<Ui::PasswordInput>(
		row,
		fieldSt,
		std::move(placeholder),
		value);
	row->sizeValue() | rpl::on_next([=](QSize size) {
		field->resize(size.width(), field->height());
	}, row->lifetime());
	return field;
}

template <typename Getter>
[[nodiscard]] rpl::producer<bool> ReactiveFlag(Getter &&getter) {
	return rpl::single(rpl::empty) | rpl::then(
		::AvnTg::Settings::instance().changes()
	) | rpl::map([getter] {
		return getter(::AvnTg::Settings::instance());
	}) | rpl::distinct_until_changed();
}

template <typename Getter, typename Setter>
Ui::SettingsButton *AddToggle(
		SectionBuilder &builder,
		QString id,
		QString title,
		const style::icon *icon,
		QStringList keywords,
		rpl::producer<bool> producer,
		Getter &&currentValue,
		Setter &&applyValue,
		rpl::producer<bool> shown = rpl::producer<bool>()) {
	const auto button = builder.addButton({
		.id = std::move(id),
		.title = rpl::single(std::move(title)),
		.icon = { icon },
		.toggled = std::move(producer),
		.keywords = std::move(keywords),
		.shown = std::move(shown),
	});
	if (button) {
		button->toggledChanges(
		) | rpl::filter([currentValue](bool checked) {
			return checked != currentValue();
		}) | rpl::on_next([applyValue](bool checked) {
			applyValue(checked);
		}, button->lifetime());
	}
	return button;
}

[[nodiscard]] QString AiConnectionLabel() {
	const auto &s = ::AvnTg::Settings::instance();
	if (s.aiApiKey().trimmed().isEmpty()) {
		return u"Не настроен"_q;
	}
	return u"%1 • %2"_q.arg(s.aiProvider(), s.aiModel());
}

[[nodiscard]] QString ColdArchiveCountLabel() {
	const auto count = int(::AvnTg::Settings::instance().frozenPeers().size());
	return (count == 0) ? u"0 чатов"_q : QString::number(count);
}

[[nodiscard]] QString AutoDotExclusionsCountLabel() {
	const auto count = int(::AvnTg::Settings::instance().autoDotExcludedPeers().size());
	return (count == 0) ? u"Нет"_q : QString::number(count);
}

void ShowAutoDotExclusionsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Исключения авто-точки"_q));
		box->setWidth(st::boxWideWidth);

		const auto container = box->verticalLayout();
		const auto rebuild = std::make_shared<Fn<void()>>();
		*rebuild = [=] {
			container->clear();
			const auto &excluded = ::AvnTg::Settings::instance().autoDotExcludedPeers();
			if (excluded.empty()) {
				container->add(
					object_ptr<Ui::FlatLabel>(
						container,
						u"Нет исключённых чатов.\nПКМ по чату → «Отключить авто-точку в чате»."_q,
						st::boxLabel),
					st::boxPadding);
			} else {
				for (const auto rawId : excluded) {
					const auto peer = controller->session().data().peer(PeerId(rawId));
					const auto title = peer->name().isEmpty()
						? u"Чат #%1"_q.arg(rawId)
						: peer->name();
					const auto row = container->add(
						object_ptr<Ui::SettingsButton>(
							container,
							rpl::single(title + u"  ·  Удалить"_q),
							st::settingsButton));
					row->setClickedCallback([=] {
						::AvnTg::Settings::instance().setAutoDotExcluded(rawId, false);
						controller->showToast(u"Чат убран из исключений авто-точки"_q);
						if (rebuild && *rebuild) {
							(*rebuild)();
						}
					});
				}
			}
		};
		(*rebuild)();

		if (!::AvnTg::Settings::instance().autoDotExcludedPeers().empty()) {
			box->addLeftButton(rpl::single(u"Очистить все"_q), [=] {
				::AvnTg::Settings::instance().clearAutoDotExclusions();
				controller->showToast(u"Список исключений авто-точки очищен"_q);
				if (rebuild && *rebuild) {
					(*rebuild)();
				}
			});
		}
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void ShowAiCredentialsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto &s = ::AvnTg::Settings::instance();
		box->setTitle(rpl::single(u"Подключение AI (Gemini / Groq / OpenAI)"_q));
		box->setWidth(st::boxWideWidth);

		const auto modelField = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				rpl::single(u"Модель (напр. gemini-2.0-flash)"_q),
				s.aiModel()),
			st::boxPadding);
		const auto endpointField = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				rpl::single(u"Custom Endpoint URL (опционально)"_q),
				s.aiEndpoint()),
			st::boxPadding);
		const auto keyField = AddPasswordRow(
			box,
			rpl::single(u"API-ключ (хранится в Windows DPAPI)"_q),
			s.aiApiKey());

		box->addButton(tr::lng_settings_save(), [=] {
			auto &cfg = ::AvnTg::Settings::instance();
			cfg.setAiModel(modelField->getLastText());
			cfg.setAiEndpoint(endpointField->getLastText());
			cfg.setAiApiKey(keyField->getLastText());
			controller->showToast(u"Настройки AI сохранены (zero-retention)"_q);
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ShowAiPromptEditorBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto &s = ::AvnTg::Settings::instance();
		box->setTitle(rpl::single(u"Промпты AI-тем"_q));
		box->setWidth(st::boxWideWidth);

		struct FieldPair {
			QString id;
			QPointer<Ui::InputField> field;
		};
		auto fields = std::make_shared<std::vector<FieldPair>>();
		for (const auto &theme : s.aiThemes()) {
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					QString::fromStdString(theme.name),
					st::boxLabel),
				QMargins(st::boxPadding.left(), 8, st::boxPadding.right(), 2));
			const auto field = box->addRow(
				object_ptr<Ui::InputField>(
					box,
					st::defaultInputField,
					Ui::InputField::Mode::MultiLine,
					rpl::single(u"Системный промпт"_q),
					QString::fromStdString(theme.systemPrompt)),
				st::boxPadding);
			fields->push_back({ QString::fromStdString(theme.id), field });
		}
		box->addButton(tr::lng_settings_save(), [=] {
			auto &cfg = ::AvnTg::Settings::instance();
			for (const auto &pair : *fields) {
				if (pair.field) {
					cfg.setAiThemePrompt(pair.id, pair.field->getLastText());
				}
			}
			controller->showToast(u"Промпты AI обновлены"_q);
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ShowPinConfigBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"PIN суб-архива (опционально)"_q));
		const auto field = AddPasswordRow(
			box,
			rpl::single(u"Новый PIN (пусто = без блокировки)"_q),
			QString());
		box->addButton(tr::lng_settings_save(), [=] {
			const auto pin = field->getLastText().trimmed();
			if (pin.isEmpty()) {
				::AvnTg::Settings::instance().clearColdArchivePin();
				controller->showToast(u"PIN суб-архива снят"_q);
			} else {
				::AvnTg::Settings::instance().setColdArchivePin(pin);
				controller->showToast(u"PIN суб-архива установлен"_q);
			}
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		box->setFocusCallback([=] { field->setFocusFast(); });
	}));
}

const SectionBuildMethod kAvnTgSection = BuildHelper::Build([](SectionBuilder &builder) {
	const auto controller = builder.controller();
	const auto container = builder.container();

	builder.addSkip();
	AddAvnTgBackgroundControls(builder);

	builder.addSkip();
	AddAvnTgGlassControls(builder);

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/ai"_q,
		.title = rpl::single(u"Авто-точка и AI-редактор"_q),
		.keywords = { u"точка"_q, u"авто"_q, u"ai"_q, u"gemini"_q, u"groq"_q, u"openai"_q, u"пунктуация"_q },
	});
	AddToggle(
		builder,
		u"avntg/ai/autodot"_q,
		u"Авто-точка при отправке"_q,
		&st::menuIconEdit,
		{ u"авто-точка"_q, u"точка"_q, u"dot"_q },
		ReactiveFlag([](const auto &s) { return s.aiAutoDotOnSend(); }),
		[] { return ::AvnTg::Settings::instance().aiAutoDotOnSend(); },
		[](bool value) { ::AvnTg::Settings::instance().setAiAutoDotOnSend(value); });
	builder.addButton({
		.id = u"avntg/ai/autodot_exclusions"_q,
		.title = rpl::single(u"Исключения авто-точки"_q),
		.icon = { &st::menuIconStealth },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().aiChanged()
		) | rpl::map([] { return AutoDotExclusionsCountLabel(); }),
		.onClick = [=] { ShowAutoDotExclusionsBox(controller); },
		.keywords = { u"авто-точка"_q, u"исключения"_q, u"чаты"_q },
	});
	AddToggle(
		builder,
		u"avntg/ai/enabled"_q,
		u"AI-редактор над полем ввода (кнопка AI)"_q,
		&st::menuIconBot,
		{ u"ai"_q, u"редактор"_q, u"подсказка"_q },
		ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
		[] { return ::AvnTg::Settings::instance().aiEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setAiEnabled(value); });
	builder.addButton({
		.id = u"avntg/ai/credentials"_q,
		.title = rpl::single(u"Подключение AI (модель и ключ)"_q),
		.icon = { &st::menuIconLock },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().aiChanged()
		) | rpl::map([] { return AiConnectionLabel(); }),
		.onClick = [=] { ShowAiCredentialsBox(controller); },
		.shown = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/ai/provider"_q,
		.title = rpl::single(u"Провайдер AI"_q),
		.icon = { &st::menuIconBotCommands },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().aiChanged()
		) | rpl::map([] {
			return ::AvnTg::Settings::instance().aiProvider();
		}),
		.onClick = [=] {
			static const auto kOptions = std::vector<QString>{
				u"gemini"_q,
				u"groq"_q,
				u"openai"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().aiProvider();
			const auto it = std::find(kOptions.begin(), kOptions.end(), cur);
			const auto idx = (it != kOptions.end()) ? int(it - kOptions.begin()) : 0;
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Выберите AI-провайдер"_q),
				.options = kOptions,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kOptions.size())) {
						::AvnTg::Settings::instance().setAiProvider(kOptions[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/ai/prompts"_q,
		.title = rpl::single(u"Промпты 4 тем"_q),
		.icon = { &st::menuIconEdit },
		.onClick = [=] { ShowAiPromptEditorBox(controller); },
		.shown = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/ai/debounce"_q,
		.title = rpl::single(u"Задержка (debounce)"_q),
		.icon = { &st::menuIconManage },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().aiChanged()
		) | rpl::map([] {
			return u"%1 мс"_q.arg(::AvnTg::Settings::instance().aiDebounceMs());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 4>{ 300, 500, 750, 1000 };
			static const auto kLabels = std::vector<QString>{
				u"300 мс"_q,
				u"500 мс (по умолчанию)"_q,
				u"750 мс"_q,
				u"1000 мс"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().aiDebounceMs();
			auto idx = 1;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Задержка AI-анализа"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setAiDebounceMs(kValues[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/ai/ping"_q,
		.title = rpl::single(u"Проверить соединение с AI"_q),
		.icon = { &st::menuIconInfo },
		.onClick = [=] {
			const auto client = container
				? container->lifetime().make_state<::AvnTg::AiClient>()
				: nullptr;
			if (!client) {
				return;
			}
			controller->showToast(u"Проверка соединения с AI..."_q);
			client->testConnection(crl::guard(container, [=](bool ok, int ms, QString detail) {
				controller->showToast(ok
					? u"AI OK (%1 мс): %2"_q.arg(ms).arg(detail)
					: u"Ошибка AI: %1"_q.arg(detail));
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Авто-точка добавляет точку в конце сообщения при отправке (кроме команд / и знаков препинания) и не требует API-ключа. API-ключ AI шифруется через Windows DPAPI."_q));

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/folders"_q,
		.title = rpl::single(u"Папки и интерфейс"_q),
		.keywords = { u"папки"_q, u"каналы"_q, u"username"_q, u"stories"_q, u"видео"_q, u"поиск"_q },
	});
	AddToggle(
		builder,
		u"avntg/folders/top"_q,
		u"Папки сверху над чатами"_q,
		&st::menuIconShowInFolder,
		{ u"папки"_q, u"сверху"_q, u"сбоку"_q },
		rpl::single(
			Core::App().settings().chatFiltersHorizontal()
		) | rpl::then(
			Core::App().settings().chatFiltersHorizontalChanges()
		) | rpl::distinct_until_changed(),
		[] { return Core::App().settings().chatFiltersHorizontal(); },
		[](bool value) {
			auto &core = Core::App().settings();
			core.setChatFiltersHorizontal(value);
			Core::App().saveSettingsDelayed();
		});
	AddToggle(
		builder,
		u"avntg/folders/channels"_q,
		u"Показывать папку «Каналы»"_q,
		&st::menuIconTagFilter,
		{ u"каналы"_q, u"папки"_q },
		ReactiveFlag([](const auto &s) { return s.showChannelsFolder(); }),
		[] { return ::AvnTg::Settings::instance().showChannelsFolder(); },
		[](bool value) { ::AvnTg::Settings::instance().setShowChannelsFolder(value); });
	AddToggle(
		builder,
		u"avntg/ui/username"_q,
		u"Показывать @username рядом с именем"_q,
		&st::menuIconProfile,
		{ u"username"_q, u"ник"_q },
		ReactiveFlag([](const auto &s) { return s.showInlineUsername(); }),
		[] { return ::AvnTg::Settings::instance().showInlineUsername(); },
		[](bool value) { ::AvnTg::Settings::instance().setShowInlineUsername(value); });
	AddToggle(
		builder,
		u"avntg/ui/stories"_q,
		u"Скрыть Истории (Stories)"_q,
		&st::menuIconStealth,
		{ u"stories"_q, u"истории"_q },
		ReactiveFlag([](const auto &s) { return s.hideStories(); }),
		[] { return ::AvnTg::Settings::instance().hideStories(); },
		[](bool value) { ::AvnTg::Settings::instance().setHideStories(value); });
	AddToggle(
		builder,
		u"avntg/media/video"_q,
		u"Автовоспроизведение видео"_q,
		&st::menuIconGif,
		{ u"видео"_q, u"автовоспроизведение"_q },
		ReactiveFlag([](const auto &s) { return s.videoAutoPlay(); }),
		[] { return ::AvnTg::Settings::instance().videoAutoPlay(); },
		[](bool value) { ::AvnTg::Settings::instance().setVideoAutoPlay(value); });
	AddToggle(
		builder,
		u"avntg/search/local"_q,
		u"Локальный поиск по умолчанию"_q,
		&st::menuIconSearch,
		{ u"поиск"_q, u"локальный"_q },
		ReactiveFlag([](const auto &s) { return s.localSearchFirst(); }),
		[] { return ::AvnTg::Settings::instance().localSearchFirst(); },
		[](bool value) { ::AvnTg::Settings::instance().setLocalSearchFirst(value); });
	AddToggle(
		builder,
		u"avntg/pdf/enabled"_q,
		u"Встроенный просмотрщик PDF (WinRT)"_q,
		&st::menuIconNewWindow,
		{ u"pdf"_q, u"просмотрщик"_q, u"документы"_q },
		ReactiveFlag([](const auto &s) { return s.pdfViewerEnabled(); }),
		[] { return ::AvnTg::Settings::instance().pdfViewerEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setPdfViewerEnabled(value); });
	builder.addButton({
		.id = u"avntg/typing/open"_q,
		.title = rpl::single(u"Анимация набора текста и частиц"_q),
		.icon = { &st::menuIconEdit },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().typingAnimChanged()
		) | rpl::map([] {
			return ::AvnTg::TypingAnim::SummaryLabel();
		}),
		.onClick = [=] { ::AvnTg::TypingAnim::ShowSettingsBox(controller); },
	});
	builder.addButton({
		.id = u"avntg/siderail/open"_q,
		.title = rpl::single(u"Настроить боковую панель (Side Rail)"_q),
		.icon = { &st::menuIconManage },
		.onClick = [=] { ::AvnTg::SideRail::ShowSettingsBox(controller); },
	});
	builder.addButton({
		.id = u"avntg/litegram/open"_q,
		.title = rpl::single(u"LiteGram — скрытие лишних пунктов"_q),
		.icon = { &st::menuIconDelete },
		.onClick = [=] { ::AvnTg::LiteGram::ShowSettingsBox(controller); },
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/streamer"_q,
		.title = rpl::single(u"Режим стримера"_q),
		.keywords = { u"streamer"_q, u"стрим"_q, u"конфиденциальность"_q },
	});
	AddToggle(
		builder,
		u"avntg/streamer/enabled"_q,
		u"Режим стримера"_q,
		&st::menuIconLock,
		{ u"streamer"_q, u"стрим"_q },
		ReactiveFlag([](const auto &s) { return s.streamerMode(); }),
		[] { return ::AvnTg::Settings::instance().streamerMode(); },
		[](bool value) { ::AvnTg::Settings::instance().setStreamerMode(value); });
	AddToggle(
		builder,
		u"avntg/streamer/messages"_q,
		u"Показывать сообщения в открытом чате"_q,
		&st::menuIconShowInChat,
		{ u"сообщения"_q, u"стрим"_q },
		ReactiveFlag([](const auto &s) { return s.streamerShowMessages(); }),
		[] { return ::AvnTg::Settings::instance().streamerShowMessages(); },
		[](bool value) { ::AvnTg::Settings::instance().setStreamerShowMessages(value); },
		ReactiveFlag([](const auto &s) { return s.streamerMode(); }));
	AddToggle(
		builder,
		u"avntg/streamer/nicknames"_q,
		u"Показывать ники/имена собеседников"_q,
		&st::menuIconProfile,
		{ u"ники"_q, u"имена"_q, u"стрим"_q },
		ReactiveFlag([](const auto &s) { return s.streamerShowNicknames(); }),
		[] { return ::AvnTg::Settings::instance().streamerShowNicknames(); },
		[](bool value) { ::AvnTg::Settings::instance().setStreamerShowNicknames(value); },
		ReactiveFlag([](const auto &s) { return s.streamerMode(); }));
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"В режиме стримера всегда скрываются @username, телефоны, превью других чатов, Архив и автозагрузка медиа."_q));

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/ghost"_q,
		.title = rpl::single(u"Скрытие активности (Ghost Mode)"_q),
		.keywords = { u"ghost"_q, u"невидимка"_q, u"онлайн"_q, u"чтение"_q },
	});
	AddToggle(
		builder,
		u"avntg/ghost/enabled"_q,
		u"Режим скрытия активности"_q,
		&st::menuIconStealth,
		{ u"ghost"_q, u"невидимка"_q },
		ReactiveFlag([](const auto &s) { return s.ghostMode(); }),
		[] { return ::AvnTg::Settings::instance().ghostMode(); },
		[](bool value) {
			::AvnTg::Settings::instance().setGhostMode(value);
			::AvnTg::Ghost::ResetSessionWarnings();
		});
	AddToggle(
		builder,
		u"avntg/ghost/online"_q,
		u"Скрывать статус «в сети»"_q,
		&st::menuIconStealthLocked,
		{ u"онлайн"_q, u"в сети"_q },
		ReactiveFlag([](const auto &s) { return s.ghostHideOnline(); }),
		[] { return ::AvnTg::Settings::instance().ghostHideOnline(); },
		[](bool value) { ::AvnTg::Settings::instance().setGhostHideOnline(value); },
		ReactiveFlag([](const auto &s) { return s.ghostMode(); }));
	AddToggle(
		builder,
		u"avntg/ghost/read"_q,
		u"Не отправлять автопрочтение"_q,
		&st::menuIconStealthLocked,
		{ u"чтение"_q, u"прочитано"_q },
		ReactiveFlag([](const auto &s) { return s.ghostHideRead(); }),
		[] { return ::AvnTg::Settings::instance().ghostHideRead(); },
		[](bool value) { ::AvnTg::Settings::instance().setGhostHideRead(value); },
		ReactiveFlag([](const auto &s) { return s.ghostMode(); }));
	AddToggle(
		builder,
		u"avntg/ghost/typing"_q,
		u"Скрывать «печатает...»"_q,
		&st::menuIconStealthLocked,
		{ u"печатает"_q, u"typing"_q },
		ReactiveFlag([](const auto &s) { return s.ghostHideTyping(); }),
		[] { return ::AvnTg::Settings::instance().ghostHideTyping(); },
		[](bool value) { ::AvnTg::Settings::instance().setGhostHideTyping(value); },
		ReactiveFlag([](const auto &s) { return s.ghostMode(); }));
	AddToggle(
		builder,
		u"avntg/ghost/warn"_q,
		u"Предупреждать перед раскрытием"_q,
		&st::menuIconInfo,
		{ u"предупреждение"_q, u"раскрытие"_q },
		ReactiveFlag([](const auto &s) { return s.ghostWarnBeforeReveal(); }),
		[] { return ::AvnTg::Settings::instance().ghostWarnBeforeReveal(); },
		[](bool value) { ::AvnTg::Settings::instance().setGhostWarnBeforeReveal(value); },
		ReactiveFlag([](const auto &s) { return s.ghostMode(); }));
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"При действиях, которые раскрывают активность (отправка, прочтение, реакция), AvnGram покажет предупреждение с точным списком того, что станет видно."_q));

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/archive"_q,
		.title = rpl::single(u"Суб-архив (Cold Archive)"_q),
		.keywords = { u"archive"_q, u"архив"_q, u"заморозка"_q },
	});
	builder.addButton({
		.id = u"avntg/archive/open"_q,
		.title = rpl::single(u"Открыть суб-архив"_q),
		.icon = { &st::menuIconArchiveOpen },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().coldArchiveChanged()
		) | rpl::map([] { return ColdArchiveCountLabel(); }),
		.onClick = [=] { ::AvnTg::ShowColdArchive(controller); },
	});
	AddToggle(
		builder,
		u"avntg/archive/hidden"_q,
		u"Спрятать закреп суб-архива в Архиве"_q,
		&st::menuIconArchive,
		{ u"архив"_q, u"спрятать"_q },
		ReactiveFlag([](const auto &s) { return s.coldArchiveHidden(); }),
		[] { return ::AvnTg::Settings::instance().coldArchiveHidden(); },
		[](bool value) { ::AvnTg::Settings::instance().setColdArchiveHidden(value); });
	builder.addButton({
		.id = u"avntg/archive/pin"_q,
		.title = rpl::single(u"PIN суб-архива"_q),
		.icon = { &st::menuIconLock },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().coldArchiveChanged()
		) | rpl::map([] {
			return ::AvnTg::Settings::instance().coldArchivePinHash().isEmpty()
				? u"Выкл"_q
				: u"Установлен"_q;
		}),
		.onClick = [=] { ShowPinConfigBox(controller); },
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/ram"_q,
		.title = rpl::single(u"Оптимизация и ОЗУ (RAM Limiter)"_q),
		.keywords = { u"ram"_q, u"озу"_q, u"память"_q, u"кэш"_q, u"оптимизация"_q, u"лимит"_q },
	});
	const auto ramRefresh = std::make_shared<rpl::event_stream<>>();
	AddToggle(
		builder,
		u"avntg/ram/enabled"_q,
		u"Умный ограничитель ОЗУ"_q,
		&st::menuIconManage,
		{ u"ram"_q, u"озу"_q, u"лимит"_q },
		ReactiveFlag([](const auto &s) { return s.ramLimiterEnabled(); }),
		[] { return ::AvnTg::Settings::instance().ramLimiterEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setRamLimiterEnabled(value); });
	builder.addButton({
		.id = u"avntg/ram/limit"_q,
		.title = rpl::single(u"Лимит ОЗУ"_q),
		.icon = { &st::menuIconInfo },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().optimizationChanged()
		) | rpl::map([] {
			return u"%1 МБ"_q.arg(::AvnTg::Settings::instance().ramLimitMb());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 6>{ 256, 384, 512, 768, 1024, 1536 };
			static const auto kLabels = std::vector<QString>{
				u"256 МБ (эконом)"_q,
				u"384 МБ"_q,
				u"512 МБ (стандарт)"_q,
				u"768 МБ"_q,
				u"1024 МБ (1 ГБ)"_q,
				u"1536 МБ (1.5 ГБ)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().ramLimitMb();
			auto idx = 2;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Лимит ОЗУ (RAM Limiter)"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setRamLimitMb(kValues[selected]);
						controller->showToast(u"Лимит ОЗУ: %1 МБ"_q.arg(kValues[selected]));
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.ramLimiterEnabled(); }),
	});
	AddToggle(
		builder,
		u"avntg/ram/hard"_q,
		u"Жёсткий лимит (Hard Mode)"_q,
		&st::menuIconLock,
		{ u"hard"_q, u"жёсткий"_q, u"озу"_q },
		ReactiveFlag([](const auto &s) { return s.ramLimiterHard(); }),
		[] { return ::AvnTg::Settings::instance().ramLimiterHard(); },
		[](bool value) { ::AvnTg::Settings::instance().setRamLimiterHard(value); },
		ReactiveFlag([](const auto &s) { return s.ramLimiterEnabled(); }));
	AddToggle(
		builder,
		u"avntg/ram/minimize"_q,
		u"Очищать ОЗУ при сворачивании"_q,
		&st::menuIconRestore,
		{ u"сворачивание"_q, u"очистка"_q, u"озу"_q },
		ReactiveFlag([](const auto &s) { return s.trimMemoryOnMinimize(); }),
		[] { return ::AvnTg::Settings::instance().trimMemoryOnMinimize(); },
		[](bool value) { ::AvnTg::Settings::instance().setTrimMemoryOnMinimize(value); });
	builder.addButton({
		.id = u"avntg/ram/trim"_q,
		.title = rpl::single(u"Очистить кэш ОЗУ сейчас"_q),
		.icon = { &st::menuIconDelete },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().optimizationChanged()
		) | rpl::then(
			ramRefresh->events()
		) | rpl::map([] {
			const auto stats = ::AvnTg::Memory::CurrentStats();
			return (stats.workingSetMb > 0)
				? u"~%1 МБ"_q.arg(stats.workingSetMb)
				: u"Готово"_q;
		}),
		.onClick = [=] {
			const auto before = ::AvnTg::Memory::CurrentWorkingSetMb();
			const auto freed = ::AvnTg::Memory::RunTrimNow(true);
			const auto after = ::AvnTg::Memory::CurrentWorkingSetMb();
			ramRefresh->fire({});
			controller->showToast(u"ОЗУ очищено: %1 МБ → %2 МБ (освобождено %3 МБ)"_q
				.arg(before)
				.arg(after)
				.arg(freed));
		},
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Soft-режим мягко сбрасывает лишний кэш на 80% лимита, Hard-режим задаёт жёсткий потолок Windows Working Set. Фото с дисковым кэшем больше не дублируются в ОЗУ, а кэш строк списка чатов ограничен 60 записями."_q));

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/vps"_q,
		.title = rpl::single(u"Сеть и VPS (Обход блокировок)"_q),
		.keywords = { u"vps"_q, u"рф"_q, u"прокси"_q, u"vless"_q, u"reality"_q, u"sing-box"_q },
	});
	builder.addButton({
		.id = u"avntg/vps/setup"_q,
		.title = rpl::single(u"Настроить VPS (VLESS + Reality)"_q),
		.icon = { &st::menuIconNetwork },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Vps::StateChanges()
		) | rpl::map([] {
			return ::AvnTg::Vps::StatusBadgeText();
		}),
		.onClick = [=] { ::AvnTg::Vps::ShowSetupModal(controller); },
	});
	builder.addButton({
		.id = u"avntg/vps/mode"_q,
		.title = rpl::single(u"Режим обхода"_q),
		.icon = { &st::menuIconManage },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().vpsChanged()
		) | rpl::map([] {
			switch (::AvnTg::Settings::instance().vpsMode()) {
			case 1: return u"Всегда VPS"_q;
			case 2: return u"Выкл"_q;
			default: return u"Auto"_q;
			}
		}),
		.onClick = [=] {
			static const auto kLabels = std::vector<QString>{
				u"Auto (РФ / таймаут)"_q,
				u"Всегда через VPS"_q,
				u"Выкл (прямое подключение)"_q,
			};
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Режим работы VPS"_q),
				.options = kLabels,
				.initialSelection = ::AvnTg::Settings::instance().vpsMode(),
				.callback = [=](int selected) {
					::AvnTg::Settings::instance().setVpsMode(selected);
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/vps/timeout"_q,
		.title = rpl::single(u"Таймаут срабатывания Auto"_q),
		.icon = { &st::menuIconInfo },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().vpsChanged()
		) | rpl::map([] {
			return u"%1 сек"_q.arg(::AvnTg::Settings::instance().vpsTimeoutSec());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 4>{ 3, 5, 10, 15 };
			static const auto kLabels = std::vector<QString>{
				u"3 сек"_q,
				u"5 сек (по умолчанию)"_q,
				u"10 сек"_q,
				u"15 сек"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().vpsTimeoutSec();
			auto idx = 1;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Таймаут ожидания Telegram"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setVpsTimeoutSec(kValues[selected]);
					}
				},
			}));
		},
	});
	AddToggle(
		builder,
		u"avntg/vps/geo"_q,
		u"Автоопределение РФ по IP при запуске"_q,
		&st::menuIconStealth,
		{ u"рф"_q, u"geo"_q, u"ip"_q },
		ReactiveFlag([](const auto &s) { return s.vpsAutoDetectRf(); }),
		[] { return ::AvnTg::Settings::instance().vpsAutoDetectRf(); },
		[](bool value) { ::AvnTg::Settings::instance().setVpsAutoDetectRf(value); });
	AddToggle(
		builder,
		u"avntg/vps/automodal"_q,
		u"Авто-окно настройки при сбое связи"_q,
		&st::menuIconLock,
		{ u"окно"_q, u"авто"_q, u"сбой"_q },
		ReactiveFlag([](const auto &s) { return s.vpsAutoModal(); }),
		[] { return ::AvnTg::Settings::instance().vpsAutoModal(); },
		[](bool value) { ::AvnTg::Settings::instance().setVpsAutoModal(value); });
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Локальный loopback-туннель 127.0.0.1 (VLESS + XTLS-Reality через sing-box / xray) без хранения секретов в бинарнике и логах. Профиль шифруется Windows DPAPI."_q));

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/config"_q,
		.title = rpl::single(u"Конфигурация и сброс"_q),
		.keywords = { u"export"_q, u"import"_q, u"config"_q, u"json"_q, u"сброс"_q },
	});
	builder.addButton({
		.id = u"avntg/config/export"_q,
		.title = rpl::single(u"Экспортировать настройки (без API-ключей)"_q),
		.icon = { &st::menuIconExport },
		.onClick = [=] {
			FileDialog::GetWritePath(
				container,
				u"Экспорт конфигурации AvnGram"_q,
				u"JSON (*.json)"_q,
				u"avntg_config.json"_q,
				crl::guard(container, [=](QString &&path) {
					QString error;
					if (::AvnTg::Settings::instance().exportConfigToFile(path, false, &error)) {
						controller->showToast(u"Конфигурация экспортирована"_q);
					} else {
						controller->showToast(error);
					}
				}));
		},
	});
	builder.addButton({
		.id = u"avntg/config/import"_q,
		.title = rpl::single(u"Импортировать конфигурацию"_q),
		.icon = { &st::menuIconImportTheme },
		.onClick = [=] {
			FileDialog::GetOpenPath(
				container,
				u"Импорт конфигурации AvnGram"_q,
				u"JSON (*.json)"_q,
				crl::guard(container, [=](FileDialog::OpenResult &&result) {
					if (result.paths.isEmpty()) {
						return;
					}
					QString error;
					if (::AvnTg::Settings::instance().importConfigFromFile(
							result.paths.front(),
							&error)) {
						controller->showToast(u"Конфигурация импортирована"_q);
					} else {
						controller->showToast(error);
					}
				}));
		},
	});
	builder.addButton({
		.id = u"avntg/config/reset"_q,
		.title = rpl::single(u"Сбросить настройки AvnGram"_q),
		.icon = { &st::menuIconRestore },
		.onClick = [=] {
			controller->show(Ui::MakeConfirmBox({
				.text = u"Сбросить все настройки AvnGram к значениям по умолчанию? API-ключ AI сохранится."_q,
				.confirmed = [=](Fn<void()> close) {
					::AvnTg::Settings::instance().resetToDefaults();
					::AvnTg::Ghost::ResetSessionWarnings();
					controller->showToast(u"Настройки AvnGram сброшены"_q);
					close();
				},
				.confirmText = rpl::single(u"Сбросить"_q),
				.confirmStyle = &st::attentionBoxButton,
			}));
		},
	});
	builder.addSkip();
});

} // namespace

void AddAvnTgBackgroundControls(Builder::SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addSubsectionTitle({
		.id = u"avntg/bg"_q,
		.title = rpl::single(u"Фон чатов AvnGram — Анимация и Обои"_q),
		.keywords = { u"фон"_q, u"обои"_q, u"анимация"_q, u"терминал"_q, u"matrix"_q, u"логи"_q },
	});
	builder.addButton({
		.id = u"avntg/bg/mode"_q,
		.title = rpl::single(u"Режим фона"_q),
		.icon = { &st::menuIconManage },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return ::AvnTg::BackgroundModeTitle(::AvnTg::Settings::instance().bgMode());
		}),
		.onClick = [=] {
			static const auto kModes = std::vector<QString>{
				u"live"_q,
				u"animated"_q,
				u"static"_q,
				u"theme"_q,
			};
			static const auto kLabels = std::vector<QString>{
				u"Живые видео-обои (21)"_q,
				u"Анимированный (процедурный)"_q,
				u"Статические обои AvnGram (20)"_q,
				u"Стандартный фон темы Telegram"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().bgMode();
			const auto it = std::find(kModes.begin(), kModes.end(), cur);
			const auto idx = (it != kModes.end()) ? int(it - kModes.begin()) : 1;
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Режим фона чатов"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kModes.size())) {
						::AvnTg::Settings::instance().setBgMode(kModes[selected]);
						controller->showToast(
							u"Режим фона: %1"_q.arg(::AvnTg::BackgroundModeTitle(kModes[selected])));
					}
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/bg/live"_q,
		.title = rpl::single(u"Живые видео-обои (21)"_q),
		.icon = { &st::menuIconGif },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return ::AvnTg::LiveWallpapers::Name(::AvnTg::Settings::instance().bgLiveId());
		}),
		.onClick = [=] {
			auto labels = std::vector<QString>();
			const auto count = ::AvnTg::LiveWallpapers::Count();
			labels.reserve(count);
			for (auto i = 1; i <= count; ++i) {
				labels.push_back(::AvnTg::LiveWallpapers::FullTitle(i));
			}
			const auto cur = ::AvnTg::Settings::instance().bgLiveId();
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Живые видео-обои (21)"_q),
				.options = labels,
				.initialSelection = std::clamp(cur - 1, 0, count - 1),
				.callback = [=](int selected) {
					if (selected >= 0 && selected < count) {
						const auto id = selected + 1;
						auto &s = ::AvnTg::Settings::instance();
						s.setBgLiveId(id);
						s.setBgMode(u"live"_q);
						if (::AvnTg::LiveWallpapers::CachedPath(id).isEmpty()) {
							controller->showToast(u"Загрузка видео-обоев: %1..."_q
								.arg(::AvnTg::LiveWallpapers::Name(id)));
							::AvnTg::LiveWallpapers::DownloadVideo(
								id,
								crl::guard(controller, [=](QString saved) {
									controller->showToast(saved.isEmpty()
										? u"Не удалось загрузить видео-обои"_q
										: u"Готово: %1"_q.arg(::AvnTg::LiveWallpapers::Name(id)));
								}));
						} else {
							controller->showToast(u"Видео-обои: %1"_q
								.arg(::AvnTg::LiveWallpapers::Name(id)));
						}
					}
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/bg/animated"_q,
		.title = rpl::single(u"Анимированные фоны (4)"_q),
		.icon = { &st::menuIconBot },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return ::AvnTg::AnimatedWallpaperShortTitle(::AvnTg::Settings::instance().bgAnimatedId());
		}),
		.onClick = [=] {
			const auto &list = ::AvnTg::AnimatedWallpapers();
			auto labels = std::vector<QString>();
			labels.reserve(list.size());
			const auto cur = ::AvnTg::Settings::instance().bgAnimatedId();
			auto idx = 0;
			for (size_t i = 0; i < list.size(); ++i) {
				labels.push_back(list[i].title);
				if (list[i].id == cur) {
					idx = int(i);
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Анимированные фоны"_q),
				.options = labels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					const auto &items = ::AvnTg::AnimatedWallpapers();
					if (selected >= 0 && selected < int(items.size())) {
						auto &s = ::AvnTg::Settings::instance();
						s.setBgAnimatedId(items[selected].id);
						s.setBgMode(u"animated"_q);
						controller->showToast(u"Фон: %1"_q.arg(items[selected].shortTitle));
					}
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/bg/anim_scale"_q,
		.title = rpl::single(u"Размер символов и частиц"_q),
		.icon = { &st::menuIconEdit },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return u"%1%"_q.arg(::AvnTg::Settings::instance().bgAnimScale());
		}),
		.onClick = [=] {
			static const auto kScales = std::array<int, 6>{ 75, 100, 125, 150, 175, 200 };
			static const auto kLabels = std::vector<QString>{
				u"75% (мельче)"_q,
				u"100% (стандарт)"_q,
				u"125% (крупнее)"_q,
				u"150% (большой)"_q,
				u"175% (очень большой)"_q,
				u"200% (максимум)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().bgAnimScale();
			auto idx = 1;
			for (size_t i = 0; i < kScales.size(); ++i) {
				if (kScales[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Размер элементов анимации"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kScales.size())) {
						::AvnTg::Settings::instance().setBgAnimScale(kScales[selected]);
						controller->showToast(u"Размер анимации: %1%"_q.arg(kScales[selected]));
					}
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/bg/static"_q,
		.title = rpl::single(u"Статические обои (20)"_q),
		.icon = { &st::menuIconPhoto },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return ::AvnTg::StaticWallpaperShortTitle(::AvnTg::Settings::instance().bgStaticId());
		}),
		.onClick = [=] {
			const auto &list = ::AvnTg::StaticWallpapers();
			auto labels = std::vector<QString>();
			labels.reserve(list.size());
			const auto cur = ::AvnTg::Settings::instance().bgStaticId();
			auto idx = 0;
			for (size_t i = 0; i < list.size(); ++i) {
				labels.push_back(list[i].title);
				if (list[i].id == cur) {
					idx = int(i);
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Статические обои AvnGram"_q),
				.options = labels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					const auto &items = ::AvnTg::StaticWallpapers();
					if (selected >= 0 && selected < int(items.size())) {
						auto &s = ::AvnTg::Settings::instance();
						s.setBgStaticId(items[selected].id);
						s.setBgMode(u"static"_q);
						controller->showToast(u"Обои: %1"_q.arg(items[selected].shortTitle));
					}
				},
			}));
		},
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Живые фоны работают на ~25 FPS и автоматически ставятся на паузу при сворачивании. Пресет Floating Embers рисует искры поверх выбранной статической обоины."_q));
}

void AddAvnTgGlassControls(Builder::SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addSubsectionTitle({
		.id = u"avntg/glass"_q,
		.title = rpl::single(u"Стеклянный интерфейс (Glass UI)"_q),
		.keywords = { u"glass"_q, u"стекло"_q, u"размытие"_q, u"blur"_q, u"прозрачность"_q },
	});
	AddToggle(
		builder,
		u"avntg/glass/enabled"_q,
		u"Включить Glass UI"_q,
		&st::menuIconPalette,
		{ u"glass"_q, u"стекло"_q },
		ReactiveFlag([](const auto &s) { return s.glassEnabled(); }),
		[] { return ::AvnTg::Settings::instance().glassEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setGlassEnabled(value); });
	builder.addButton({
		.id = u"avntg/glass/blur"_q,
		.title = rpl::single(u"Размытие фона (Blur)"_q),
		.icon = { &st::menuIconManage },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().glassChanged()
		) | rpl::map([] {
			const auto v = ::AvnTg::Settings::instance().glassBlurStrength();
			return (v == 0) ? u"Выкл"_q : QString::number(v);
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 5>{ 0, 10, 18, 28, 40 };
			static const auto kLabels = std::vector<QString>{
				u"0 (без размытия)"_q,
				u"10 (лёгкое)"_q,
				u"18 (стандарт)"_q,
				u"28 (сильное)"_q,
				u"40 (максимум)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().glassBlurStrength();
			auto idx = 2;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Размытие Glass UI"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setGlassBlurStrength(kValues[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.glassEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/glass/panel_opacity"_q,
		.title = rpl::single(u"Прозрачность панелей"_q),
		.icon = { &st::menuIconPhoto },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().glassChanged()
		) | rpl::map([] {
			return u"%1%"_q.arg(::AvnTg::Settings::instance().glassPanelOpacity());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 5>{ 35, 50, 62, 75, 85 };
			static const auto kLabels = std::vector<QString>{
				u"35% (очень прозрачно)"_q,
				u"50%"_q,
				u"62% (стандарт)"_q,
				u"75%"_q,
				u"85% (плотнее)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().glassPanelOpacity();
			auto idx = 2;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Плотность стеклянных панелей"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setGlassPanelOpacity(kValues[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.glassEnabled(); }),
	});
	builder.addButton({
		.id = u"avntg/glass/bubble_opacity"_q,
		.title = rpl::single(u"Прозрачность сообщений"_q),
		.icon = { &st::menuIconShowInChat },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().glassChanged()
		) | rpl::map([] {
			return u"%1%"_q.arg(::AvnTg::Settings::instance().glassBubbleOpacity());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 5>{ 40, 55, 68, 80, 90 };
			static const auto kLabels = std::vector<QString>{
				u"40% (прозрачные)"_q,
				u"55%"_q,
				u"68% (стандарт)"_q,
				u"80%"_q,
				u"90% (почти сплошные)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().glassBubbleOpacity();
			auto idx = 2;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Плотность пузырей сообщений"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setGlassBubbleOpacity(kValues[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.glassEnabled(); }),
	});
	AddToggle(
		builder,
		u"avntg/glass/border"_q,
		u"Стеклянная обводка и блики"_q,
		&st::menuIconEdit,
		{ u"обводка"_q, u"блики"_q, u"glass"_q },
		ReactiveFlag([](const auto &s) { return s.glassBorderEnabled(); }),
		[] { return ::AvnTg::Settings::instance().glassBorderEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setGlassBorderEnabled(value); },
		ReactiveFlag([](const auto &s) { return s.glassEnabled(); }));
	AddToggle(
		builder,
		u"avntg/glass/true_clear"_q,
		u"True Clear — прозрачное окно Windows"_q,
		&st::menuIconStealth,
		{ u"clear"_q, u"прозрачность"_q, u"окно"_q },
		ReactiveFlag([](const auto &s) { return s.trueClearEnabled(); }),
		[] { return ::AvnTg::Settings::instance().trueClearEnabled(); },
		[](bool value) { ::AvnTg::Settings::instance().setTrueClearEnabled(value); });
	builder.addButton({
		.id = u"avntg/glass/true_clear_opacity"_q,
		.title = rpl::single(u"Прозрачность окна True Clear"_q),
		.icon = { &st::menuIconPhoto },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().glassChanged()
		) | rpl::map([] {
			return u"%1%"_q.arg(::AvnTg::Settings::instance().trueClearOpacity());
		}),
		.onClick = [=] {
			static const auto kValues = std::array<int, 6>{ 50, 65, 75, 85, 88, 95 };
			static const auto kLabels = std::vector<QString>{
				u"50% (сильная прозрачность)"_q,
				u"65%"_q,
				u"75%"_q,
				u"85%"_q,
				u"88% (стандарт)"_q,
				u"95% (едва прозрачно)"_q,
			};
			const auto cur = ::AvnTg::Settings::instance().trueClearOpacity();
			auto idx = 4;
			for (size_t i = 0; i < kValues.size(); ++i) {
				if (kValues[i] == cur) {
					idx = int(i);
					break;
				}
			}
			controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Прозрачность окна Windows"_q),
				.options = kLabels,
				.initialSelection = idx,
				.callback = [=](int selected) {
					if (selected >= 0 && selected < int(kValues.size())) {
						::AvnTg::Settings::instance().setTrueClearOpacity(kValues[selected]);
					}
				},
			}));
		},
		.shown = ReactiveFlag([](const auto &s) { return s.trueClearEnabled(); }),
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Эффект матового тёмного стекла с янтарными гранями работает поверх статических и анимированных фонов AvnGram без артефактов прозрачности Windows."_q));
}

Type AvnTgId() {
	return AvnTg::Id();
}

AvnTg::AvnTg(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> AvnTg::title() {
	return rpl::single(u"Настройки AvnGram"_q);
}

void AvnTg::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kAvnTgSection);
	Ui::ResizeFitChild(this, content);
}

} // namespace Settings

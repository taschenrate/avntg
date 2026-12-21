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
#include "avntg/avntg_settings.h"
#include "avntg/avntg_wallpapers.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "lang/lang_keys.h"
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
		u"При действиях, которые раскрывают активность (отправка, прочтение, реакция), AvnTG покажет предупреждение с точным списком того, что станет видно."_q));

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
				u"Экспорт конфигурации AvnTG"_q,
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
				u"Импорт конфигурации AvnTG"_q,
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
		.title = rpl::single(u"Сбросить настройки AvnTG"_q),
		.icon = { &st::menuIconRestore },
		.onClick = [=] {
			controller->show(Ui::MakeConfirmBox({
				.text = u"Сбросить все настройки AvnTG к значениям по умолчанию? API-ключ AI сохранится."_q,
				.confirmed = [=](Fn<void()> close) {
					::AvnTg::Settings::instance().resetToDefaults();
					::AvnTg::Ghost::ResetSessionWarnings();
					controller->showToast(u"Настройки AvnTG сброшены"_q);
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
		.title = rpl::single(u"Фон чатов AvnTG — Анимация и Обои"_q),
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
				u"animated"_q,
				u"static"_q,
				u"theme"_q,
			};
			static const auto kLabels = std::vector<QString>{
				u"Анимированный (живой фон)"_q,
				u"Статические обои AvnTG (20)"_q,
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
				.title = rpl::single(u"Статические обои AvnTG"_q),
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
	return rpl::single(u"Настройки AvnTG"_q);
}

void AvnTg::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kAvnTgSection);
	Ui::ResizeFitChild(this, content);
}

} // namespace Settings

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
	builder.addSubsectionTitle({
		.id = u"avntg/ai"_q,
		.title = rpl::single(u"AI-ассистент ввода (zero-retention)"_q),
		.keywords = { u"ai"_q, u"gemini"_q, u"groq"_q, u"openai"_q, u"пунктуация"_q },
	});
	builder.addButton({
		.id = u"avntg/ai/enabled"_q,
		.title = rpl::single(u"Включить AI-подсказку над полем ввода"_q),
		.icon = { &st::menuIconBot },
		.toggled = ReactiveFlag([](const auto &s) { return s.aiEnabled(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setAiEnabled(!s.aiEnabled());
		},
	});
	builder.addButton({
		.id = u"avntg/ai/autodot"_q,
		.title = rpl::single(u"Авто-точка при отправке"_q),
		.icon = { &st::menuIconEdit },
		.toggled = ReactiveFlag([](const auto &s) { return s.aiAutoDotOnSend(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setAiAutoDotOnSend(!s.aiAutoDotOnSend());
		},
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
	});
	builder.addButton({
		.id = u"avntg/ai/credentials"_q,
		.title = rpl::single(u"Модель, Endpoint и API-ключ"_q),
		.icon = { &st::menuIconLock },
		.onClick = [=] { ShowAiCredentialsBox(controller); },
	});
	builder.addButton({
		.id = u"avntg/ai/prompts"_q,
		.title = rpl::single(u"Редактировать промпты 4 тем"_q),
		.icon = { &st::menuIconEdit },
		.onClick = [=] { ShowAiPromptEditorBox(controller); },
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
			client->testConnection([=](bool ok, int ms, QString detail) {
				controller->showToast(ok
					? u"AI OK (%1 мс): %2"_q.arg(ms).arg(detail)
					: u"Ошибка AI: %1"_q.arg(detail));
			});
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/folders"_q,
		.title = rpl::single(u"Папки и интерфейс"_q),
		.keywords = { u"папки"_q, u"каналы"_q, u"username"_q, u"stories"_q },
	});
	builder.addButton({
		.id = u"avntg/folders/top"_q,
		.title = rpl::single(u"Папки сверху над чатами (иначе сбоку)"_q),
		.icon = { &st::menuIconShowInFolder },
		.toggled = rpl::single(
			Core::App().settings().chatFiltersHorizontal()
		) | rpl::then(Core::App().settings().chatFiltersHorizontalChanges()),
		.onClick = [=] {
			auto &core = Core::App().settings();
			core.setChatFiltersHorizontal(!core.chatFiltersHorizontal());
			Core::App().saveSettingsDelayed();
		},
	});
	builder.addButton({
		.id = u"avntg/folders/channels"_q,
		.title = rpl::single(u"Показывать папку «Каналы»"_q),
		.icon = { &st::menuIconTagFilter },
		.toggled = ReactiveFlag([](const auto &s) { return s.showChannelsFolder(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setShowChannelsFolder(!s.showChannelsFolder());
		},
	});
	builder.addButton({
		.id = u"avntg/ui/username"_q,
		.title = rpl::single(u"Показывать @username рядом с именем"_q),
		.icon = { &st::menuIconProfile },
		.toggled = ReactiveFlag([](const auto &s) { return s.showInlineUsername(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setShowInlineUsername(!s.showInlineUsername());
		},
	});
	builder.addButton({
		.id = u"avntg/ui/stories"_q,
		.title = rpl::single(u"Отключить и скрыть Истории (Stories)"_q),
		.icon = { &st::menuIconStealth },
		.toggled = ReactiveFlag([](const auto &s) { return s.hideStories(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setHideStories(!s.hideStories());
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	AddAvnTgBackgroundControls(builder);

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/ghost"_q,
		.title = rpl::single(u"Скрытие активности (Ghost Mode)"_q),
		.keywords = { u"ghost"_q, u"невидимка"_q, u"онлайн"_q, u"чтение"_q },
	});
	builder.addButton({
		.id = u"avntg/ghost/enabled"_q,
		.title = rpl::single(u"Режим скрытия активности"_q),
		.icon = { &st::menuIconStealth },
		.toggled = ReactiveFlag([](const auto &s) { return s.ghostMode(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setGhostMode(!s.ghostMode());
			::AvnTg::Ghost::ResetSessionWarnings();
		},
	});
	builder.addButton({
		.id = u"avntg/ghost/online"_q,
		.title = rpl::single(u"Скрывать статус «в сети»"_q),
		.icon = { &st::menuIconStealthLocked },
		.toggled = ReactiveFlag([](const auto &s) { return s.ghostHideOnline(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setGhostHideOnline(!s.ghostHideOnline());
		},
	});
	builder.addButton({
		.id = u"avntg/ghost/read"_q,
		.title = rpl::single(u"Не отправлять автопрочтение сообщений"_q),
		.icon = { &st::menuIconStealthLocked },
		.toggled = ReactiveFlag([](const auto &s) { return s.ghostHideRead(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setGhostHideRead(!s.ghostHideRead());
		},
	});
	builder.addButton({
		.id = u"avntg/ghost/typing"_q,
		.title = rpl::single(u"Скрывать «печатает...»"_q),
		.icon = { &st::menuIconStealthLocked },
		.toggled = ReactiveFlag([](const auto &s) { return s.ghostHideTyping(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setGhostHideTyping(!s.ghostHideTyping());
		},
	});
	builder.addButton({
		.id = u"avntg/ghost/warn"_q,
		.title = rpl::single(u"Предупреждать о действиях, раскрывающих активность"_q),
		.icon = { &st::menuIconInfo },
		.toggled = ReactiveFlag([](const auto &s) { return s.ghostWarnBeforeReveal(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setGhostWarnBeforeReveal(!s.ghostWarnBeforeReveal());
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/streamer"_q,
		.title = rpl::single(u"Режим стримера"_q),
		.keywords = { u"streamer"_q, u"стрим"_q, u"конфиденциальность"_q },
	});
	builder.addButton({
		.id = u"avntg/streamer/enabled"_q,
		.title = rpl::single(u"Режим стримера (скрывать конфиденциальную инфу)"_q),
		.icon = { &st::menuIconLock },
		.toggled = ReactiveFlag([](const auto &s) { return s.streamerMode(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setStreamerMode(!s.streamerMode());
		},
	});
	builder.addButton({
		.id = u"avntg/streamer/messages"_q,
		.title = rpl::single(u"Показывать сообщения в открытом чате"_q),
		.icon = { &st::menuIconShowInChat },
		.toggled = ReactiveFlag([](const auto &s) { return s.streamerShowMessages(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setStreamerShowMessages(!s.streamerShowMessages());
		},
	});
	builder.addButton({
		.id = u"avntg/streamer/nicknames"_q,
		.title = rpl::single(u"Показывать ники/имена собеседников"_q),
		.icon = { &st::menuIconProfile },
		.toggled = ReactiveFlag([](const auto &s) { return s.streamerShowNicknames(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setStreamerShowNicknames(!s.streamerShowNicknames());
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/archive"_q,
		.title = rpl::single(u"Суб-архив (Cold Archive)"_q),
		.keywords = { u"archive"_q, u"архив"_q, u"заморозка"_q },
	});
	builder.addButton({
		.id = u"avntg/archive/hidden"_q,
		.title = rpl::single(u"Спрятать закреп суб-архива в Архиве"_q),
		.icon = { &st::menuIconArchive },
		.toggled = ReactiveFlag([](const auto &s) { return s.coldArchiveHidden(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setColdArchiveHidden(!s.coldArchiveHidden());
		},
	});
	builder.addButton({
		.id = u"avntg/archive/pin"_q,
		.title = rpl::single(u"Установить/сбросить PIN суб-архива"_q),
		.icon = { &st::menuIconLock },
		.onClick = [=] { ShowPinConfigBox(controller); },
	});
	builder.addButton({
		.id = u"avntg/archive/open"_q,
		.title = rpl::single(u"Открыть суб-архив"_q),
		.icon = { &st::menuIconArchiveOpen },
		.onClick = [=] { ::AvnTg::ShowColdArchive(controller); },
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/media"_q,
		.title = rpl::single(u"Медиа и поиск"_q),
		.keywords = { u"видео"_q, u"поиск"_q, u"локальный"_q },
	});
	builder.addButton({
		.id = u"avntg/media/video"_q,
		.title = rpl::single(u"Автовоспроизведение видео (выкл. по умолчанию)"_q),
		.icon = { &st::menuIconGif },
		.toggled = ReactiveFlag([](const auto &s) { return s.videoAutoPlay(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setVideoAutoPlay(!s.videoAutoPlay());
		},
	});
	builder.addButton({
		.id = u"avntg/search/local"_q,
		.title = rpl::single(u"Локальный поиск по умолчанию (+ кнопка сервера)"_q),
		.icon = { &st::menuIconSearch },
		.toggled = ReactiveFlag([](const auto &s) { return s.localSearchFirst(); }),
		.onClick = [=] {
			auto &s = ::AvnTg::Settings::instance();
			s.setLocalSearchFirst(!s.localSearchFirst());
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"avntg/config"_q,
		.title = rpl::single(u"Конфигурация (avntg_config.json)"_q),
		.keywords = { u"export"_q, u"import"_q, u"config"_q, u"json"_q },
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
			return ::AvnTg::AnimatedWallpaperTitle(::AvnTg::Settings::instance().bgAnimatedId());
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
					}
				},
			}));
		},
	});
	builder.addButton({
		.id = u"avntg/bg/static"_q,
		.title = rpl::single(u"Статические обои AvnTG (20)"_q),
		.icon = { &st::menuIconPhoto },
		.label = rpl::single(rpl::empty) | rpl::then(
			::AvnTg::Settings::instance().backgroundChanged()
		) | rpl::map([] {
			return ::AvnTg::StaticWallpaperTitle(::AvnTg::Settings::instance().bgStaticId());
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
					}
				},
			}));
		},
	});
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

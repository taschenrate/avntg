/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_ai_card.h"

#include "avntg/avntg_settings.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/painter.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_window.h"

#include <QtGui/QPainter>

#include <algorithm>

namespace AvnTg {
namespace {

constexpr auto kCardPadding = 10;
constexpr auto kHeaderHeight = 30;
constexpr auto kFooterHeight = 32;
constexpr auto kSpacing = 6;
constexpr auto kChipGap = 6;

} // namespace

AiAssistantCard::AiAssistantCard(QWidget *parent)
: Ui::RpWidget(parent)
, _debounceTimer([=] { triggerRequest(); })
, _status(this, rpl::single(u"AI-ассистент"_q), st::boxDividerLabel)
, _close(this, st::boxTitleClose)
, _editor(
	this,
	st::defaultInputField,
	Ui::InputField::Mode::MultiLine,
	rpl::single(u"Подсказка AI..."_q),
	QString())
, _apply(this, rpl::single(u"Применить"_q), st::defaultLightButton)
, _send(this, rpl::single(u"Отправить"_q), st::defaultActiveButton) {
	hide();

	_close->setClickedCallback([=] {
		_client.cancelPending();
		setCardShown(false);
	});
	_apply->setClickedCallback([=] {
		const auto text = _editor->getLastText().trimmed();
		if (!text.isEmpty()) {
			_applyRequested.fire_copy(text);
			setCardShown(false);
		}
	});
	_send->setClickedCallback([=] {
		const auto text = _editor->getLastText().trimmed();
		if (!text.isEmpty()) {
			_sendRequested.fire_copy(text);
			resetDraft();
		}
	});

	const auto &themes = Settings::instance().aiThemes();
	for (const auto &theme : themes) {
		const auto id = QString::fromStdString(theme.id);
		auto btn = object_ptr<Ui::RoundButton>(
			this,
			rpl::single(QString::fromStdString(theme.name)),
			st::defaultLightButton);
		btn->setClickedCallback([=] { selectTheme(id); });
		_themeIds.push_back(id);
		_themeButtons.push_back(std::move(btn));
	}
	updateThemeButtons();

	_editor->heightValue() | rpl::on_next([=] {
		layoutControls();
		_visibilityOrHeightChanged.fire({});
	}, lifetime());
}

void AiAssistantCard::onDraftChanged(const QString &draft) {
	_currentDraft = draft;
	const auto &settings = Settings::instance();
	if (!settings.aiEnabled() || settings.aiApiKey().isEmpty()) {
		_debounceTimer.cancel();
		_client.cancelPending();
		if (_cardShown) {
			setCardShown(false);
		}
		return;
	}
	const auto draftUtf8 = draft.toStdString();
	const auto themeUtf8 = settings.aiActiveThemeId().toStdString();
	const auto shouldRun = ShouldRunSmartFilter(
		draftUtf8,
		_lastRequestedDraft.toStdString(),
		themeUtf8,
		_lastRequestedThemeId.toStdString());
	if (!shouldRun) {
		_debounceTimer.cancel();
		if (draft.trimmed().isEmpty() && _cardShown) {
			setCardShown(false);
		}
		return;
	}
	_debounceTimer.callOnce(settings.aiDebounceMs());
}

void AiAssistantCard::resetDraft() {
	_debounceTimer.cancel();
	_client.cancelPending();
	_currentDraft.clear();
	_lastRequestedDraft.clear();
	_editor->setText(QString());
	setCardShown(false);
}

bool AiAssistantCard::isCardVisible() const {
	return _cardShown;
}

int AiAssistantCard::desiredHeight() const {
	if (!_cardShown) {
		return 0;
	}
	const auto editorHeight = std::clamp(_editor->height(), 42, 112);
	return kCardPadding * 2
		+ kHeaderHeight
		+ kSpacing
		+ editorHeight
		+ kSpacing
		+ kFooterHeight;
}

rpl::producer<QString> AiAssistantCard::applyRequested() const {
	return _applyRequested.events();
}

rpl::producer<QString> AiAssistantCard::sendRequested() const {
	return _sendRequested.events();
}

rpl::producer<> AiAssistantCard::visibilityOrHeightChanged() const {
	return _visibilityOrHeightChanged.events();
}

void AiAssistantCard::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto r = rect().adjusted(1, 1, -1, -1);
	p.setBrush(st::windowBg);
	p.setPen(QPen(st::windowBgActive->c, 1.2));
	p.drawRoundedRect(r, st::roundRadiusLarge, st::roundRadiusLarge);
}

void AiAssistantCard::resizeEvent(QResizeEvent *e) {
	layoutControls();
}

void AiAssistantCard::triggerRequest() {
	const auto &settings = Settings::instance();
	if (!settings.aiEnabled() || settings.aiApiKey().isEmpty()) {
		return;
	}
	const auto themeId = settings.aiActiveThemeId();
	const auto draftUtf8 = _currentDraft.toStdString();
	if (!ShouldRunSmartFilter(
			draftUtf8,
			_lastRequestedDraft.toStdString(),
			themeId.toStdString(),
			_lastRequestedThemeId.toStdString())) {
		return;
	}
	AiTheme activeTheme = DefaultAiThemes().front();
	for (const auto &t : settings.aiThemes()) {
		if (t.id == themeId.toStdString()) {
			activeTheme = t;
			break;
		}
	}
	_lastRequestedDraft = _currentDraft;
	_lastRequestedThemeId = themeId;

	setStatus(u"Обработка..."_q);
	setCardShown(true);

	const auto weak = base::make_weak(this);
	_client.requestTransform(
		_currentDraft,
		activeTheme,
		[=](QString result) {
			if (!weak) {
				return;
			}
			_editor->setText(result);
			setStatus(QString::fromStdString(activeTheme.name));
			layoutControls();
			_visibilityOrHeightChanged.fire({});
		},
		[=](QString error) {
			if (!weak) {
				return;
			}
			setStatus(error);
		});
}

void AiAssistantCard::selectTheme(const QString &themeId) {
	Settings::instance().setAiActiveThemeId(themeId);
	updateThemeButtons();
	if (!_currentDraft.trimmed().isEmpty()) {
		triggerRequest();
	}
}

void AiAssistantCard::updateThemeButtons() {
	const auto activeId = Settings::instance().aiActiveThemeId();
	for (size_t i = 0; i < _themeButtons.size(); ++i) {
		const auto isActive = (_themeIds[i] == activeId);
		if (isActive) {
			_themeButtons[i]->setBrushOverride(st::windowBgActive->b);
			_themeButtons[i]->setPenOverride(QPen(st::windowFgActive->c));
		} else {
			_themeButtons[i]->setBrushOverride(st::windowBgOver->b);
			_themeButtons[i]->setPenOverride(QPen(st::windowFg->c));
		}
	}
}

void AiAssistantCard::setCardShown(bool shown) {
	if (_cardShown == shown) {
		return;
	}
	_cardShown = shown;
	setVisible(shown);
	if (shown) {
		layoutControls();
	}
	_visibilityOrHeightChanged.fire({});
}

void AiAssistantCard::setStatus(const QString &text) {
	_status->setText(text);
	layoutControls();
}

void AiAssistantCard::layoutControls() {
	if (width() <= kCardPadding * 2) {
		return;
	}
	const auto innerWidth = width() - kCardPadding * 2;
	auto left = kCardPadding;
	const auto top = kCardPadding;

	for (auto &btn : _themeButtons) {
		btn->moveToLeft(left, top);
		left += btn->width() + kChipGap;
	}
	_close->moveToRight(kCardPadding, top - 2);
	const auto statusWidth = std::max(0, width() - kCardPadding - _close->width() - left - 6);
	_status->resizeToWidth(statusWidth);
	_status->moveToLeft(left, top + 6);

	const auto editorTop = top + kHeaderHeight + kSpacing;
	const auto editorHeight = std::clamp(_editor->height(), 42, 112);
	_editor->setGeometryToLeft(kCardPadding, editorTop, innerWidth, editorHeight);

	const auto footerTop = editorTop + editorHeight + kSpacing;
	_send->moveToRight(kCardPadding, footerTop);
	_apply->moveToRight(kCardPadding + _send->width() + kChipGap, footerTop);
}

} // namespace AvnTg

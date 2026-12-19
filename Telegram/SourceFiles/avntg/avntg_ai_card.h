/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "avntg/avntg_ai_client.h"
#include "base/object_ptr.h"
#include "base/timer.h"
#include "ui/rp_widget.h"

#include <vector>

namespace Ui {
class FlatLabel;
class IconButton;
class InputField;
class RoundButton;
} // namespace Ui

namespace AvnTg {

class AiAssistantCard final : public Ui::RpWidget {
public:
	explicit AiAssistantCard(QWidget *parent);

	void onDraftChanged(const QString &draft);
	void togglePanel(const QString &currentDraft);
	void resetDraft();

	[[nodiscard]] bool isCardVisible() const;
	[[nodiscard]] int desiredHeight() const;

	[[nodiscard]] rpl::producer<QString> applyRequested() const;
	[[nodiscard]] rpl::producer<QString> sendRequested() const;
	[[nodiscard]] rpl::producer<> openSettingsRequested() const;
	[[nodiscard]] rpl::producer<> visibilityOrHeightChanged() const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void resizeEvent(QResizeEvent *e) override;

private:
	void triggerRequest(bool force = false);
	void selectTheme(const QString &themeId);
	void updateThemeButtons();
	void updateConfigureButton();
	void setCardShown(bool shown);
	void setStatus(const QString &text);
	void layoutControls();

	AiClient _client;
	base::Timer _debounceTimer;

	QString _currentDraft;
	QString _lastRequestedDraft;
	QString _lastRequestedThemeId;
	bool _cardShown = false;

	std::vector<object_ptr<Ui::RoundButton>> _themeButtons;
	std::vector<QString> _themeIds;
	object_ptr<Ui::FlatLabel> _status;
	object_ptr<Ui::IconButton> _close;
	object_ptr<Ui::InputField> _editor;
	object_ptr<Ui::RoundButton> _configure;
	object_ptr<Ui::RoundButton> _apply;
	object_ptr<Ui::RoundButton> _send;

	rpl::event_stream<QString> _applyRequested;
	rpl::event_stream<QString> _sendRequested;
	rpl::event_stream<> _openSettingsRequested;
	rpl::event_stream<> _visibilityOrHeightChanged;

};

} // namespace AvnTg

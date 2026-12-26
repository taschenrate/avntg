/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "avntg/avntg_logic.h"
#include "base/basic_types.h"
#include "rpl/producer.h"

#include <QtCore/QString>

#include <memory>

namespace Main {
class Account;
} // namespace Main

namespace Ui {
class Show;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace AvnTg::Vps {

enum class TunnelStatus {
	Direct,
	Starting,
	Connected,
	Reconnecting,
	Error,
};

struct StateSnapshot {
	TunnelStatus status = TunnelStatus::Direct;
	uint16 localPort = 0;
	int pingMs = -1;
	QString detail;
	QString detectedCountry;

};

[[nodiscard]] StateSnapshot CurrentState();
[[nodiscard]] QString StatusBadgeText();
[[nodiscard]] bool IsTunnelActive();
[[nodiscard]] QString FindCoreExecutable();
[[nodiscard]] rpl::producer<> StateChanges();

void Start();
void Stop();
void HandleConnectionStateChanged(not_null<Main::Account*> account, int32 state);
void ApplyModeNow();
void DismissAutoModalForSession();

void TestProfile(
	const VpsProfile &profile,
	Fn<void(bool ok, int pingMs, QString message)> onDone);

void DownloadSingBoxCore(
	Fn<void(QString status)> onProgress,
	Fn<void(bool ok, QString pathOrError)> onDone);

void ShowSetupModal(std::shared_ptr<Ui::Show> show);
void ShowSetupModal(not_null<Window::SessionController*> controller);

} // namespace AvnTg::Vps

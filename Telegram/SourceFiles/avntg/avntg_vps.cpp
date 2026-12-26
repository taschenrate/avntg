/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_vps.h"

#include "avntg/avntg_settings.h"
#include "base/debug_log.h"
#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "mtproto/facade.h"
#include "mtproto/mtp_instance.h"
#include "mtproto/mtproto_proxy_data.h"
#include "rpl/event_stream.h"
#include "rpl/lifetime.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/show.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcess>
#include <QtCore/QSaveFile>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtNetwork/QHostAddress>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif // Q_OS_WIN

namespace AvnTg::Vps {
namespace {

constexpr auto kGuardTickMs = crl::time(1000);
constexpr auto kHealthPollMs = 100;
constexpr auto kHealthMaxAttempts = 40; // 4.0 seconds
constexpr auto kGeoTimeoutMs = 3500;
constexpr auto kTestTimeoutMs = 5000;
constexpr auto kRestartBackoffMs = 3000;

[[nodiscard]] rpl::event_stream<> &StateStream() {
	static rpl::event_stream<> stream;
	return stream;
}

[[nodiscard]] QNetworkAccessManager *SharedNam() {
	static QNetworkAccessManager *nam = new QNetworkAccessManager();
	return nam;
}

[[nodiscard]] QString TempDirPath() {
	const auto dir = QDir::cleanPath(cWorkingDir() + u"/tdata/temp"_q);
	QDir().mkpath(dir);
	return dir;
}

[[nodiscard]] uint16 PickFreeLoopbackPort() {
	QTcpServer server;
	if (!server.listen(QHostAddress::LocalHost, 0)) {
		return 0;
	}
	const auto port = server.serverPort();
	server.close();
	return uint16(port);
}

[[nodiscard]] bool IsXrayExecutable(const QString &exePath) {
	return QFileInfo(exePath).fileName().toLower().contains(u"xray"_q);
}

void RestartActiveAccounts() {
	if (!Core::IsAppLaunched()) {
		return;
	}
	auto &domain = Core::App().domain();
	if (!domain.started()) {
		return;
	}
	for (const auto &[index, account] : domain.accounts()) {
		if (account) {
			account->mtp().restart();
		}
	}
}

struct ManagerState {
	StateSnapshot snapshot;
	bool running = false;
	bool tunnelDesired = false;
	bool geoCheckDone = false;
	bool isRussia = false;
	bool dismissedThisSession = false;
	bool autoModalShownOnce = false;
	bool savedUserProxyValid = false;
	MTP::ProxyData savedUserProxy;
	MTP::ProxyData::Settings savedUserProxySettings = MTP::ProxyData::Settings::System;

	crl::time connectingSinceMs = 0;
	bool stopInProgress = false;
	QString tempConfigPath;
	std::unique_ptr<QProcess> process;
	QTimer *healthTimer = nullptr;
	QTimer *restartTimer = nullptr;
	int healthAttempts = 0;
	uint16 pendingPort = 0;

	std::unique_ptr<base::Timer> guardTimer;
	rpl::lifetime lifetime;

#ifdef Q_OS_WIN
	HANDLE jobHandle = nullptr;
#endif // Q_OS_WIN
};

ManagerState &State() {
	static ManagerState state;
	return state;
}

void EnsureJobObject(ManagerState &state) {
#ifdef Q_OS_WIN
	if (state.jobHandle) {
		return;
	}
	const auto job = CreateJobObjectW(nullptr, nullptr);
	if (!job) {
		return;
	}
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
	info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(
			job,
			JobObjectExtendedLimitInformation,
			&info,
			sizeof(info))) {
		CloseHandle(job);
		return;
	}
	state.jobHandle = job;
#endif // Q_OS_WIN
}

void AttachProcessToJob(ManagerState &state, qint64 pid) {
#ifdef Q_OS_WIN
	if (!pid) {
		return;
	}
	EnsureJobObject(state);
	if (!state.jobHandle) {
		return;
	}
	const auto proc = OpenProcess(
		PROCESS_SET_QUOTA | PROCESS_TERMINATE,
		FALSE,
		DWORD(pid));
	if (proc) {
		AssignProcessToJobObject(state.jobHandle, proc);
		CloseHandle(proc);
	}
#endif // Q_OS_WIN
}

void SetSnapshot(
		TunnelStatus status,
		uint16 port = 0,
		int pingMs = -1,
		const QString &detail = {}) {
	auto &s = State().snapshot;
	s.status = status;
	s.localPort = port;
	s.pingMs = pingMs;
	s.detail = detail;
	StateStream().fire({});
}

void RemoveTempConfig(ManagerState &state) {
	if (!state.tempConfigPath.isEmpty()) {
		QFile::remove(state.tempConfigPath);
		state.tempConfigPath.clear();
	}
}

void RestoreUserProxy(ManagerState &state) {
	if (!state.savedUserProxyValid || !Core::IsAppLaunched()) {
		return;
	}
	const auto proxy = state.savedUserProxy;
	const auto settings = state.savedUserProxySettings;
	state.savedUserProxyValid = false;
	Core::App().setCurrentProxy(proxy, settings);
	RestartActiveAccounts();
}

void KillTunnelProcess(ManagerState &state) {
	state.stopInProgress = true;
	if (state.healthTimer) {
		state.healthTimer->stop();
	}
	if (state.restartTimer) {
		state.restartTimer->stop();
	}
	if (state.process) {
		QObject::disconnect(state.process.get(), nullptr, nullptr, nullptr);
		if (state.process->state() != QProcess::NotRunning) {
			state.process->terminate();
			if (!state.process->waitForFinished(1200)) {
				state.process->kill();
				state.process->waitForFinished(800);
			}
		}
		state.process.reset();
	}
	RemoveTempConfig(state);
	state.pendingPort = 0;
	state.healthAttempts = 0;
	state.stopInProgress = false;
}

void StopTunnelInternal(bool restoreProxy) {
	auto &state = State();
	state.tunnelDesired = false;
	KillTunnelProcess(state);
	if (restoreProxy) {
		RestoreUserProxy(state);
	}
	SetSnapshot(TunnelStatus::Direct, 0, -1, {});
}

void ApplySocksProxyToTelegram(ManagerState &state, uint16 port) {
	if (!Core::IsAppLaunched()) {
		return;
	}
	if (!state.savedUserProxyValid) {
		const auto &proxySettings = Core::App().settings().proxy();
		state.savedUserProxy = proxySettings.selected();
		state.savedUserProxySettings = proxySettings.settings();
		state.savedUserProxyValid = true;
	}
	auto local = MTP::ProxyData();
	local.type = MTP::ProxyData::Type::Socks5;
	local.host = u"127.0.0.1"_q;
	local.port = port;
	Core::App().setCurrentProxy(local, MTP::ProxyData::Settings::Enabled);
	RestartActiveAccounts();
}

void ScheduleHealthcheck();

void StartTunnelInternal(bool isReconnect) {
	auto &state = State();
	const auto profile = Settings::instance().vpsProfile();
	if (!profile.isValid()) {
		SetSnapshot(TunnelStatus::Error, 0, -1, u"Профиль VPS не настроен"_q);
		return;
	}
	const auto exePath = FindCoreExecutable();
	if (exePath.isEmpty()) {
		SetSnapshot(TunnelStatus::Error, 0, -1, u"Не найден sing-box.exe / xray.exe"_q);
		return;
	}

	KillTunnelProcess(state);
	state.tunnelDesired = true;

	const auto port = PickFreeLoopbackPort();
	if (!port) {
		SetSnapshot(TunnelStatus::Error, 0, -1, u"Нет свободного loopback-порта"_q);
		return;
	}

	const auto configText = IsXrayExecutable(exePath)
		? BuildXrayClientConfigJson(profile, port)
		: BuildSingBoxClientConfigJson(profile, port);
	const auto cfgPath = TempDirPath()
		+ u"/avntg_vps_%1.json"_q.arg(QCoreApplication::applicationPid());
	{
		QSaveFile file(cfgPath);
		if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			SetSnapshot(TunnelStatus::Error, 0, -1, u"Ошибка записи временного конфига"_q);
			return;
		}
		file.write(configText.data(), qint64(configText.size()));
		if (!file.commit()) {
			SetSnapshot(TunnelStatus::Error, 0, -1, u"Ошибка сохранения временного конфига"_q);
			return;
		}
	}
	state.tempConfigPath = cfgPath;
	state.pendingPort = port;
	state.healthAttempts = 0;

	SetSnapshot(
		isReconnect ? TunnelStatus::Reconnecting : TunnelStatus::Starting,
		port,
		-1,
		{});

	LOG(("AvnTG VPS: starting tunnel via %1 on 127.0.0.1:%2 (host=%3, uuid=%4)")
		.arg(QFileInfo(exePath).fileName())
		.arg(port)
		.arg(QString::fromStdString(MaskVpsSensitive(profile.host)))
		.arg(QString::fromStdString(MaskVpsSensitive(profile.uuid))));

	state.process = std::make_unique<QProcess>();
	state.process->setProgram(exePath);
	state.process->setArguments({ u"run"_q, u"-c"_q, cfgPath });
	state.process->setStandardOutputFile(QProcess::nullDevice());
	state.process->setStandardErrorFile(QProcess::nullDevice());

	QObject::connect(
		state.process.get(),
		QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
		state.process.get(),
		[](int, QProcess::ExitStatus) {
			auto &s = State();
			if (s.stopInProgress || !s.tunnelDesired) {
				return;
			}
			LOG(("AvnTG VPS: tunnel process exited unexpectedly, scheduling restart"));
			SetSnapshot(TunnelStatus::Reconnecting, s.pendingPort, -1, u"Перезапуск туннеля..."_q);
			if (!s.restartTimer) {
				s.restartTimer = new QTimer(QCoreApplication::instance());
				s.restartTimer->setSingleShot(true);
				QObject::connect(s.restartTimer, &QTimer::timeout, s.restartTimer, [] {
					if (State().tunnelDesired) {
						StartTunnelInternal(true);
					}
				});
			}
			s.restartTimer->start(kRestartBackoffMs);
		});

	state.process->start();
	if (!state.process->waitForStarted(2000)) {
		KillTunnelProcess(state);
		SetSnapshot(TunnelStatus::Error, 0, -1, u"Не удалось запустить ядро туннеля"_q);
		return;
	}
	AttachProcessToJob(state, state.process->processId());
	ScheduleHealthcheck();
}

void ScheduleHealthcheck() {
	auto &state = State();
	if (!state.healthTimer) {
		state.healthTimer = new QTimer(QCoreApplication::instance());
		state.healthTimer->setSingleShot(true);
		QObject::connect(state.healthTimer, &QTimer::timeout, state.healthTimer, [] {
			auto &s = State();
			if (!s.tunnelDesired || !s.pendingPort) {
				return;
			}
			++s.healthAttempts;
			auto sock = new QTcpSocket(s.healthTimer);
			const auto port = s.pendingPort;
			QObject::connect(sock, &QTcpSocket::connected, sock, [sock, port] {
				sock->abort();
				sock->deleteLater();
				auto &st = State();
				if (!st.tunnelDesired || st.pendingPort != port) {
					return;
				}
				ApplySocksProxyToTelegram(st, port);
				SetSnapshot(TunnelStatus::Connected, port, -1, {});
				const auto profile = Settings::instance().vpsProfile();
				if (profile.isValid()) {
					TestProfile(profile, [port](bool ok, int pingMs, QString) {
						auto &cur = State();
						if (cur.snapshot.status == TunnelStatus::Connected
							&& cur.snapshot.localPort == port
							&& ok) {
							SetSnapshot(TunnelStatus::Connected, port, pingMs, {});
						}
					});
				}
			});
			QObject::connect(sock, &QTcpSocket::errorOccurred, sock, [sock, port](QAbstractSocket::SocketError) {
				sock->deleteLater();
				auto &st = State();
				if (!st.tunnelDesired || st.pendingPort != port) {
					return;
				}
				if (st.healthAttempts >= kHealthMaxAttempts) {
					KillTunnelProcess(st);
					SetSnapshot(TunnelStatus::Error, 0, -1, u"Локальный SOCKS5-порт не ответил"_q);
					return;
				}
				if (st.healthTimer) {
					st.healthTimer->start(kHealthPollMs);
				}
			});
			sock->connectToHost(QHostAddress::LocalHost, port);
		});
	}
	state.healthTimer->start(kHealthPollMs);
}

void MaybeShowAutoModal() {
	auto &state = State();
	if (state.autoModalShownOnce || state.dismissedThisSession) {
		return;
	}
	if (!Core::IsAppLaunched()) {
		return;
	}
	const auto window = Core::App().activePrimaryWindow();
	if (!window) {
		return;
	}
	state.autoModalShownOnce = true;
	ShowSetupModal(window->uiShow());
}

void EvaluateGuardNow() {
	auto &state = State();
	if (!state.running) {
		return;
	}
	const auto &settings = Settings::instance();
	const auto mode = static_cast<VpsMode>(settings.vpsMode());
	const auto hasProfile = settings.vpsProfile().isValid();
	const auto tunnelActive = state.tunnelDesired;
	const auto timedOut = (state.connectingSinceMs > 0)
		&& (crl::now() - state.connectingSinceMs >= crl::time(settings.vpsTimeoutSec()) * 1000);

	const auto action = EvaluateVpsGuard(
		mode,
		hasProfile,
		tunnelActive,
		state.isRussia,
		timedOut,
		settings.vpsAutoModal(),
		state.dismissedThisSession || state.autoModalShownOnce);

	switch (action) {
	case VpsGuardAction::StopTunnel:
		StopTunnelInternal(true);
		break;
	case VpsGuardAction::StartTunnel:
		StartTunnelInternal(false);
		break;
	case VpsGuardAction::ShowSetupModal:
		MaybeShowAutoModal();
		break;
	case VpsGuardAction::None:
		break;
	}
}

void FetchGeoCountry(int attempt) {
	const auto url = (attempt == 0)
		? QUrl(u"https://api.country.is/"_q)
		: QUrl(u"https://ipwho.is/?fields=country_code"_q);
	QNetworkRequest req(url);
	req.setTransferTimeout(kGeoTimeoutMs);
	req.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	const auto reply = SharedNam()->get(req);
	QObject::connect(reply, &QNetworkReply::finished, reply, [reply, attempt] {
		const auto err = reply->error();
		const auto body = reply->readAll();
		reply->deleteLater();
		auto &state = State();
		if (!state.running) {
			return;
		}
		if (err == QNetworkReply::NoError && !body.isEmpty()) {
			const auto code = ParseCountryCodeFromGeoJson(body.toStdString());
			if (!code.empty()) {
				state.geoCheckDone = true;
				state.snapshot.detectedCountry = QString::fromStdString(code);
				state.isRussia = (code == "RU");
				LOG(("AvnTG VPS: geo check country=%1").arg(state.snapshot.detectedCountry));
				StateStream().fire({});
				EvaluateGuardNow();
				return;
			}
		}
		if (attempt == 0) {
			FetchGeoCountry(1);
		} else {
			state.geoCheckDone = true;
		}
	});
}

void AddModalInputRow(
		not_null<Ui::GenericBox*> box,
		const QString &label,
		not_null<Ui::RpWidget*> widget) {
	box->addRow(
		object_ptr<Ui::FlatLabel>(box, label, st::boxLabel),
		QMargins(st::boxPadding.left(), 8, st::boxPadding.right(), 2));
	box->addRow(
		object_ptr<Ui::RpWidget>::fromRaw(widget),
		QMargins(st::boxPadding.left(), 0, st::boxPadding.right(), 2));
}

not_null<Ui::PasswordInput*> AddModalPasswordRow(
		not_null<Ui::GenericBox*> box,
		const QString &label,
		const QString &placeholder,
		const QString &value) {
	box->addRow(
		object_ptr<Ui::FlatLabel>(box, label, st::boxLabel),
		QMargins(st::boxPadding.left(), 8, st::boxPadding.right(), 2));
	const auto &fieldSt = st::defaultInputField;
	const auto row = box->addRow(
		object_ptr<Ui::RpWidget>(box),
		QMargins(st::boxPadding.left(), 0, st::boxPadding.right(), 2));
	row->resize(row->width(), fieldSt.heightMin);
	const auto field = Ui::CreateChild<Ui::PasswordInput>(
		row,
		fieldSt,
		rpl::single(placeholder),
		value);
	row->sizeValue() | rpl::on_next([=](QSize size) {
		field->resize(size.width(), field->height());
	}, row->lifetime());
	return field;
}

} // namespace

StateSnapshot CurrentState() {
	return State().snapshot;
}

QString StatusBadgeText() {
	const auto &s = State().snapshot;
	switch (s.status) {
	case TunnelStatus::Connected:
		return (s.pingMs > 0)
			? u"VPS: Подключено (%1 ms)"_q.arg(s.pingMs)
			: u"VPS: Подключено"_q;
	case TunnelStatus::Starting:
		return u"VPS: Запуск..."_q;
	case TunnelStatus::Reconnecting:
		return u"VPS: Переподключение..."_q;
	case TunnelStatus::Error:
		return s.detail.isEmpty()
			? u"VPS: Ошибка"_q
			: u"VPS: %1"_q.arg(s.detail);
	case TunnelStatus::Direct:
	default:
		return u"Сеть: Прямое"_q;
	}
}

bool IsTunnelActive() {
	const auto status = State().snapshot.status;
	return status == TunnelStatus::Connected
		|| status == TunnelStatus::Starting
		|| status == TunnelStatus::Reconnecting;
}

QString FindCoreExecutable() {
	const auto configured = Settings::instance().vpsCorePath().trimmed();
	if (!configured.isEmpty() && QFileInfo::exists(configured)) {
		return configured;
	}
	const auto appDir = QCoreApplication::applicationDirPath();
	const auto workDir = cWorkingDir();
	const auto candidates = std::array<QString, 6>{
		QDir::cleanPath(appDir + u"/sing-box.exe"_q),
		QDir::cleanPath(appDir + u"/tools/sing-box.exe"_q),
		QDir::cleanPath(workDir + u"/sing-box.exe"_q),
		QDir::cleanPath(appDir + u"/xray.exe"_q),
		QDir::cleanPath(appDir + u"/tools/xray.exe"_q),
		QDir::cleanPath(workDir + u"/xray.exe"_q),
	};
	for (const auto &path : candidates) {
		if (QFileInfo::exists(path)) {
			return path;
		}
	}
	return {};
}

rpl::producer<> StateChanges() {
	return StateStream().events();
}

void Start() {
	auto &state = State();
	if (state.running) {
		return;
	}
	state.running = true;
	state.guardTimer = std::make_unique<base::Timer>([] {
		EvaluateGuardNow();
	});
	state.guardTimer->callEach(kGuardTickMs);

	Settings::instance().vpsChanged(
	) | rpl::on_next([] {
		ApplyModeNow();
	}, state.lifetime);

	const auto &settings = Settings::instance();
	const auto mode = static_cast<VpsMode>(settings.vpsMode());
	if (mode == VpsMode::Manual) {
		EvaluateGuardNow();
	} else if (mode == VpsMode::Auto && settings.vpsAutoDetectRf()) {
		FetchGeoCountry(0);
	}
}

void Stop() {
	auto &state = State();
	if (!state.running) {
		return;
	}
	state.running = false;
	state.lifetime.destroy();
	if (state.guardTimer) {
		state.guardTimer->cancel();
		state.guardTimer.reset();
	}
	KillTunnelProcess(state);
#ifdef Q_OS_WIN
	if (state.jobHandle) {
		CloseHandle(state.jobHandle);
		state.jobHandle = nullptr;
	}
#endif // Q_OS_WIN
}

void HandleConnectionStateChanged(not_null<Main::Account*>, int32 stateCode) {
	auto &state = State();
	if (!state.running) {
		return;
	}
	if (stateCode == MTP::ConnectedState) {
		state.connectingSinceMs = 0;
	} else if (stateCode == MTP::ConnectingState || stateCode == MTP::DisconnectedState) {
		if (state.connectingSinceMs == 0) {
			state.connectingSinceMs = crl::now();
		}
	}
}

void ApplyModeNow() {
	auto &state = State();
	if (!state.running) {
		return;
	}
	const auto mode = static_cast<VpsMode>(Settings::instance().vpsMode());
	if (mode == VpsMode::Off) {
		StopTunnelInternal(true);
	} else if (mode == VpsMode::Manual) {
		if (Settings::instance().vpsProfile().isValid()) {
			StartTunnelInternal(false);
		} else {
			StopTunnelInternal(true);
		}
	} else {
		if (state.tunnelDesired && !Settings::instance().vpsProfile().isValid()) {
			StopTunnelInternal(true);
		} else {
			EvaluateGuardNow();
		}
	}
}

void DismissAutoModalForSession() {
	State().dismissedThisSession = true;
}

void TestProfile(
		const VpsProfile &profile,
		Fn<void(bool ok, int pingMs, QString message)> onDone) {
	if (!profile.isValid()) {
		if (onDone) {
			onDone(false, -1, u"Заполните адрес, порт, UUID, SNI и Public Key"_q);
		}
		return;
	}
	auto sock = new QTcpSocket();
	auto timer = new QTimer(sock);
	auto elapsed = std::make_shared<QElapsedTimer>();
	auto finished = std::make_shared<bool>(false);
	auto cb = std::make_shared<Fn<void(bool, int, QString)>>(std::move(onDone));
	auto finish = [sock, timer, finished, cb](
			bool ok,
			int pingMs,
			QString msg) {
		if (*finished) {
			return;
		}
		*finished = true;
		timer->stop();
		sock->abort();
		sock->deleteLater();
		if (*cb) {
			(*cb)(ok, pingMs, std::move(msg));
		}
	};

	timer->setSingleShot(true);
	QObject::connect(timer, &QTimer::timeout, sock, [finish] {
		finish(false, -1, u"Таймаут подключения к VPS (5 с)"_q);
	});
	QObject::connect(sock, &QTcpSocket::connected, sock, [finish, elapsed] {
		const auto ms = int(std::max<qint64>(1, elapsed->elapsed()));
		finish(true, ms, u"VPS доступен (%1 ms)"_q.arg(ms));
	});
	QObject::connect(
		sock,
		&QTcpSocket::errorOccurred,
		sock,
		[finish](QAbstractSocket::SocketError err) {
			const auto text = (err == QAbstractSocket::ConnectionRefusedError)
				? u"Порт VPS недоступен (Connection refused)"_q
				: (err == QAbstractSocket::HostNotFoundError)
				? u"Адрес VPS не найден (DNS)"_q
				: u"Ошибка подключения к VPS"_q;
			finish(false, -1, text);
		});

	elapsed->start();
	timer->start(kTestTimeoutMs);
	sock->connectToHost(QString::fromStdString(profile.host), profile.port);
}

void DownloadSingBoxCore(
		Fn<void(QString status)> onProgress,
		Fn<void(bool ok, QString pathOrError)> onDone) {
	const auto progressCb = std::make_shared<Fn<void(QString)>>(std::move(onProgress));
	const auto doneCb = std::make_shared<Fn<void(bool, QString)>>(std::move(onDone));
	if (*progressCb) {
		(*progressCb)(u"Поиск последнего релиза sing-box..."_q);
	}
	auto req = QNetworkRequest(QUrl(u"https://api.github.com/repos/SagerNet/sing-box/releases/latest"_q));
	req.setHeader(QNetworkRequest::UserAgentHeader, u"AvnTG/1.0"_q);
	req.setTransferTimeout(20000);
	const auto reply = SharedNam()->get(req);
	QObject::connect(reply, &QNetworkReply::finished, reply, [reply, progressCb, doneCb] {
		const auto err = reply->error();
		const auto raw = reply->readAll();
		reply->deleteLater();
		if (err != QNetworkReply::NoError) {
			if (*doneCb) {
				(*doneCb)(false, u"Не удалось получить релиз sing-box с GitHub"_q);
			}
			return;
		}
		const auto doc = QJsonDocument::fromJson(raw);
		const auto assets = doc.object().value(u"assets"_q).toArray();
		QString downloadUrl;
		for (const auto &a : assets) {
			const auto obj = a.toObject();
			const auto name = obj.value(u"name"_q).toString();
			if (name.endsWith(u"windows-amd64.zip"_q, Qt::CaseInsensitive)) {
				downloadUrl = obj.value(u"browser_download_url"_q).toString();
				break;
			}
		}
		if (downloadUrl.isEmpty()) {
			if (*doneCb) {
				(*doneCb)(false, u"Архив windows-amd64.zip не найден в релизе"_q);
			}
			return;
		}
		if (*progressCb) {
			(*progressCb)(u"Загрузка sing-box..."_q);
		}
		auto zipReq = QNetworkRequest(QUrl(downloadUrl));
		zipReq.setAttribute(
			QNetworkRequest::RedirectPolicyAttribute,
			QNetworkRequest::NoLessSafeRedirectPolicy);
		zipReq.setTransferTimeout(90000);
		zipReq.setHeader(QNetworkRequest::UserAgentHeader, u"AvnTG/1.0"_q);
		const auto zipReply = SharedNam()->get(zipReq);
		QObject::connect(zipReply, &QNetworkReply::finished, zipReply, [zipReply, progressCb, doneCb] {
			const auto zErr = zipReply->error();
			const auto zBytes = zipReply->readAll();
			zipReply->deleteLater();
			if (zErr != QNetworkReply::NoError || zBytes.size() < 100000) {
				if (*doneCb) {
					(*doneCb)(false, u"Ошибка скачивания архива sing-box"_q);
				}
				return;
			}
			const auto tmpDir = TempDirPath();
			const auto zipPath = tmpDir + u"/sing-box-win.zip"_q;
			const auto extDir = tmpDir + u"/sing-box-ext"_q;
			QDir(extDir).removeRecursively();
			{
				QSaveFile zf(zipPath);
				if (!zf.open(QIODevice::WriteOnly | QIODevice::Truncate)
					|| zf.write(zBytes) != zBytes.size()
					|| !zf.commit()) {
					if (*doneCb) {
						(*doneCb)(false, u"Не удалось сохранить архив sing-box"_q);
					}
					return;
				}
			}
			if (*progressCb) {
				(*progressCb)(u"Распаковка sing-box.exe..."_q);
			}
			auto proc = new QProcess();
			proc->setProgram(u"powershell"_q);
			proc->setArguments({
				u"-NoProfile"_q,
				u"-Command"_q,
				u"Expand-Archive -Path '%1' -DestinationPath '%2' -Force"_q
					.arg(zipPath, extDir),
			});
			QObject::connect(
				proc,
				QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
				proc,
				[proc, zipPath, extDir, doneCb](int code, QProcess::ExitStatus) {
					proc->deleteLater();
					QFile::remove(zipPath);
					QString foundExe;
					if (code == 0) {
						const auto top = QDir(extDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
						if (QFileInfo::exists(extDir + u"/sing-box.exe"_q)) {
							foundExe = extDir + u"/sing-box.exe"_q;
						} else if (!top.isEmpty()) {
							const auto nested = extDir + u"/"_q + top.front() + u"/sing-box.exe"_q;
							if (QFileInfo::exists(nested)) {
								foundExe = nested;
							}
						}
					}
					const auto targetExe = QDir::cleanPath(cWorkingDir() + u"/sing-box.exe"_q);
					if (foundExe.isEmpty()) {
						QDir(extDir).removeRecursively();
						if (*doneCb) {
							(*doneCb)(false, u"sing-box.exe не найден в архиве"_q);
						}
						return;
					}
					QFile::remove(targetExe);
					const auto copied = QFile::copy(foundExe, targetExe);
					QDir(extDir).removeRecursively();
					if (!copied) {
						if (*doneCb) {
							(*doneCb)(false, u"Не удалось скопировать sing-box.exe"_q);
						}
						return;
					}
					Settings::instance().setVpsCorePath(targetExe);
					if (*doneCb) {
						(*doneCb)(true, targetExe);
					}
				});
			proc->start();
		});
	});
}

void ShowSetupModal(std::shared_ptr<Ui::Show> show) {
	if (!show) {
		return;
	}
	show->show(Box([show](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Подключение к VPS (VLESS + Reality)"_q));
		box->setWidth(st::boxWideWidth);

		const auto &cfg = Settings::instance();
		const auto current = cfg.vpsProfile();
		const auto currentMode = std::make_shared<int>(cfg.vpsMode());

		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(rpl::empty) | rpl::then(
					StateChanges()
				) | rpl::map([] {
					const auto snap = CurrentState();
					const auto country = snap.detectedCountry.isEmpty()
						? QString()
						: u" • Регион: %1"_q.arg(snap.detectedCountry);
					return StatusBadgeText() + country;
				}),
				st::boxLabel),
			QMargins(st::boxPadding.left(), 4, st::boxPadding.right(), 6));

		const auto uriField = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::MultiLine,
				rpl::single(u"Вставьте ссылку vless://... для быстрого импорта"_q),
				QString()),
			st::boxPadding);
		uriField->setMaxHeight(72);

		const auto parseBtn = box->addRow(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(u"Разобрать ссылку vless://"_q),
				st::settingsButtonNoIcon));

		const auto hostField = Ui::CreateChild<Ui::InputField>(
			box.get(),
			st::defaultInputField,
			rpl::single(u"example.com или IP"_q),
			QString::fromStdString(current.host));
		AddModalInputRow(box, u"Адрес / домен VPS"_q, hostField);

		const auto portField = Ui::CreateChild<Ui::InputField>(
			box.get(),
			st::defaultInputField,
			rpl::single(u"443"_q),
			QString::number(current.port > 0 ? current.port : 443));
		AddModalInputRow(box, u"Порт"_q, portField);

		const auto uuidField = AddModalPasswordRow(
			box,
			u"UUID / ключ"_q,
			u"UUID клиента"_q,
			QString::fromStdString(current.uuid));

		const auto sniField = Ui::CreateChild<Ui::InputField>(
			box.get(),
			st::defaultInputField,
			rpl::single(u"www.microsoft.com"_q),
			QString::fromStdString(current.sni));
		AddModalInputRow(box, u"SNI (маскировка TLS)"_q, sniField);

		const auto pbkField = AddModalPasswordRow(
			box,
			u"Public Key (pbk)"_q,
			u"Reality Public Key"_q,
			QString::fromStdString(current.publicKey));

		const auto sidField = Ui::CreateChild<Ui::InputField>(
			box.get(),
			st::defaultInputField,
			rpl::single(u"Short ID (опционально)"_q),
			QString::fromStdString(current.shortId));
		AddModalInputRow(box, u"Short ID (sid)"_q, sidField);

		const auto modeLabel = [](int m) {
			switch (m) {
			case 1: return u"Всегда через VPS"_q;
			case 2: return u"Выкл (прямое)"_q;
			default: return u"Auto (РФ / таймаут)"_q;
			}
		};
		const auto modeRefresh = std::make_shared<rpl::event_stream<>>();
		const auto modeBtn = box->addRow(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(rpl::empty) | rpl::then(
					modeRefresh->events()
				) | rpl::map([currentMode, modeLabel] {
					return u"Режим: %1"_q.arg(modeLabel(*currentMode));
				}),
				st::settingsButtonNoIcon));
		modeBtn->setClickedCallback([=] {
			static const auto kOptions = std::vector<QString>{
				u"Auto (РФ / таймаут)"_q,
				u"Всегда через VPS"_q,
				u"Выкл (прямое)"_q,
			};
			show->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
				.title = rpl::single(u"Режим работы VPS"_q),
				.options = kOptions,
				.initialSelection = *currentMode,
				.callback = [=](int selected) {
					*currentMode = ClampVpsMode(selected);
					modeRefresh->fire({});
				},
			}));
		});

		const auto coreRefresh = std::make_shared<rpl::event_stream<>>();
		const auto coreBtn = box->addRow(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(rpl::empty) | rpl::then(
					coreRefresh->events()
				) | rpl::map([] {
					const auto path = FindCoreExecutable();
					return path.isEmpty()
						? u"Ядро sing-box не найдено — скачать"_q
						: u"Ядро: %1"_q.arg(QFileInfo(path).fileName());
				}),
				st::settingsButtonNoIcon));
		coreBtn->setClickedCallback([=] {
			if (!FindCoreExecutable().isEmpty()) {
				FileDialog::GetOpenPath(
					box.get(),
					u"Выбрать sing-box.exe или xray.exe"_q,
					u"Executable (*.exe)"_q,
					crl::guard(box.get(), [=](FileDialog::OpenResult &&result) {
						if (!result.paths.isEmpty()) {
							Settings::instance().setVpsCorePath(result.paths.front());
							coreRefresh->fire({});
						}
					}));
				return;
			}
			DownloadSingBoxCore(
				crl::guard(box.get(), [=](QString text) {
					show->showToast(text);
				}),
				crl::guard(box.get(), [=](bool ok, QString detail) {
					coreRefresh->fire({});
					show->showToast(ok
						? u"sing-box.exe установлен"_q
						: detail);
				}));
		});

		parseBtn->setClickedCallback([=] {
			const auto parsed = ParseVlessUri(uriField->getLastText().toStdString());
			if (!parsed) {
				show->showToast(u"Некорректная ссылка vless:// (нужны host, port, uuid, sni, pbk)"_q);
				return;
			}
			hostField->setText(QString::fromStdString(parsed->host));
			portField->setText(QString::number(parsed->port));
			uuidField->setText(QString::fromStdString(parsed->uuid));
			sniField->setText(QString::fromStdString(parsed->sni));
			pbkField->setText(QString::fromStdString(parsed->publicKey));
			sidField->setText(QString::fromStdString(parsed->shortId));
			show->showToast(u"Ссылка vless:// разобрана"_q);
		});

		const auto buildProfile = [=] {
			VpsProfile p;
			p.host = hostField->getLastText().trimmed().toStdString();
			auto ok = false;
			const auto portVal = portField->getLastText().trimmed().toInt(&ok);
			p.port = (ok && portVal > 0 && portVal <= 65535) ? uint16_t(portVal) : uint16_t(0);
			p.uuid = uuidField->getLastText().trimmed().toStdString();
			p.sni = sniField->getLastText().trimmed().toStdString();
			p.publicKey = pbkField->getLastText().trimmed().toStdString();
			p.shortId = sidField->getLastText().trimmed().toStdString();
			p.fingerprint = "chrome";
			p.flow = "xtls-rprx-vision";
			return p;
		};

		const auto testBtn = box->addRow(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(u"Проверить соединение"_q),
				st::settingsButtonNoIcon));
		testBtn->setClickedCallback([=] {
			const auto p = buildProfile();
			show->showToast(u"Проверка VPS..."_q);
			TestProfile(p, crl::guard(box.get(), [=](bool ok, int, QString msg) {
				show->showToast(msg);
			}));
		});

		box->addButton(rpl::single(u"Сохранить и подключиться"_q), [=] {
			const auto p = buildProfile();
			auto &s = Settings::instance();
			s.setVpsMode(*currentMode);
			if (*currentMode != int(VpsMode::Off)) {
				if (!p.isValid()) {
					show->showToast(u"Заполните все обязательные поля VPS"_q);
					return;
				}
				s.setVpsProfile(p);
				if (FindCoreExecutable().isEmpty()) {
					show->showToast(u"Профиль сохранён. Установите sing-box.exe для запуска туннеля."_q);
					return;
				}
				StartTunnelInternal(false);
				show->showToast(u"Запуск локального TLS-туннеля..."_q);
			} else {
				StopTunnelInternal(true);
				show->showToast(u"Прямое подключение активно"_q);
			}
			box->closeBox();
		});
		box->addButton(rpl::single(u"Продолжить без VPS"_q), [=] {
			DismissAutoModalForSession();
			box->closeBox();
		});
	}));
}

void ShowSetupModal(not_null<Window::SessionController*> controller) {
	ShowSetupModal(controller->uiShow());
}

} // namespace AvnTg::Vps

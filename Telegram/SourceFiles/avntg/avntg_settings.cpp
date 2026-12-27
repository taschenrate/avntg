/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_settings.h"

#include "base/qt/qt_common_adapters.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include <algorithm>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif // Q_OS_WIN

namespace AvnTg {
namespace {

constexpr auto kDefaultDebounceMs = 500;
constexpr auto kMinDebounceMs = 300;
constexpr auto kMaxDebounceMs = 1000;
constexpr auto kDefaultBgAnimScale = 100;
constexpr auto kMinBgAnimScale = 75;
constexpr auto kMaxBgAnimScale = 200;

[[nodiscard]] QByteArray ProtectBytes(const QByteArray &plain) {
	if (plain.isEmpty()) {
		return {};
	}
#ifdef Q_OS_WIN
	DATA_BLOB input;
	input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()));
	input.cbData = static_cast<DWORD>(plain.size());
	DATA_BLOB output{};
	if (CryptProtectData(&input, L"AvnTG", nullptr, nullptr, nullptr, 0, &output)) {
		auto result = QByteArray(
			reinterpret_cast<const char*>(output.pbData),
			static_cast<int>(output.cbData));
		LocalFree(output.pbData);
		return result;
	}
#endif // Q_OS_WIN
	return plain;
}

[[nodiscard]] QByteArray UnprotectBytes(const QByteArray &cipher) {
	if (cipher.isEmpty()) {
		return {};
	}
#ifdef Q_OS_WIN
	DATA_BLOB input;
	input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(cipher.data()));
	input.cbData = static_cast<DWORD>(cipher.size());
	DATA_BLOB output{};
	if (CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, 0, &output)) {
		auto result = QByteArray(
			reinterpret_cast<const char*>(output.pbData),
			static_cast<int>(output.cbData));
		LocalFree(output.pbData);
		return result;
	}
#endif // Q_OS_WIN
	return cipher;
}

[[nodiscard]] QJsonObject SerializeThemes(const std::vector<AiTheme> &themes) {
	auto obj = QJsonObject();
	for (const auto &theme : themes) {
		auto entry = QJsonObject();
		entry.insert(u"name"_q, QString::fromStdString(theme.name));
		entry.insert(u"prompt"_q, QString::fromStdString(theme.systemPrompt));
		entry.insert(u"stripTrailingPeriod"_q, theme.stripTrailingPeriod);
		obj.insert(QString::fromStdString(theme.id), entry);
	}
	return obj;
}

} // namespace

Settings &Settings::instance() {
	static Settings instance;
	if (!instance._loaded
		|| (!cWorkingDir().isEmpty() && instance._loadedFromDir != cWorkingDir())) {
		instance.load();
	}
	return instance;
}

Settings::Settings()
: _aiThemes(DefaultAiThemes()) {
}

QString Settings::configFilePath() const {
	return QDir::cleanPath(cWorkingDir() + u"/avntg_config.json"_q);
}

QString Settings::secretFilePath() const {
	return QDir::cleanPath(cWorkingDir() + u"/avntg_secret.bin"_q);
}

QString Settings::vpsSecretFilePath() const {
	return QDir::cleanPath(cWorkingDir() + u"/avntg_vps_secret.bin"_q);
}

void Settings::loadApiKey() {
	auto file = QFile(secretFilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto decrypted = UnprotectBytes(file.readAll());
	_aiApiKey = QString::fromUtf8(decrypted).trimmed();
}

void Settings::saveApiKey() const {
	const auto path = secretFilePath();
	if (_aiApiKey.trimmed().isEmpty()) {
		QFile::remove(path);
		return;
	}
	auto file = QFile(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(ProtectBytes(_aiApiKey.trimmed().toUtf8()));
	}
}

void Settings::loadVpsProfile() {
	auto file = QFile(vpsSecretFilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto decrypted = UnprotectBytes(file.readAll());
	const auto doc = QJsonDocument::fromJson(decrypted);
	if (!doc.isObject()) {
		return;
	}
	const auto o = doc.object();
	VpsProfile p;
	p.host = o.value(u"host"_q).toString().toStdString();
	p.port = uint16_t(std::clamp(o.value(u"port"_q).toInt(443), 1, 65535));
	p.uuid = o.value(u"uuid"_q).toString().toStdString();
	p.sni = o.value(u"sni"_q).toString().toStdString();
	p.publicKey = o.value(u"pbk"_q).toString().toStdString();
	p.shortId = o.value(u"sid"_q).toString().toStdString();
	p.fingerprint = o.value(u"fp"_q).toString(u"chrome"_q).toStdString();
	p.flow = o.value(u"flow"_q).toString(u"xtls-rprx-vision"_q).toStdString();
	p.remark = o.value(u"remark"_q).toString().toStdString();
	_vpsProfile = std::move(p);
}

void Settings::saveVpsProfile() const {
	const auto path = vpsSecretFilePath();
	if (!_vpsProfile.isValid()) {
		QFile::remove(path);
		return;
	}
	QJsonObject o;
	o.insert(u"host"_q, QString::fromStdString(_vpsProfile.host));
	o.insert(u"port"_q, int(_vpsProfile.port));
	o.insert(u"uuid"_q, QString::fromStdString(_vpsProfile.uuid));
	o.insert(u"sni"_q, QString::fromStdString(_vpsProfile.sni));
	o.insert(u"pbk"_q, QString::fromStdString(_vpsProfile.publicKey));
	o.insert(u"sid"_q, QString::fromStdString(_vpsProfile.shortId));
	o.insert(u"fp"_q, QString::fromStdString(_vpsProfile.fingerprint));
	o.insert(u"flow"_q, QString::fromStdString(_vpsProfile.flow));
	o.insert(u"remark"_q, QString::fromStdString(_vpsProfile.remark));
	auto file = QFile(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(ProtectBytes(QJsonDocument(o).toJson(QJsonDocument::Compact)));
	}
}

void Settings::load() {
	_loaded = true;
	_loadedFromDir = cWorkingDir();
	loadApiKey();
	loadVpsProfile();

	auto file = QFile(configFilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	if (!doc.isObject()) {
		return;
	}
	const auto root = doc.object();
	const auto folders = root.value(u"folders"_q).toObject();
	if (folders.contains(u"showChannels"_q)) {
		_showChannelsFolder = folders.value(u"showChannels"_q).toBool(false);
	}
	const auto ui = root.value(u"ui"_q).toObject();
	if (ui.contains(u"showInlineUsername"_q)) {
		_showInlineUsername = ui.value(u"showInlineUsername"_q).toBool(true);
	}
	if (ui.contains(u"hideStories"_q)) {
		_hideStories = ui.value(u"hideStories"_q).toBool(true);
	}
	if (ui.contains(u"localSearchFirst"_q)) {
		_localSearchFirst = ui.value(u"localSearchFirst"_q).toBool(true);
	}
	if (ui.contains(u"videoAutoPlay"_q)) {
		_videoAutoPlay = ui.value(u"videoAutoPlay"_q).toBool(false);
	}
	if (ui.contains(u"pdfViewerEnabled"_q)) {
		_pdfViewerEnabled = ui.value(u"pdfViewerEnabled"_q).toBool(true);
	}

	const auto bg = root.value(u"background"_q).toObject();
	if (!bg.isEmpty()) {
		const auto mode = bg.value(u"mode"_q).toString(_bgMode);
		if (mode == u"static"_q
			|| mode == u"animated"_q
			|| mode == u"live"_q
			|| mode == u"theme"_q) {
			_bgMode = mode;
		}
		const auto staticId = bg.value(u"staticId"_q).toString();
		if (!staticId.isEmpty()) {
			_bgStaticId = staticId;
		}
		const auto animatedId = bg.value(u"animatedId"_q).toString();
		if (!animatedId.isEmpty()) {
			_bgAnimatedId = animatedId;
		}
		_bgAnimScale = std::clamp(
			bg.value(u"animScale"_q).toInt(kDefaultBgAnimScale),
			kMinBgAnimScale,
			kMaxBgAnimScale);
		_bgLiveId = ClampLiveWallpaperId(
			bg.value(u"liveId"_q).toInt(_bgLiveId));
	}

	const auto glass = root.value(u"glass"_q).toObject();
	if (!glass.isEmpty()) {
		_glassEnabled = glass.value(u"enabled"_q).toBool(_glassEnabled);
		_glassBlurStrength = ClampGlassBlur(
			glass.value(u"blurStrength"_q).toInt(_glassBlurStrength));
		_glassPanelOpacity = ClampGlassPanelOpacity(
			glass.value(u"panelOpacity"_q).toInt(_glassPanelOpacity));
		_glassBubbleOpacity = ClampGlassBubbleOpacity(
			glass.value(u"bubbleOpacity"_q).toInt(_glassBubbleOpacity));
		_glassBorderEnabled = glass.value(u"borderEnabled"_q).toBool(_glassBorderEnabled);
		_trueClearEnabled = glass.value(u"trueClearEnabled"_q).toBool(_trueClearEnabled);
		_trueClearOpacity = ClampTrueClearOpacity(
			glass.value(u"trueClearOpacity"_q).toInt(_trueClearOpacity));
	}

	const auto typing = root.value(u"typingAnim"_q).toObject();
	if (!typing.isEmpty()) {
		_typingAnimEnabled = typing.value(u"enabled"_q).toBool(_typingAnimEnabled);
		_typingEraseEnabled = typing.value(u"eraseEnabled"_q).toBool(_typingEraseEnabled);
		_typingStyle = ClampTypingStyle(typing.value(u"style"_q).toInt(_typingStyle));
		_typingColorMode = ClampTypingColorMode(
			typing.value(u"colorMode"_q).toInt(_typingColorMode));
		_typingSmoothCaret = typing.value(u"smoothCaret"_q).toBool(_typingSmoothCaret);
		_typingSpeed = ClampTypingSpeed(typing.value(u"speed"_q).toInt(_typingSpeed));
		_typingIntensity = ClampTypingIntensity(
			typing.value(u"intensity"_q).toInt(_typingIntensity));
		_typingEffectSize = ClampTypingEffectSize(
			typing.value(u"effectSize"_q).toInt(_typingEffectSize));
	}

	const auto rail = root.value(u"sideRail"_q).toObject();
	if (!rail.isEmpty()) {
		if (rail.contains(u"items"_q)) {
			_sideRailItems = rail.value(u"items"_q).toString(_sideRailItems);
		}
		_sideRailNavPos = ClampSideRailNavPos(
			rail.value(u"navPos"_q).toInt(_sideRailNavPos));
		_sideRailShowMenu = rail.value(u"showMenu"_q).toBool(_sideRailShowMenu);
		_sideRailShowEdit = rail.value(u"showEdit"_q).toBool(_sideRailShowEdit);
		_sideRailCompact = rail.value(u"compact"_q).toBool(_sideRailCompact);
	}

	const auto lite = root.value(u"liteGram"_q).toObject();
	if (!lite.isEmpty()) {
		_liteHideWallet = lite.value(u"hideWallet"_q).toBool(_liteHideWallet);
		_liteHideStars = lite.value(u"hideStars"_q).toBool(_liteHideStars);
		_liteHideGifts = lite.value(u"hideGifts"_q).toBool(_liteHideGifts);
		_liteHidePremium = lite.value(u"hidePremium"_q).toBool(_liteHidePremium);
		_liteHideBusiness = lite.value(u"hideBusiness"_q).toBool(_liteHideBusiness);
		_liteHideCalls = lite.value(u"hideCalls"_q).toBool(_liteHideCalls);
		_liteHideContacts = lite.value(u"hideContacts"_q).toBool(_liteHideContacts);
		_liteHideCreate = lite.value(u"hideCreate"_q).toBool(_liteHideCreate);
		_liteHideEmojiBtn = lite.value(u"hideEmojiBtn"_q).toBool(_liteHideEmojiBtn);
		_liteHideAttachBtn = lite.value(u"hideAttachBtn"_q).toBool(_liteHideAttachBtn);
	}

	const auto opt = root.value(u"optimization"_q).toObject();
	if (!opt.isEmpty()) {
		_ramLimiterEnabled = opt.value(u"ramLimiterEnabled"_q).toBool(_ramLimiterEnabled);
		_ramLimitMb = ClampRamLimitMb(
			opt.value(u"ramLimitMb"_q).toInt(_ramLimitMb));
		_ramLimiterHard = opt.value(u"ramLimiterHard"_q).toBool(_ramLimiterHard);
		_trimMemoryOnMinimize = opt.value(u"trimOnMinimize"_q).toBool(_trimMemoryOnMinimize);
	}

	const auto ghost = root.value(u"ghost"_q).toObject();
	if (!ghost.isEmpty()) {
		_ghostMode = ghost.value(u"enabled"_q).toBool(_ghostMode);
		_ghostHideOnline = ghost.value(u"hideOnline"_q).toBool(_ghostHideOnline);
		_ghostHideRead = ghost.value(u"hideRead"_q).toBool(_ghostHideRead);
		_ghostHideTyping = ghost.value(u"hideTyping"_q).toBool(_ghostHideTyping);
		_ghostWarnBeforeReveal = ghost.value(u"warnBeforeReveal"_q).toBool(_ghostWarnBeforeReveal);
	}

	const auto streamer = root.value(u"streamer"_q).toObject();
	if (!streamer.isEmpty()) {
		_streamerMode = streamer.value(u"enabled"_q).toBool(_streamerMode);
		_streamerShowMessages = streamer.value(u"showMessages"_q).toBool(true);
		_streamerShowNicknames = streamer.value(u"showNicknames"_q).toBool(true);
	}

	const auto archive = root.value(u"coldArchive"_q).toObject();
	if (!archive.isEmpty()) {
		_coldArchiveHidden = archive.value(u"hidden"_q).toBool(false);
		_coldArchivePinHash = archive.value(u"pinHash"_q).toString();
		_frozenPeers.clear();
		for (const auto &v : archive.value(u"frozenPeers"_q).toArray()) {
			const auto idStr = v.toString();
			auto ok = false;
			const auto id = idStr.toULongLong(&ok);
			if (ok && id > 0) {
				_frozenPeers.insert(id);
			}
		}
	}

	const auto ai = root.value(u"ai"_q).toObject();
	if (!ai.isEmpty()) {
		_aiEnabled = ai.value(u"enabled"_q).toBool(true);
		_aiProvider = ai.value(u"provider"_q).toString(_aiProvider);
		_aiEndpoint = ai.value(u"endpoint"_q).toString(_aiEndpoint);
		_aiModel = ai.value(u"model"_q).toString(_aiModel);
		_aiDebounceMs = std::clamp(
			ai.value(u"debounceMs"_q).toInt(kDefaultDebounceMs),
			kMinDebounceMs,
			kMaxDebounceMs);
		_aiAutoDotOnSend = ai.value(u"autoDotOnSend"_q).toBool(true);
		_autoDotExcludedPeers.clear();
		for (const auto &v : ai.value(u"autoDotExcludedPeers"_q).toArray()) {
			const auto idStr = v.toString();
			auto ok = false;
			const auto id = idStr.toULongLong(&ok);
			if (ok && id > 0) {
				_autoDotExcludedPeers.insert(id);
			}
		}
		_aiActiveThemeId = ai.value(u"activeThemeId"_q).toString(_aiActiveThemeId);
		const auto themesObj = ai.value(u"themes"_q).toObject();
		for (auto &theme : _aiThemes) {
			const auto key = QString::fromStdString(theme.id);
			if (themesObj.contains(key)) {
				const auto entry = themesObj.value(key).toObject();
				const auto prompt = entry.value(u"prompt"_q).toString();
				if (!prompt.isEmpty()) {
					theme.systemPrompt = prompt.toStdString();
				}
			}
		}
	}

	const auto vps = root.value(u"vps"_q).toObject();
	if (!vps.isEmpty()) {
		_vpsMode = ClampVpsMode(vps.value(u"mode"_q).toInt(_vpsMode));
		_vpsTimeoutSec = ClampVpsTimeoutSec(
			vps.value(u"timeoutSec"_q).toInt(_vpsTimeoutSec));
		_vpsAutoDetectRf = vps.value(u"autoDetectRf"_q).toBool(_vpsAutoDetectRf);
		_vpsAutoModal = vps.value(u"autoModal"_q).toBool(_vpsAutoModal);
		_vpsCorePath = vps.value(u"corePath"_q).toString(_vpsCorePath);
	}
}

void Settings::save() const {
	auto frozenArray = QJsonArray();
	for (const auto id : _frozenPeers) {
		frozenArray.push_back(QString::number(id));
	}

	auto root = QJsonObject();
	root.insert(u"version"_q, 1);

	auto folders = QJsonObject();
	folders.insert(u"showChannels"_q, _showChannelsFolder);
	root.insert(u"folders"_q, folders);

	auto ui = QJsonObject();
	ui.insert(u"showInlineUsername"_q, _showInlineUsername);
	ui.insert(u"hideStories"_q, _hideStories);
	ui.insert(u"localSearchFirst"_q, _localSearchFirst);
	ui.insert(u"videoAutoPlay"_q, _videoAutoPlay);
	ui.insert(u"pdfViewerEnabled"_q, _pdfViewerEnabled);
	root.insert(u"ui"_q, ui);

	auto bg = QJsonObject();
	bg.insert(u"mode"_q, _bgMode);
	bg.insert(u"staticId"_q, _bgStaticId);
	bg.insert(u"animatedId"_q, _bgAnimatedId);
	bg.insert(u"animScale"_q, _bgAnimScale);
	bg.insert(u"liveId"_q, _bgLiveId);
	root.insert(u"background"_q, bg);

	auto glass = QJsonObject();
	glass.insert(u"enabled"_q, _glassEnabled);
	glass.insert(u"blurStrength"_q, _glassBlurStrength);
	glass.insert(u"panelOpacity"_q, _glassPanelOpacity);
	glass.insert(u"bubbleOpacity"_q, _glassBubbleOpacity);
	glass.insert(u"borderEnabled"_q, _glassBorderEnabled);
	glass.insert(u"trueClearEnabled"_q, _trueClearEnabled);
	glass.insert(u"trueClearOpacity"_q, _trueClearOpacity);
	root.insert(u"glass"_q, glass);

	auto typing = QJsonObject();
	typing.insert(u"enabled"_q, _typingAnimEnabled);
	typing.insert(u"eraseEnabled"_q, _typingEraseEnabled);
	typing.insert(u"style"_q, _typingStyle);
	typing.insert(u"colorMode"_q, _typingColorMode);
	typing.insert(u"smoothCaret"_q, _typingSmoothCaret);
	typing.insert(u"speed"_q, _typingSpeed);
	typing.insert(u"intensity"_q, _typingIntensity);
	typing.insert(u"effectSize"_q, _typingEffectSize);
	root.insert(u"typingAnim"_q, typing);

	auto rail = QJsonObject();
	rail.insert(u"items"_q, _sideRailItems);
	rail.insert(u"navPos"_q, _sideRailNavPos);
	rail.insert(u"showMenu"_q, _sideRailShowMenu);
	rail.insert(u"showEdit"_q, _sideRailShowEdit);
	rail.insert(u"compact"_q, _sideRailCompact);
	root.insert(u"sideRail"_q, rail);

	auto lite = QJsonObject();
	lite.insert(u"hideWallet"_q, _liteHideWallet);
	lite.insert(u"hideStars"_q, _liteHideStars);
	lite.insert(u"hideGifts"_q, _liteHideGifts);
	lite.insert(u"hidePremium"_q, _liteHidePremium);
	lite.insert(u"hideBusiness"_q, _liteHideBusiness);
	lite.insert(u"hideCalls"_q, _liteHideCalls);
	lite.insert(u"hideContacts"_q, _liteHideContacts);
	lite.insert(u"hideCreate"_q, _liteHideCreate);
	lite.insert(u"hideEmojiBtn"_q, _liteHideEmojiBtn);
	lite.insert(u"hideAttachBtn"_q, _liteHideAttachBtn);
	root.insert(u"liteGram"_q, lite);

	auto opt = QJsonObject();
	opt.insert(u"ramLimiterEnabled"_q, _ramLimiterEnabled);
	opt.insert(u"ramLimitMb"_q, _ramLimitMb);
	opt.insert(u"ramLimiterHard"_q, _ramLimiterHard);
	opt.insert(u"trimOnMinimize"_q, _trimMemoryOnMinimize);
	root.insert(u"optimization"_q, opt);

	auto ghost = QJsonObject();
	ghost.insert(u"enabled"_q, _ghostMode);
	ghost.insert(u"hideOnline"_q, _ghostHideOnline);
	ghost.insert(u"hideRead"_q, _ghostHideRead);
	ghost.insert(u"hideTyping"_q, _ghostHideTyping);
	ghost.insert(u"warnBeforeReveal"_q, _ghostWarnBeforeReveal);
	root.insert(u"ghost"_q, ghost);

	auto streamer = QJsonObject();
	streamer.insert(u"enabled"_q, _streamerMode);
	streamer.insert(u"showMessages"_q, _streamerShowMessages);
	streamer.insert(u"showNicknames"_q, _streamerShowNicknames);
	root.insert(u"streamer"_q, streamer);

	auto archive = QJsonObject();
	archive.insert(u"hidden"_q, _coldArchiveHidden);
	archive.insert(u"pinHash"_q, _coldArchivePinHash);
	archive.insert(u"frozenPeers"_q, frozenArray);
	root.insert(u"coldArchive"_q, archive);

	auto autoDotExcludedArray = QJsonArray();
	for (const auto id : _autoDotExcludedPeers) {
		autoDotExcludedArray.push_back(QString::number(id));
	}

	auto ai = QJsonObject();
	ai.insert(u"enabled"_q, _aiEnabled);
	ai.insert(u"provider"_q, _aiProvider);
	ai.insert(u"endpoint"_q, _aiEndpoint);
	ai.insert(u"model"_q, _aiModel);
	ai.insert(u"debounceMs"_q, _aiDebounceMs);
	ai.insert(u"autoDotOnSend"_q, _aiAutoDotOnSend);
	ai.insert(u"autoDotExcludedPeers"_q, autoDotExcludedArray);
	ai.insert(u"activeThemeId"_q, _aiActiveThemeId);
	ai.insert(u"themes"_q, SerializeThemes(_aiThemes));
	root.insert(u"ai"_q, ai);

	auto vps = QJsonObject();
	vps.insert(u"mode"_q, _vpsMode);
	vps.insert(u"timeoutSec"_q, _vpsTimeoutSec);
	vps.insert(u"autoDetectRf"_q, _vpsAutoDetectRf);
	vps.insert(u"autoModal"_q, _vpsAutoModal);
	vps.insert(u"corePath"_q, _vpsCorePath);
	root.insert(u"vps"_q, vps);

	auto file = QFile(configFilePath());
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
	}
	saveApiKey();
	saveVpsProfile();
}

bool Settings::showChannelsFolder() const {
	return _showChannelsFolder;
}

void Settings::setShowChannelsFolder(bool value) {
	if (_showChannelsFolder == value) {
		return;
	}
	_showChannelsFolder = value;
	save();
	_filtersChanged.fire({});
	_changes.fire({});
}

bool Settings::showInlineUsername() const {
	return _showInlineUsername;
}

void Settings::setShowInlineUsername(bool value) {
	if (_showInlineUsername == value) {
		return;
	}
	_showInlineUsername = value;
	save();
	_changes.fire({});
}

bool Settings::hideStories() const {
	return _hideStories;
}

void Settings::setHideStories(bool value) {
	if (_hideStories == value) {
		return;
	}
	_hideStories = value;
	save();
	_changes.fire({});
}

bool Settings::localSearchFirst() const {
	return _localSearchFirst;
}

void Settings::setLocalSearchFirst(bool value) {
	if (_localSearchFirst == value) {
		return;
	}
	_localSearchFirst = value;
	save();
	_changes.fire({});
}

bool Settings::videoAutoPlay() const {
	return _videoAutoPlay;
}

void Settings::setVideoAutoPlay(bool value) {
	if (_videoAutoPlay == value) {
		return;
	}
	_videoAutoPlay = value;
	save();
	_changes.fire({});
}

QString Settings::bgMode() const {
	return _bgMode;
}

void Settings::setBgMode(const QString &mode) {
	if (mode != u"static"_q
		&& mode != u"animated"_q
		&& mode != u"live"_q
		&& mode != u"theme"_q) {
		return;
	}
	if (_bgMode == mode) {
		return;
	}
	_bgMode = mode;
	save();
	_backgroundChanged.fire({});
	_changes.fire({});
}

QString Settings::bgStaticId() const {
	return _bgStaticId;
}

void Settings::setBgStaticId(const QString &id) {
	if (id.isEmpty() || _bgStaticId == id) {
		return;
	}
	_bgStaticId = id;
	save();
	_backgroundChanged.fire({});
	_changes.fire({});
}

QString Settings::bgAnimatedId() const {
	return _bgAnimatedId;
}

void Settings::setBgAnimatedId(const QString &id) {
	if (id.isEmpty() || _bgAnimatedId == id) {
		return;
	}
	_bgAnimatedId = id;
	save();
	_backgroundChanged.fire({});
	_changes.fire({});
}

int Settings::bgAnimScale() const {
	return _bgAnimScale;
}

void Settings::setBgAnimScale(int percent) {
	const auto clamped = std::clamp(percent, kMinBgAnimScale, kMaxBgAnimScale);
	if (_bgAnimScale == clamped) {
		return;
	}
	_bgAnimScale = clamped;
	save();
	_backgroundChanged.fire({});
	_changes.fire({});
}

bool Settings::glassEnabled() const {
	return _glassEnabled;
}

void Settings::setGlassEnabled(bool value) {
	if (_glassEnabled == value) {
		return;
	}
	_glassEnabled = value;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

int Settings::glassBlurStrength() const {
	return _glassBlurStrength;
}

void Settings::setGlassBlurStrength(int value) {
	const auto clamped = ClampGlassBlur(value);
	if (_glassBlurStrength == clamped) {
		return;
	}
	_glassBlurStrength = clamped;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

int Settings::glassPanelOpacity() const {
	return _glassPanelOpacity;
}

void Settings::setGlassPanelOpacity(int value) {
	const auto clamped = ClampGlassPanelOpacity(value);
	if (_glassPanelOpacity == clamped) {
		return;
	}
	_glassPanelOpacity = clamped;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

int Settings::glassBubbleOpacity() const {
	return _glassBubbleOpacity;
}

void Settings::setGlassBubbleOpacity(int value) {
	const auto clamped = ClampGlassBubbleOpacity(value);
	if (_glassBubbleOpacity == clamped) {
		return;
	}
	_glassBubbleOpacity = clamped;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

bool Settings::glassBorderEnabled() const {
	return _glassBorderEnabled;
}

void Settings::setGlassBorderEnabled(bool value) {
	if (_glassBorderEnabled == value) {
		return;
	}
	_glassBorderEnabled = value;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

bool Settings::ramLimiterEnabled() const {
	return _ramLimiterEnabled;
}

void Settings::setRamLimiterEnabled(bool value) {
	if (_ramLimiterEnabled == value) {
		return;
	}
	_ramLimiterEnabled = value;
	save();
	_optimizationChanged.fire({});
	_changes.fire({});
}

int Settings::ramLimitMb() const {
	return _ramLimitMb;
}

void Settings::setRamLimitMb(int value) {
	const auto clamped = ClampRamLimitMb(value);
	if (_ramLimitMb == clamped) {
		return;
	}
	_ramLimitMb = clamped;
	save();
	_optimizationChanged.fire({});
	_changes.fire({});
}

bool Settings::ramLimiterHard() const {
	return _ramLimiterHard;
}

void Settings::setRamLimiterHard(bool value) {
	if (_ramLimiterHard == value) {
		return;
	}
	_ramLimiterHard = value;
	save();
	_optimizationChanged.fire({});
	_changes.fire({});
}

bool Settings::trimMemoryOnMinimize() const {
	return _trimMemoryOnMinimize;
}

void Settings::setTrimMemoryOnMinimize(bool value) {
	if (_trimMemoryOnMinimize == value) {
		return;
	}
	_trimMemoryOnMinimize = value;
	save();
	_optimizationChanged.fire({});
	_changes.fire({});
}

bool Settings::trueClearEnabled() const { return _trueClearEnabled; }
void Settings::setTrueClearEnabled(bool value) {
	if (_trueClearEnabled == value) return;
	_trueClearEnabled = value;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

int Settings::trueClearOpacity() const { return _trueClearOpacity; }
void Settings::setTrueClearOpacity(int value) {
	const auto clamped = ClampTrueClearOpacity(value);
	if (_trueClearOpacity == clamped) return;
	_trueClearOpacity = clamped;
	save();
	_glassChanged.fire({});
	_changes.fire({});
}

int Settings::bgLiveId() const { return _bgLiveId; }
void Settings::setBgLiveId(int id) {
	const auto clamped = ClampLiveWallpaperId(id);
	if (_bgLiveId == clamped) return;
	_bgLiveId = clamped;
	save();
	_backgroundChanged.fire({});
	_changes.fire({});
}

bool Settings::typingAnimEnabled() const { return _typingAnimEnabled; }
void Settings::setTypingAnimEnabled(bool value) {
	if (_typingAnimEnabled == value) return;
	_typingAnimEnabled = value;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

bool Settings::typingEraseEnabled() const { return _typingEraseEnabled; }
void Settings::setTypingEraseEnabled(bool value) {
	if (_typingEraseEnabled == value) return;
	_typingEraseEnabled = value;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

int Settings::typingStyle() const { return _typingStyle; }
void Settings::setTypingStyle(int value) {
	const auto clamped = ClampTypingStyle(value);
	if (_typingStyle == clamped) return;
	_typingStyle = clamped;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

int Settings::typingColorMode() const { return _typingColorMode; }
void Settings::setTypingColorMode(int value) {
	const auto clamped = ClampTypingColorMode(value);
	if (_typingColorMode == clamped) return;
	_typingColorMode = clamped;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

bool Settings::typingSmoothCaret() const { return _typingSmoothCaret; }
void Settings::setTypingSmoothCaret(bool value) {
	if (_typingSmoothCaret == value) return;
	_typingSmoothCaret = value;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

int Settings::typingSpeed() const { return _typingSpeed; }
void Settings::setTypingSpeed(int value) {
	const auto clamped = ClampTypingSpeed(value);
	if (_typingSpeed == clamped) return;
	_typingSpeed = clamped;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

int Settings::typingIntensity() const { return _typingIntensity; }
void Settings::setTypingIntensity(int value) {
	const auto clamped = ClampTypingIntensity(value);
	if (_typingIntensity == clamped) return;
	_typingIntensity = clamped;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

int Settings::typingEffectSize() const { return _typingEffectSize; }
void Settings::setTypingEffectSize(int value) {
	const auto clamped = ClampTypingEffectSize(value);
	if (_typingEffectSize == clamped) return;
	_typingEffectSize = clamped;
	save();
	_typingAnimChanged.fire({});
	_changes.fire({});
}

QString Settings::sideRailItems() const { return _sideRailItems; }
void Settings::setSideRailItems(const QString &items) {
	if (_sideRailItems == items) return;
	_sideRailItems = items;
	save();
	_sideRailChanged.fire({});
	_changes.fire({});
}

int Settings::sideRailNavPos() const { return _sideRailNavPos; }
void Settings::setSideRailNavPos(int pos) {
	const auto clamped = ClampSideRailNavPos(pos);
	if (_sideRailNavPos == clamped) return;
	_sideRailNavPos = clamped;
	save();
	_sideRailChanged.fire({});
	_changes.fire({});
}

bool Settings::sideRailShowMenu() const { return _sideRailShowMenu; }
void Settings::setSideRailShowMenu(bool value) {
	if (_sideRailShowMenu == value) return;
	_sideRailShowMenu = value;
	save();
	_sideRailChanged.fire({});
	_changes.fire({});
}

bool Settings::sideRailShowEdit() const { return _sideRailShowEdit; }
void Settings::setSideRailShowEdit(bool value) {
	if (_sideRailShowEdit == value) return;
	_sideRailShowEdit = value;
	save();
	_sideRailChanged.fire({});
	_changes.fire({});
}

bool Settings::sideRailCompact() const { return _sideRailCompact; }
void Settings::setSideRailCompact(bool value) {
	if (_sideRailCompact == value) return;
	_sideRailCompact = value;
	save();
	_sideRailChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideWallet() const { return _liteHideWallet; }
void Settings::setLiteHideWallet(bool value) {
	if (_liteHideWallet == value) return;
	_liteHideWallet = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideStars() const { return _liteHideStars; }
void Settings::setLiteHideStars(bool value) {
	if (_liteHideStars == value) return;
	_liteHideStars = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideGifts() const { return _liteHideGifts; }
void Settings::setLiteHideGifts(bool value) {
	if (_liteHideGifts == value) return;
	_liteHideGifts = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHidePremium() const { return _liteHidePremium; }
void Settings::setLiteHidePremium(bool value) {
	if (_liteHidePremium == value) return;
	_liteHidePremium = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideBusiness() const { return _liteHideBusiness; }
void Settings::setLiteHideBusiness(bool value) {
	if (_liteHideBusiness == value) return;
	_liteHideBusiness = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideCalls() const { return _liteHideCalls; }
void Settings::setLiteHideCalls(bool value) {
	if (_liteHideCalls == value) return;
	_liteHideCalls = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideContacts() const { return _liteHideContacts; }
void Settings::setLiteHideContacts(bool value) {
	if (_liteHideContacts == value) return;
	_liteHideContacts = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideCreate() const { return _liteHideCreate; }
void Settings::setLiteHideCreate(bool value) {
	if (_liteHideCreate == value) return;
	_liteHideCreate = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideEmojiBtn() const { return _liteHideEmojiBtn; }
void Settings::setLiteHideEmojiBtn(bool value) {
	if (_liteHideEmojiBtn == value) return;
	_liteHideEmojiBtn = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::liteHideAttachBtn() const { return _liteHideAttachBtn; }
void Settings::setLiteHideAttachBtn(bool value) {
	if (_liteHideAttachBtn == value) return;
	_liteHideAttachBtn = value;
	save();
	_liteGramChanged.fire({});
	_changes.fire({});
}

bool Settings::pdfViewerEnabled() const { return _pdfViewerEnabled; }
void Settings::setPdfViewerEnabled(bool value) {
	if (_pdfViewerEnabled == value) return;
	_pdfViewerEnabled = value;
	save();
	_changes.fire({});
}

bool Settings::ghostMode() const {
	return _ghostMode;
}

void Settings::setGhostMode(bool value) {
	if (_ghostMode == value) {
		return;
	}
	_ghostMode = value;
	save();
	_ghostChanged.fire({});
	_changes.fire({});
}

bool Settings::ghostHideOnline() const {
	return _ghostHideOnline;
}

void Settings::setGhostHideOnline(bool value) {
	if (_ghostHideOnline == value) {
		return;
	}
	_ghostHideOnline = value;
	save();
	_ghostChanged.fire({});
	_changes.fire({});
}

bool Settings::ghostHideRead() const {
	return _ghostHideRead;
}

void Settings::setGhostHideRead(bool value) {
	if (_ghostHideRead == value) {
		return;
	}
	_ghostHideRead = value;
	save();
	_ghostChanged.fire({});
	_changes.fire({});
}

bool Settings::ghostHideTyping() const {
	return _ghostHideTyping;
}

void Settings::setGhostHideTyping(bool value) {
	if (_ghostHideTyping == value) {
		return;
	}
	_ghostHideTyping = value;
	save();
	_ghostChanged.fire({});
	_changes.fire({});
}

bool Settings::ghostWarnBeforeReveal() const {
	return _ghostWarnBeforeReveal;
}

void Settings::setGhostWarnBeforeReveal(bool value) {
	if (_ghostWarnBeforeReveal == value) {
		return;
	}
	_ghostWarnBeforeReveal = value;
	save();
	_ghostChanged.fire({});
	_changes.fire({});
}

bool Settings::streamerMode() const {
	return _streamerMode;
}

void Settings::setStreamerMode(bool value) {
	if (_streamerMode == value) {
		return;
	}
	_streamerMode = value;
	save();
	_streamerChanged.fire({});
	_changes.fire({});
}

bool Settings::streamerShowMessages() const {
	return _streamerShowMessages;
}

void Settings::setStreamerShowMessages(bool value) {
	if (_streamerShowMessages == value) {
		return;
	}
	_streamerShowMessages = value;
	save();
	_streamerChanged.fire({});
	_changes.fire({});
}

bool Settings::streamerShowNicknames() const {
	return _streamerShowNicknames;
}

void Settings::setStreamerShowNicknames(bool value) {
	if (_streamerShowNicknames == value) {
		return;
	}
	_streamerShowNicknames = value;
	save();
	_streamerChanged.fire({});
	_changes.fire({});
}

StreamerPolicy Settings::streamerPolicy() const {
	return {
		.active = _streamerMode,
		.showMessages = _streamerShowMessages,
		.showNicknames = _streamerShowNicknames,
	};
}

bool Settings::coldArchiveHidden() const {
	return _coldArchiveHidden;
}

void Settings::setColdArchiveHidden(bool value) {
	if (_coldArchiveHidden == value) {
		return;
	}
	_coldArchiveHidden = value;
	save();
	_coldArchiveChanged.fire({});
	_changes.fire({});
}

QString Settings::coldArchivePinHash() const {
	return _coldArchivePinHash;
}

void Settings::setColdArchivePin(const QString &pin) {
	_coldArchivePinHash = QString::fromStdString(
		HashColdArchivePin(pin.toStdString()));
	save();
	_coldArchiveChanged.fire({});
	_changes.fire({});
}

void Settings::clearColdArchivePin() {
	if (_coldArchivePinHash.isEmpty()) {
		return;
	}
	_coldArchivePinHash.clear();
	save();
	_coldArchiveChanged.fire({});
	_changes.fire({});
}

const base::flat_set<uint64> &Settings::frozenPeers() const {
	return _frozenPeers;
}

bool Settings::isPeerFrozen(uint64 peerId) const {
	return peerId != 0 && _frozenPeers.contains(peerId);
}

bool Settings::isPeerEffectivelyFrozen(uint64 peerId) const {
	return isPeerFrozen(peerId) && (_activeOpenedFrozenPeer != peerId);
}

void Settings::freezePeer(uint64 peerId) {
	if (!peerId || _frozenPeers.contains(peerId)) {
		return;
	}
	_frozenPeers.insert(peerId);
	if (_activeOpenedFrozenPeer == peerId) {
		_activeOpenedFrozenPeer = 0;
	}
	save();
	_coldArchiveChanged.fire({});
	_filtersChanged.fire({});
	_changes.fire({});
}

void Settings::unfreezePeer(uint64 peerId) {
	if (!_frozenPeers.remove(peerId)) {
		return;
	}
	if (_activeOpenedFrozenPeer == peerId) {
		_activeOpenedFrozenPeer = 0;
	}
	save();
	_coldArchiveChanged.fire({});
	_filtersChanged.fire({});
	_changes.fire({});
}

uint64 Settings::activeOpenedFrozenPeer() const {
	return _activeOpenedFrozenPeer;
}

void Settings::setActiveOpenedFrozenPeer(uint64 peerId) {
	if (_activeOpenedFrozenPeer == peerId) {
		return;
	}
	_activeOpenedFrozenPeer = peerId;
	_coldArchiveChanged.fire({});
}

bool Settings::aiEnabled() const {
	return _aiEnabled;
}

void Settings::setAiEnabled(bool value) {
	if (_aiEnabled == value) {
		return;
	}
	_aiEnabled = value;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

QString Settings::aiProvider() const {
	return _aiProvider;
}

void Settings::setAiProvider(const QString &provider) {
	const auto clean = provider.trimmed().toLower();
	if (clean.isEmpty() || _aiProvider == clean) {
		return;
	}
	_aiProvider = clean;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

QString Settings::aiEndpoint() const {
	return _aiEndpoint;
}

void Settings::setAiEndpoint(const QString &endpoint) {
	const auto clean = endpoint.trimmed();
	if (_aiEndpoint == clean) {
		return;
	}
	_aiEndpoint = clean;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

QString Settings::aiModel() const {
	return _aiModel;
}

void Settings::setAiModel(const QString &model) {
	const auto clean = model.trimmed();
	if (_aiModel == clean) {
		return;
	}
	_aiModel = clean;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

QString Settings::aiApiKey() const {
	return _aiApiKey;
}

void Settings::setAiApiKey(const QString &apiKey) {
	const auto clean = apiKey.trimmed();
	if (_aiApiKey == clean) {
		return;
	}
	_aiApiKey = clean;
	saveApiKey();
	_aiChanged.fire({});
	_changes.fire({});
}

int Settings::aiDebounceMs() const {
	return _aiDebounceMs;
}

void Settings::setAiDebounceMs(int ms) {
	const auto clamped = std::clamp(ms, kMinDebounceMs, kMaxDebounceMs);
	if (_aiDebounceMs == clamped) {
		return;
	}
	_aiDebounceMs = clamped;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

bool Settings::aiAutoDotOnSend() const {
	return _aiAutoDotOnSend;
}

void Settings::setAiAutoDotOnSend(bool value) {
	if (_aiAutoDotOnSend == value) {
		return;
	}
	_aiAutoDotOnSend = value;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

const base::flat_set<uint64> &Settings::autoDotExcludedPeers() const {
	return _autoDotExcludedPeers;
}

bool Settings::isAutoDotExcluded(uint64 peerId) const {
	return peerId != 0 && _autoDotExcludedPeers.contains(peerId);
}

void Settings::setAutoDotExcluded(uint64 peerId, bool excluded) {
	if (!peerId) {
		return;
	}
	const auto changed = excluded
		? _autoDotExcludedPeers.insert(peerId).second
		: _autoDotExcludedPeers.remove(peerId);
	if (!changed) {
		return;
	}
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

bool Settings::toggleAutoDotExcluded(uint64 peerId) {
	const auto next = !isAutoDotExcluded(peerId);
	setAutoDotExcluded(peerId, next);
	return next;
}

void Settings::clearAutoDotExclusions() {
	if (_autoDotExcludedPeers.empty()) {
		return;
	}
	_autoDotExcludedPeers.clear();
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

QString Settings::aiActiveThemeId() const {
	return _aiActiveThemeId;
}

void Settings::setAiActiveThemeId(const QString &themeId) {
	if (_aiActiveThemeId == themeId) {
		return;
	}
	_aiActiveThemeId = themeId;
	save();
	_aiChanged.fire({});
	_changes.fire({});
}

const std::vector<AiTheme> &Settings::aiThemes() const {
	return _aiThemes;
}

void Settings::setAiThemePrompt(
		const QString &themeId,
		const QString &prompt) {
	const auto target = themeId.toStdString();
	for (auto &theme : _aiThemes) {
		if (theme.id == target) {
			theme.systemPrompt = prompt.toStdString();
			save();
			_aiChanged.fire({});
			_changes.fire({});
			return;
		}
	}
}

bool Settings::exportConfigToFile(
		const QString &path,
		bool includeSecrets,
		QString *errorOut) const {
	const auto decision = EvaluateConfigExport(
		includeSecrets,
		streamerPolicy());
	if (!decision.allowed) {
		if (errorOut) {
			*errorOut = QString::fromStdString(decision.blockReason);
		}
		return false;
	}
	save();
	auto src = QFile(configFilePath());
	if (!src.open(QIODevice::ReadOnly)) {
		if (errorOut) {
			*errorOut = u"Не удалось прочитать avntg_config.json"_q;
		}
		return false;
	}
	auto doc = QJsonDocument::fromJson(src.readAll());
	if (!doc.isObject()) {
		if (errorOut) {
			*errorOut = u"Повреждённый локальный конфиг."_q;
		}
		return false;
	}
	auto root = doc.object();
	if (decision.includeSecrets && !_aiApiKey.isEmpty()) {
		auto ai = root.value(u"ai"_q).toObject();
		ai.insert(u"apiKey"_q, _aiApiKey);
		root.insert(u"ai"_q, ai);
	}
	auto dst = QFile(path);
	if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		if (errorOut) {
			*errorOut = u"Не удалось записать файл экспорта."_q;
		}
		return false;
	}
	dst.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
	return true;
}

bool Settings::importConfigFromFile(
		const QString &path,
		QString *errorOut) {
	auto src = QFile(path);
	if (!src.open(QIODevice::ReadOnly)) {
		if (errorOut) {
			*errorOut = u"Не удалось открыть выбранный файл."_q;
		}
		return false;
	}
	const auto raw = src.readAll();
	auto doc = QJsonDocument::fromJson(raw);
	if (!doc.isObject()) {
		if (errorOut) {
			*errorOut = u"Файл не является корректным JSON-конфигом AvnGram."_q;
		}
		return false;
	}
	auto root = doc.object();
	const auto ai = root.value(u"ai"_q).toObject();
	if (ai.contains(u"apiKey"_q)) {
		const auto importedKey = ai.value(u"apiKey"_q).toString().trimmed();
		if (!importedKey.isEmpty()) {
			_aiApiKey = importedKey;
			saveApiKey();
		}
		auto cleanAi = ai;
		cleanAi.remove(u"apiKey"_q);
		root.insert(u"ai"_q, cleanAi);
	}
	auto dst = QFile(configFilePath());
	if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		if (errorOut) {
			*errorOut = u"Не удалось сохранить импортированную конфигурацию."_q;
		}
		return false;
	}
	dst.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
	dst.close();
	load();
	notifyAll();
	return true;
}

void Settings::resetToDefaults() {
	_showChannelsFolder = false;
	_showInlineUsername = true;
	_hideStories = true;
	_localSearchFirst = true;
	_videoAutoPlay = false;

	_bgMode = u"static"_q;
	_bgStaticId = u"01_smoked_glass_waves"_q;
	_bgAnimatedId = u"amber_matrix"_q;
	_bgAnimScale = kDefaultBgAnimScale;

	_glassEnabled = true;
	_glassBlurStrength = 18;
	_glassPanelOpacity = 62;
	_glassBubbleOpacity = 68;
	_glassBorderEnabled = true;

	_ramLimiterEnabled = true;
	_ramLimitMb = 512;
	_ramLimiterHard = false;
	_trimMemoryOnMinimize = true;

	_trueClearEnabled = false;
	_trueClearOpacity = 88;
	_bgLiveId = 1;

	_typingAnimEnabled = true;
	_typingEraseEnabled = true;
	_typingStyle = 3;
	_typingColorMode = 0;
	_typingSmoothCaret = true;
	_typingSpeed = 100;
	_typingIntensity = 100;
	_typingEffectSize = 100;

	_sideRailItems = u"saved,archive,ghost,avntg,settings"_q;
	_sideRailNavPos = 0;
	_sideRailShowMenu = true;
	_sideRailShowEdit = true;
	_sideRailCompact = false;

	_liteHideWallet = false;
	_liteHideStars = false;
	_liteHideGifts = false;
	_liteHidePremium = false;
	_liteHideBusiness = false;
	_liteHideCalls = false;
	_liteHideContacts = false;
	_liteHideCreate = false;
	_liteHideEmojiBtn = false;
	_liteHideAttachBtn = false;

	_pdfViewerEnabled = true;

	_ghostMode = false;
	_ghostHideOnline = true;
	_ghostHideRead = true;
	_ghostHideTyping = true;
	_ghostWarnBeforeReveal = true;

	_streamerMode = false;
	_streamerShowMessages = true;
	_streamerShowNicknames = true;

	_coldArchiveHidden = false;
	_coldArchivePinHash.clear();
	_frozenPeers.clear();
	_activeOpenedFrozenPeer = 0;

	_aiEnabled = true;
	_aiProvider = u"gemini"_q;
	_aiEndpoint.clear();
	_aiModel = u"gemini-2.0-flash"_q;
	_aiDebounceMs = kDefaultDebounceMs;
	_aiAutoDotOnSend = true;
	_autoDotExcludedPeers.clear();
	_aiActiveThemeId = u"punctuation"_q;
	_aiThemes = DefaultAiThemes();

	_vpsMode = 0;
	_vpsTimeoutSec = 5;
	_vpsAutoDetectRf = true;
	_vpsAutoModal = true;

	save();
	notifyAll();
}

void Settings::notifyAll() {
	_filtersChanged.fire({});
	_streamerChanged.fire({});
	_coldArchiveChanged.fire({});
	_ghostChanged.fire({});
	_aiChanged.fire({});
	_backgroundChanged.fire({});
	_glassChanged.fire({});
	_optimizationChanged.fire({});
	_typingAnimChanged.fire({});
	_sideRailChanged.fire({});
	_liteGramChanged.fire({});
	_vpsChanged.fire({});
	_changes.fire({});
}

rpl::producer<> Settings::changes() const {
	return _changes.events();
}

rpl::producer<> Settings::filtersChanged() const {
	return _filtersChanged.events();
}

rpl::producer<> Settings::streamerChanged() const {
	return _streamerChanged.events();
}

rpl::producer<> Settings::coldArchiveChanged() const {
	return _coldArchiveChanged.events();
}

rpl::producer<> Settings::ghostChanged() const {
	return _ghostChanged.events();
}

rpl::producer<> Settings::aiChanged() const {
	return _aiChanged.events();
}

rpl::producer<> Settings::backgroundChanged() const {
	return _backgroundChanged.events();
}

rpl::producer<> Settings::glassChanged() const {
	return _glassChanged.events();
}

rpl::producer<> Settings::optimizationChanged() const {
	return _optimizationChanged.events();
}

rpl::producer<> Settings::typingAnimChanged() const {
	return _typingAnimChanged.events();
}

rpl::producer<> Settings::sideRailChanged() const {
	return _sideRailChanged.events();
}

rpl::producer<> Settings::liteGramChanged() const {
	return _liteGramChanged.events();
}

rpl::producer<> Settings::vpsChanged() const {
	return _vpsChanged.events();
}

int Settings::vpsMode() const { return _vpsMode; }
void Settings::setVpsMode(int mode) {
	const auto clamped = ClampVpsMode(mode);
	if (_vpsMode == clamped) return;
	_vpsMode = clamped;
	save();
	_vpsChanged.fire({});
	_changes.fire({});
}

int Settings::vpsTimeoutSec() const { return _vpsTimeoutSec; }
void Settings::setVpsTimeoutSec(int seconds) {
	const auto clamped = ClampVpsTimeoutSec(seconds);
	if (_vpsTimeoutSec == clamped) return;
	_vpsTimeoutSec = clamped;
	save();
	_vpsChanged.fire({});
	_changes.fire({});
}

bool Settings::vpsAutoDetectRf() const { return _vpsAutoDetectRf; }
void Settings::setVpsAutoDetectRf(bool value) {
	if (_vpsAutoDetectRf == value) return;
	_vpsAutoDetectRf = value;
	save();
	_vpsChanged.fire({});
	_changes.fire({});
}

bool Settings::vpsAutoModal() const { return _vpsAutoModal; }
void Settings::setVpsAutoModal(bool value) {
	if (_vpsAutoModal == value) return;
	_vpsAutoModal = value;
	save();
	_vpsChanged.fire({});
	_changes.fire({});
}

QString Settings::vpsCorePath() const { return _vpsCorePath; }
void Settings::setVpsCorePath(const QString &path) {
	const auto clean = path.trimmed();
	if (_vpsCorePath == clean) return;
	_vpsCorePath = clean;
	save();
	_vpsChanged.fire({});
	_changes.fire({});
}

VpsProfile Settings::vpsProfile() const {
	return _vpsProfile;
}

void Settings::setVpsProfile(const VpsProfile &profile) {
	_vpsProfile = profile;
	saveVpsProfile();
	_vpsChanged.fire({});
	_changes.fire({});
}

void Settings::clearVpsProfile() {
	_vpsProfile = {};
	saveVpsProfile();
	_vpsChanged.fire({});
	_changes.fire({});
}

} // namespace AvnTg

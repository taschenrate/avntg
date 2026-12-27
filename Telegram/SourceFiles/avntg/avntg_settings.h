/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "avntg/avntg_logic.h"
#include "base/flat_set.h"
#include "rpl/event_stream.h"
#include "rpl/producer.h"

#include <QtCore/QString>

#include <vector>

namespace AvnTg {

class Settings final {
public:
	[[nodiscard]] static Settings &instance();

	void load();
	void save() const;
	void resetToDefaults();

	[[nodiscard]] bool showChannelsFolder() const;
	void setShowChannelsFolder(bool value);

	[[nodiscard]] bool showInlineUsername() const;
	void setShowInlineUsername(bool value);

	[[nodiscard]] bool hideStories() const;
	void setHideStories(bool value);

	[[nodiscard]] bool localSearchFirst() const;
	void setLocalSearchFirst(bool value);

	[[nodiscard]] bool videoAutoPlay() const;
	void setVideoAutoPlay(bool value);

	[[nodiscard]] QString bgMode() const;
	void setBgMode(const QString &mode);

	[[nodiscard]] QString bgStaticId() const;
	void setBgStaticId(const QString &id);

	[[nodiscard]] QString bgAnimatedId() const;
	void setBgAnimatedId(const QString &id);

	[[nodiscard]] int bgAnimScale() const;
	void setBgAnimScale(int percent);

	[[nodiscard]] bool glassEnabled() const;
	void setGlassEnabled(bool value);

	[[nodiscard]] int glassBlurStrength() const;
	void setGlassBlurStrength(int value);

	[[nodiscard]] int glassPanelOpacity() const;
	void setGlassPanelOpacity(int value);

	[[nodiscard]] int glassBubbleOpacity() const;
	void setGlassBubbleOpacity(int value);

	[[nodiscard]] bool glassBorderEnabled() const;
	void setGlassBorderEnabled(bool value);

	[[nodiscard]] bool ramLimiterEnabled() const;
	void setRamLimiterEnabled(bool value);

	[[nodiscard]] int ramLimitMb() const;
	void setRamLimitMb(int value);

	[[nodiscard]] bool ramLimiterHard() const;
	void setRamLimiterHard(bool value);

	[[nodiscard]] bool trimMemoryOnMinimize() const;
	void setTrimMemoryOnMinimize(bool value);

	[[nodiscard]] bool trueClearEnabled() const;
	void setTrueClearEnabled(bool value);

	[[nodiscard]] int trueClearOpacity() const;
	void setTrueClearOpacity(int value);

	[[nodiscard]] int bgLiveId() const;
	void setBgLiveId(int id);

	[[nodiscard]] bool typingAnimEnabled() const;
	void setTypingAnimEnabled(bool value);

	[[nodiscard]] bool typingEraseEnabled() const;
	void setTypingEraseEnabled(bool value);

	[[nodiscard]] int typingStyle() const;
	void setTypingStyle(int value);

	[[nodiscard]] int typingColorMode() const;
	void setTypingColorMode(int value);

	[[nodiscard]] bool typingSmoothCaret() const;
	void setTypingSmoothCaret(bool value);

	[[nodiscard]] int typingSpeed() const;
	void setTypingSpeed(int value);

	[[nodiscard]] int typingIntensity() const;
	void setTypingIntensity(int value);

	[[nodiscard]] int typingEffectSize() const;
	void setTypingEffectSize(int value);

	[[nodiscard]] QString sideRailItems() const;
	void setSideRailItems(const QString &items);

	[[nodiscard]] int sideRailNavPos() const;
	void setSideRailNavPos(int pos);

	[[nodiscard]] bool sideRailShowMenu() const;
	void setSideRailShowMenu(bool value);

	[[nodiscard]] bool sideRailShowEdit() const;
	void setSideRailShowEdit(bool value);

	[[nodiscard]] bool sideRailCompact() const;
	void setSideRailCompact(bool value);

	[[nodiscard]] bool liteHideWallet() const;
	void setLiteHideWallet(bool value);

	[[nodiscard]] bool liteHideStars() const;
	void setLiteHideStars(bool value);

	[[nodiscard]] bool liteHideGifts() const;
	void setLiteHideGifts(bool value);

	[[nodiscard]] bool liteHidePremium() const;
	void setLiteHidePremium(bool value);

	[[nodiscard]] bool liteHideBusiness() const;
	void setLiteHideBusiness(bool value);

	[[nodiscard]] bool liteHideCalls() const;
	void setLiteHideCalls(bool value);

	[[nodiscard]] bool liteHideContacts() const;
	void setLiteHideContacts(bool value);

	[[nodiscard]] bool liteHideCreate() const;
	void setLiteHideCreate(bool value);

	[[nodiscard]] bool liteHideEmojiBtn() const;
	void setLiteHideEmojiBtn(bool value);

	[[nodiscard]] bool liteHideAttachBtn() const;
	void setLiteHideAttachBtn(bool value);

	[[nodiscard]] bool pdfViewerEnabled() const;
	void setPdfViewerEnabled(bool value);

	[[nodiscard]] int vpsMode() const;
	void setVpsMode(int mode);

	[[nodiscard]] int vpsTimeoutSec() const;
	void setVpsTimeoutSec(int seconds);

	[[nodiscard]] bool vpsAutoDetectRf() const;
	void setVpsAutoDetectRf(bool value);

	[[nodiscard]] bool vpsAutoModal() const;
	void setVpsAutoModal(bool value);

	[[nodiscard]] QString vpsCorePath() const;
	void setVpsCorePath(const QString &path);

	[[nodiscard]] VpsProfile vpsProfile() const;
	void setVpsProfile(const VpsProfile &profile);
	void clearVpsProfile();

	[[nodiscard]] bool ghostMode() const;
	void setGhostMode(bool value);

	[[nodiscard]] bool ghostHideOnline() const;
	void setGhostHideOnline(bool value);

	[[nodiscard]] bool ghostHideRead() const;
	void setGhostHideRead(bool value);

	[[nodiscard]] bool ghostHideTyping() const;
	void setGhostHideTyping(bool value);

	[[nodiscard]] bool ghostWarnBeforeReveal() const;
	void setGhostWarnBeforeReveal(bool value);

	[[nodiscard]] bool streamerMode() const;
	void setStreamerMode(bool value);

	[[nodiscard]] bool streamerShowMessages() const;
	void setStreamerShowMessages(bool value);

	[[nodiscard]] bool streamerShowNicknames() const;
	void setStreamerShowNicknames(bool value);

	[[nodiscard]] StreamerPolicy streamerPolicy() const;

	[[nodiscard]] bool coldArchiveHidden() const;
	void setColdArchiveHidden(bool value);

	[[nodiscard]] QString coldArchivePinHash() const;
	void setColdArchivePin(const QString &pin);
	void clearColdArchivePin();

	[[nodiscard]] const base::flat_set<uint64> &frozenPeers() const;
	[[nodiscard]] bool isPeerFrozen(uint64 peerId) const;
	[[nodiscard]] bool isPeerEffectivelyFrozen(uint64 peerId) const;
	void freezePeer(uint64 peerId);
	void unfreezePeer(uint64 peerId);

	[[nodiscard]] uint64 activeOpenedFrozenPeer() const;
	void setActiveOpenedFrozenPeer(uint64 peerId);

	[[nodiscard]] bool aiEnabled() const;
	void setAiEnabled(bool value);

	[[nodiscard]] QString aiProvider() const;
	void setAiProvider(const QString &provider);

	[[nodiscard]] QString aiEndpoint() const;
	void setAiEndpoint(const QString &endpoint);

	[[nodiscard]] QString aiModel() const;
	void setAiModel(const QString &model);

	[[nodiscard]] QString aiApiKey() const;
	void setAiApiKey(const QString &apiKey);

	[[nodiscard]] int aiDebounceMs() const;
	void setAiDebounceMs(int ms);

	[[nodiscard]] bool aiAutoDotOnSend() const;
	void setAiAutoDotOnSend(bool value);

	[[nodiscard]] const base::flat_set<uint64> &autoDotExcludedPeers() const;
	[[nodiscard]] bool isAutoDotExcluded(uint64 peerId) const;
	void setAutoDotExcluded(uint64 peerId, bool excluded);
	bool toggleAutoDotExcluded(uint64 peerId);
	void clearAutoDotExclusions();

	[[nodiscard]] QString aiActiveThemeId() const;
	void setAiActiveThemeId(const QString &themeId);

	[[nodiscard]] const std::vector<AiTheme> &aiThemes() const;
	void setAiThemePrompt(const QString &themeId, const QString &prompt);

	[[nodiscard]] bool exportConfigToFile(
		const QString &path,
		bool includeSecrets,
		QString *errorOut) const;
	[[nodiscard]] bool importConfigFromFile(
		const QString &path,
		QString *errorOut);

	[[nodiscard]] rpl::producer<> changes() const;
	[[nodiscard]] rpl::producer<> filtersChanged() const;
	[[nodiscard]] rpl::producer<> streamerChanged() const;
	[[nodiscard]] rpl::producer<> coldArchiveChanged() const;
	[[nodiscard]] rpl::producer<> ghostChanged() const;
	[[nodiscard]] rpl::producer<> aiChanged() const;
	[[nodiscard]] rpl::producer<> backgroundChanged() const;
	[[nodiscard]] rpl::producer<> glassChanged() const;
	[[nodiscard]] rpl::producer<> optimizationChanged() const;
	[[nodiscard]] rpl::producer<> typingAnimChanged() const;
	[[nodiscard]] rpl::producer<> sideRailChanged() const;
	[[nodiscard]] rpl::producer<> liteGramChanged() const;
	[[nodiscard]] rpl::producer<> vpsChanged() const;

private:
	Settings();
	[[nodiscard]] QString configFilePath() const;
	[[nodiscard]] QString secretFilePath() const;
	[[nodiscard]] QString vpsSecretFilePath() const;
	void loadApiKey();
	void saveApiKey() const;
	void loadVpsProfile();
	void saveVpsProfile() const;
	void notifyAll();

	bool _loaded = false;
	QString _loadedFromDir;
	bool _showChannelsFolder = false;
	bool _showInlineUsername = true;
	bool _hideStories = true;
	bool _localSearchFirst = true;
	bool _videoAutoPlay = false;

	QString _bgMode = u"static"_q;
	QString _bgStaticId = u"01_smoked_glass_waves"_q;
	QString _bgAnimatedId = u"amber_matrix"_q;
	int _bgAnimScale = 100;

	bool _glassEnabled = true;
	int _glassBlurStrength = 18;
	int _glassPanelOpacity = 62;
	int _glassBubbleOpacity = 68;
	bool _glassBorderEnabled = true;

	bool _ramLimiterEnabled = true;
	int _ramLimitMb = 512;
	bool _ramLimiterHard = false;
	bool _trimMemoryOnMinimize = true;

	bool _trueClearEnabled = false;
	int _trueClearOpacity = 88;
	int _bgLiveId = 1;

	bool _typingAnimEnabled = true;
	bool _typingEraseEnabled = true;
	int _typingStyle = 3;
	int _typingColorMode = 0;
	bool _typingSmoothCaret = true;
	int _typingSpeed = 100;
	int _typingIntensity = 100;
	int _typingEffectSize = 100;

	QString _sideRailItems = u"saved,archive,ghost,avntg,settings"_q;
	int _sideRailNavPos = 0;
	bool _sideRailShowMenu = true;
	bool _sideRailShowEdit = true;
	bool _sideRailCompact = false;

	bool _liteHideWallet = false;
	bool _liteHideStars = false;
	bool _liteHideGifts = false;
	bool _liteHidePremium = false;
	bool _liteHideBusiness = false;
	bool _liteHideCalls = false;
	bool _liteHideContacts = false;
	bool _liteHideCreate = false;
	bool _liteHideEmojiBtn = false;
	bool _liteHideAttachBtn = false;

	bool _pdfViewerEnabled = true;

	int _vpsMode = 0;
	int _vpsTimeoutSec = 5;
	bool _vpsAutoDetectRf = true;
	bool _vpsAutoModal = true;
	QString _vpsCorePath;
	VpsProfile _vpsProfile;

	bool _ghostMode = false;
	bool _ghostHideOnline = true;
	bool _ghostHideRead = true;
	bool _ghostHideTyping = true;
	bool _ghostWarnBeforeReveal = true;

	bool _streamerMode = false;
	bool _streamerShowMessages = true;
	bool _streamerShowNicknames = true;

	bool _coldArchiveHidden = false;
	QString _coldArchivePinHash;
	base::flat_set<uint64> _frozenPeers;
	uint64 _activeOpenedFrozenPeer = 0;

	bool _aiEnabled = true;
	QString _aiProvider = u"gemini"_q;
	QString _aiEndpoint;
	QString _aiModel = u"gemini-2.0-flash"_q;
	QString _aiApiKey;
	int _aiDebounceMs = 500;
	bool _aiAutoDotOnSend = true;
	base::flat_set<uint64> _autoDotExcludedPeers;
	QString _aiActiveThemeId = u"punctuation"_q;
	std::vector<AiTheme> _aiThemes;

	rpl::event_stream<> _changes;
	rpl::event_stream<> _filtersChanged;
	rpl::event_stream<> _streamerChanged;
	rpl::event_stream<> _coldArchiveChanged;
	rpl::event_stream<> _ghostChanged;
	rpl::event_stream<> _aiChanged;
	rpl::event_stream<> _backgroundChanged;
	rpl::event_stream<> _glassChanged;
	rpl::event_stream<> _optimizationChanged;
	rpl::event_stream<> _typingAnimChanged;
	rpl::event_stream<> _sideRailChanged;
	rpl::event_stream<> _liteGramChanged;
	rpl::event_stream<> _vpsChanged;

};

} // namespace AvnTg

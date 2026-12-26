/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace AvnTg {

inline constexpr int32_t kPeopleFilterId = 1001;
inline constexpr int32_t kChatsFilterId = 1002;
inline constexpr int32_t kChannelsFilterId = 1003;

enum class PeerKind {
	PrivateUser,
	Bot,
	BasicGroup,
	Supergroup,
	Channel,
};

enum class GhostAction {
	SendMessage,
	MarkRead,
	AddReaction,
	TypingStatus,
};

struct GhostWarningText {
	std::string title;
	std::string body;
	std::string confirmLabel;

};

struct StreamerPolicy {
	bool active = false;
	bool showMessages = true;
	bool showNicknames = true;

};

struct AiTheme {
	std::string id;
	std::string name;
	std::string systemPrompt;
	bool stripTrailingPeriod = false;

};

struct ConfigExportDecision {
	bool allowed = true;
	bool includeSecrets = false;
	std::string blockReason;

};

enum class RamPressureZone {
	Normal,
	Soft,
	Hard,
};

enum class VpsMode {
	Auto = 0,
	Manual = 1,
	Off = 2,
};

enum class VpsGuardAction {
	None,
	StartTunnel,
	ShowSetupModal,
	StopTunnel,
};

struct VpsProfile {
	std::string host;
	uint16_t port = 443;
	std::string uuid;
	std::string sni;
	std::string publicKey;
	std::string shortId;
	std::string fingerprint = "chrome";
	std::string flow = "xtls-rprx-vision";
	std::string remark;

	[[nodiscard]] bool isValid() const;

};

[[nodiscard]] bool IsLocalAutoFilterId(int32_t id);
[[nodiscard]] bool IsIconOnlyAutoFilterId(int32_t id);

[[nodiscard]] bool MatchesAutoFilter(
	int32_t filterId,
	PeerKind kind,
	bool isArchived,
	bool isFrozen);

[[nodiscard]] bool ShouldRunSmartFilter(
	std::string_view draft,
	std::string_view lastDraft,
	std::string_view themeId,
	std::string_view lastThemeId);

[[nodiscard]] std::string StripTrailingSinglePeriod(std::string_view text);
[[nodiscard]] std::string ApplyAutoDotOnSend(std::string_view text);

[[nodiscard]] GhostWarningText DescribeGhostReveal(GhostAction action);

[[nodiscard]] bool CanShowInlineUsername(const StreamerPolicy &policy);
[[nodiscard]] bool CanShowPhoneOrProfileSecrets(const StreamerPolicy &policy);
[[nodiscard]] bool CanShowOtherChatPreview(
	const StreamerPolicy &policy,
	bool isActiveChat);
[[nodiscard]] bool CanShowOtherChatName(
	const StreamerPolicy &policy,
	bool isActiveChat);
[[nodiscard]] bool CanShowArchiveOrColdArchive(const StreamerPolicy &policy);
[[nodiscard]] bool CanAutoPlayMedia(const StreamerPolicy &policy);
[[nodiscard]] bool CanExportSecrets(const StreamerPolicy &policy);
[[nodiscard]] bool CanShowActiveChatMessages(const StreamerPolicy &policy);

[[nodiscard]] std::vector<AiTheme> DefaultAiThemes();

[[nodiscard]] std::string HashColdArchivePin(std::string_view pin);
[[nodiscard]] bool VerifyColdArchivePin(
	std::string_view pin,
	std::string_view storedHash);

[[nodiscard]] ConfigExportDecision EvaluateConfigExport(
	bool requestIncludeSecrets,
	const StreamerPolicy &streamer);

[[nodiscard]] int ClampGlassBlur(int value);
[[nodiscard]] int ClampGlassPanelOpacity(int value);
[[nodiscard]] int ClampGlassBubbleOpacity(int value);
[[nodiscard]] int ClampRamLimitMb(int value);
[[nodiscard]] RamPressureZone EvaluateRamPressure(
	uint64_t workingSetMb,
	int limitMb);

[[nodiscard]] int ClampTrueClearOpacity(int value);
[[nodiscard]] int ClampLiveWallpaperId(int value);
[[nodiscard]] int ClampTypingStyle(int value);
[[nodiscard]] int ClampTypingColorMode(int value);
[[nodiscard]] int ClampTypingSpeed(int value);
[[nodiscard]] int ClampTypingIntensity(int value);
[[nodiscard]] int ClampTypingEffectSize(int value);
[[nodiscard]] int ClampSideRailNavPos(int value);

[[nodiscard]] int ClampVpsMode(int value);
[[nodiscard]] int ClampVpsTimeoutSec(int value);
[[nodiscard]] std::optional<VpsProfile> ParseVlessUri(std::string_view uri);
[[nodiscard]] std::string BuildVlessUri(const VpsProfile &profile);
[[nodiscard]] std::string MaskVpsSensitive(std::string_view value);
[[nodiscard]] std::string BuildSingBoxClientConfigJson(
	const VpsProfile &profile,
	uint16_t socksPort);
[[nodiscard]] std::string BuildXrayClientConfigJson(
	const VpsProfile &profile,
	uint16_t socksPort);
[[nodiscard]] std::string ParseCountryCodeFromGeoJson(std::string_view json);
[[nodiscard]] VpsGuardAction EvaluateVpsGuard(
	VpsMode mode,
	bool hasValidProfile,
	bool tunnelRunning,
	bool isRussia,
	bool timedOutConnecting,
	bool autoModalEnabled,
	bool dismissedThisSession);

} // namespace AvnTg

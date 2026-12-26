/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_logic.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int gPassed = 0;
int gFailed = 0;

void Expect(bool cond, const char *name) {
	if (cond) {
		++gPassed;
	} else {
		++gFailed;
		std::cerr << "[FAIL] " << name << '\n';
	}
}

} // namespace

int main() {
	using namespace AvnTg;

	// 1. Auto-folders & icon-only rules
	Expect(IsLocalAutoFilterId(kPeopleFilterId), "people id is local");
	Expect(IsLocalAutoFilterId(kChatsFilterId), "chats id is local");
	Expect(IsLocalAutoFilterId(kChannelsFilterId), "channels id is local");
	Expect(!IsLocalAutoFilterId(0), "all chats id is not local");
	Expect(!IsLocalAutoFilterId(2), "server filter id is not local");

	Expect(IsIconOnlyAutoFilterId(kPeopleFilterId), "people folder is icon-only");
	Expect(IsIconOnlyAutoFilterId(kChatsFilterId), "chats folder is icon-only");
	Expect(!IsIconOnlyAutoFilterId(kChannelsFilterId), "channels folder shows text");

	// People strictly without bots
	Expect(MatchesAutoFilter(kPeopleFilterId, PeerKind::PrivateUser, false, false), "people includes private user");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::Bot, false, false), "people excludes bots");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::BasicGroup, false, false), "people excludes basic groups");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::Supergroup, false, false), "people excludes supergroups");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::Channel, false, false), "people excludes channels");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::PrivateUser, true, false), "people excludes archived");
	Expect(!MatchesAutoFilter(kPeopleFilterId, PeerKind::PrivateUser, false, true), "people excludes frozen");

	// Chats strictly groups + supergroups, no channels
	Expect(MatchesAutoFilter(kChatsFilterId, PeerKind::BasicGroup, false, false), "chats includes basic group");
	Expect(MatchesAutoFilter(kChatsFilterId, PeerKind::Supergroup, false, false), "chats includes supergroup");
	Expect(!MatchesAutoFilter(kChatsFilterId, PeerKind::Channel, false, false), "chats excludes channels");
	Expect(!MatchesAutoFilter(kChatsFilterId, PeerKind::PrivateUser, false, false), "chats excludes private");
	Expect(!MatchesAutoFilter(kChatsFilterId, PeerKind::Supergroup, true, false), "chats excludes archived");
	Expect(!MatchesAutoFilter(kChatsFilterId, PeerKind::Supergroup, false, true), "chats excludes frozen");

	// Channels strictly channels
	Expect(MatchesAutoFilter(kChannelsFilterId, PeerKind::Channel, false, false), "channels includes channel");
	Expect(!MatchesAutoFilter(kChannelsFilterId, PeerKind::Supergroup, false, false), "channels excludes supergroup");

	// 2. Smart filter (min 2 real words, skip urls/numbers/emojis, skip unchanged)
	Expect(!ShouldRunSmartFilter("", "", "punctuation", "dev"), "smart filter skips empty");
	Expect(!ShouldRunSmartFilter("привет", "", "punctuation", ""), "smart filter skips < 2 words");
	Expect(!ShouldRunSmartFilter("12345 67890", "", "punctuation", ""), "smart filter skips pure digits");
	Expect(!ShouldRunSmartFilter("https://t.me/test @user", "", "punctuation", ""), "smart filter skips links and handles");
	Expect(!ShouldRunSmartFilter("\xF0\x9F\x98\x80 \xF0\x9F\x94\xA5", "", "punctuation", ""), "smart filter skips pure emojis");
	Expect(ShouldRunSmartFilter("привет мир", "", "punctuation", ""), "smart filter accepts 2 Russian words");
	Expect(!ShouldRunSmartFilter("привет мир", "привет мир", "punctuation", "punctuation"), "smart filter skips unchanged draft+theme");
	Expect(ShouldRunSmartFilter("привет мир", "привет мир", "dev", "punctuation"), "smart filter reruns on theme change");

	// 3. Punctuation trailing period stripping & auto-dot on send
	Expect(StripTrailingSinglePeriod("Привет мир.") == "Привет мир", "strip single trailing period");
	Expect(StripTrailingSinglePeriod("Привет мир... ") == "Привет мир...", "preserve ellipsis");
	Expect(StripTrailingSinglePeriod("Привет мир?") == "Привет мир?", "preserve question mark");
	Expect(StripTrailingSinglePeriod("Привет мир!") == "Привет мир!", "preserve exclamation mark");

	Expect(ApplyAutoDotOnSend("Привет мир") == "Привет мир.", "auto-dot appends period");
	Expect(ApplyAutoDotOnSend("Привет мир.") == "Привет мир.", "auto-dot preserves period");
	Expect(ApplyAutoDotOnSend("Привет мир!") == "Привет мир!", "auto-dot preserves bang");
	Expect(ApplyAutoDotOnSend("Привет мир?") == "Привет мир?", "auto-dot preserves question");
	Expect(ApplyAutoDotOnSend("Привет мир\xE2\x80\xA6") == "Привет мир\xE2\x80\xA6", "auto-dot preserves unicode ellipsis");
	Expect(ApplyAutoDotOnSend("Вариант:") == "Вариант:", "auto-dot preserves colon");
	Expect(ApplyAutoDotOnSend("Хорошо)") == "Хорошо)", "auto-dot preserves closing paren");
	Expect(ApplyAutoDotOnSend("Грустно(") == "Грустно(", "auto-dot preserves opening paren");
	Expect(ApplyAutoDotOnSend("   ") == "", "auto-dot returns empty on whitespace");
	Expect(ApplyAutoDotOnSend("Привет мир\n  ") == "Привет мир.", "auto-dot trims trailing newline and appends period");

	// 4. Ghost Mode explicit reveal warnings
	const auto sendWarn = DescribeGhostReveal(GhostAction::SendMessage);
	Expect(sendWarn.body.find("в сети") != std::string::npos, "send warning mentions what stays hidden");
	Expect(!sendWarn.confirmLabel.empty(), "send warning has confirm button");
	Expect(!DescribeGhostReveal(GhostAction::MarkRead).title.empty(), "mark read warning populated");
	Expect(!DescribeGhostReveal(GhostAction::AddReaction).title.empty(), "reaction warning populated");

	// 5. Streamer Mode visibility (shows messages + nicknames by default, hides confidential info)
	const StreamerPolicy streamerDefault{ true, true, true };
	Expect(CanShowActiveChatMessages(streamerDefault), "streamer allows messages when toggled on");
	Expect(CanShowOtherChatName(streamerDefault, true), "streamer allows nicknames when toggled on");
	Expect(!CanShowInlineUsername(streamerDefault), "streamer hides inline usernames");
	Expect(!CanShowPhoneOrProfileSecrets(streamerDefault), "streamer hides phone/secrets");
	Expect(!CanShowOtherChatPreview(streamerDefault, false), "streamer hides other chat previews");
	Expect(!CanShowArchiveOrColdArchive(streamerDefault), "streamer hides Archive and Cold Archive");
	Expect(!CanAutoPlayMedia(streamerDefault), "streamer blocks autoplay media");
	Expect(!CanExportSecrets(streamerDefault), "streamer blocks secret export");

	const StreamerPolicy streamerHideNicks{ true, true, false };
	Expect(!CanShowOtherChatName(streamerHideNicks, true), "streamer hides nicknames when toggled off");

	// 6. Export safety evaluation
	const auto blocked = EvaluateConfigExport(true, streamerDefault);
	Expect(!blocked.allowed, "secret export blocked in streamer mode");
	const auto cleanExport = EvaluateConfigExport(false, streamerDefault);
	Expect(cleanExport.allowed && !cleanExport.includeSecrets, "sanitized export allowed without secrets");

	// 7. PIN verification (empty = unlocked by default)
	Expect(VerifyColdArchivePin("", ""), "empty stored hash stays unlocked");
	const auto hash = HashColdArchivePin("2580");
	Expect(!hash.empty() && hash != "2580", "PIN hash is non-plaintext");
	Expect(VerifyColdArchivePin("2580", hash), "correct PIN verifies");
	Expect(!VerifyColdArchivePin("0000", hash), "wrong PIN fails");

	// 8. 4 AI themes present with Punctuation stripping trailing period
	const auto themes = DefaultAiThemes();
	Expect(themes.size() == 4, "exactly 4 default AI themes");
	Expect(themes[0].id == "punctuation" && themes[0].stripTrailingPeriod, "first theme is punctuation without trailing dot");

	// 9. Glass UI clamping & RAM limiter pressure zones
	Expect(ClampGlassBlur(-5) == 0, "glass blur lower clamp");
	Expect(ClampGlassBlur(18) == 18, "glass blur preserves valid value");
	Expect(ClampGlassBlur(99) == 40, "glass blur upper clamp");
	Expect(ClampGlassPanelOpacity(10) == 30, "glass panel opacity lower clamp");
	Expect(ClampGlassPanelOpacity(62) == 62, "glass panel opacity preserves valid value");
	Expect(ClampGlassPanelOpacity(99) == 85, "glass panel opacity upper clamp");
	Expect(ClampGlassBubbleOpacity(20) == 35, "glass bubble opacity lower clamp");
	Expect(ClampGlassBubbleOpacity(68) == 68, "glass bubble opacity preserves valid value");
	Expect(ClampGlassBubbleOpacity(100) == 90, "glass bubble opacity upper clamp");
	Expect(ClampRamLimitMb(100) == 256, "ram limit lower clamp");
	Expect(ClampRamLimitMb(512) == 512, "ram limit preserves valid value");
	Expect(ClampRamLimitMb(4096) == 1536, "ram limit upper clamp");
	Expect(EvaluateRamPressure(300, 512) == RamPressureZone::Normal, "ram pressure normal below 80%");
	Expect(EvaluateRamPressure(409, 512) == RamPressureZone::Normal, "ram pressure normal at <=80% boundary");
	Expect(EvaluateRamPressure(410, 512) == RamPressureZone::Soft, "ram pressure soft above 80%");
	Expect(EvaluateRamPressure(486, 512) == RamPressureZone::Soft, "ram pressure soft below 95%");
	Expect(EvaluateRamPressure(487, 512) == RamPressureZone::Hard, "ram pressure hard above 95%");
	Expect(EvaluateRamPressure(100, 100) == RamPressureZone::Normal, "ram pressure uses clamped min 256 MB limit");

	// 10. True Clear, live wallpapers, typing anim, side rail clamping
	Expect(ClampTrueClearOpacity(10) == 35, "true clear lower clamp");
	Expect(ClampTrueClearOpacity(88) == 88, "true clear preserves valid value");
	Expect(ClampTrueClearOpacity(120) == 100, "true clear upper clamp");
	Expect(ClampLiveWallpaperId(0) == 1, "live wallpaper lower clamp");
	Expect(ClampLiveWallpaperId(21) == 21, "live wallpaper preserves max");
	Expect(ClampLiveWallpaperId(99) == 21, "live wallpaper upper clamp");
	Expect(ClampTypingStyle(-1) == 0 && ClampTypingStyle(9) == 5, "typing style clamp");
	Expect(ClampTypingColorMode(-1) == 0 && ClampTypingColorMode(9) == 4, "typing color clamp");
	Expect(ClampTypingSpeed(10) == 50 && ClampTypingSpeed(300) == 200, "typing speed clamp");
	Expect(ClampTypingIntensity(10) == 30 && ClampTypingIntensity(300) == 150, "typing intensity clamp");
	Expect(ClampTypingEffectSize(10) == 60 && ClampTypingEffectSize(300) == 160, "typing size clamp");
	Expect(ClampSideRailNavPos(-1) == 0 && ClampSideRailNavPos(5) == 2, "side rail nav pos clamp");

	// 11. VPS VLESS URI parsing, config generation, masking, Geo-IP, and ConnectionGuard
	Expect(ClampVpsMode(-1) == 0 && ClampVpsMode(9) == 2, "vps mode clamp");
	Expect(ClampVpsTimeoutSec(1) == 3 && ClampVpsTimeoutSec(5) == 5 && ClampVpsTimeoutSec(99) == 30, "vps timeout clamp");

	const auto parsed = ParseVlessUri(
		"vless://11111111-2222-3333-4444-555555555555@nl.example.test:443"
		"?encryption=none&security=reality&sni=www.microsoft.com"
		"&pbk=PubKeySample123&sid=a1b2c3d4&fp=chrome&flow=xtls-rprx-vision#NL%20Relay");
	Expect(parsed.has_value(), "parse valid vless reality uri");
	Expect(parsed && parsed->host == "nl.example.test" && parsed->port == 443, "vless host and port");
	Expect(parsed && parsed->sni == "www.microsoft.com" && parsed->publicKey == "PubKeySample123", "vless sni and pbk");
	Expect(parsed && parsed->shortId == "a1b2c3d4" && parsed->remark == "NL Relay", "vless sid and decoded remark");

	const auto parsedV6 = ParseVlessUri(
		"vless://uuid-v6@[2001:db8::1]:8443?sni=example.com&pbk=key123");
	Expect(parsedV6.has_value() && parsedV6->host == "2001:db8::1" && parsedV6->port == 8443, "parse ipv6 vless uri");
	Expect(!ParseVlessUri("socks5://1.2.3.4:1080").has_value(), "reject non-vless uri");
	Expect(!ParseVlessUri("vless://only-uuid@host:443").has_value(), "reject vless without sni/pbk");
	Expect(!ParseVlessUri("vless://u@host:99999?sni=a&pbk=b").has_value(), "reject out-of-range port");

	if (parsed) {
		const auto built = BuildVlessUri(*parsed);
		Expect(ParseVlessUri(built).has_value(), "vless uri round-trip");
		const auto sbCfg = BuildSingBoxClientConfigJson(*parsed, 18080);
		Expect(sbCfg.find("\"127.0.0.1\"") != std::string::npos, "sing-box binds loopback");
		Expect(sbCfg.find("0.0.0.0") == std::string::npos, "sing-box never binds 0.0.0.0");
		Expect(sbCfg.find("\"disabled\": true") != std::string::npos, "sing-box disables logs");
		const auto xrCfg = BuildXrayClientConfigJson(*parsed, 18081);
		Expect(xrCfg.find("\"127.0.0.1\"") != std::string::npos && xrCfg.find("\"loglevel\": \"none\"") != std::string::npos, "xray loopback and no logs");
	}

	Expect(MaskVpsSensitive("11111111-2222-3333-4444-555555555555") == "11***55", "mask uuid");
	Expect(MaskVpsSensitive("ab") == "****", "mask short secret");
	Expect(ParseCountryCodeFromGeoJson("{\"ip\":\"1.2.3.4\",\"country\":\"ru\"}") == "RU", "geo json country");
	Expect(ParseCountryCodeFromGeoJson("{\"country_code\":\"NL\"}") == "NL", "geo json country_code");
	Expect(ParseCountryCodeFromGeoJson("{\"error\":true}") == "", "geo json invalid");

	Expect(EvaluateVpsGuard(VpsMode::Off, true, true, true, true, true, false) == VpsGuardAction::StopTunnel, "off stops running tunnel");
	Expect(EvaluateVpsGuard(VpsMode::Off, true, false, true, true, true, false) == VpsGuardAction::None, "off stays direct");
	Expect(EvaluateVpsGuard(VpsMode::Manual, true, false, false, false, true, false) == VpsGuardAction::StartTunnel, "manual starts tunnel immediately");
	Expect(EvaluateVpsGuard(VpsMode::Auto, true, false, true, false, true, false) == VpsGuardAction::StartTunnel, "auto starts tunnel in RU");
	Expect(EvaluateVpsGuard(VpsMode::Auto, false, false, false, true, true, false) == VpsGuardAction::ShowSetupModal, "auto shows modal on timeout without profile");
	Expect(EvaluateVpsGuard(VpsMode::Auto, false, false, false, true, true, true) == VpsGuardAction::None, "auto respects session dismissal");
	Expect(EvaluateVpsGuard(VpsMode::Auto, true, false, false, false, true, false) == VpsGuardAction::None, "auto stays direct outside RU when healthy");

	std::cout << "AvnTg logic tests: " << gPassed << " passed, " << gFailed << " failed.\n";
	return gFailed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

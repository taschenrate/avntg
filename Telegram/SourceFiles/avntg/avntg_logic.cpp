/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_logic.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace AvnTg {
namespace {

[[nodiscard]] bool IsAsciiSpace(unsigned char ch) {
	return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' || ch == '\f';
}

[[nodiscard]] bool IsAsciiLetter(uint32_t cp) {
	return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
}

[[nodiscard]] bool IsAsciiDigit(uint32_t cp) {
	return cp >= '0' && cp <= '9';
}

[[nodiscard]] bool IsUnicodeLetter(uint32_t cp) {
	if (IsAsciiLetter(cp)) {
		return true;
	}
	// Cyrillic, Latin Extended, Greek, Armenian, Hebrew, Arabic, CJK basic blocks.
	return (cp >= 0x00C0 && cp <= 0x024F)
		|| (cp >= 0x0400 && cp <= 0x052F)
		|| (cp >= 0x0370 && cp <= 0x03FF)
		|| (cp >= 0x0530 && cp <= 0x06FF)
		|| (cp >= 0x4E00 && cp <= 0x9FFF);
}

[[nodiscard]] bool DecodeUtf8(
		std::string_view input,
		size_t &index,
		uint32_t &outCodepoint) {
	if (index >= input.size()) {
		return false;
	}
	const auto b0 = static_cast<unsigned char>(input[index]);
	if (b0 < 0x80) {
		outCodepoint = b0;
		++index;
		return true;
	}
	if ((b0 & 0xE0) == 0xC0 && index + 1 < input.size()) {
		const auto b1 = static_cast<unsigned char>(input[index + 1]);
		if ((b1 & 0xC0) == 0x80) {
			outCodepoint = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
			index += 2;
			return true;
		}
	}
	if ((b0 & 0xF0) == 0xE0 && index + 2 < input.size()) {
		const auto b1 = static_cast<unsigned char>(input[index + 1]);
		const auto b2 = static_cast<unsigned char>(input[index + 2]);
		if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
			outCodepoint = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
			index += 3;
			return true;
		}
	}
	if ((b0 & 0xF8) == 0xF0 && index + 3 < input.size()) {
		const auto b1 = static_cast<unsigned char>(input[index + 1]);
		const auto b2 = static_cast<unsigned char>(input[index + 2]);
		const auto b3 = static_cast<unsigned char>(input[index + 3]);
		if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
			outCodepoint = ((b0 & 0x07) << 18)
				| ((b1 & 0x3F) << 12)
				| ((b2 & 0x3F) << 6)
				| (b3 & 0x3F);
			index += 4;
			return true;
		}
	}
	outCodepoint = 0xFFFD;
	++index;
	return true;
}

[[nodiscard]] std::string_view TrimTrailingSpacesAndTabs(std::string_view text) {
	while (!text.empty()) {
		const auto last = static_cast<unsigned char>(text.back());
		if (last == ' ' || last == '\t' || last == '\r' || last == '\n') {
			text.remove_suffix(1);
		} else {
			break;
		}
	}
	return text;
}

[[nodiscard]] std::string LowerAscii(std::string_view token) {
	auto result = std::string(token);
	for (auto &ch : result) {
		if (ch >= 'A' && ch <= 'Z') {
			ch = static_cast<char>(ch - 'A' + 'a');
		}
	}
	return result;
}

[[nodiscard]] bool IsUrlOrHandleToken(std::string_view token) {
	if (token.empty()) {
		return false;
	}
	if (token.front() == '@') {
		return true;
	}
	const auto lower = LowerAscii(token);
	return lower.rfind("http://", 0) == 0
		|| lower.rfind("https://", 0) == 0
		|| lower.rfind("t.me/", 0) == 0
		|| lower.rfind("www.", 0) == 0
		|| lower.rfind("tg://", 0) == 0;
}

[[nodiscard]] bool TokenHasWordLetters(std::string_view token) {
	if (IsUrlOrHandleToken(token)) {
		return false;
	}
	size_t idx = 0;
	uint32_t cp = 0;
	while (DecodeUtf8(token, idx, cp)) {
		if (IsUnicodeLetter(cp)) {
			return true;
		}
		if (IsAsciiDigit(cp)) {
			continue;
		}
	}
	return false;
}

} // namespace

bool IsLocalAutoFilterId(int32_t id) {
	return id == kPeopleFilterId
		|| id == kChatsFilterId
		|| id == kChannelsFilterId;
}

bool IsIconOnlyAutoFilterId(int32_t id) {
	return id == kPeopleFilterId || id == kChatsFilterId;
}

bool MatchesAutoFilter(
		int32_t filterId,
		PeerKind kind,
		bool isArchived,
		bool isFrozen) {
	if (isArchived || isFrozen) {
		return false;
	}
	switch (filterId) {
	case kPeopleFilterId:
		return kind == PeerKind::PrivateUser;
	case kChatsFilterId:
		return kind == PeerKind::BasicGroup || kind == PeerKind::Supergroup;
	case kChannelsFilterId:
		return kind == PeerKind::Channel;
	default:
		return false;
	}
}

bool ShouldRunSmartFilter(
		std::string_view draft,
		std::string_view lastDraft,
		std::string_view themeId,
		std::string_view lastThemeId) {
	if (draft == lastDraft && themeId == lastThemeId) {
		return false;
	}
	auto wordCount = 0;
	size_t i = 0;
	const auto n = draft.size();
	while (i < n) {
		while (i < n && IsAsciiSpace(static_cast<unsigned char>(draft[i]))) {
			++i;
		}
		if (i >= n) {
			break;
		}
		const auto start = i;
		while (i < n && !IsAsciiSpace(static_cast<unsigned char>(draft[i]))) {
			++i;
		}
		const auto token = draft.substr(start, i - start);
		if (TokenHasWordLetters(token)) {
			++wordCount;
			if (wordCount >= 2) {
				return true;
			}
		}
	}
	return false;
}

std::string StripTrailingSinglePeriod(std::string_view text) {
	const auto trimmed = TrimTrailingSpacesAndTabs(text);
	if (trimmed.empty()) {
		return {};
	}
	if (trimmed.back() == '.') {
		// Preserve ellipses ("..." or "..").
		if (trimmed.size() >= 2 && trimmed[trimmed.size() - 2] == '.') {
			return std::string(trimmed);
		}
		return std::string(trimmed.substr(0, trimmed.size() - 1));
	}
	return std::string(trimmed);
}

std::string ApplyAutoDotOnSend(std::string_view text) {
	const auto trimmed = TrimTrailingSpacesAndTabs(text);
	if (trimmed.empty()) {
		return {};
	}
	const auto last = trimmed.back();
	if (last == '.'
		|| last == '!'
		|| last == '?'
		|| last == ':'
		|| last == ')'
		|| last == '(') {
		return std::string(trimmed);
	}
	// Check UTF-8 horizontal ellipsis U+2026: E2 80 A6.
	if (trimmed.size() >= 3
		&& static_cast<unsigned char>(trimmed[trimmed.size() - 3]) == 0xE2
		&& static_cast<unsigned char>(trimmed[trimmed.size() - 2]) == 0x80
		&& static_cast<unsigned char>(trimmed[trimmed.size() - 1]) == 0xA6) {
		return std::string(trimmed);
	}
	auto result = std::string(trimmed);
	result.push_back('.');
	return result;
}

GhostWarningText DescribeGhostReveal(GhostAction action) {
	switch (action) {
	case GhostAction::SendMessage:
		return {
			"Отправка сообщения раскроет активность",
			"Что станет видно получателю и участникам чата:\n"
			"- Само отправленное сообщение и время его отправки.\n"
			"- Уведомление об ответе/сообщении.\n\n"
			"Что останется скрытым:\n"
			"- Статус «в сети» (online).\n"
			"- Статус «печатает...».",
			"Всё равно отправить",
		};
	case GhostAction::MarkRead:
		return {
			"Прочтение раскроет активность",
			"Что станет видно собеседнику:\n"
			"- Отметка о прочтении (двойная галочка) до последнего сообщения.\n\n"
			"Что останется скрытым:\n"
			"- Статус «в сети» (online).\n"
			"- Автоматическое прочтение других чатов.",
			"Отметить прочитанным",
		};
	case GhostAction::AddReaction:
		return {
			"Реакция раскроет активность",
			"Что станет видно участникам чата:\n"
			"- Ваша реакция и ваш аккаунт в списке отреагировавших.\n\n"
			"Что останется скрытым:\n"
			"- Статус «в сети» и прочтение остальных сообщений.",
			"Поставить реакцию",
		};
	case GhostAction::TypingStatus:
		return {
			"Отправка статуса набора раскроет активность",
			"Что станет видно собеседнику:\n"
			"- Индикатор «печатает...» в текущем чате.\n\n"
			"Что останется скрытым:\n"
			"- Статус «в сети» и отметки о прочтении.",
			"Показать «печатает»",
		};
	}
	return {};
}

bool CanShowInlineUsername(const StreamerPolicy &policy) {
	return !policy.active;
}

bool CanShowPhoneOrProfileSecrets(const StreamerPolicy &policy) {
	return !policy.active;
}

bool CanShowOtherChatPreview(
		const StreamerPolicy &policy,
		bool isActiveChat) {
	if (!policy.active) {
		return true;
	}
	return isActiveChat && policy.showMessages;
}

bool CanShowOtherChatName(
		const StreamerPolicy &policy,
		bool isActiveChat) {
	if (!policy.active) {
		return true;
	}
	return isActiveChat ? policy.showNicknames : policy.showNicknames;
}

bool CanShowArchiveOrColdArchive(const StreamerPolicy &policy) {
	return !policy.active;
}

bool CanAutoPlayMedia(const StreamerPolicy &policy) {
	return !policy.active;
}

bool CanExportSecrets(const StreamerPolicy &policy) {
	return !policy.active;
}

bool CanShowActiveChatMessages(const StreamerPolicy &policy) {
	return !policy.active || policy.showMessages;
}

std::vector<AiTheme> DefaultAiThemes() {
	return {
		{
			"punctuation",
			"Пунктуация",
			"Исправь орфографию и пунктуацию в тексте на том же языке. "
			"Не меняй стиль, тон и смысл. Не ставь точку в самом конце предложения.",
			true,
		},
		{
			"dev",
			"Dev",
			"Перепиши сообщение кратко, технически точно и по делу для разработчиков, "
			"сохраняя термины, идентификаторы и язык оригинала.",
			false,
		},
		{
			"polite",
			"Вежливый",
			"Перепиши сообщение вежливо, ясно и уважительно на языке оригинала, "
			"сохраняя исходный смысл без лишней воды.",
			false,
		},
		{
			"tldr",
			"Коротко",
			"Сократи сообщение до самой сути (1-2 короткие фразы) на языке оригинала.",
			false,
		},
	};
}

std::string HashColdArchivePin(std::string_view pin) {
	if (pin.empty()) {
		return {};
	}
	// Four independent 64-bit FNV-1a lanes with distinct domain salts for 256-bit digest.
	constexpr std::array<uint64_t, 4> kOffsets = {
		0xcbf29ce484222325ULL,
		0x9e3779b97f4a7c15ULL,
		0x517cc1b727220a95ULL,
		0x94d049bb133111ebULL,
	};
	constexpr uint64_t kPrime = 0x100000001b3ULL;
	constexpr std::string_view kDomain = "avntg:cold-pin:v1:";
	constexpr char kHex[] = "0123456789abcdef";

	auto lanes = kOffsets;
	auto feed = [&](std::string_view data) {
		for (const auto ch : data) {
			const auto byte = static_cast<uint64_t>(static_cast<unsigned char>(ch));
			for (size_t i = 0; i < lanes.size(); ++i) {
				lanes[i] ^= (byte + static_cast<uint64_t>(i) * 31ULL);
				lanes[i] *= kPrime;
			}
		}
	};
	feed(kDomain);
	feed(pin);

	auto out = std::string();
	out.reserve(64);
	for (const auto lane : lanes) {
		for (auto shift = 60; shift >= 0; shift -= 4) {
			out.push_back(kHex[(lane >> shift) & 0xF]);
		}
	}
	return out;
}

bool VerifyColdArchivePin(std::string_view pin, std::string_view storedHash) {
	if (storedHash.empty()) {
		return true;
	}
	const auto computed = HashColdArchivePin(pin);
	if (computed.size() != storedHash.size()) {
		return false;
	}
	unsigned char diff = 0;
	for (size_t i = 0; i < computed.size(); ++i) {
		diff |= static_cast<unsigned char>(computed[i] ^ storedHash[i]);
	}
	return diff == 0;
}

ConfigExportDecision EvaluateConfigExport(
		bool requestIncludeSecrets,
		const StreamerPolicy &streamer) {
	if (requestIncludeSecrets && !CanExportSecrets(streamer)) {
		return {
			false,
			false,
			"Экспорт API-ключей и секретов заблокирован пока включён Режим стримера.",
		};
	}
	return { true, requestIncludeSecrets, {} };
}

int ClampGlassBlur(int value) {
	return std::clamp(value, 0, 40);
}

int ClampGlassPanelOpacity(int value) {
	return std::clamp(value, 30, 85);
}

int ClampGlassBubbleOpacity(int value) {
	return std::clamp(value, 35, 90);
}

int ClampRamLimitMb(int value) {
	return std::clamp(value, 256, 1536);
}

RamPressureZone EvaluateRamPressure(uint64_t workingSetMb, int limitMb) {
	const auto limit = static_cast<uint64_t>(ClampRamLimitMb(limitMb));
	if (workingSetMb * 100ULL > limit * 95ULL) {
		return RamPressureZone::Hard;
	}
	if (workingSetMb * 100ULL > limit * 80ULL) {
		return RamPressureZone::Soft;
	}
	return RamPressureZone::Normal;
}

int ClampTrueClearOpacity(int value) {
	return std::clamp(value, 35, 100);
}

int ClampLiveWallpaperId(int value) {
	return std::clamp(value, 1, 21);
}

int ClampTypingStyle(int value) {
	return std::clamp(value, 0, 5);
}

int ClampTypingColorMode(int value) {
	return std::clamp(value, 0, 4);
}

int ClampTypingSpeed(int value) {
	return std::clamp(value, 50, 200);
}

int ClampTypingIntensity(int value) {
	return std::clamp(value, 30, 150);
}

int ClampTypingEffectSize(int value) {
	return std::clamp(value, 60, 160);
}

int ClampSideRailNavPos(int value) {
	return std::clamp(value, 0, 2);
}

namespace {

[[nodiscard]] std::string TrimAscii(std::string_view s) {
	while (!s.empty() && IsAsciiSpace(static_cast<unsigned char>(s.front()))) {
		s.remove_prefix(1);
	}
	while (!s.empty() && IsAsciiSpace(static_cast<unsigned char>(s.back()))) {
		s.remove_suffix(1);
	}
	return std::string(s);
}

[[nodiscard]] int HexVal(char ch) {
	if (ch >= '0' && ch <= '9') return ch - '0';
	if (ch >= 'a' && ch <= 'f') return 10 + (ch - 'a');
	if (ch >= 'A' && ch <= 'F') return 10 + (ch - 'A');
	return -1;
}

[[nodiscard]] std::string PercentDecode(std::string_view s) {
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '%' && i + 2 < s.size()) {
			const auto h1 = HexVal(s[i + 1]);
			const auto h2 = HexVal(s[i + 2]);
			if (h1 >= 0 && h2 >= 0) {
				out.push_back(static_cast<char>((h1 << 4) | h2));
				i += 2;
				continue;
			}
		} else if (s[i] == '+') {
			out.push_back(' ');
			continue;
		}
		out.push_back(s[i]);
	}
	return out;
}

[[nodiscard]] std::string JsonEscape(std::string_view s) {
	std::string out;
	out.reserve(s.size() + 8);
	for (const unsigned char ch : s) {
		switch (ch) {
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\b': out += "\\b"; break;
		case '\f': out += "\\f"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (ch >= 0x20) {
				out.push_back(static_cast<char>(ch));
			}
			break;
		}
	}
	return out;
}

[[nodiscard]] std::string ExtractJsonStringValue(
		std::string_view json,
		std::string_view key) {
	const auto needle = std::string("\"") + std::string(key) + "\"";
	auto pos = json.find(needle);
	if (pos == std::string_view::npos) {
		return {};
	}
	pos = json.find(':', pos + needle.size());
	if (pos == std::string_view::npos) {
		return {};
	}
	++pos;
	while (pos < json.size() && IsAsciiSpace(static_cast<unsigned char>(json[pos]))) {
		++pos;
	}
	if (pos >= json.size() || json[pos] != '"') {
		return {};
	}
	++pos;
	const auto end = json.find('"', pos);
	if (end == std::string_view::npos) {
		return {};
	}
	return std::string(json.substr(pos, end - pos));
}

[[nodiscard]] std::string UpperAscii(std::string_view s) {
	std::string out(s);
	for (auto &ch : out) {
		if (ch >= 'a' && ch <= 'z') {
			ch = static_cast<char>(ch - 'a' + 'A');
		}
	}
	return out;
}

} // namespace

bool VpsProfile::isValid() const {
	return !host.empty()
		&& port > 0
		&& !uuid.empty()
		&& !sni.empty()
		&& !publicKey.empty();
}

int ClampVpsMode(int value) {
	return std::clamp(value, 0, 2);
}

int ClampVpsTimeoutSec(int value) {
	return std::clamp(value, 3, 30);
}

std::optional<VpsProfile> ParseVlessUri(std::string_view rawUri) {
	const auto trimmed = TrimAscii(rawUri);
	constexpr std::string_view kScheme = "vless://";
	if (trimmed.size() <= kScheme.size()
		|| LowerAscii(std::string_view(trimmed).substr(0, kScheme.size())) != kScheme) {
		return std::nullopt;
	}
	auto body = std::string_view(trimmed).substr(kScheme.size());
	VpsProfile profile;

	if (const auto hashPos = body.find('#'); hashPos != std::string_view::npos) {
		profile.remark = PercentDecode(body.substr(hashPos + 1));
		body = body.substr(0, hashPos);
	}

	auto query = std::string_view();
	if (const auto qPos = body.find('?'); qPos != std::string_view::npos) {
		query = body.substr(qPos + 1);
		body = body.substr(0, qPos);
	}

	const auto atPos = body.find('@');
	if (atPos == std::string_view::npos || atPos == 0) {
		return std::nullopt;
	}
	profile.uuid = PercentDecode(body.substr(0, atPos));
	auto hostPort = body.substr(atPos + 1);
	if (const auto slashPos = hostPort.find('/'); slashPos != std::string_view::npos) {
		hostPort = hostPort.substr(0, slashPos);
	}
	if (hostPort.empty()) {
		return std::nullopt;
	}

	std::string_view portStr;
	if (hostPort.front() == '[') {
		const auto closeBracket = hostPort.find(']');
		if (closeBracket == std::string_view::npos || closeBracket <= 1) {
			return std::nullopt;
		}
		profile.host = std::string(hostPort.substr(1, closeBracket - 1));
		if (closeBracket + 1 >= hostPort.size() || hostPort[closeBracket + 1] != ':') {
			return std::nullopt;
		}
		portStr = hostPort.substr(closeBracket + 2);
	} else {
		const auto colon = hostPort.rfind(':');
		if (colon == std::string_view::npos || colon == 0) {
			return std::nullopt;
		}
		profile.host = std::string(hostPort.substr(0, colon));
		portStr = hostPort.substr(colon + 1);
	}

	if (portStr.empty()) {
		return std::nullopt;
	}
	uint32_t portVal = 0;
	for (const char ch : portStr) {
		if (ch < '0' || ch > '9') {
			return std::nullopt;
		}
		portVal = portVal * 10 + uint32_t(ch - '0');
		if (portVal > 65535) {
			return std::nullopt;
		}
	}
	if (portVal == 0) {
		return std::nullopt;
	}
	profile.port = static_cast<uint16_t>(portVal);

	size_t qIdx = 0;
	while (qIdx < query.size()) {
		const auto amp = query.find('&', qIdx);
		const auto pair = (amp == std::string_view::npos)
			? query.substr(qIdx)
			: query.substr(qIdx, amp - qIdx);
		qIdx = (amp == std::string_view::npos) ? query.size() : (amp + 1);
		const auto eq = pair.find('=');
		if (eq == std::string_view::npos) {
			continue;
		}
		const auto key = LowerAscii(pair.substr(0, eq));
		const auto val = PercentDecode(pair.substr(eq + 1));
		if (key == "sni") {
			profile.sni = val;
		} else if (key == "pbk") {
			profile.publicKey = val;
		} else if (key == "sid") {
			profile.shortId = val;
		} else if (key == "fp" && !val.empty()) {
			profile.fingerprint = val;
		} else if (key == "flow") {
			profile.flow = val;
		}
	}
	if (profile.sni.empty() || profile.publicKey.empty() || profile.uuid.empty()) {
		return std::nullopt;
	}
	return profile;
}

std::string BuildVlessUri(const VpsProfile &profile) {
	if (!profile.isValid()) {
		return {};
	}
	const auto hostFormatted = (profile.host.find(':') != std::string::npos)
		? ("[" + profile.host + "]")
		: profile.host;
	std::string out = "vless://" + profile.uuid + "@" + hostFormatted
		+ ":" + std::to_string(profile.port)
		+ "?encryption=none&security=reality"
		+ "&sni=" + profile.sni
		+ "&pbk=" + profile.publicKey;
	if (!profile.shortId.empty()) {
		out += "&sid=" + profile.shortId;
	}
	out += "&fp=" + (profile.fingerprint.empty() ? "chrome" : profile.fingerprint);
	if (!profile.flow.empty()) {
		out += "&flow=" + profile.flow;
	}
	if (!profile.remark.empty()) {
		out += "#" + profile.remark;
	}
	return out;
}

std::string MaskVpsSensitive(std::string_view value) {
	if (value.empty()) {
		return {};
	}
	if (value.size() <= 4) {
		return "****";
	}
	return std::string(value.substr(0, 2))
		+ "***"
		+ std::string(value.substr(value.size() - 2));
}

std::string BuildSingBoxClientConfigJson(
		const VpsProfile &profile,
		uint16_t socksPort) {
	const auto fp = profile.fingerprint.empty() ? "chrome" : profile.fingerprint;
	const auto flow = profile.flow;
	std::string json = "{\n"
		"  \"log\": { \"disabled\": true },\n"
		"  \"inbounds\": [\n"
		"    {\n"
		"      \"type\": \"socks\",\n"
		"      \"tag\": \"socks-in\",\n"
		"      \"listen\": \"127.0.0.1\",\n"
		"      \"listen_port\": " + std::to_string(socksPort) + "\n"
		"    }\n"
		"  ],\n"
		"  \"outbounds\": [\n"
		"    {\n"
		"      \"type\": \"vless\",\n"
		"      \"tag\": \"vps-out\",\n"
		"      \"server\": \"" + JsonEscape(profile.host) + "\",\n"
		"      \"server_port\": " + std::to_string(profile.port) + ",\n"
		"      \"uuid\": \"" + JsonEscape(profile.uuid) + "\",\n";
	if (!flow.empty()) {
		json += "      \"flow\": \"" + JsonEscape(flow) + "\",\n";
	}
	json += "      \"tls\": {\n"
		"        \"enabled\": true,\n"
		"        \"server_name\": \"" + JsonEscape(profile.sni) + "\",\n"
		"        \"utls\": {\n"
		"          \"enabled\": true,\n"
		"          \"fingerprint\": \"" + JsonEscape(fp) + "\"\n"
		"        },\n"
		"        \"reality\": {\n"
		"          \"enabled\": true,\n"
		"          \"public_key\": \"" + JsonEscape(profile.publicKey) + "\",\n"
		"          \"short_id\": \"" + JsonEscape(profile.shortId) + "\"\n"
		"        }\n"
		"      }\n"
		"    }\n"
		"  ]\n"
		"}\n";
	return json;
}

std::string BuildXrayClientConfigJson(
		const VpsProfile &profile,
		uint16_t socksPort) {
	const auto fp = profile.fingerprint.empty() ? "chrome" : profile.fingerprint;
	std::string json = "{\n"
		"  \"log\": { \"loglevel\": \"none\" },\n"
		"  \"inbounds\": [\n"
		"    {\n"
		"      \"listen\": \"127.0.0.1\",\n"
		"      \"port\": " + std::to_string(socksPort) + ",\n"
		"      \"protocol\": \"socks\",\n"
		"      \"settings\": { \"udp\": true }\n"
		"    }\n"
		"  ],\n"
		"  \"outbounds\": [\n"
		"    {\n"
		"      \"protocol\": \"vless\",\n"
		"      \"settings\": {\n"
		"        \"vnext\": [\n"
		"          {\n"
		"            \"address\": \"" + JsonEscape(profile.host) + "\",\n"
		"            \"port\": " + std::to_string(profile.port) + ",\n"
		"            \"users\": [\n"
		"              {\n"
		"                \"id\": \"" + JsonEscape(profile.uuid) + "\",\n"
		"                \"encryption\": \"none\",\n"
		"                \"flow\": \"" + JsonEscape(profile.flow) + "\"\n"
		"              }\n"
		"            ]\n"
		"          }\n"
		"        ]\n"
		"      },\n"
		"      \"streamSettings\": {\n"
		"        \"network\": \"tcp\",\n"
		"        \"security\": \"reality\",\n"
		"        \"realitySettings\": {\n"
		"          \"serverName\": \"" + JsonEscape(profile.sni) + "\",\n"
		"          \"fingerprint\": \"" + JsonEscape(fp) + "\",\n"
		"          \"publicKey\": \"" + JsonEscape(profile.publicKey) + "\",\n"
		"          \"shortId\": \"" + JsonEscape(profile.shortId) + "\"\n"
		"        }\n"
		"      }\n"
		"    }\n"
		"  ]\n"
		"}\n";
	return json;
}

std::string ParseCountryCodeFromGeoJson(std::string_view json) {
	for (const auto key : { "country", "country_code", "countryCode" }) {
		const auto val = UpperAscii(TrimAscii(ExtractJsonStringValue(json, key)));
		if (val.size() == 2
			&& val[0] >= 'A' && val[0] <= 'Z'
			&& val[1] >= 'A' && val[1] <= 'Z') {
			return val;
		}
	}
	return {};
}

VpsGuardAction EvaluateVpsGuard(
		VpsMode mode,
		bool hasValidProfile,
		bool tunnelRunning,
		bool isRussia,
		bool timedOutConnecting,
		bool autoModalEnabled,
		bool dismissedThisSession) {
	if (mode == VpsMode::Off) {
		return tunnelRunning ? VpsGuardAction::StopTunnel : VpsGuardAction::None;
	}
	if (mode == VpsMode::Manual) {
		if (hasValidProfile) {
			return tunnelRunning ? VpsGuardAction::None : VpsGuardAction::StartTunnel;
		}
		return (!dismissedThisSession && autoModalEnabled)
			? VpsGuardAction::ShowSetupModal
			: VpsGuardAction::None;
	}
	// Auto mode.
	if (tunnelRunning) {
		return VpsGuardAction::None;
	}
	if (isRussia || timedOutConnecting) {
		if (hasValidProfile) {
			return VpsGuardAction::StartTunnel;
		}
		if (autoModalEnabled && !dismissedThisSession) {
			return VpsGuardAction::ShowSetupModal;
		}
	}
	return VpsGuardAction::None;
}

} // namespace AvnTg

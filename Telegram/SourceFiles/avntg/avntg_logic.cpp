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

} // namespace AvnTg

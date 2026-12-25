/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_memory.h"

#include "avntg/avntg_glass.h"
#include "avntg/avntg_logic.h"
#include "avntg/avntg_settings.h"
#include "avntg/avntg_wallpapers.h"
#include "base/timer.h"
#include "dialogs/dialogs_inner_widget.h"
#include "rpl/lifetime.h"

#include <QtGui/QPixmapCache>

#include <algorithm>
#include <memory>

#ifdef Q_OS_WIN
#include <malloc.h>
#include <windows.h>
#include <psapi.h>
#endif // Q_OS_WIN

namespace AvnTg::Memory {
namespace {

constexpr auto kBytesPerMb = uint64(1024) * uint64(1024);
constexpr auto kStartupTrimDelayMs = crl::time(120 * 1000);
constexpr auto kLimiterTickMs = crl::time(3000);
constexpr auto kSoftCooldownMs = crl::time(20 * 1000);
constexpr auto kHardCooldownMs = crl::time(10 * 1000);

#ifdef Q_OS_WIN
struct AvnProcessMemoryCountersEx2 {
	DWORD cb = 0;
	DWORD PageFaultCount = 0;
	SIZE_T PeakWorkingSetSize = 0;
	SIZE_T WorkingSetSize = 0;
	SIZE_T QuotaPeakPagedPoolUsage = 0;
	SIZE_T QuotaPagedPoolUsage = 0;
	SIZE_T QuotaPeakNonPagedPoolUsage = 0;
	SIZE_T QuotaNonPagedPoolUsage = 0;
	SIZE_T PagefileUsage = 0;
	SIZE_T PeakPagefileUsage = 0;
	SIZE_T PrivateUsage = 0;
	SIZE_T PrivateWorkingSetSize = 0;
	ULONG64 SharedCommitUsage = 0;
};
#endif // Q_OS_WIN

struct ControllerState {
	std::unique_ptr<base::Timer> trimTimer;
	std::unique_ptr<base::Timer> limiterTimer;
	rpl::lifetime lifetime;
	bool pendingAggressive = false;
	bool running = false;
	uint64 appliedHardLimitMb = 0;
	crl::time lastSoftTrimMs = 0;
	crl::time lastHardTrimMs = 0;
	uint64 lastFreedMb = 0;
	uint64 trimCount = 0;
};

ControllerState &State() {
	static ControllerState state;
	return state;
}

void SyncWorkingSetQuota() {
	auto &state = State();
	const auto &settings = Settings::instance();
	const auto wantMb = (settings.ramLimiterEnabled() && settings.ramLimiterHard())
		? uint64(settings.ramLimitMb())
		: uint64(0);
	if (state.appliedHardLimitMb != wantMb) {
		state.appliedHardLimitMb = wantMb;
		ApplyWorkingSetLimit(wantMb);
	}
}

void OnLimiterTick() {
	auto &state = State();
	const auto &settings = Settings::instance();
	SyncWorkingSetQuota();
	if (!settings.ramLimiterEnabled()) {
		return;
	}
	const auto limitMb = settings.ramLimitMb();
	const auto currentMb = CurrentWorkingSetMb();
	const auto zone = EvaluateRamPressure(currentMb, limitMb);
	const auto now = crl::now();

	if (zone == RamPressureZone::Hard) {
		if (state.lastHardTrimMs == 0 || now - state.lastHardTrimMs >= kHardCooldownMs) {
			state.lastHardTrimMs = now;
			state.lastSoftTrimMs = now;
			Glass::TrimMemory(true);
			BackgroundEngine::instance().trimMemory(true);
			QPixmapCache::clear();
			Dialogs::InnerWidget::TrimAllOffscreenCaches();
			if (settings.ramLimiterHard()) {
				HardTrimWorkingSet();
			} else {
				SoftTrimWorkingSetToLimit(uint64(limitMb));
			}
			++state.trimCount;
		}
	} else if (zone == RamPressureZone::Soft) {
		if (state.lastSoftTrimMs == 0 || now - state.lastSoftTrimMs >= kSoftCooldownMs) {
			state.lastSoftTrimMs = now;
			Glass::TrimMemory(false);
			BackgroundEngine::instance().trimMemory(false);
			QPixmapCache::clear();
			SoftTrimWorkingSetToLimit(uint64(limitMb));
			++state.trimCount;
		}
	}
}

} // namespace

uint64 CurrentWorkingSetMb() {
#ifdef Q_OS_WIN
	AvnProcessMemoryCountersEx2 pmc2{};
	pmc2.cb = sizeof(pmc2);
	if (K32GetProcessMemoryInfo(
			GetCurrentProcess(),
			reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc2),
			sizeof(pmc2))) {
		if (pmc2.PrivateWorkingSetSize > 0) {
			return uint64(pmc2.PrivateWorkingSetSize) / kBytesPerMb;
		}
		return uint64(pmc2.WorkingSetSize) / kBytesPerMb;
	}
	PROCESS_MEMORY_COUNTERS pmc{};
	pmc.cb = sizeof(pmc);
	if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
		return uint64(pmc.WorkingSetSize) / kBytesPerMb;
	}
#endif // Q_OS_WIN
	return 0;
}

void TrimProcessMemory(bool aggressive) {
#ifdef Q_OS_WIN
	_heapmin();
	HeapCompact(GetProcessHeap(), 0);
	const auto minMb = aggressive ? SIZE_T(120) : SIZE_T(160);
	const auto maxMb = SIZE_T(512);
	SetProcessWorkingSetSizeEx(
		GetCurrentProcess(),
		minMb * SIZE_T(kBytesPerMb),
		maxMb * SIZE_T(kBytesPerMb),
		QUOTA_LIMITS_HARDWS_MIN_DISABLE);
#else
	if (aggressive) {
		QPixmapCache::clear();
	}
#endif // Q_OS_WIN
}

void SoftTrimWorkingSetToLimit(uint64 limitMb) {
#ifdef Q_OS_WIN
	_heapmin();
	HeapCompact(GetProcessHeap(), 0);
	const auto clamped = uint64(ClampRamLimitMb(int(limitMb)));
	const auto minBytes = SIZE_T(std::max<uint64>(96, clamped / 3)) * SIZE_T(kBytesPerMb);
	const auto maxBytes = SIZE_T(clamped) * SIZE_T(kBytesPerMb);
	SetProcessWorkingSetSizeEx(
		GetCurrentProcess(),
		minBytes,
		maxBytes,
		QUOTA_LIMITS_HARDWS_MIN_DISABLE);
#else
	if (limitMb > 0) {
		QPixmapCache::clear();
	}
#endif // Q_OS_WIN
}

void HardTrimWorkingSet() {
#ifdef Q_OS_WIN
	_heapmin();
	HeapCompact(GetProcessHeap(), 0);
	K32EmptyWorkingSet(GetCurrentProcess());
#else
	QPixmapCache::clear();
#endif // Q_OS_WIN
}

void ApplyWorkingSetLimit(uint64 limitMb) {
#ifdef Q_OS_WIN
	const auto process = GetCurrentProcess();
	if (limitMb == 0) {
		SetProcessWorkingSetSizeEx(
			process,
			SIZE_T(-1),
			SIZE_T(-1),
			QUOTA_LIMITS_HARDWS_MAX_DISABLE | QUOTA_LIMITS_HARDWS_MIN_DISABLE);
		return;
	}
	const auto clamped = uint64(ClampRamLimitMb(int(limitMb)));
	const auto minBytes = SIZE_T(std::max<uint64>(96, clamped / 3)) * SIZE_T(kBytesPerMb);
	const auto maxBytes = SIZE_T(clamped) * SIZE_T(kBytesPerMb);
	SetProcessWorkingSetSizeEx(
		process,
		minBytes,
		maxBytes,
		QUOTA_LIMITS_HARDWS_MAX_ENABLE | QUOTA_LIMITS_HARDWS_MIN_DISABLE);
#else
	if (limitMb > 0) {
		QPixmapCache::clear();
	}
#endif // Q_OS_WIN
}

void Start() {
	auto &state = State();
	if (state.running) {
		return;
	}
	state.running = true;
	state.trimTimer = std::make_unique<base::Timer>([] {
		auto &s = State();
		RunTrimNow(s.pendingAggressive);
	});
	state.limiterTimer = std::make_unique<base::Timer>([] {
		OnLimiterTick();
	});
	Settings::instance().optimizationChanged(
	) | rpl::on_next([] {
		SyncWorkingSetQuota();
	}, state.lifetime);

	SyncWorkingSetQuota();
	state.limiterTimer->callEach(kLimiterTickMs);
	ScheduleTrim(false, kStartupTrimDelayMs);
}

void Stop() {
	auto &state = State();
	if (!state.running) {
		return;
	}
	state.running = false;
	state.lifetime.destroy();
	if (state.trimTimer) {
		state.trimTimer->cancel();
		state.trimTimer.reset();
	}
	if (state.limiterTimer) {
		state.limiterTimer->cancel();
		state.limiterTimer.reset();
	}
	if (state.appliedHardLimitMb > 0) {
		state.appliedHardLimitMb = 0;
		ApplyWorkingSetLimit(0);
	}
}

void ScheduleTrim(bool aggressive, crl::time delayMs) {
	auto &state = State();
	if (!state.trimTimer) {
		return;
	}
	state.pendingAggressive = aggressive;
	state.trimTimer->callOnce(delayMs);
}

void CancelScheduledTrim() {
	auto &state = State();
	if (state.trimTimer) {
		state.trimTimer->cancel();
	}
}

uint64 RunTrimNow(bool aggressive) {
	auto &state = State();
	const auto beforeMb = CurrentWorkingSetMb();

	Glass::TrimMemory(aggressive);
	BackgroundEngine::instance().trimMemory(aggressive);
	QPixmapCache::clear();
	Dialogs::InnerWidget::TrimAllOffscreenCaches();
	TrimProcessMemory(aggressive);

	const auto afterMb = CurrentWorkingSetMb();
	const auto freed = (beforeMb > afterMb) ? (beforeMb - afterMb) : uint64(0);
	state.lastFreedMb = freed;
	++state.trimCount;
	return freed;
}

Stats CurrentStats() {
	const auto &state = State();
	return {
		.workingSetMb = CurrentWorkingSetMb(),
		.lastFreedMb = state.lastFreedMb,
		.trimCount = state.trimCount,
	};
}

} // namespace AvnTg::Memory

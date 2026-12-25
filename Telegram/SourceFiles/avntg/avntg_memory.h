/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

#include <crl/crl_time.h>

namespace AvnTg::Memory {

struct Stats {
	uint64 workingSetMb = 0;
	uint64 lastFreedMb = 0;
	uint64 trimCount = 0;

};

[[nodiscard]] uint64 CurrentWorkingSetMb();
void TrimProcessMemory(bool aggressive);
void SoftTrimWorkingSetToLimit(uint64 limitMb);
void HardTrimWorkingSet();
void ApplyWorkingSetLimit(uint64 limitMb);

void Start();
void Stop();
void ScheduleTrim(bool aggressive, crl::time delayMs);
void CancelScheduledTrim();
uint64 RunTrimNow(bool aggressive);
[[nodiscard]] Stats CurrentStats();

} // namespace AvnTg::Memory

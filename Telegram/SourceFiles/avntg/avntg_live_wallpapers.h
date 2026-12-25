/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"
#include "rpl/producer.h"

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtGui/QImage>

class QPainter;

namespace AvnTg::LiveWallpapers {

inline constexpr int kCount = 21;

[[nodiscard]] int Count();
[[nodiscard]] QString Name(int index);
[[nodiscard]] QString Tag(int index);
[[nodiscard]] QString FullTitle(int index);
[[nodiscard]] QString CachedPath(int index);

void DownloadVideo(int index, Fn<void(QString)> onDone);

[[nodiscard]] rpl::producer<> RepaintRequests();
bool Paint(QPainter &p, QSize fill, QRect clip, bool paused);
[[nodiscard]] QImage CurrentFrame();

void TrimMemory(bool aggressive);
void Stop();

} // namespace AvnTg::LiveWallpapers

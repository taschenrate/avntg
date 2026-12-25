/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "rpl/event_stream.h"
#include "rpl/lifetime.h"
#include "rpl/producer.h"

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtGui/QPixmap>

#include <vector>

class QPainter;

namespace AvnTg {

struct WallpaperOption {
	QString id;
	QString filename;
	QString title;
	QString shortTitle;

};

[[nodiscard]] const std::vector<WallpaperOption> &StaticWallpapers();
[[nodiscard]] const std::vector<WallpaperOption> &AnimatedWallpapers();
[[nodiscard]] QString StaticWallpaperTitle(const QString &id);
[[nodiscard]] QString StaticWallpaperShortTitle(const QString &id);
[[nodiscard]] QString AnimatedWallpaperTitle(const QString &id);
[[nodiscard]] QString AnimatedWallpaperShortTitle(const QString &id);
[[nodiscard]] QString BackgroundModeTitle(const QString &mode);

class BackgroundEngine final {
public:
	[[nodiscard]] static BackgroundEngine &instance();

	[[nodiscard]] rpl::producer<> repaintRequests() const;
	bool paint(QPainter &p, QSize fill, QRect clip, bool paused);
	[[nodiscard]] QImage currentWallpaperImage();
	void trimMemory(bool aggressive);

private:
	BackgroundEngine();

	void onTick();
	void onSettingsChanged();
	[[nodiscard]] QString resolveStaticPath(const QString &id) const;
	[[nodiscard]] bool paintStatic(
		QPainter &p,
		QSize fill,
		QRect clip,
		const QString &id);
	void paintAmberMatrix(QPainter &p, QSize fill, float64 t, float64 scale);
	void paintTerminalLogs(QPainter &p, QSize fill, float64 t, float64 scale);
	void paintHexSignal(QPainter &p, QSize fill, float64 t, float64 scale);
	void paintFloatingEmbers(
		QPainter &p,
		QSize fill,
		QRect clip,
		float64 t,
		float64 scale);

	base::Timer _tickTimer;
	crl::time _lastPaintMs = 0;
	crl::time _lastStepMs = 0;
	float64 _animTimeSec = 0.;

	QString _cachedRawId;
	QImage _cachedRaw;
	QString _cachedScaledId;
	QSize _cachedScaledSize;
	int _cachedDpr = 1;
	QPixmap _cachedScaled;

	rpl::event_stream<> _repaintRequests;
	rpl::lifetime _lifetime;

};

} // namespace AvnTg

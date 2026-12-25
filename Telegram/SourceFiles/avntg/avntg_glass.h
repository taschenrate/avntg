/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

#include <QtCore/QRect>
#include <QtGui/QColor>

#include <optional>

class QPainter;
class QWidget;

namespace Ui {
struct SimpleBubble;
} // namespace Ui

namespace AvnTg::Glass {

[[nodiscard]] bool IsEnabled();
void Init();
void ApplyTrueClear();
void InvalidateCache();
void TrimMemory(bool aggressive);
void RepaintAllWindows();

bool PaintWallpaperSlice(
	QPainter &p,
	not_null<const QWidget*> widget,
	const QRect &rect,
	bool blurred);

void PaintGlassPanel(
	QPainter &p,
	not_null<const QWidget*> widget,
	const QRect &rect,
	int radius = 0,
	int opacityOverride = -1,
	std::optional<QColor> tintOverride = std::nullopt,
	bool withBorder = true);

void PaintGlassHairline(QPainter &p, const QRect &rect, bool topEdge);

void PaintGlassPill(
	QPainter &p,
	const QRect &rect,
	int radius,
	bool active,
	bool hovered);

bool PaintBubble(QPainter &p, const Ui::SimpleBubble &args);

} // namespace AvnTg::Glass

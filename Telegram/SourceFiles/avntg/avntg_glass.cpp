/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_glass.h"

#include "avntg/avntg_logic.h"
#include "avntg/avntg_settings.h"
#include "avntg/avntg_wallpapers.h"
#include "rpl/lifetime.h"
#include "ui/cached_round_corners.h"
#include "ui/chat/chat_style_radius.h"
#include "ui/chat/message_bubble.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"

#include <QtCore/QEvent>
#include <QtCore/QObject>
#include <QtGui/QImage>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPen>
#include <QtGui/QPixmap>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>

namespace AvnTg::Glass {
namespace {

struct BlurCache {
	QSize winSize;
	QString wallpaperKey;
	int blurStrength = -1;
	int dpr = 1;
	QPixmap crisp;
	QPixmap blurred;

};

BlurCache &Cache() {
	static BlurCache cache;
	return cache;
}

rpl::lifetime &GlassLifetime() {
	static rpl::lifetime lifetime;
	return lifetime;
}

class TrueClearWindowFilter final : public QObject {
public:
	explicit TrueClearWindowFilter(QObject *parent = nullptr)
	: QObject(parent) {
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (event->type() == QEvent::Show) {
			if (const auto w = qobject_cast<QWidget*>(watched)) {
				if (w->isWindow() && w->windowType() == Qt::Window) {
					const auto &s = Settings::instance();
					const auto opacity = s.trueClearEnabled()
						? (ClampTrueClearOpacity(s.trueClearOpacity()) / 100.0)
						: 1.0;
					w->setWindowOpacity(opacity);
				}
			}
		}
		return QObject::eventFilter(watched, event);
	}

};

[[nodiscard]] QImage MakeFallbackBackdrop(QSize pixelSize) {
	auto image = QImage(pixelSize, QImage::Format_RGB32);
	image.fill(QColor(13, 13, 16));
	auto p = QPainter(&image);
	p.setRenderHint(QPainter::Antialiasing, true);
	const auto w = float64(pixelSize.width());
	const auto h = float64(pixelSize.height());
	auto glowTop = QRadialGradient(QPointF(w * 0.78, h * 0.16), std::max(w, h) * 0.58);
	glowTop.setColorAt(0.0, QColor(255, 107, 0, 38));
	glowTop.setColorAt(0.55, QColor(140, 48, 8, 16));
	glowTop.setColorAt(1.0, QColor(13, 13, 16, 0));
	p.fillRect(QRect(QPoint(), pixelSize), glowTop);

	auto glowBottom = QRadialGradient(QPointF(w * 0.18, h * 0.86), std::max(w, h) * 0.48);
	glowBottom.setColorAt(0.0, QColor(255, 128, 32, 26));
	glowBottom.setColorAt(1.0, QColor(13, 13, 16, 0));
	p.fillRect(QRect(QPoint(), pixelSize), glowBottom);
	return image;
}

[[nodiscard]] QPixmap PrepareBlurredPixmap(
		const QImage &base,
		QSize targetPx,
		int blurStrength,
		int dpr) {
	if (blurStrength <= 0) {
		auto out = QPixmap::fromImage(base);
		out.setDevicePixelRatio(dpr);
		return out;
	}
	const auto factor = std::clamp(blurStrength / 8.0, 1.5, 5.5);
	const auto smallSize = QSize(
		std::max(1, int(std::lround(targetPx.width() / factor))),
		std::max(1, int(std::lround(targetPx.height() / factor))));
	auto down = base.scaled(
		smallSize,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	if (down.format() != QImage::Format_ARGB32_Premultiplied
		&& down.format() != QImage::Format_RGB32) {
		down = std::move(down).convertToFormat(QImage::Format_ARGB32_Premultiplied);
	}
	auto blurred = Images::BlurLargeImage(std::move(down), 3);
	auto up = blurred.scaled(
		targetPx,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	auto out = QPixmap::fromImage(std::move(up));
	out.setDevicePixelRatio(dpr);
	return out;
}

[[nodiscard]] const QPixmap &EnsureSlicePixmap(
		QSize winSize,
		int dpr,
		bool wantBlurred) {
	auto &cache = Cache();
	const auto &settings = Settings::instance();
	const auto mode = settings.bgMode();
	const auto key = (mode == u"static"_q || settings.bgAnimatedId() == u"floating_embers"_q)
		? settings.bgStaticId()
		: u"__fallback__"_q;
	const auto blur = settings.glassBlurStrength();

	const auto sizeMatches = (cache.winSize == winSize)
		&& (cache.dpr == dpr)
		&& (cache.wallpaperKey == key);
	if (!sizeMatches) {
		cache.winSize = winSize;
		cache.dpr = dpr;
		cache.wallpaperKey = key;
		cache.blurStrength = -1;
		cache.crisp = QPixmap();
		cache.blurred = QPixmap();
	}

	const auto targetPx = QSize(
		std::max(1, winSize.width() * dpr),
		std::max(1, winSize.height() * dpr));

	if (cache.crisp.isNull()) {
		auto raw = (key == u"__fallback__"_q)
			? QImage()
			: BackgroundEngine::instance().currentWallpaperImage();
		QImage base;
		if (!raw.isNull()) {
			auto scaled = raw.scaled(
				targetPx,
				Qt::KeepAspectRatioByExpanding,
				Qt::SmoothTransformation);
			const auto cropX = std::max(0, (scaled.width() - targetPx.width()) / 2);
			const auto cropY = std::max(0, (scaled.height() - targetPx.height()) / 2);
			base = scaled.copy(
				cropX,
				cropY,
				std::min(targetPx.width(), scaled.width()),
				std::min(targetPx.height(), scaled.height()));
		} else {
			base = MakeFallbackBackdrop(targetPx);
		}
		cache.crisp = QPixmap::fromImage(std::move(base));
		cache.crisp.setDevicePixelRatio(dpr);
	}

	if (!wantBlurred) {
		return cache.crisp;
	}
	if (cache.blurred.isNull() || cache.blurStrength != blur) {
		cache.blurStrength = blur;
		cache.blurred = PrepareBlurredPixmap(
			cache.crisp.toImage(),
			targetPx,
			blur,
			dpr);
	}
	return cache.blurred;
}

[[nodiscard]] qreal BubbleCornerRadius(Ui::BubbleCornerRounding corner) {
	switch (corner) {
	case Ui::BubbleCornerRounding::Large: return Ui::BubbleRadiusLarge();
	case Ui::BubbleCornerRounding::Small: return Ui::BubbleRadiusSmall();
	case Ui::BubbleCornerRounding::Tail: return 4.0;
	case Ui::BubbleCornerRounding::None: return 0.0;
	}
	return 0.0;
}

[[nodiscard]] QPainterPath BuildBubblePath(
		const QRectF &r,
		const Ui::BubbleRounding &rounding) {
	const auto maxR = std::min(r.width(), r.height()) * 0.5;
	const auto tl = std::min(BubbleCornerRadius(rounding.topLeft), maxR);
	const auto tr = std::min(BubbleCornerRadius(rounding.topRight), maxR);
	const auto br = std::min(BubbleCornerRadius(rounding.bottomRight), maxR);
	const auto bl = std::min(BubbleCornerRadius(rounding.bottomLeft), maxR);

	QPainterPath path;
	path.moveTo(r.left() + tl, r.top());
	path.lineTo(r.right() - tr, r.top());
	if (tr > 0) {
		path.arcTo(r.right() - 2 * tr, r.top(), 2 * tr, 2 * tr, 90, -90);
	}
	path.lineTo(r.right(), r.bottom() - br);
	if (br > 0) {
		path.arcTo(r.right() - 2 * br, r.bottom() - 2 * br, 2 * br, 2 * br, 0, -90);
	}
	path.lineTo(r.left() + bl, r.bottom());
	if (bl > 0) {
		path.arcTo(r.left(), r.bottom() - 2 * bl, 2 * bl, 2 * bl, 270, -90);
	}
	path.lineTo(r.left(), r.top() + tl);
	if (tl > 0) {
		path.arcTo(r.left(), r.top(), 2 * tl, 2 * tl, 180, -90);
	}
	path.closeSubpath();
	return path;
}

} // namespace

bool IsEnabled() {
	return Settings::instance().glassEnabled();
}

void ApplyTrueClear() {
	const auto &s = Settings::instance();
	const auto opacity = s.trueClearEnabled()
		? (ClampTrueClearOpacity(s.trueClearOpacity()) / 100.0)
		: 1.0;
	for (const auto top : QApplication::topLevelWidgets()) {
		if (top && top->isWindow() && top->windowType() == Qt::Window) {
			top->setWindowOpacity(opacity);
		}
	}
}

void Init() {
	static auto initialized = false;
	if (initialized) {
		return;
	}
	initialized = true;
	Ui::SetBubbleGlassPainter(&PaintBubble);

	if (const auto app = QApplication::instance()) {
		app->installEventFilter(new TrueClearWindowFilter(app));
	}
	ApplyTrueClear();

	auto &lifetime = GlassLifetime();
	Settings::instance().glassChanged(
	) | rpl::on_next([] {
		ApplyTrueClear();
		InvalidateCache();
		RepaintAllWindows();
	}, lifetime);

	Settings::instance().backgroundChanged(
	) | rpl::on_next([] {
		InvalidateCache();
		RepaintAllWindows();
	}, lifetime);
}

void InvalidateCache() {
	auto &cache = Cache();
	cache.blurStrength = -1;
	cache.wallpaperKey.clear();
	cache.crisp = QPixmap();
	cache.blurred = QPixmap();
}

void TrimMemory(bool aggressive) {
	auto &cache = Cache();
	cache.blurred = QPixmap();
	cache.blurStrength = -1;
	if (aggressive) {
		cache.crisp = QPixmap();
		cache.wallpaperKey.clear();
		cache.winSize = QSize();
	}
}

void RepaintAllWindows() {
	for (const auto widget : QApplication::topLevelWidgets()) {
		if (widget && widget->isVisible()) {
			widget->update();
		}
	}
}

bool PaintWallpaperSlice(
		QPainter &p,
		not_null<const QWidget*> widget,
		const QRect &rect,
		bool blurred) {
	if (rect.isEmpty()) {
		return false;
	}
	const auto topLevel = widget->window();
	if (!topLevel || topLevel->size().isEmpty()) {
		return false;
	}
	const auto dpr = std::max(1, style::DevicePixelRatio());
	const auto winSize = topLevel->size();
	const auto &pixmap = EnsureSlicePixmap(winSize, dpr, blurred);
	if (pixmap.isNull()) {
		return false;
	}
	const auto origin = widget->mapTo(topLevel, rect.topLeft());
	const auto dst = QRectF(rect);
	const auto src = QRectF(
		origin.x() * dpr,
		origin.y() * dpr,
		rect.width() * dpr,
		rect.height() * dpr);
	p.drawPixmap(dst, pixmap, src);
	return true;
}

void PaintGlassPanel(
		QPainter &p,
		not_null<const QWidget*> widget,
		const QRect &rect,
		int radius,
		int opacityOverride,
		std::optional<QColor> tintOverride,
		bool withBorder) {
	if (rect.isEmpty()) {
		return;
	}
	p.save();
	if (radius > 0) {
		p.setRenderHint(QPainter::Antialiasing, true);
		QPainterPath clipPath;
		clipPath.addRoundedRect(QRectF(rect), radius, radius);
		p.setClipPath(clipPath, Qt::IntersectClip);
	} else {
		p.setClipRect(rect, Qt::IntersectClip);
	}

	PaintWallpaperSlice(p, widget, rect, true);

	const auto pct = (opacityOverride >= 0)
		? std::clamp(opacityOverride, 20, 95)
		: Settings::instance().glassPanelOpacity();
	const auto alpha = pct * 255 / 100;
	auto tint = tintOverride.value_or(QColor(15, 14, 19));
	tint.setAlpha(alpha);
	p.fillRect(rect, tint);

	auto sheen = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	sheen.setColorAt(0.0, QColor(255, 165, 100, 12));
	sheen.setColorAt(0.45, QColor(255, 255, 255, 4));
	sheen.setColorAt(1.0, QColor(0, 0, 0, 22));
	p.fillRect(rect, sheen);

	p.restore();

	if (withBorder && Settings::instance().glassBorderEnabled()) {
		p.save();
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(QColor(255, 185, 130, 34), 1.0));
		const auto rim = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
		if (radius > 0) {
			p.drawRoundedRect(rim, radius, radius);
		} else {
			p.drawRect(rim);
		}
		p.restore();
	}
}

void PaintGlassHairline(QPainter &p, const QRect &rect, bool topEdge) {
	if (!IsEnabled() || !Settings::instance().glassBorderEnabled() || rect.isEmpty()) {
		return;
	}
	const auto y = topEdge ? rect.top() : (rect.bottom());
	p.fillRect(QRect(rect.left(), y, rect.width(), 1), QColor(255, 165, 100, 34));
}

void PaintGlassPill(
		QPainter &p,
		const QRect &rect,
		int radius,
		bool active,
		bool hovered) {
	if (rect.isEmpty() || (!active && !hovered)) {
		return;
	}
	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	const auto rf = QRectF(rect);
	if (active) {
		auto grad = QLinearGradient(rf.topLeft(), rf.bottomRight());
		grad.setColorAt(0.0, QColor(255, 107, 0, 92));
		grad.setColorAt(1.0, QColor(145, 52, 8, 72));
		p.setBrush(grad);
		p.setPen(Settings::instance().glassBorderEnabled()
			? QPen(QColor(255, 170, 105, 96), 1.0)
			: QPen(Qt::NoPen));
	} else {
		p.setBrush(QColor(255, 220, 190, 20));
		p.setPen(Settings::instance().glassBorderEnabled()
			? QPen(QColor(255, 190, 140, 36), 1.0)
			: QPen(Qt::NoPen));
	}
	p.drawRoundedRect(rf.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
	p.restore();
}

bool PaintBubble(QPainter &p, const Ui::SimpleBubble &args) {
	if (!IsEnabled() || args.geometry.isEmpty()) {
		return false;
	}
	const auto r = QRectF(args.geometry);
	const auto path = BuildBubblePath(r, args.rounding);
	const auto alpha = Settings::instance().glassBubbleOpacity() * 255 / 100;

	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);

	auto body = QLinearGradient(r.topLeft(), r.bottomRight());
	if (args.selected) {
		body.setColorAt(0.0, QColor(255, 107, 0, 145));
		body.setColorAt(1.0, QColor(195, 72, 0, 125));
	} else if (args.outbg) {
		body.setColorAt(0.0, QColor(68, 30, 12, alpha));
		body.setColorAt(1.0, QColor(38, 17, 9, alpha));
	} else {
		body.setColorAt(0.0, QColor(27, 26, 34, alpha));
		body.setColorAt(1.0, QColor(17, 17, 23, alpha));
	}
	p.fillPath(path, body);

	const auto sheenHeight = std::max(8.0, r.height() * 0.32);
	auto sheen = QLinearGradient(
		QPointF(r.left(), r.top()),
		QPointF(r.left(), r.top() + sheenHeight));
	sheen.setColorAt(0.0, QColor(255, 225, 200, args.selected ? 34 : 18));
	sheen.setColorAt(1.0, QColor(255, 225, 200, 0));
	p.save();
	p.setClipPath(path, Qt::IntersectClip);
	p.fillRect(QRectF(r.left(), r.top(), r.width(), sheenHeight), sheen);
	p.restore();

	if (Settings::instance().glassBorderEnabled()) {
		const auto rimColor = args.selected
			? QColor(255, 140, 50, 130)
			: args.outbg
			? QColor(255, 165, 100, 58)
			: QColor(255, 255, 255, 30);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(rimColor, 1.0));
		p.drawPath(BuildBubblePath(r.adjusted(0.5, 0.5, -0.5, -0.5), args.rounding));
	}

	p.restore();
	return true;
}

} // namespace AvnTg::Glass

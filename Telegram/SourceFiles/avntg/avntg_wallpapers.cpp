/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_wallpapers.h"

#include "avntg/avntg_live_wallpapers.h"
#include "avntg/avntg_settings.h"
#include "ui/painter.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtGui/QFont>
#include <QtGui/QFontMetrics>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>

#include <algorithm>
#include <array>
#include <cmath>

namespace AvnTg {
namespace {

constexpr auto kTickMs = crl::time(40);
constexpr auto kIdleStopMs = crl::time(1500);
constexpr auto kMaxDtSec = 0.1;

[[nodiscard]] uint32 Hash32(uint32 x) {
	x ^= x >> 16;
	x *= 0x7feb352dU;
	x ^= x >> 15;
	x *= 0x846ca68bU;
	x ^= x >> 16;
	return x;
}

[[nodiscard]] float64 HashUnit(uint32 x) {
	return (Hash32(x) & 0xFFFFFFU) / float64(0x1000000U);
}

[[nodiscard]] QFont MakeMonoFont(int pixelSize, bool bold = false) {
	auto font = QFont(u"Consolas"_q);
	font.setStyleHint(QFont::Monospace);
	font.setPixelSize(pixelSize);
	font.setBold(bold);
	return font;
}

[[nodiscard]] float64 EdgeWeight(float64 nx) {
	const auto dist = std::abs(nx - 0.5) * 2.0;
	if (dist >= 0.42) {
		return 1.0;
	}
	const auto k = dist / 0.42;
	return 0.42 + 0.58 * (k * k);
}

constexpr std::array<const char*, 12> kLogMessages = {
	"[OK]   mtproto::dc2_ack       rtt=28ms",
	"[NET]  tls1.3 keepalive       session=active",
	"[SYNC] avntg::filters         local=ok",
	"[HEX]  0x7F4A..9C2B           checksum=valid",
	"[AI]   zero-retention         queue=idle",
	"[GHOST] stealth-guard         armed",
	"[CACHE] wallpaper-pool        hit=100%",
	"[PIPE] frame-composer         fps=25",
	"[CORE] stream-mask            verified",
	"[AUTH] key-fingerprint        ok",
	"[MEM]  arena-alloc            frag=0.02%",
	"[SYS]  avntg-client           ready",
};

constexpr char kMatrixGlyphs[] = "0123456789ABCDEF{}[]<>/|:;_$#+";
constexpr auto kMatrixGlyphCount = int(sizeof(kMatrixGlyphs) - 1);

} // namespace

const std::vector<WallpaperOption> &StaticWallpapers() {
	static const auto kList = std::vector<WallpaperOption>{
		{ u"01_smoked_glass_waves"_q, u"01_smoked_glass_waves.jpg"_q, u"01. Smoked Glass Waves"_q, u"01. Smoked Glass"_q },
		{ u"02_obsidian_ember_mist"_q, u"02_obsidian_ember_mist.jpg"_q, u"02. Obsidian Ember Mist"_q, u"02. Ember Mist"_q },
		{ u"03_neon_topographic"_q, u"03_neon_topographic.jpg"_q, u"03. Neon Topographic Lines"_q, u"03. Topographic"_q },
		{ u"04_obsidian_crystal"_q, u"04_obsidian_crystal.jpg"_q, u"04. Faceted Obsidian Crystal"_q, u"04. Crystal"_q },
		{ u"05_subtle_pattern"_q, u"05_subtle_pattern.jpg"_q, u"05. AvnGram Subtle Pattern"_q, u"05. Subtle Pattern"_q },
		{ u"06_carbon_aurora"_q, u"06_carbon_aurora.jpg"_q, u"06. Dark Carbon & Amber Aurora"_q, u"06. Carbon Aurora"_q },
		{ u"07_dark_orange_eclipse"_q, u"07_dark_orange_eclipse.jpg"_q, u"07. Dark Orange Eclipse"_q, u"07. Eclipse"_q },
		{ u"08_amber_terminal_rain"_q, u"08_amber_terminal_rain.jpg"_q, u"08. Amber Terminal Rain"_q, u"08. Terminal Rain"_q },
		{ u"09_syntax_code_flow"_q, u"09_syntax_code_flow.jpg"_q, u"09. Syntax Code Flow"_q, u"09. Syntax Flow"_q },
		{ u"10_hex_signal_grid"_q, u"10_hex_signal_grid.jpg"_q, u"10. Hex Dump & Signal Grid"_q, u"10. Hex & Signal"_q },
		{ u"11_obsidian_circuit"_q, u"11_obsidian_circuit.jpg"_q, u"11. Obsidian Circuit Board"_q, u"11. Circuit Board"_q },
		{ u"12_neural_constellation"_q, u"12_neural_constellation.jpg"_q, u"12. Neural Data Constellation"_q, u"12. Neural Net"_q },
		{ u"13_wireframe_grid"_q, u"13_wireframe_grid.jpg"_q, u"13. Wireframe Vector Grid"_q, u"13. Wireframe"_q },
		{ u"14_obsidian_kintsugi"_q, u"14_obsidian_kintsugi.jpg"_q, u"14. Obsidian Kintsugi"_q, u"14. Kintsugi"_q },
		{ u"15_smoked_glass_ripples"_q, u"15_smoked_glass_ripples.jpg"_q, u"15. Smoked Glass Ripples"_q, u"15. Glass Ripples"_q },
		{ u"16_velvet_copper_silk"_q, u"16_velvet_copper_silk.jpg"_q, u"16. Velvet Copper Silk"_q, u"16. Copper Silk"_q },
		{ u"17_rainy_night_glass"_q, u"17_rainy_night_glass.jpg"_q, u"17. Rainy Night Amber Glass"_q, u"17. Rainy Glass"_q },
		{ u"18_obsidian_ink_peaks"_q, u"18_obsidian_ink_peaks.jpg"_q, u"18. Obsidian Ink Peaks"_q, u"18. Ink Peaks"_q },
		{ u"19_brushed_titanium"_q, u"19_brushed_titanium.jpg"_q, u"19. Brushed Titanium & Ember"_q, u"19. Titanium"_q },
		{ u"20_abyssal_nebula"_q, u"20_abyssal_nebula.jpg"_q, u"20. Abyssal Amber Nebula"_q, u"20. Abyssal Nebula"_q },
	};
	return kList;
}

const std::vector<WallpaperOption> &AnimatedWallpapers() {
	static const auto kList = std::vector<WallpaperOption>{
		{ u"amber_matrix"_q, {}, u"Amber Matrix (падающие символы)"_q, u"Amber Matrix"_q },
		{ u"terminal_logs"_q, {}, u"Terminal Logs (бегущие логи)"_q, u"Terminal Logs"_q },
		{ u"hex_signal"_q, {}, u"Hex & Signal (осциллограф и hex)"_q, u"Hex & Signal"_q },
		{ u"floating_embers"_q, {}, u"Floating Embers (искры поверх обоев)"_q, u"Floating Embers"_q },
	};
	return kList;
}

QString StaticWallpaperTitle(const QString &id) {
	for (const auto &item : StaticWallpapers()) {
		if (item.id == id) {
			return item.title;
		}
	}
	return StaticWallpapers().front().title;
}

QString StaticWallpaperShortTitle(const QString &id) {
	for (const auto &item : StaticWallpapers()) {
		if (item.id == id) {
			return item.shortTitle;
		}
	}
	return StaticWallpapers().front().shortTitle;
}

QString AnimatedWallpaperTitle(const QString &id) {
	for (const auto &item : AnimatedWallpapers()) {
		if (item.id == id) {
			return item.title;
		}
	}
	return AnimatedWallpapers().front().title;
}

QString AnimatedWallpaperShortTitle(const QString &id) {
	for (const auto &item : AnimatedWallpapers()) {
		if (item.id == id) {
			return item.shortTitle;
		}
	}
	return AnimatedWallpapers().front().shortTitle;
}

QString BackgroundModeTitle(const QString &mode) {
	if (mode == u"animated"_q) {
		return u"Анимированный"_q;
	} else if (mode == u"live"_q) {
		return u"Живые видео (21)"_q;
	} else if (mode == u"static"_q) {
		return u"Статика (20)"_q;
	}
	return u"Тема Telegram"_q;
}

BackgroundEngine &BackgroundEngine::instance() {
	static BackgroundEngine instance;
	return instance;
}

BackgroundEngine::BackgroundEngine()
: _tickTimer([=] { onTick(); }) {
	Settings::instance().backgroundChanged(
	) | rpl::on_next([=] {
		onSettingsChanged();
	}, _lifetime);
	LiveWallpapers::RepaintRequests(
	) | rpl::on_next([=] {
		_repaintRequests.fire({});
	}, _lifetime);
}

rpl::producer<> BackgroundEngine::repaintRequests() const {
	return _repaintRequests.events();
}

void BackgroundEngine::onSettingsChanged() {
	_cachedScaled = QPixmap();
	_cachedScaledSize = QSize();
	_lastStepMs = 0;
	if (Settings::instance().bgMode() == u"animated"_q) {
		_lastPaintMs = crl::now();
		if (!_tickTimer.isActive()) {
			_tickTimer.callEach(kTickMs);
		}
	} else {
		_tickTimer.cancel();
	}
	_repaintRequests.fire({});
}

void BackgroundEngine::onTick() {
	if (Settings::instance().bgMode() != u"animated"_q) {
		_tickTimer.cancel();
		return;
	}
	if (crl::now() - _lastPaintMs > kIdleStopMs) {
		_tickTimer.cancel();
		return;
	}
	_repaintRequests.fire({});
}

QString BackgroundEngine::resolveStaticPath(const QString &id) const {
	auto filename = QString();
	for (const auto &item : StaticWallpapers()) {
		if (item.id == id) {
			filename = item.filename;
			break;
		}
	}
	if (filename.isEmpty()) {
		filename = StaticWallpapers().front().filename;
	}
	const auto appPath = QDir::cleanPath(
		QCoreApplication::applicationDirPath()
		+ u"/avntg_wallpapers/"_q
		+ filename);
	if (QFileInfo::exists(appPath)) {
		return appPath;
	}
	const auto workPath = QDir::cleanPath(
		cWorkingDir()
		+ u"/avntg_wallpapers/"_q
		+ filename);
	if (QFileInfo::exists(workPath)) {
		return workPath;
	}
	return {};
}

bool BackgroundEngine::paintStatic(
		QPainter &p,
		QSize fill,
		QRect clip,
		const QString &id) {
	if (fill.isEmpty()) {
		return false;
	}
	if (_cachedRawId != id || _cachedRaw.isNull()) {
		const auto path = resolveStaticPath(id);
		if (path.isEmpty()) {
			return false;
		}
		auto loaded = QImage(path);
		if (loaded.isNull()) {
			return false;
		}
		_cachedRawId = id;
		_cachedRaw = std::move(loaded);
		_cachedScaled = QPixmap();
		_cachedScaledSize = QSize();
	}
	const auto dpr = std::max(1, style::DevicePixelRatio());
	if (_cachedScaled.isNull()
		|| _cachedScaledId != id
		|| _cachedScaledSize != fill
		|| _cachedDpr != dpr) {
		const auto targetPx = fill * dpr;
		auto scaled = _cachedRaw.scaled(
			targetPx,
			Qt::KeepAspectRatioByExpanding,
			Qt::SmoothTransformation);
		const auto cropX = std::max(0, (scaled.width() - targetPx.width()) / 2);
		const auto cropY = std::max(0, (scaled.height() - targetPx.height()) / 2);
		auto cropped = scaled.copy(
			cropX,
			cropY,
			std::min(targetPx.width(), scaled.width()),
			std::min(targetPx.height(), scaled.height()));
		_cachedScaled = QPixmap::fromImage(std::move(cropped));
		_cachedScaled.setDevicePixelRatio(dpr);
		_cachedScaledId = id;
		_cachedScaledSize = fill;
		_cachedDpr = dpr;
	}
	const auto src = QRectF(
		clip.x() * dpr,
		clip.y() * dpr,
		clip.width() * dpr,
		clip.height() * dpr);
	p.drawPixmap(QRectF(clip), _cachedScaled, src);
	return true;
}

QImage BackgroundEngine::currentWallpaperImage() {
	const auto &settings = Settings::instance();
	if (settings.bgMode() == u"live"_q) {
		const auto frame = LiveWallpapers::CurrentFrame();
		if (!frame.isNull()) {
			return frame;
		}
	}
	const auto id = settings.bgStaticId();
	if (_cachedRawId != id || _cachedRaw.isNull()) {
		const auto path = resolveStaticPath(id);
		if (path.isEmpty()) {
			return {};
		}
		auto loaded = QImage(path);
		if (loaded.isNull()) {
			return {};
		}
		_cachedRawId = id;
		_cachedRaw = std::move(loaded);
		_cachedScaled = QPixmap();
		_cachedScaledSize = QSize();
	}
	return _cachedRaw;
}

void BackgroundEngine::trimMemory(bool aggressive) {
	_cachedScaled = QPixmap();
	_cachedScaledSize = QSize();
	_cachedScaledId.clear();
	if (aggressive) {
		_cachedRaw = QImage();
		_cachedRawId.clear();
	}
	LiveWallpapers::TrimMemory(aggressive);
}

bool BackgroundEngine::paint(
		QPainter &p,
		QSize fill,
		QRect clip,
		bool paused) {
	if (fill.isEmpty() || clip.isEmpty()) {
		return false;
	}
	const auto &settings = Settings::instance();
	const auto mode = settings.bgMode();
	if (mode == u"theme"_q) {
		return false;
	}
	if (mode == u"static"_q) {
		return paintStatic(p, fill, clip, settings.bgStaticId());
	}
	if (mode == u"live"_q) {
		if (LiveWallpapers::Paint(p, fill, clip, paused)) {
			return true;
		}
		return paintStatic(p, fill, clip, settings.bgStaticId());
	}
	if (mode != u"animated"_q) {
		return false;
	}

	const auto now = crl::now();
	_lastPaintMs = now;
	if (!paused) {
		if (_lastStepMs > 0) {
			const auto dt = std::clamp(
				(now - _lastStepMs) / 1000.0,
				0.0,
				kMaxDtSec);
			_animTimeSec += dt;
		}
		_lastStepMs = now;
		if (!_tickTimer.isActive()) {
			_tickTimer.callEach(kTickMs);
		}
	} else {
		_lastStepMs = 0;
	}

	p.save();
	p.setClipRect(clip, Qt::IntersectClip);
	const auto userScale = std::clamp(settings.bgAnimScale(), 75, 200) / 100.0;
	const auto autoBoost = std::clamp(
		std::min(fill.width(), fill.height()) / 720.0,
		1.0,
		1.55);
	const auto scale = userScale * autoBoost;
	const auto animId = settings.bgAnimatedId();
	if (animId == u"terminal_logs"_q) {
		paintTerminalLogs(p, fill, _animTimeSec, scale);
	} else if (animId == u"hex_signal"_q) {
		paintHexSignal(p, fill, _animTimeSec, scale);
	} else if (animId == u"floating_embers"_q) {
		paintFloatingEmbers(p, fill, clip, _animTimeSec, scale);
	} else {
		paintAmberMatrix(p, fill, _animTimeSec, scale);
	}
	p.restore();
	return true;
}

void BackgroundEngine::paintAmberMatrix(
		QPainter &p,
		QSize fill,
		float64 t,
		float64 scale) {
	const auto w = fill.width();
	const auto h = fill.height();
	auto grad = QLinearGradient(0, 0, 0, h);
	grad.setColorAt(0.0, QColor(7, 7, 10));
	grad.setColorAt(0.5, QColor(11, 9, 10));
	grad.setColorAt(1.0, QColor(13, 10, 9));
	p.fillRect(QRect(QPoint(), fill), grad);

	const auto fontPx = std::clamp(int(std::lround(18.0 * scale)), 12, 46);
	const auto colStep = std::max(20, int(std::lround(30.0 * scale)));
	const auto rowStep = std::max(16, int(std::lround(24.0 * scale)));
	const auto cols = std::max(1, (w + colStep - 1) / colStep);
	const auto speedBoost = std::sqrt(scale);
	p.setFont(MakeMonoFont(fontPx, true));

	for (auto c = 0; c < cols; ++c) {
		const auto seed = uint32(c * 2654435761U + 1013U);
		const auto x = c * colStep + 6;
		const auto edge = EdgeWeight((x + fontPx * 0.5) / std::max(1, w));
		const auto speed = (30.0 + HashUnit(seed + 1U) * 42.0) * speedBoost;
		const auto trail = 8 + int(HashUnit(seed + 2U) * 9.0);
		const auto cycleH = float64(h + trail * rowStep + 140);
		const auto headY = std::fmod(
			t * speed + HashUnit(seed + 3U) * cycleH,
			cycleH) - 40.0;

		for (auto i = 0; i < trail; ++i) {
			const auto y = int(headY - i * rowStep);
			if (y < -rowStep || y > h + rowStep) {
				continue;
			}
			const auto fade = 1.0 - (float64(i) / trail);
			const auto baseAlpha = (i == 0)
				? 195.0
				: (32.0 + fade * 88.0);
			const auto alpha = std::clamp(int(baseAlpha * edge), 10, 210);
			const auto color = (i == 0)
				? QColor(255, 186, 98, alpha)
				: QColor(245, 114, 24, alpha);
			const auto tick = uint32(t * 4.5 + i * 3 + c * 7);
			const auto glyphIdx = int(Hash32(seed + tick * 31U) % kMatrixGlyphCount);
			p.setPen(color);
			p.drawText(x, y, QString(QChar::fromLatin1(kMatrixGlyphs[glyphIdx])));
		}
	}
}

void BackgroundEngine::paintTerminalLogs(
		QPainter &p,
		QSize fill,
		float64 t,
		float64 scale) {
	const auto w = fill.width();
	const auto h = fill.height();
	p.fillRect(QRect(QPoint(), fill), QColor(8, 8, 11));
	const auto scanStep = std::max(3, int(std::lround(4.0 * scale)));
	p.setPen(QColor(255, 110, 24, 10));
	for (auto y = 0; y < h; y += scanStep) {
		p.drawLine(0, y, w, y);
	}

	const auto fontPx = std::clamp(int(std::lround(16.0 * scale)), 11, 40);
	const auto font = MakeMonoFont(fontPx, false);
	const auto boldFont = MakeMonoFont(fontPx, true);
	const auto metrics = QFontMetrics(font);
	const auto lineH = std::max(20, int(std::lround(29.0 * scale)));
	const auto marginX = std::max(16, int(std::lround(24.0 * scale)));
	const auto speed = 20.0 * std::sqrt(scale);
	const auto totalOffset = t * speed;
	const auto firstIdx = int(std::floor(totalOffset / lineH));
	const auto subY = std::fmod(totalOffset, float64(lineH));
	const auto visibleLines = h / lineH + 3;

	const auto totalSecBase = 3600 * 12 + int(t);
	for (auto i = 0; i < visibleLines; ++i) {
		const auto lineIdx = firstIdx + i;
		const auto y = int(i * lineH - subY) + fontPx + 4;
		if (y < -lineH || y > h + lineH) {
			continue;
		}
		const auto hVal = Hash32(uint32(lineIdx * 7919 + 42));
		const auto msg = QString::fromLatin1(kLogMessages[hVal % kLogMessages.size()]);
		const auto sec = (totalSecBase + lineIdx) % 86400;
		const auto hh = sec / 3600;
		const auto mm = (sec % 3600) / 60;
		const auto ss = sec % 60;
		const auto ts = u"%1:%2:%3  "_q
			.arg(hh, 2, 10, QChar('0'))
			.arg(mm, 2, 10, QChar('0'))
			.arg(ss, 2, 10, QChar('0'));
		const auto body = u"%1  #%2"_q
			.arg(msg)
			.arg(hVal & 0xFFFFU, 4, 16, QChar('0'));

		p.setFont(font);
		const auto tsW = metrics.horizontalAdvance(ts);
		p.setPen(QColor(198, 92, 26, 86));
		p.drawText(marginX, y, ts);

		const auto isAccent = (lineIdx % 3 == 0);
		p.setFont(isAccent ? boldFont : font);
		p.setPen(QColor(255, 132, 40, isAccent ? 132 : 96));
		p.drawText(marginX + tsW, y, body);

		const auto leftW = tsW + metrics.horizontalAdvance(body);
		const auto rightTag = u"0x%1  [%2]  %3"_q
			.arg(Hash32(hVal + 9U), 8, 16, QChar('0'))
			.arg((hVal % 2 == 0) ? u"OK"_q : u"RX"_q)
			.arg(int(12 + (hVal % 84)));
		const auto rightW = metrics.horizontalAdvance(rightTag);
		if (w > leftW + rightW + marginX * 3) {
			p.setFont(font);
			p.setPen(QColor(235, 110, 28, 76));
			p.drawText(w - rightW - marginX, y, rightTag);
		}
	}

	const auto blinkOn = (std::fmod(t, 1.0) < 0.55);
	const auto curW = std::max(7, int(std::lround(10.0 * scale)));
	const auto curH = std::max(11, int(std::lround(17.0 * scale)));
	if (blinkOn && h > curH + 16) {
		p.fillRect(
			marginX,
			h - curH - 12,
			curW,
			curH,
			QColor(255, 146, 52, 185));
	}

	auto veil = QRadialGradient(w * 0.5, h * 0.5, std::max(w, h) * 0.55);
	veil.setColorAt(0.0, QColor(8, 8, 11, 72));
	veil.setColorAt(0.6, QColor(8, 8, 11, 30));
	veil.setColorAt(1.0, QColor(8, 8, 11, 0));
	p.fillRect(QRect(QPoint(), fill), veil);
}

void BackgroundEngine::paintHexSignal(
		QPainter &p,
		QSize fill,
		float64 t,
		float64 scale) {
	const auto w = fill.width();
	const auto h = fill.height();
	p.fillRect(QRect(QPoint(), fill), QColor(7, 7, 10));

	const auto grid = std::max(36, int(std::lround(60.0 * scale)));
	p.setPen(QColor(255, 108, 22, 18));
	for (auto x = 0; x < w; x += grid) {
		p.drawLine(x, 0, x, h);
	}
	for (auto y = 0; y < h; y += grid) {
		p.drawLine(0, y, w, y);
	}

	const auto fontPx = std::clamp(int(std::lround(15.0 * scale)), 11, 38);
	const auto font = MakeMonoFont(fontPx, true);
	const auto metrics = QFontMetrics(font);
	const auto rowH = std::max(18, int(std::lround(26.0 * scale)));
	const auto marginY = std::max(48, int(std::lround(62.0 * scale)));
	const auto marginX = std::max(16, int(std::lround(20.0 * scale)));
	p.setFont(font);
	const auto scrollRows = t * 0.9;
	const auto baseRow = int(std::floor(scrollRows));
	const auto rowFrac = std::fmod(scrollRows, 1.0) * rowH;
	const auto rows = h / rowH + 2;
	const auto rightSampleW = metrics.horizontalAdvance(u"FF FF FF FF"_q);
	p.setPen(QColor(245, 118, 32, 102));
	for (auto r = 0; r < rows; ++r) {
		const auto y = int(r * rowH - rowFrac) + fontPx;
		if (y < marginY || y > h - marginY + rowH / 2) {
			continue;
		}
		const auto idx = uint32(baseRow + r);
		const auto hv = Hash32(idx * 131U + 17U);
		const auto leftHex = u"%1  %2 %3 %4 %5"_q
			.arg((idx * 16U) & 0xFFFFU, 4, 16, QChar('0'))
			.arg((hv >> 0) & 0xFFU, 2, 16, QChar('0'))
			.arg((hv >> 8) & 0xFFU, 2, 16, QChar('0'))
			.arg((hv >> 16) & 0xFFU, 2, 16, QChar('0'))
			.arg((hv >> 24) & 0xFFU, 2, 16, QChar('0'));
		p.drawText(marginX, y, leftHex.toUpper());
		if (w > rightSampleW * 3 + marginX * 3) {
			const auto hv2 = Hash32(hv ^ 0x9e3779b9U);
			const auto rightHex = u"%1 %2 %3 %4"_q
				.arg((hv2 >> 0) & 0xFFU, 2, 16, QChar('0'))
				.arg((hv2 >> 8) & 0xFFU, 2, 16, QChar('0'))
				.arg((hv2 >> 16) & 0xFFU, 2, 16, QChar('0'))
				.arg((hv2 >> 24) & 0xFFU, 2, 16, QChar('0'));
			p.drawText(w - rightSampleW - marginX, y, rightHex.toUpper());
		}
	}

	auto hq = PainterHighQualityEnabler(p);
	const auto drawWave = [&](float64 centerY, float64 phase, float64 amp) {
		auto path = QPainterPath();
		const auto step = std::max(4, w / 220);
		for (auto x = 0; x <= w; x += step) {
			const auto nx = x / std::max(1.0, float64(w));
			const auto env = 0.55 + 0.45 * std::sin(nx * 6.28318 * 3.0 + t * 0.9);
			const auto y = centerY
				+ (std::sin(nx * 28.0 - t * 2.6 + phase) * 0.65
					+ std::sin(nx * 63.0 + t * 1.9 + phase * 1.7) * 0.35)
					* amp * env;
			if (x == 0) {
				path.moveTo(x, y);
			} else {
				path.lineTo(x, y);
			}
		}
		p.setPen(QPen(QColor(255, 112, 22, 54), 4.8 * scale));
		p.drawPath(path);
		p.setPen(QPen(QColor(255, 168, 76, 185), 1.8 * scale));
		p.drawPath(path);
	};
	drawWave(marginY * 0.5, 0.0, 15.0 * scale);
	drawWave(h - marginY * 0.5, 1.8, 15.0 * scale);
}

void BackgroundEngine::paintFloatingEmbers(
		QPainter &p,
		QSize fill,
		QRect clip,
		float64 t,
		float64 scale) {
	const auto w = fill.width();
	const auto h = fill.height();
	if (!paintStatic(p, fill, clip, Settings::instance().bgStaticId())) {
		auto bg = QRadialGradient(w * 0.25, h * 0.85, std::max(w, h) * 0.85);
		bg.setColorAt(0.0, QColor(42, 18, 7));
		bg.setColorAt(0.45, QColor(14, 10, 11));
		bg.setColorAt(1.0, QColor(7, 7, 10));
		p.fillRect(QRect(QPoint(), fill), bg);
	}

	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	constexpr auto kMotes = 52;
	for (auto i = 0; i < kMotes; ++i) {
		const auto seed = uint32(i * 40503U + 911U);
		const auto baseX = HashUnit(seed + 1U) * w;
		const auto speed = (14.0 + HashUnit(seed + 2U) * 26.0) * std::sqrt(scale);
		const auto phaseY = HashUnit(seed + 3U) * (h + 60.0);
		const auto y = (h + 30.0) - std::fmod(t * speed + phaseY, h + 60.0);
		const auto swayAmp = (12.0 + HashUnit(seed + 4U) * 24.0) * scale;
		const auto swayFreq = 0.4 + HashUnit(seed + 5U) * 0.8;
		const auto x = baseX + std::sin(t * swayFreq + seed) * swayAmp;
		const auto ny = std::clamp(y / std::max(1.0, float64(h)), 0.0, 1.0);
		const auto lifeAlpha = std::sin(ny * 3.14159);
		const auto radius = (2.0 + HashUnit(seed + 6U) * 2.8) * scale;
		const auto haloAlpha = int(lifeAlpha * 82.0);
		const auto coreAlpha = int(lifeAlpha * 210.0);

		p.setBrush(QColor(255, 92, 16, haloAlpha));
		p.drawEllipse(QPointF(x, y), radius * 2.9, radius * 2.9);
		p.setBrush(QColor(255, 174, 78, coreAlpha));
		p.drawEllipse(QPointF(x, y), radius, radius);
	}
}

} // namespace AvnTg

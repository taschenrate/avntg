/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_live_wallpapers.h"

#include "avntg/avntg_logic.h"
#include "avntg/avntg_settings.h"
#include "crl/crl_on_main.h"
#include "rpl/event_stream.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QUrl>
#include <QtGui/QPainter>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtWidgets/QApplication>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
} // extern "C"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace AvnTg::LiveWallpapers {
namespace {

struct VideoItem {
	const char *name;
	const char *tag;
	const char *id;
};

constexpr std::array<VideoItem, kCount> kItems = {{
	{ "Неон I",          "Неон",     "35327" },
	{ "Неон II",         "Неон",     "18151" },
	{ "Неон III",        "Неон",     "35644" },
	{ "Неон IV",         "Неон",     "35338" },
	{ "Космос I",        "Космос",   "18791" },
	{ "Космос II",       "Космос",   "29351" },
	{ "Космос III",      "Космос",   "45020" },
	{ "Космос IV",       "Космос",   "14185" },
	{ "Абстракт I",      "Абстракт", "31497" },
	{ "Абстракт II",     "Абстракт", "31562" },
	{ "Абстракт III",    "Абстракт", "14165" },
	{ "Ночной дождь I",  "Дождь",    "25375" },
	{ "Ночной дождь II", "Дождь",    "6890" },
	{ "Ночной город",    "Ночь",     "30605" },
	{ "Ночные огни",     "Ночь",     "48525" },
	{ "Океан I",         "Океан",    "15209" },
	{ "Океан II",        "Океан",    "15169" },
	{ "Волны",           "Океан",    "44974" },
	{ "Прибой",          "Океан",    "9294" },
	{ "Зимний снег",     "Зима",     "28844" },
	{ "Огонь и искры",   "Огонь",    "45676" },
}};

constexpr auto kMaxVideoDecodeDim = 1280;
constexpr auto kMaxDownloadBytes = qint64(80) * 1024 * 1024;
constexpr auto kChunkBytes = qint64(64) * 1024;
constexpr auto kIdlePauseMs = crl::time(1500);
constexpr auto kTargetFrameMs = 42; // ~24 FPS

[[nodiscard]] QString CacheDir() {
	const auto dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
		+ u"/avntg_live_wallpapers"_q;
	QDir().mkpath(dir);
	return dir;
}

[[nodiscard]] QString VideoUrl(int index) {
	const auto id = QString::fromLatin1(kItems[index - 1].id);
	return u"https://assets.mixkit.co/videos/"_q + id + u"/"_q + id + u"-720.mp4"_q;
}

QNetworkAccessManager *SharedNam() {
	static QNetworkAccessManager *nam = new QNetworkAccessManager();
	return nam;
}

rpl::event_stream<> &RepaintStream() {
	static rpl::event_stream<> stream;
	return stream;
}

class DecoderSlot final {
public:
	explicit DecoderSlot(const QString &path)
	: _path(path) {
		_lastPaintMs.store(crl::now());
		_thread = std::thread([this] { run(); });
	}

	~DecoderSlot() {
		_stop.store(true);
		if (_thread.joinable()) {
			_thread.join();
		}
	}

	[[nodiscard]] const QString &path() const {
		return _path;
	}

	void touch(bool paused) {
		_lastPaintMs.store(crl::now());
		_paused.store(paused);
	}

	[[nodiscard]] QImage latestFrame() const {
		std::lock_guard lock(_frameMutex);
		return _frame;
	}

private:
	void run() {
		const auto utf8 = _path.toUtf8();
		AVFormatContext *fmt = nullptr;
		if (avformat_open_input(&fmt, utf8.constData(), nullptr, nullptr) < 0 || !fmt) {
			return;
		}
		struct Guard {
			AVFormatContext *fmt = nullptr;
			AVCodecContext *codec = nullptr;
			SwsContext *sws = nullptr;
			AVFrame *frame = nullptr;
			AVPacket *pkt = nullptr;
			~Guard() {
				if (pkt) av_packet_free(&pkt);
				if (frame) av_frame_free(&frame);
				if (sws) sws_freeContext(sws);
				if (codec) avcodec_free_context(&codec);
				if (fmt) avformat_close_input(&fmt);
			}
		} g;
		g.fmt = fmt;

		if (avformat_find_stream_info(fmt, nullptr) < 0) {
			return;
		}
		const AVCodec *decoder = nullptr;
		const auto streamIdx = av_find_best_stream(
			fmt,
			AVMEDIA_TYPE_VIDEO,
			-1,
			-1,
			&decoder,
			0);
		if (streamIdx < 0 || !decoder) {
			return;
		}
		g.codec = avcodec_alloc_context3(decoder);
		if (!g.codec
			|| avcodec_parameters_to_context(
				g.codec,
				fmt->streams[streamIdx]->codecpar) < 0
			|| avcodec_open2(g.codec, decoder, nullptr) < 0) {
			return;
		}
		g.frame = av_frame_alloc();
		g.pkt = av_packet_alloc();
		if (!g.frame || !g.pkt) {
			return;
		}

		while (!_stop.load()) {
			const auto idle = (crl::now() - _lastPaintMs.load()) > kIdlePauseMs;
			if (_paused.load() || idle) {
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}
			const auto readRes = av_read_frame(fmt, g.pkt);
			if (readRes < 0) {
				av_seek_frame(fmt, streamIdx, 0, AVSEEK_FLAG_BACKWARD);
				avcodec_flush_buffers(g.codec);
				continue;
			}
			if (g.pkt->stream_index != streamIdx) {
				av_packet_unref(g.pkt);
				continue;
			}
			const auto sendRes = avcodec_send_packet(g.codec, g.pkt);
			av_packet_unref(g.pkt);
			if (sendRes < 0 && sendRes != AVERROR(EAGAIN)) {
				continue;
			}
			while (!_stop.load() && avcodec_receive_frame(g.codec, g.frame) == 0) {
				const auto fw = g.frame->width;
				const auto fh = g.frame->height;
				const auto ffmt = AVPixelFormat(g.frame->format);
				if (fw <= 0 || fh <= 0 || ffmt == AV_PIX_FMT_NONE) {
					continue;
				}
				auto outW = fw;
				auto outH = fh;
				if (outW > kMaxVideoDecodeDim || outH > kMaxVideoDecodeDim) {
					const auto scale = double(kMaxVideoDecodeDim) / std::max(outW, outH);
					outW = std::max(2, int(std::round(outW * scale)) & ~1);
					outH = std::max(2, int(std::round(outH * scale)) & ~1);
				}
				g.sws = sws_getCachedContext(
					g.sws,
					fw,
					fh,
					ffmt,
					outW,
					outH,
					AV_PIX_FMT_BGRA,
					SWS_BILINEAR,
					nullptr,
					nullptr,
					nullptr);
				if (!g.sws) {
					return;
				}
				QImage img(outW, outH, QImage::Format_ARGB32_Premultiplied);
				uint8_t *dstData[4] = { img.bits(), nullptr, nullptr, nullptr };
				int dstLinesize[4] = { int(img.bytesPerLine()), 0, 0, 0 };
				sws_scale(
					g.sws,
					g.frame->data,
					g.frame->linesize,
					0,
					fh,
					dstData,
					dstLinesize);
				{
					std::lock_guard lock(_frameMutex);
					_frame = std::move(img);
				}
				crl::on_main([] {
					RepaintStream().fire({});
				});
				std::this_thread::sleep_for(std::chrono::milliseconds(kTargetFrameMs));
			}
		}
	}

	QString _path;
	std::atomic<bool> _stop = false;
	std::atomic<bool> _paused = false;
	std::atomic<crl::time> _lastPaintMs = 0;
	mutable std::mutex _frameMutex;
	QImage _frame;
	std::thread _thread;

};

struct EngineState {
	std::unique_ptr<DecoderSlot> slot;
	int downloadingId = 0;
};

EngineState &State() {
	static EngineState state;
	return state;
}

} // namespace

int Count() {
	return kCount;
}

QString Name(int index) {
	if (index <= 0 || index > kCount) {
		return u"Неон I"_q;
	}
	return QString::fromUtf8(kItems[index - 1].name);
}

QString Tag(int index) {
	if (index <= 0 || index > kCount) {
		return u"Неон"_q;
	}
	return QString::fromUtf8(kItems[index - 1].tag);
}

QString FullTitle(int index) {
	const auto i = ClampLiveWallpaperId(index);
	return u"%1. %2 [%3]"_q
		.arg(i, 2, 10, QChar('0'))
		.arg(Name(i))
		.arg(Tag(i));
}

QString CachedPath(int index) {
	const auto i = ClampLiveWallpaperId(index);
	const auto id = QString::fromLatin1(kItems[i - 1].id);
	const auto path = CacheDir() + u"/video_"_q + id + u".mp4"_q;
	if (QFile::exists(path) && QFileInfo(path).size() > 50000) {
		return path;
	}
	return {};
}

void DownloadVideo(int index, Fn<void(QString)> onDone) {
	const auto i = ClampLiveWallpaperId(index);
	const auto id = QString::fromLatin1(kItems[i - 1].id);
	const auto cachePath = CacheDir() + u"/video_"_q + id + u".mp4"_q;
	if (QFile::exists(cachePath) && QFileInfo(cachePath).size() > 50000) {
		if (onDone) {
			onDone(cachePath);
		}
		return;
	}
	static auto inFlight = std::map<int, std::vector<Fn<void(QString)>>>();
	auto &waiters = inFlight[i];
	const auto alreadyRunning = !waiters.empty();
	waiters.push_back(std::move(onDone));
	if (alreadyRunning) {
		return;
	}
	auto saveFile = std::make_shared<QSaveFile>(cachePath);
	if (!saveFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		auto callbacks = std::move(inFlight[i]);
		inFlight.erase(i);
		for (auto &cb : callbacks) {
			if (cb) {
				cb(QString());
			}
		}
		return;
	}
	auto totalBytes = std::make_shared<qint64>(0);
	auto writeError = std::make_shared<bool>(false);

	QNetworkRequest req(QUrl(VideoUrl(i)));
	req.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	req.setTransferTimeout(60000);
	req.setHeader(QNetworkRequest::UserAgentHeader, u"Mozilla/5.0 AvnTG/1.0"_q);
	const auto reply = SharedNam()->get(req);

	const auto drain = [=] {
		while (reply->bytesAvailable() > 0) {
			const auto chunk = reply->read(kChunkBytes);
			if (chunk.isEmpty()) {
				break;
			}
			*totalBytes += chunk.size();
			if (*totalBytes > kMaxDownloadBytes || saveFile->write(chunk) != chunk.size()) {
				*writeError = true;
				saveFile->cancelWriting();
				if (reply->isRunning()) {
					reply->abort();
				}
				return;
			}
		}
	};

	QObject::connect(reply, &QNetworkReply::readyRead, reply, [=] {
		if (*writeError) {
			return;
		}
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (status >= 400) {
			*writeError = true;
			reply->abort();
			return;
		}
		drain();
	});

	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		const auto err = reply->error();
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (err == QNetworkReply::NoError && !*writeError && status < 400) {
			drain();
		}
		QString savedPath;
		if (err == QNetworkReply::NoError
			&& status < 400
			&& !*writeError
			&& *totalBytes > 50000
			&& saveFile->commit()) {
			savedPath = cachePath;
		} else {
			saveFile->cancelWriting();
		}
		reply->deleteLater();
		auto callbacks = std::move(inFlight[i]);
		inFlight.erase(i);
		for (auto &cb : callbacks) {
			if (cb) {
				cb(savedPath);
			}
		}
	});
}

rpl::producer<> RepaintRequests() {
	return RepaintStream().events();
}

bool Paint(QPainter &p, QSize fill, QRect clip, bool paused) {
	if (fill.isEmpty() || clip.isEmpty()) {
		return false;
	}
	const auto liveId = Settings::instance().bgLiveId();
	const auto path = CachedPath(liveId);
	auto &state = State();
	if (path.isEmpty()) {
		if (state.downloadingId != liveId) {
			state.downloadingId = liveId;
			DownloadVideo(liveId, [liveId](QString saved) {
				if (State().downloadingId == liveId) {
					State().downloadingId = 0;
				}
				if (!saved.isEmpty()) {
					RepaintStream().fire({});
				}
			});
		}
		return false;
	}
	if (!state.slot || state.slot->path() != path) {
		state.slot = std::make_unique<DecoderSlot>(path);
	}
	const auto appActive = (QApplication::applicationState() == Qt::ApplicationActive);
	state.slot->touch(paused || !appActive);
	const auto frame = state.slot->latestFrame();
	if (frame.isNull()) {
		return false;
	}
	const auto target = QRectF(QPointF(0, 0), QSizeF(fill));
	const auto fw = qreal(frame.width());
	const auto fh = qreal(frame.height());
	const auto scale = std::max(target.width() / fw, target.height() / fh);
	const auto drawW = fw * scale;
	const auto drawH = fh * scale;
	const auto drawRect = QRectF(
		target.center().x() - drawW * 0.5,
		target.center().y() - drawH * 0.5,
		drawW,
		drawH);

	p.save();
	p.setClipRect(clip, Qt::IntersectClip);
	p.setRenderHint(QPainter::SmoothPixmapTransform, true);
	p.drawImage(drawRect, frame);
	p.fillRect(clip, QColor(10, 10, 14, 78));
	p.restore();
	return true;
}

QImage CurrentFrame() {
	auto &state = State();
	return state.slot ? state.slot->latestFrame() : QImage();
}

void TrimMemory(bool aggressive) {
	if (aggressive) {
		State().slot.reset();
	}
}

void Stop() {
	State().slot.reset();
}

} // namespace AvnTg::LiveWallpapers

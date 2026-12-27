/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_pdf_viewer.h"

#include "core/file_utilities.h"
#include "lang/lang_keys.h"
#include "ui/abstract_button.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/style/style_core.h"
#include "ui/ui_utility.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_window.h"

#include <QtCore/QDir>
#include <QtCore/QEvent>
#include <QtCore/QSizeF>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#ifdef Q_OS_WIN
#include "base/platform/win/base_windows_winrt.h"

#pragma warning(push)
#pragma warning(disable:4265)
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)
#endif // Q_OS_WIN

namespace AvnTg::PdfViewer {
namespace {

constexpr auto kMaxPages = 200;
constexpr auto kMaxCachedPages = 10;
constexpr auto kPrefetchMarginPages = 2;

struct Page {
	int index = 0;
	QImage image;

};

struct CachedPage {
	int index = 0;
	QImage image;
	uint64 lastUsed = 0;

};

#ifdef Q_OS_WIN
struct RenderSession : std::enable_shared_from_this<RenderSession> {
	using PdfDocument = winrt::Windows::Data::Pdf::PdfDocument;

	std::mutex mutex;
	bool cancelled = false;
	bool workerRunning = false;
	int targetWidth = 0;
	std::deque<int> pending;
	int activePage = -1;
	std::optional<PdfDocument> document;

	[[nodiscard]] bool isCancelled() {
		std::lock_guard lock(mutex);
		return cancelled;
	}

	void startLoad(
			const QString &path,
			int width,
			base::weak_qptr<Ui::GenericBox> guard,
			Fn<void(int count, std::vector<QSizeF> sizes)> onCounted) {
		{
			std::lock_guard lock(mutex);
			targetWidth = width;
		}
		crl::async([
				self = shared_from_this(),
				path,
				guard,
				onCounted = std::move(onCounted)]() mutable {
			base::WinRT::Try([] { winrt::init_apartment(); });
			using namespace winrt::Windows::Data::Pdf;
			using namespace winrt::Windows::Storage;
			const auto native = QDir::toNativeSeparators(path).toStdWString();
			auto doc = std::optional<PdfDocument>();
			base::WinRT::Try([&] {
				const auto file = StorageFile::GetFileFromPathAsync(
					winrt::hstring(native)).get();
				doc = PdfDocument::LoadFromFileAsync(file).get();
			});
			const auto count = doc
				? std::min(int(doc->PageCount()), kMaxPages)
				: 0;
			auto sizes = std::vector<QSizeF>(count, QSizeF(1., 1.414));
			for (auto i = 0; i < count; ++i) {
				if (self->isCancelled()) {
					doc.reset();
					return;
				}
				base::WinRT::Try([&] {
					const auto s = doc->GetPage(uint32_t(i)).Size();
					if (s.Width > 0 && s.Height > 0) {
						sizes[i] = QSizeF(s.Width, s.Height);
					}
				});
			}
			{
				std::lock_guard lock(self->mutex);
				if (self->cancelled) {
					doc.reset();
					return;
				}
				self->document = std::move(doc);
			}
			crl::on_main([
					guard,
					self,
					count,
					sizes = std::move(sizes),
					onCounted = std::move(onCounted)]() mutable {
				if (guard && !self->isCancelled()) {
					onCounted(count, std::move(sizes));
				}
			});
		});
	}

	void setPending(
			const std::vector<int> &pages,
			base::weak_qptr<Ui::GenericBox> guard,
			Fn<void(Page page)> onRendered) {
		auto launchWorker = false;
		{
			std::lock_guard lock(mutex);
			if (cancelled || !document.has_value()) {
				return;
			}
			pending.clear();
			for (const auto idx : pages) {
				if (idx != activePage) {
					pending.push_back(idx);
				}
			}
			if (!workerRunning && !pending.empty()) {
				workerRunning = true;
				launchWorker = true;
			}
		}
		if (!launchWorker) {
			return;
		}
		crl::async([
				self = shared_from_this(),
				guard,
				onRendered = std::move(onRendered)]() mutable {
			base::WinRT::Try([] { winrt::init_apartment(); });
			using namespace winrt::Windows::Data::Pdf;
			using namespace winrt::Windows::Storage::Streams;
			while (true) {
				auto idx = -1;
				auto width = 0;
				auto doc = std::optional<PdfDocument>();
				{
					std::lock_guard lock(self->mutex);
					if (self->cancelled || !self->document.has_value() || self->pending.empty()) {
						self->workerRunning = false;
						if (self->cancelled) {
							self->document.reset();
						}
						break;
					}
					idx = self->pending.front();
					self->pending.pop_front();
					self->activePage = idx;
					width = self->targetWidth;
					doc = self->document;
				}
				auto image = QImage();
				base::WinRT::Try([&] {
					const auto page = doc->GetPage(uint32_t(idx));
					auto stream = InMemoryRandomAccessStream();
					auto options = PdfPageRenderOptions();
					options.DestinationWidth(uint32_t(std::max(width, 1)));
					page.RenderToStreamAsync(stream, options).get();
					const auto size = uint32_t(stream.Size());
					auto reader = DataReader(stream.GetInputStreamAt(0));
					reader.LoadAsync(size).get();
					auto bytes = std::vector<uint8_t>(size);
					reader.ReadBytes(bytes);
					image = QImage::fromData(
						reinterpret_cast<const uchar*>(bytes.data()),
						int(bytes.size()));
				});
				doc.reset();
				auto aborted = false;
				{
					std::lock_guard lock(self->mutex);
					self->activePage = -1;
					aborted = self->cancelled;
				}
				if (!aborted && !image.isNull()) {
					crl::on_main([
							guard,
							self,
							idx,
							image = std::move(image),
							onRendered]() mutable {
						if (guard && !self->isCancelled()) {
							onRendered({ idx, std::move(image) });
						}
					});
				}
			}
		});
	}

	void cancel() {
		std::optional<PdfDocument> stale;
		{
			std::lock_guard lock(mutex);
			cancelled = true;
			pending.clear();
			if (!workerRunning && document.has_value()) {
				stale = std::move(document);
				document.reset();
			}
		}
		if (stale.has_value()) {
			crl::async([d = std::move(stale)]() mutable {
				base::WinRT::Try([] { winrt::init_apartment(); });
				d.reset();
			});
		}
	}

};
#endif // Q_OS_WIN

[[nodiscard]] QColor Mix(QColor a, QColor b, float64 k) {
	return QColor(
		anim::interpolate(a.red(), b.red(), k),
		anim::interpolate(a.green(), b.green(), k),
		anim::interpolate(a.blue(), b.blue(), k));
}

void SetupHoverRepaint(not_null<Ui::AbstractButton*> button) {
	button->setCursor(style::cur_pointer);
	button->events() | rpl::filter([](not_null<QEvent*> e) {
		return (e->type() == QEvent::Enter) || (e->type() == QEvent::Leave);
	}) | rpl::on_next([=] {
		crl::on_main(button, [=] { button->update(); });
	}, button->lifetime());
}

not_null<Ui::RpWidget*> AddPdfHeader(
		not_null<Ui::GenericBox*> box,
		const QString &title,
		rpl::producer<int> pages,
		Fn<void()> openExternal) {
	const auto header = box->setPinnedToTopContent(
		object_ptr<Ui::RpWidget>(box));
	header->resize(st::boxWideWidth * 3 / 2, 60);

	struct State {
		int pages = 0;

	};
	const auto state = header->lifetime().make_state<State>();
	std::move(pages) | rpl::on_next([=](int count) {
		state->pages = count;
		header->update();
	}, header->lifetime());

	const auto close = Ui::CreateChild<Ui::AbstractButton>(header);
	close->resize(34, 34);
	close->setAccessibleName(tr::lng_close(tr::now));
	close->setClickedCallback([=] { box->closeBox(); });
	SetupHoverRepaint(close);
	close->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(close);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(Mix(st::windowBg->c, st::windowFg->c, close->isOver() ? 0.16 : 0.08));
		p.drawEllipse(close->rect());
		auto pen = QPen(st::windowFg->c);
		pen.setWidthF(1.8);
		pen.setCapStyle(Qt::RoundCap);
		p.setPen(pen);
		const auto c = QRectF(close->rect()).center();
		p.drawLine(c + QPointF(-5, -5), c + QPointF(5, 5));
		p.drawLine(c + QPointF(5, -5), c + QPointF(-5, 5));
	}, close->lifetime());

	const auto open = Ui::CreateChild<Ui::AbstractButton>(header);
	const auto openText = u"Открыть"_q;
	const auto &openIcon = st::menuIconNewWindow;
	open->resize(14 + openIcon.width() + 6 + st::semiboldFont->width(openText) + 14, 34);
	open->setAccessibleName(openText);
	open->setClickedCallback(openExternal);
	SetupHoverRepaint(open);
	open->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(open);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		const auto accent = QColor(255, 107, 0);
		auto fill = accent;
		fill.setAlpha(open->isOver() ? 225 : 185);
		p.setBrush(fill);
		p.drawRoundedRect(open->rect(), 10, 10);
		openIcon.paint(p, 14, (open->height() - openIcon.height()) / 2, open->width(), Qt::white);
		p.setPen(Qt::white);
		p.setFont(st::semiboldFont);
		p.drawText(
			QRect(14 + openIcon.width() + 6, 0, open->width() - 28 - openIcon.width(), open->height()),
			Qt::AlignVCenter | Qt::AlignLeft,
			openText);
	}, open->lifetime());

	header->sizeValue() | rpl::on_next([=](QSize s) {
		close->move(s.width() - 14 - close->width(), (s.height() - close->height()) / 2);
		open->move(close->x() - 10 - open->width(), (s.height() - open->height()) / 2);
	}, header->lifetime());

	header->paintRequest() | rpl::on_next([=](QRect) {
		auto p = QPainter(header);
		p.fillRect(header->rect(), QColor(15, 14, 19));
		p.fillRect(QRect(0, header->height() - 1, header->width(), 1), QColor(255, 165, 100, 42));

		const auto textRight = open->x() - 12;
		const auto textWidth = std::max(40, textRight - 18);
		p.setPen(st::windowFg->c);
		p.setFont(st::semiboldFont);
		const auto elided = st::semiboldFont->elided(title, textWidth);
		p.drawText(QRect(18, 10, textWidth, 22), Qt::AlignVCenter | Qt::AlignLeft, elided);

		p.setPen(QColor(255, 165, 100));
		p.setFont(st::normalFont);
		const auto sub = (state->pages > 0)
			? u"%1 стр. • AvnGram PDF"_q.arg(state->pages)
			: u"Загрузка PDF..."_q;
		p.drawText(QRect(18, 32, textWidth, 18), Qt::AlignVCenter | Qt::AlignLeft, sub);
	}, header->lifetime());

	return header;
}

} // namespace

bool Supported() {
#ifdef Q_OS_WIN
	return base::WinRT::Supported();
#else
	return false;
#endif // Q_OS_WIN
}

void Show(
		not_null<Window::SessionController*> controller,
		const QString &path,
		const QString &title) {
#ifndef Q_OS_WIN
	File::Launch(path);
#else
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto boxWidth = std::min(760, st::boxWideWidth * 3 / 2);
		box->setWidth(boxWidth);
		box->setNoContentMargin(true);

		const auto pageCountStream = box->lifetime().make_state<rpl::event_stream<int>>();
		AddPdfHeader(
			box,
			title.isEmpty() ? u"Документ PDF"_q : title,
			pageCountStream->events(),
			[=] { File::Launch(path); });

		const auto container = box->verticalLayout();
		const auto status = box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(u"Рендер страниц PDF через Windows.Data.Pdf..."_q),
				st::boxLabel),
			QMargins(20, 18, 20, 18));

		struct ViewState {
			std::shared_ptr<RenderSession> session;
			std::vector<Ui::RpWidget*> pages;
			std::vector<CachedPage> cache;
			uint64 tick = 0;
			int firstVisible = 0;
			int lastVisible = 0;
			bool viewportQueued = false;
			bool closing = false;

		};
		const auto state = box->lifetime().make_state<ViewState>();
		state->session = std::make_shared<RenderSession>();

		const auto guard = base::make_weak(box.get());
		const auto pageMargins = QMargins(16, 10, 16, 10);
		const auto pageWidth = std::max(320, boxWidth - pageMargins.left() - pageMargins.right());
		const auto renderWidth = int(std::clamp(pageWidth * std::max(1, style::DevicePixelRatio()), 640, 2000));

		box->boxClosing() | rpl::on_next([=] {
			state->closing = true;
			if (state->session) {
				state->session->cancel();
			}
		}, box->lifetime());

		const auto findCached = [=](int index) -> const QImage* {
			for (auto &entry : state->cache) {
				if (entry.index == index) {
					entry.lastUsed = ++state->tick;
					return &entry.image;
				}
			}
			return nullptr;
		};

		const auto isCached = [=](int index) {
			for (const auto &entry : state->cache) {
				if (entry.index == index) {
					return true;
				}
			}
			return false;
		};

		const auto evictOne = [=](int firstKeep, int lastKeep) {
			auto victim = state->cache.end();
			for (auto it = state->cache.begin(); it != state->cache.end(); ++it) {
				if (it->index < firstKeep || it->index > lastKeep) {
					if (victim == state->cache.end() || it->lastUsed < victim->lastUsed) {
						victim = it;
					}
				}
			}
			if (victim == state->cache.end()) {
				victim = std::min_element(
					state->cache.begin(),
					state->cache.end(),
					[](const CachedPage &a, const CachedPage &b) {
						return a.lastUsed < b.lastUsed;
					});
			}
			if (victim != state->cache.end()) {
				state->cache.erase(victim);
			}
		};

		const auto insertCached = [=](int index, QImage image) {
			if (image.isNull()) {
				return;
			}
			const auto count = int(state->pages.size());
			const auto firstKeep = std::max(0, state->firstVisible - kPrefetchMarginPages);
			const auto lastKeep = std::min(count - 1, state->lastVisible + kPrefetchMarginPages);
			for (auto &entry : state->cache) {
				if (entry.index == index) {
					entry.image = std::move(image);
					entry.lastUsed = ++state->tick;
					return;
				}
			}
			while (int(state->cache.size()) >= kMaxCachedPages) {
				evictOne(firstKeep, lastKeep);
			}
			state->cache.push_back({ index, std::move(image), ++state->tick });
		};

		const auto onRendered = std::make_shared<Fn<void(Page)>>();
		const auto updateViewport = std::make_shared<Fn<void()>>();

		*onRendered = [=](Page page) {
			if (!guard
				|| state->closing
				|| page.index < 0
				|| page.index >= int(state->pages.size())
				|| page.image.isNull()) {
				return;
			}
			const auto widget = state->pages[page.index];
			const auto renderedH = std::max(
				1,
				pageWidth * page.image.height() / std::max(page.image.width(), 1));
			if (std::abs(widget->height() - renderedH) > 2) {
				widget->resize(pageWidth, renderedH);
			}
			insertCached(page.index, std::move(page.image));
			widget->update();
		};

		*updateViewport = [=] {
			state->viewportQueued = false;
			if (!guard || state->closing || state->pages.empty() || !state->session) {
				return;
			}
			const auto count = int(state->pages.size());
			const auto viewTop = box->scrollTop();
			const auto viewH = (box->scrollHeight() > 0) ? box->scrollHeight() : 800;
			const auto viewBottom = viewTop + viewH;

			auto firstVis = -1;
			auto lastVis = -1;
			for (auto i = 0; i != count; ++i) {
				const auto w = state->pages[i];
				const auto top = w->y();
				const auto bottom = top + std::max(w->height(), 1);
				if (bottom >= viewTop && top <= viewBottom) {
					if (firstVis < 0) {
						firstVis = i;
					}
					lastVis = i;
				}
			}
			if (firstVis < 0) {
				firstVis = 0;
				lastVis = std::min(count - 1, 1);
			}
			state->firstVisible = firstVis;
			state->lastVisible = lastVis;

			const auto firstKeep = std::max(0, firstVis - kPrefetchMarginPages);
			const auto lastKeep = std::min(count - 1, lastVis + kPrefetchMarginPages);
			while (int(state->cache.size()) > kMaxCachedPages) {
				evictOne(firstKeep, lastKeep);
			}

			std::vector<int> missing;
			for (auto i = firstKeep; i <= lastKeep; ++i) {
				if (!isCached(i)) {
					missing.push_back(i);
				}
			}
			if (!missing.empty()) {
				state->session->setPending(missing, guard, *onRendered);
			}
		};

		box->scrolls() | rpl::on_next([=] {
			if (!state->viewportQueued) {
				state->viewportQueued = true;
				crl::on_main(box, [=] { (*updateViewport)(); });
			}
		}, box->lifetime());

		state->session->startLoad(
			path,
			renderWidth,
			guard,
			[=](int count, std::vector<QSizeF> sizes) {
				if (!guard || state->closing) {
					return;
				}
				if (count <= 0) {
					status->setText(u"Не удалось открыть PDF встроенным просмотрщиком. Нажмите «Открыть» в шапке."_q);
					pageCountStream->fire(0);
					return;
				}
				status->hide();
				pageCountStream->fire_copy(count);
				for (auto i = 0; i < count; ++i) {
					const auto aspect = (sizes[i].width() > 0)
						? (sizes[i].height() / sizes[i].width())
						: 1.414;
					const auto h = std::max(120, int(std::round(pageWidth * aspect)));
					const auto w = container->add(
						object_ptr<Ui::RpWidget>(container),
						pageMargins);
					w->resize(pageWidth, h);
					w->show();
					w->paintRequest() | rpl::on_next([=](QRect) {
						auto p = QPainter(w);
						auto hq = PainterHighQualityEnabler(p);
						QPainterPath clip;
						clip.addRoundedRect(w->rect(), 8, 8);
						p.setClipPath(clip);
						if (const auto img = findCached(i)) {
							p.setRenderHint(QPainter::SmoothPixmapTransform, true);
							p.drawImage(w->rect(), *img);
						} else {
							p.fillRect(w->rect(), QColor(24, 23, 29));
							p.setPen(QColor(255, 165, 100, 140));
							p.setFont(st::normalFont);
							p.drawText(
								w->rect(),
								Qt::AlignCenter,
								u"Страница %1..."_q.arg(i + 1));
						}
					}, w->lifetime());
					state->pages.push_back(w);
				}
				container->resizeToWidth(boxWidth);
				crl::on_main(box, [=] { (*updateViewport)(); });
			});
	}));
#endif // Q_OS_WIN
}

} // namespace AvnTg::PdfViewer

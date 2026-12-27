/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_typing_anim.h"

#include "avntg/avntg_settings.h"
#include "settings/settings_common.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QLinearGradient>
#include <QtGui/QRadialGradient>
#include <QtGui/QTextCursor>
#include <QtWidgets/QApplication>
#include <QtWidgets/QTextEdit>

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace AvnTg::TypingAnim {
namespace {

constexpr auto kStylePulse = 0;
constexpr auto kStyleBounce = 1;
constexpr auto kStyleGlow = 2;
constexpr auto kStyleSparks = 3;
constexpr auto kStyleRipple = 4;
constexpr auto kStyleTypewriter = 5;
constexpr auto kStyleCount = 6;

constexpr auto kColorAccent = 0;
constexpr auto kColorRainbow = 1;
constexpr auto kColorCyan = 2;
constexpr auto kColorRose = 3;
constexpr auto kColorMono = 4;

[[nodiscard]] QColor AvnAccent() {
	return QColor(255, 107, 0);
}

[[nodiscard]] QColor Blend(const QColor &a, const QColor &b, float k) {
	return QColor(
		int(a.red() + (b.red() - a.red()) * k),
		int(a.green() + (b.green() - a.green()) * k),
		int(a.blue() + (b.blue() - a.blue()) * k));
}

[[nodiscard]] QString StyleName(int style) {
	switch (style) {
	case kStylePulse: return u"Пульс"_q;
	case kStyleBounce: return u"Прыжок"_q;
	case kStyleGlow: return u"Свечение"_q;
	case kStyleSparks: return u"Искры"_q;
	case kStyleRipple: return u"Волна"_q;
	case kStyleTypewriter: return u"Печатная машинка"_q;
	}
	return u"Искры"_q;
}

[[nodiscard]] QString ColorModeName(int mode) {
	switch (mode) {
	case kColorAccent: return u"Акцент AvnGram (#ff6b00)"_q;
	case kColorRainbow: return u"Радуга"_q;
	case kColorCyan: return u"Неон Cyan"_q;
	case kColorRose: return u"Розовый"_q;
	case kColorMono: return u"Монохром"_q;
	}
	return u"Акцент AvnGram (#ff6b00)"_q;
}

[[nodiscard]] QColor ResolveColor(int mode, float huePhase, bool erase) {
	QColor base;
	switch (mode) {
	case kColorRainbow:
		base = QColor::fromHslF(std::fmod(huePhase, 1.f), 0.78, 0.62);
		break;
	case kColorCyan:
		base = QColor(56, 189, 248);
		break;
	case kColorRose:
		base = QColor(251, 113, 133);
		break;
	case kColorMono:
		base = Window::Theme::IsNightMode()
			? QColor(245, 245, 250)
			: QColor(32, 34, 42);
		break;
	case kColorAccent:
	default:
		base = AvnAccent();
		break;
	}
	if (erase && mode == kColorAccent) {
		return Blend(base, QColor(244, 114, 146), 0.38f);
	}
	return base;
}

class TypingOverlay final : public Ui::RpWidget {
public:
	TypingOverlay(QWidget *parent, not_null<Ui::InputField*> field)
	: RpWidget(parent)
	, _field(field)
	, _edit(field->rawTextEdit())
	, _lastPlainText(_edit->toPlainText())
	, _rng(std::random_device{}()) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setAttribute(Qt::WA_TranslucentBackground);

		const auto vp = _edit->viewport();
		setGeometry(vp->rect());
		raise();
		show();

		vp->installEventFilter(this);
		_edit->installEventFilter(this);

		_timer.setInterval(16);
		_timer.setTimerType(Qt::CoarseTimer);
		QObject::connect(&_timer, &QTimer::timeout, this, [=] {
			onTick();
		});
		if (const auto guiApp = qobject_cast<QGuiApplication*>(QApplication::instance())) {
			QObject::connect(
				guiApp,
				&QGuiApplication::applicationStateChanged,
				this,
				[=](Qt::ApplicationState state) {
					if (state == Qt::ApplicationActive) {
						if (_focused && Enabled() && SmoothCaret() && isVisible()) {
							startTicking();
						}
					} else {
						_timer.stop();
						_lastNs = 0;
					}
				});
		}

		QObject::connect(
			_edit->document(),
			&QTextDocument::contentsChange,
			this,
			[=](int position, int charsRemoved, int charsAdded) {
				if (!Enabled() || !_edit) {
					return;
				}
				const auto currentPlain = _edit->toPlainText();
				if (currentPlain == _lastPlainText) {
					return;
				}
				const auto prevLen = int(_lastPlainText.size());
				const auto curLen = int(currentPlain.size());
				_lastPlainText = currentPlain;
				const auto delta = curLen - prevLen;
				if (delta > 0 && delta <= 6) {
					QTimer::singleShot(0, this, [=] {
						if (!Enabled() || !_edit) {
							return;
						}
						spawnForInsertionPostLayout(delta);
						syncCaretTarget(false);
					});
				} else if (delta < 0 && -delta <= 12 && EraseEnabled()) {
					QTimer::singleShot(0, this, [=] {
						if (!Enabled() || !_edit) {
							return;
						}
						spawnForErasePostLayout();
						syncCaretTarget(false);
					});
				} else {
					QTimer::singleShot(0, this, [=] {
						if (Enabled() && _edit) {
							syncCaretTarget(false);
						}
					});
				}
			});

		_field->focusedChanges(
		) | rpl::on_next([=](bool focused) {
			_focused = focused;
			if (focused) {
				syncCaretTarget(true);
				_blinkClock = 0.f;
				if (Enabled() && SmoothCaret()) {
					startTicking();
				}
			} else {
				update();
			}
		}, lifetime());

		QObject::connect(
			_edit.data(),
			&QTextEdit::cursorPositionChanged,
			this,
			[=] {
				if (Enabled()) {
					syncCaretTarget(false);
				}
			});

		Settings::instance().typingAnimChanged(
		) | rpl::on_next([=] {
			if (!Enabled()) {
				_glyphs.clear();
				_sparks.clear();
				_timer.stop();
			} else if (_focused && SmoothCaret()) {
				syncCaretTarget(true);
				startTicking();
			}
			update();
		}, lifetime());
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (!_edit) {
			return RpWidget::eventFilter(watched, event);
		}
		if (watched == _edit->viewport()
			&& (event->type() == QEvent::Resize
				|| event->type() == QEvent::Move)) {
			setGeometry(_edit->viewport()->rect());
			raise();
		} else if (watched == _edit
			&& (event->type() == QEvent::KeyPress
				|| event->type() == QEvent::MouseButtonPress)) {
			if (Enabled()) {
				_prevCaretRect = _edit->cursorRect();
				_blinkClock = 0.f;
				syncCaretTarget(false);
			}
		}
		return RpWidget::eventFilter(watched, event);
	}

	void paintEvent(QPaintEvent *e) override {
		if (!Enabled() || !_edit) {
			return;
		}
		QPainter p(this);
		auto hq = PainterHighQualityEnabler(p);

		const auto intensity = Intensity() / 100.f;
		const auto sizeMul = EffectSize() / 100.f;
		const auto caretColor = ResolveColor(ColorMode(), _hueClock, false);

		for (const auto &g : _glyphs) {
			const auto t = std::clamp(g.age / std::max(0.05f, g.duration), 0.f, 1.f);
			const auto easeOut = 1.f - std::pow(1.f - t, 3.f);
			const auto fade = 1.f - t;
			const auto color = g.color;

			if (g.style == kStylePulse) {
				if (!g.erase) {
					const auto maxR = (15.f * sizeMul) * (0.75f + 0.25f * intensity);
					const auto r1 = 3.f + maxR * easeOut;
					const auto r2 = 2.f + maxR * 0.65f * std::clamp(t * 1.25f, 0.f, 1.f);

					QRadialGradient bloom(g.center, r1);
					auto b0 = color;
					b0.setAlphaF(std::clamp(0.28f * fade * intensity, 0.f, 0.6f));
					auto b1 = color;
					b1.setAlphaF(0.0);
					bloom.setColorAt(0.0, b0);
					bloom.setColorAt(1.0, b1);
					p.setPen(Qt::NoPen);
					p.setBrush(bloom);
					p.drawEllipse(g.center, r1, r1);

					auto ring1 = color;
					ring1.setAlphaF(std::clamp(0.55f * fade * intensity, 0.f, 0.85f));
					p.setPen(QPen(ring1, 1.8f));
					p.setBrush(Qt::NoBrush);
					p.drawEllipse(g.center, r1, r1);

					auto ring2 = color.lighter(125);
					ring2.setAlphaF(std::clamp(0.35f * (1.f - std::clamp(t * 1.2f, 0.f, 1.f)) * intensity, 0.f, 0.7f));
					p.setPen(QPen(ring2, 1.2f));
					p.drawEllipse(g.center, r2, r2);
				} else {
					const auto r = std::max(1.5f, (13.f * sizeMul) * (1.f - easeOut));
					auto ring = color;
					ring.setAlphaF(std::clamp(0.52f * fade * intensity, 0.f, 0.8f));
					p.setPen(QPen(ring, 1.6f));
					p.setBrush(Qt::NoBrush);
					p.drawEllipse(g.center, r, r);

					auto mist = color;
					mist.setAlphaF(std::clamp(0.18f * fade * intensity, 0.f, 0.45f));
					p.setPen(Qt::NoPen);
					p.setBrush(mist);
					p.drawEllipse(g.center, r * 0.7f, r * 0.7f);
				}
			} else if (g.style == kStyleBounce) {
				if (!g.erase) {
					const auto spring = std::sin(t * 3.14159f);
					const auto scale = 1.f + 0.36f * spring * intensity * sizeMul;
					const auto liftY = -3.5f * spring * intensity * sizeMul;
					const auto pill = QRectF(
						g.rect.left() - 2.0 * sizeMul,
						g.rect.top() + liftY,
						std::max(10.0, g.rect.width() + 4.0 * sizeMul),
						g.rect.height());

					auto bg = color;
					bg.setAlphaF(std::clamp(0.24f * fade * intensity, 0.f, 0.55f));
					p.setPen(Qt::NoPen);
					p.setBrush(bg);
					p.drawRoundedRect(pill, 6.0, 6.0);

					if (!g.text.isEmpty()) {
						p.save();
						p.translate(g.center.x(), g.center.y() + liftY);
						p.scale(scale, scale);
						auto tc = color;
						tc.setAlphaF(std::clamp(0.75f * fade * intensity, 0.f, 0.95f));
						p.setPen(tc);
						p.setFont(_edit->font());
						p.drawText(QRectF(-18, -18, 36, 36), Qt::AlignCenter, g.text);
						p.restore();
					}
				} else {
					const auto dropY = 7.f * easeOut * intensity * sizeMul;
					const auto scale = std::max(0.35f, 1.f - 0.65f * easeOut);
					const auto w = std::max(6.0, g.rect.width() * scale);
					const auto h = std::max(6.0, g.rect.height() * scale);
					const auto pill = QRectF(
						g.center.x() - w * 0.5,
						g.center.y() - h * 0.5 + dropY,
						w,
						h);
					auto bg = color;
					bg.setAlphaF(std::clamp(0.28f * fade * intensity, 0.f, 0.6f));
					p.setPen(Qt::NoPen);
					p.setBrush(bg);
					p.drawRoundedRect(pill, 5.0, 5.0);
				}
			} else if (g.style == kStyleGlow) {
				const auto radius = (18.f * sizeMul) * (0.65f + 0.5f * easeOut) * (0.7f + 0.3f * intensity);
				QRadialGradient grad(g.center, radius);
				auto c0 = color;
				c0.setAlphaF(std::clamp((g.erase ? 0.42f : 0.52f) * fade * intensity, 0.f, 0.85f));
				auto c1 = color;
				c1.setAlphaF(std::clamp(0.16f * fade * intensity, 0.f, 0.35f));
				auto c2 = color;
				c2.setAlphaF(0.0);
				grad.setColorAt(0.0, c0);
				grad.setColorAt(0.45, c1);
				grad.setColorAt(1.0, c2);
				p.setPen(Qt::NoPen);
				p.setBrush(grad);
				p.drawEllipse(g.center, radius, radius);
			} else if (g.style == kStyleRipple) {
				const auto span = std::max(14.0, g.rect.width() + 14.0 * sizeMul);
				const auto curW = g.erase ? span * (1.f - easeOut) : span * easeOut;
				const auto waveRect = QRectF(
					g.center.x() - curW * 0.5,
					g.rect.top() + 1.0,
					curW,
					g.rect.height() - 2.0);
				QLinearGradient lg(waveRect.topLeft(), waveRect.topRight());
				auto edge = color;
				edge.setAlphaF(0.0);
				auto mid = color;
				mid.setAlphaF(std::clamp(0.32f * fade * intensity, 0.f, 0.65f));
				lg.setColorAt(0.0, edge);
				lg.setColorAt(0.5, mid);
				lg.setColorAt(1.0, edge);
				p.setPen(Qt::NoPen);
				p.setBrush(lg);
				p.drawRoundedRect(waveRect, 5.0, 5.0);

				auto lineC = color;
				lineC.setAlphaF(std::clamp(0.7f * fade * intensity, 0.f, 0.95f));
				p.setPen(QPen(lineC, 2.0, Qt::SolidLine, Qt::RoundCap));
				const auto y = g.rect.bottom() - 1.0;
				p.drawLine(
					QPointF(g.center.x() - curW * 0.4, y),
					QPointF(g.center.x() + curW * 0.4, y));
			} else if (g.style == kStyleTypewriter) {
				if (!g.erase) {
					const auto barH = (g.rect.height() + 4.0) * (0.6f + 0.4f * (1.f - t));
					const auto bar = QRectF(
						g.center.x() - 1.5 * sizeMul,
						g.center.y() - barH * 0.5,
						3.0 * sizeMul,
						barH);
					auto c = color;
					c.setAlphaF(std::clamp(0.75f * fade * intensity, 0.f, 0.95f));
					p.setPen(Qt::NoPen);
					p.setBrush(c);
					p.drawRoundedRect(bar, 1.5, 1.5);
				} else {
					const auto w = std::max(8.0, g.rect.width() + 6.0) * sizeMul * (1.f - 0.35f * easeOut);
					auto c = color;
					c.setAlphaF(std::clamp(0.72f * fade * intensity, 0.f, 0.9f));
					p.setPen(QPen(c, 2.0, Qt::SolidLine, Qt::RoundCap));
					p.drawLine(
						QPointF(g.center.x() - w * 0.5, g.center.y()),
						QPointF(g.center.x() + w * 0.5, g.center.y()));
				}
			}
		}

		for (const auto &s : _sparks) {
			const auto t = std::clamp(s.age / std::max(0.05f, s.life), 0.f, 1.f);
			const auto alpha = std::clamp((1.f - t) * 0.92f * intensity, 0.f, 1.f);
			auto c = s.color;
			c.setAlphaF(alpha);
			const auto sz = s.size * sizeMul * (1.f - 0.5f * t);

			auto halo = s.color;
			halo.setAlphaF(alpha * 0.32f);
			p.setPen(Qt::NoPen);
			p.setBrush(halo);
			p.drawEllipse(QPointF(s.x, s.y), sz * 1.9f, sz * 1.9f);

			p.setBrush(c);
			p.drawEllipse(QPointF(s.x, s.y), sz, sz);
		}

		if (SmoothCaret() && _focused && _hasCaret) {
			const auto moving = (std::hypot(
				_caretTarget.x() - _caretCur.x(),
				_caretTarget.y() - _caretCur.y()) > 0.6f);
			const auto blink = moving
				? 1.f
				: (0.5f + 0.5f * std::cos(_blinkClock * 5.8f));
			const auto alpha = std::clamp(0.28f + 0.72f * blink, 0.f, 1.f);

			const auto caretRect = QRectF(
				_caretCur.x() - 1.0,
				_caretCur.y() + 1.0,
				2.4,
				std::max(12.0, double(_caretH) - 2.0));

			auto glow = caretColor;
			glow.setAlphaF(std::clamp(0.30f * alpha * intensity, 0.f, 0.55f));
			p.setPen(Qt::NoPen);
			p.setBrush(glow);
			p.drawRoundedRect(caretRect.adjusted(-2.5, -1.5, 2.5, 1.5), 3.5, 3.5);

			auto bar = caretColor;
			bar.setAlphaF(alpha);
			p.setBrush(bar);
			p.drawRoundedRect(caretRect, 1.2, 1.2);
		}
	}

private:
	struct GlyphAnim {
		QRectF rect;
		QPointF center;
		QString text;
		QColor color;
		int style = kStylePulse;
		bool erase = false;
		float age = 0.f;
		float duration = 0.28f;

	};

	struct Spark {
		float x = 0.f;
		float y = 0.f;
		float vx = 0.f;
		float vy = 0.f;
		float gravity = 180.f;
		float size = 2.4f;
		float age = 0.f;
		float life = 0.35f;
		QColor color;

	};

	void startTicking() {
		if (_timer.interval() != 16) {
			_timer.setInterval(16);
		}
		if (!_timer.isActive()) {
			_elapsed.restart();
			_lastNs = 0;
			_timer.start();
		}
	}

	void syncCaretTarget(bool snap) {
		if (!_edit) {
			return;
		}
		const auto cursor = _edit->textCursor();
		const auto cr = _edit->cursorRect(cursor);
		if (cursor.position() > 0
			&& cr.left() <= 1
			&& cr.top() == 0
			&& _hasCaret
			&& _caretTarget.x() > 16.0) {
			if (!_caretRetryPending) {
				_caretRetryPending = true;
				QTimer::singleShot(0, this, [=] {
					_caretRetryPending = false;
					if (Enabled() && _edit) {
						syncCaretTarget(false);
					}
				});
			}
			return;
		}
		_caretTarget = QPointF(cr.left() + 1.0, cr.top());
		_caretH = std::max(14.f, float(cr.height()));
		if (!_hasCaret || snap) {
			_caretCur = _caretTarget;
			_hasCaret = true;
		}
		_prevCaretRect = cr;
		if (SmoothCaret() && _focused) {
			startTicking();
		}
	}

	void emitEffect(const QRectF &rect, const QString &text, bool erase) {
		const auto style = Style();
		const auto speedMul = std::clamp(Speed() / 100.f, 0.5f, 2.0f);
		const auto intensity = std::clamp(Intensity() / 100.f, 0.3f, 1.5f);
		_hueClock += 0.06f;
		const auto color = ResolveColor(ColorMode(), _hueClock, erase);
		const auto center = rect.center();

		if (style == kStyleSparks) {
			const auto lighter = color.lighter(135);
			const auto count = std::clamp(
				int(std::round((erase ? 5 : 7) * intensity)),
				3,
				11);
			std::uniform_real_distribution<float> angDist(
				erase ? 0.4f : -2.75f,
				erase ? 2.7f : -0.40f);
			std::uniform_real_distribution<float> spdDist(
				erase ? 22.f : 42.f,
				erase ? 64.f : 108.f);
			std::uniform_real_distribution<float> szDist(1.6f, 3.1f);
			for (auto i = 0; i < count; ++i) {
				const auto a = angDist(_rng);
				const auto sp = spdDist(_rng) * (0.7f + 0.3f * intensity);
				Spark s;
				s.x = float(center.x());
				s.y = float(center.y());
				s.vx = std::cos(a) * sp;
				s.vy = std::sin(a) * sp;
				s.gravity = erase ? 95.f : 190.f;
				s.size = szDist(_rng);
				s.life = (0.30f + 0.14f * (i % 3)) / speedMul;
				s.color = (i % 2 == 0) ? color : lighter;
				_sparks.push_back(s);
			}
			if (_sparks.size() > 84) {
				_sparks.erase(_sparks.begin(), _sparks.begin() + (_sparks.size() - 84));
			}
		} else {
			GlyphAnim g;
			g.rect = rect;
			g.center = center;
			g.text = text;
			g.color = color;
			g.style = style;
			g.erase = erase;
			g.duration = ((style == kStyleGlow || style == kStylePulse) ? 0.34f : 0.27f) / speedMul;
			_glyphs.push_back(std::move(g));
			if (_glyphs.size() > 28) {
				_glyphs.erase(_glyphs.begin());
			}
		}

		_blinkClock = 0.f;
		startTicking();
	}

	void spawnForInsertionPostLayout(int added) {
		if (!_edit || !_field) {
			return;
		}
		const auto doc = _edit->document();
		if (!doc) {
			return;
		}
		const auto maxPos = std::max(0, doc->characterCount() - 1);
		const auto liveCursor = _edit->textCursor();
		const auto endPos = std::clamp(liveCursor.position(), 0, maxPos);
		const auto startPos = std::clamp(endPos - added, 0, maxPos);

		auto r2 = _edit->cursorRect(liveCursor);
		if (endPos > 0 && r2.left() <= 1 && r2.top() == 0 && _hasCaret && _caretTarget.x() > 16.0) {
			r2 = QRect(int(_caretTarget.x()), int(_caretTarget.y()), 2, int(_caretH));
		}
		QTextCursor cStart(doc);
		cStart.setPosition(startPos);
		auto r1 = _edit->cursorRect(cStart);
		if (startPos > 0 && r1.left() <= 1 && r1.top() == 0) {
			r1 = r2;
		}

		const auto sameLine = (std::abs(r1.top() - r2.top()) < 4);
		const auto left = sameLine ? std::min(r1.left(), r2.left()) : std::max(0, r2.left() - 10);
		const auto right = sameLine ? std::max(r1.right(), r2.right()) : r2.right();
		const auto rect = QRectF(left, r2.top(), std::max(8, right - left), std::max(14, r2.height()));

		QString inserted;
		if (added == 1) {
			QTextCursor sel(doc);
			sel.setPosition(startPos);
			sel.setPosition(endPos, QTextCursor::KeepAnchor);
			inserted = sel.selectedText().trimmed();
		}
		emitEffect(rect, inserted, false);
	}

	void spawnForErasePostLayout() {
		if (!_edit || !_field) {
			return;
		}
		const auto cursor = _edit->textCursor();
		auto rNow = _edit->cursorRect(cursor);
		if (cursor.position() > 0 && rNow.left() <= 1 && rNow.top() == 0 && _hasCaret && _caretTarget.x() > 16.0) {
			rNow = QRect(int(_caretTarget.x()), int(_caretTarget.y()), 2, int(_caretH));
		}

		QRectF rect;
		if (_prevCaretRect.isValid()
			&& std::abs(_prevCaretRect.top() - rNow.top()) < 6
			&& _prevCaretRect.left() > rNow.left()) {
			const auto w = std::clamp(_prevCaretRect.left() - rNow.left(), 8, 44);
			rect = QRectF(rNow.left(), rNow.top(), w, std::max(14, rNow.height()));
		} else {
			rect = QRectF(rNow.left() + 2, rNow.top(), 10, std::max(14, rNow.height()));
		}
		emitEffect(rect, QString(), true);
	}

	void onTick() {
		const auto nowNs = _elapsed.nsecsElapsed();
		const auto dt = (_lastNs > 0)
			? std::clamp(float(nowNs - _lastNs) / 1e9f, 0.001f, 0.05f)
			: 0.016f;
		_lastNs = nowNs;

		for (auto &g : _glyphs) {
			g.age += dt;
		}
		_glyphs.erase(
			std::remove_if(_glyphs.begin(), _glyphs.end(), [](const GlyphAnim &g) {
				return g.age >= g.duration;
			}),
			_glyphs.end());

		for (auto &s : _sparks) {
			s.age += dt;
			s.x += s.vx * dt;
			s.y += s.vy * dt;
			s.vy += s.gravity * dt;
		}
		_sparks.erase(
			std::remove_if(_sparks.begin(), _sparks.end(), [](const Spark &s) {
				return s.age >= s.life;
			}),
			_sparks.end());

		const auto speedMul = std::clamp(Speed() / 100.f, 0.5f, 2.0f);
		const auto follow = 1.f - std::exp(-22.f * speedMul * dt);
		_caretCur.setX(_caretCur.x() + (_caretTarget.x() - _caretCur.x()) * follow);
		_caretCur.setY(_caretCur.y() + (_caretTarget.y() - _caretCur.y()) * follow);
		_blinkClock += dt;

		const auto appActive = (QApplication::applicationState() == Qt::ApplicationActive);
		const auto visible = isVisible() && !size().isEmpty();
		const auto caretMoving = std::abs(_caretCur.x() - _caretTarget.x()) > 0.25f
			|| std::abs(_caretCur.y() - _caretTarget.y()) > 0.25f;
		const auto hasActiveEffects = !_glyphs.empty() || !_sparks.empty() || caretMoving;
		const auto needCaret = SmoothCaret() && _focused && _hasCaret && appActive && visible;
		if (!appActive || !visible || (!hasActiveEffects && !needCaret)) {
			_timer.stop();
			return;
		}
		const auto desiredInterval = hasActiveEffects ? 16 : 80;
		if (_timer.interval() != desiredInterval) {
			_timer.setInterval(desiredInterval);
		}
		if (hasActiveEffects) {
			update();
		} else {
			const auto caretRect = QRect(
				int(std::floor(_caretCur.x())) - 6,
				int(std::floor(_caretCur.y())) - 4,
				14,
				int(std::ceil(_caretH)) + 8);
			update(caretRect.united(_prevCaretRect).intersected(rect()));
			_prevCaretRect = caretRect;
		}
	}

	QPointer<Ui::InputField> _field;
	QPointer<QTextEdit> _edit;
	QString _lastPlainText;
	QTimer _timer;
	QElapsedTimer _elapsed;
	qint64 _lastNs = 0;
	std::mt19937 _rng;

	std::vector<GlyphAnim> _glyphs;
	std::vector<Spark> _sparks;

	QRect _prevCaretRect;
	QPointF _caretCur;
	QPointF _caretTarget;
	float _caretH = 18.f;
	float _blinkClock = 0.f;
	float _hueClock = 0.f;
	bool _hasCaret = false;
	bool _focused = false;
	bool _caretRetryPending = false;

};

} // namespace

bool Enabled() {
	return Settings::instance().typingAnimEnabled();
}

bool EraseEnabled() {
	return Settings::instance().typingEraseEnabled();
}

int Style() {
	return Settings::instance().typingStyle();
}

int ColorMode() {
	return Settings::instance().typingColorMode();
}

bool SmoothCaret() {
	return Settings::instance().typingSmoothCaret();
}

int Speed() {
	return Settings::instance().typingSpeed();
}

int Intensity() {
	return Settings::instance().typingIntensity();
}

int EffectSize() {
	return Settings::instance().typingEffectSize();
}

QString SummaryLabel() {
	if (!Enabled()) {
		return u"Выкл"_q;
	}
	return u"Вкл • %1"_q.arg(StyleName(Style()));
}

void Attach(not_null<Ui::InputField*> field) {
	if (field->property("avntg_typing_anim_attached").toBool()) {
		return;
	}
	const auto edit = field->rawTextEdit();
	if (!edit || !edit->viewport()) {
		return;
	}
	field->setProperty("avntg_typing_anim_attached", true);
	new TypingOverlay(edit->viewport(), field);
}

void ShowSettingsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Анимация набора текста и частиц"_q));
		box->setWidth(st::boxWideWidth);

		const auto content = box->verticalLayout();
		const auto addToggle = [&](
				const QString &title,
				auto getter,
				auto setter) {
			const auto btn = content->add(object_ptr<Ui::SettingsButton>(
				content,
				rpl::single(title),
				st::settingsButtonNoIcon));
			btn->toggleOn(rpl::single(rpl::empty) | rpl::then(
				Settings::instance().typingAnimChanged()
			) | rpl::map([getter] {
				return getter(Settings::instance());
			}) | rpl::distinct_until_changed());
			btn->toggledChanges(
			) | rpl::filter([getter](bool value) {
				return value != getter(Settings::instance());
			}) | rpl::on_next([setter](bool value) {
				setter(Settings::instance(), value);
			}, btn->lifetime());
		};

		addToggle(
			u"Включить анимацию набора"_q,
			[](const Settings &s) { return s.typingAnimEnabled(); },
			[](Settings &s, bool v) { s.setTypingAnimEnabled(v); });
		addToggle(
			u"Анимация стирания (Backspace)"_q,
			[](const Settings &s) { return s.typingEraseEnabled(); },
			[](Settings &s, bool v) { s.setTypingEraseEnabled(v); });
		addToggle(
			u"Плавный скользящий курсор"_q,
			[](const Settings &s) { return s.typingSmoothCaret(); },
			[](Settings &s, bool v) { s.setTypingSmoothCaret(v); });

		const auto addChoice = [&](
				const QString &title,
				std::vector<QString> labels,
				std::vector<int> values,
				auto getter,
				auto setter,
				QString suffix = {}) {
			const auto btn = ::Settings::AddButtonWithLabel(
				content,
				rpl::single(title),
				rpl::single(rpl::empty) | rpl::then(
					Settings::instance().typingAnimChanged()
				) | rpl::map([labels, values, getter, suffix] {
					const auto cur = getter(Settings::instance());
					for (size_t i = 0; i < values.size(); ++i) {
						if (values[i] == cur) {
							return labels[i];
						}
					}
					return u"%1%2"_q.arg(cur).arg(suffix);
				}),
				st::settingsButtonNoIcon);
			btn->setClickedCallback([=] {
				const auto cur = getter(Settings::instance());
				auto idx = 0;
				for (size_t i = 0; i < values.size(); ++i) {
					if (values[i] == cur) {
						idx = int(i);
						break;
					}
				}
				controller->show(Box(SingleChoiceBox, SingleChoiceBoxArgs{
					.title = rpl::single(title),
					.options = labels,
					.initialSelection = idx,
					.callback = [=](int selected) {
						if (selected >= 0 && selected < int(values.size())) {
							setter(Settings::instance(), values[selected]);
						}
					},
				}));
			});
		};

		Ui::AddSubsectionTitle(content, rpl::single(u"Стиль и цвет"_q));
		addChoice(
			u"Стиль эффекта"_q,
			{ StyleName(0), StyleName(1), StyleName(2), StyleName(3), StyleName(4), StyleName(5) },
			{ 0, 1, 2, 3, 4, 5 },
			[](const Settings &s) { return s.typingStyle(); },
			[](Settings &s, int v) { s.setTypingStyle(v); });
		addChoice(
			u"Палитра частиц"_q,
			{ ColorModeName(0), ColorModeName(1), ColorModeName(2), ColorModeName(3), ColorModeName(4) },
			{ 0, 1, 2, 3, 4 },
			[](const Settings &s) { return s.typingColorMode(); },
			[](Settings &s, int v) { s.setTypingColorMode(v); });

		Ui::AddSubsectionTitle(content, rpl::single(u"Параметры"_q));
		addChoice(
			u"Скорость анимации"_q,
			{ u"70% (плавно)"_q, u"100% (стандарт)"_q, u"135% (быстро)"_q, u"175% (резко)"_q },
			{ 70, 100, 135, 175 },
			[](const Settings &s) { return s.typingSpeed(); },
			[](Settings &s, int v) { s.setTypingSpeed(v); },
			u"%"_q);
		addChoice(
			u"Яркость / интенсивность"_q,
			{ u"50% (деликатно)"_q, u"80%"_q, u"100% (стандарт)"_q, u"130% (ярко)"_q, u"150% (максимум)"_q },
			{ 50, 80, 100, 130, 150 },
			[](const Settings &s) { return s.typingIntensity(); },
			[](Settings &s, int v) { s.setTypingIntensity(v); },
			u"%"_q);
		addChoice(
			u"Размер частиц"_q,
			{ u"75% (мельче)"_q, u"100% (стандарт)"_q, u"125% (крупнее)"_q, u"150% (максимум)"_q },
			{ 75, 100, 125, 150 },
			[](const Settings &s) { return s.typingEffectSize(); },
			[](Settings &s, int v) { s.setTypingEffectSize(v); },
			u"%"_q);

		Ui::AddDividerText(
			content,
			rpl::single(u"Эффекты рисуются поверх поля ввода с нулевой нагрузкой в простое — таймер автоматически останавливается, когда окно неактивно или нет ввода."_q));

		box->addButton(rpl::single(u"Готово"_q), [=] {
			box->closeBox();
		});
	}));
}

} // namespace AvnTg::TypingAnim

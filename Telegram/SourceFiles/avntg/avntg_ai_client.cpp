/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "avntg/avntg_ai_client.h"

#include "avntg/avntg_settings.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QUrl>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace AvnTg {
namespace {

constexpr auto kRequestTimeoutMs = 15000;

[[nodiscard]] QString ExtractTextFromReply(
		const QString &provider,
		const QByteArray &raw) {
	const auto doc = QJsonDocument::fromJson(raw);
	if (!doc.isObject()) {
		return {};
	}
	const auto root = doc.object();
	if (provider == u"gemini"_q) {
		const auto candidates = root.value(u"candidates"_q).toArray();
		if (candidates.isEmpty()) {
			return {};
		}
		const auto content = candidates.first().toObject().value(u"content"_q).toObject();
		const auto parts = content.value(u"parts"_q).toArray();
		if (parts.isEmpty()) {
			return {};
		}
		return parts.first().toObject().value(u"text"_q).toString().trimmed();
	}
	const auto choices = root.value(u"choices"_q).toArray();
	if (choices.isEmpty()) {
		return {};
	}
	const auto message = choices.first().toObject().value(u"message"_q).toObject();
	return message.value(u"content"_q).toString().trimmed();
}

[[nodiscard]] QString ExtractErrorDetail(
		const QNetworkReply *reply,
		const QByteArray &raw) {
	const auto doc = QJsonDocument::fromJson(raw);
	if (doc.isObject()) {
		const auto err = doc.object().value(u"error"_q);
		if (err.isObject()) {
			const auto msg = err.toObject().value(u"message"_q).toString();
			if (!msg.isEmpty()) {
				return msg;
			}
		} else if (err.isString()) {
			return err.toString();
		}
	}
	return reply ? reply->errorString() : u"Сетевая ошибка"_q;
}

} // namespace

AiClient::AiClient() = default;

AiClient::~AiClient() {
	cancelPending();
	if (_pingReply) {
		_pingReply->abort();
		_pingReply->deleteLater();
	}
}

void AiClient::cancelPending() {
	if (_activeReply) {
		_activeReply->abort();
		_activeReply->deleteLater();
		_activeReply = nullptr;
	}
}

QString AiClient::resolveEndpoint(
		const QString &provider,
		const QString &model,
		const QString &customEndpoint,
		const QString &apiKey) const {
	if (provider == u"gemini"_q) {
		const auto base = customEndpoint.isEmpty()
			? u"https://generativelanguage.googleapis.com/v1beta/models"_q
			: customEndpoint;
		const auto cleanModel = model.isEmpty() ? u"gemini-2.0-flash"_q : model;
		return u"%1/%2:generateContent?key=%3"_q.arg(base, cleanModel, apiKey);
	}
	if (provider == u"groq"_q && customEndpoint.isEmpty()) {
		return u"https://api.groq.com/openai/v1/chat/completions"_q;
	}
	if (!customEndpoint.isEmpty()) {
		return customEndpoint;
	}
	return u"https://api.openai.com/v1/chat/completions"_q;
}

void AiClient::requestTransform(
		const QString &draft,
		const AiTheme &theme,
		Fn<void(QString)> onSuccess,
		Fn<void(QString)> onError) {
	cancelPending();

	const auto &settings = Settings::instance();
	const auto apiKey = settings.aiApiKey();
	if (apiKey.isEmpty()) {
		if (onError) {
			onError(u"API-ключ не указан в настройках AvnGram."_q);
		}
		return;
	}

	const auto provider = settings.aiProvider();
	const auto model = settings.aiModel();
	const auto url = QUrl(resolveEndpoint(
		provider,
		model,
		settings.aiEndpoint(),
		apiKey));
	if (!url.isValid()) {
		if (onError) {
			onError(u"Некорректный endpoint URL."_q);
		}
		return;
	}

	auto request = QNetworkRequest(url);
	request.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/json"_q);
	request.setTransferTimeout(kRequestTimeoutMs);

	auto body = QJsonObject();
	if (provider == u"gemini"_q) {
		auto sysParts = QJsonArray();
		sysParts.push_back(QJsonObject{
			{ u"text"_q, QString::fromStdString(theme.systemPrompt) },
		});
		body.insert(
			u"system_instruction"_q,
			QJsonObject{ { u"parts"_q, sysParts } });
		auto userParts = QJsonArray();
		userParts.push_back(QJsonObject{ { u"text"_q, draft } });
		auto contents = QJsonArray();
		contents.push_back(QJsonObject{
			{ u"role"_q, u"user"_q },
			{ u"parts"_q, userParts },
		});
		body.insert(u"contents"_q, contents);
		body.insert(
			u"generationConfig"_q,
			QJsonObject{ { u"temperature"_q, 0.25 } });
	} else {
		request.setRawHeader(
			"Authorization",
			("Bearer " + apiKey).toUtf8());
		const auto usedModel = model.isEmpty()
			? ((provider == u"groq"_q)
				? u"llama-3.3-70b-versatile"_q
				: u"gpt-4o-mini"_q)
			: model;
		body.insert(u"model"_q, usedModel);
		body.insert(u"temperature"_q, 0.25);
		auto messages = QJsonArray();
		messages.push_back(QJsonObject{
			{ u"role"_q, u"system"_q },
			{ u"content"_q, QString::fromStdString(theme.systemPrompt) },
		});
		messages.push_back(QJsonObject{
			{ u"role"_q, u"user"_q },
			{ u"content"_q, draft },
		});
		body.insert(u"messages"_q, messages);
	}

	const auto reply = _network.post(
		request,
		QJsonDocument(body).toJson(QJsonDocument::Compact));
	_activeReply = reply;

	const auto stripPeriod = theme.stripTrailingPeriod;
	const auto weak = base::make_weak(this);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		if (!weak || _activeReply != reply) {
			return;
		}
		_activeReply = nullptr;

		if (reply->error() == QNetworkReply::OperationCanceledError) {
			return;
		}
		const auto raw = reply->readAll();
		if (reply->error() != QNetworkReply::NoError) {
			if (onError) {
				onError(ExtractErrorDetail(reply, raw));
			}
			return;
		}
		auto text = ExtractTextFromReply(provider, raw);
		if (text.isEmpty()) {
			if (onError) {
				onError(u"Пустой ответ модели."_q);
			}
			return;
		}
		if (stripPeriod) {
			text = QString::fromStdString(
				StripTrailingSinglePeriod(text.toStdString()));
		}
		if (onSuccess) {
			onSuccess(text);
		}
	});
}

void AiClient::testConnection(
		Fn<void(bool ok, int latencyMs, QString detail)> done) {
	if (_pingReply) {
		_pingReply->abort();
		_pingReply->deleteLater();
		_pingReply = nullptr;
	}
	const auto &settings = Settings::instance();
	const auto apiKey = settings.aiApiKey();
	if (apiKey.isEmpty()) {
		if (done) {
			done(false, 0, u"API-ключ не задан."_q);
		}
		return;
	}

	const auto provider = settings.aiProvider();
	const auto url = QUrl(resolveEndpoint(
		provider,
		settings.aiModel(),
		settings.aiEndpoint(),
		apiKey));
	if (!url.isValid()) {
		if (done) {
			done(false, 0, u"Некорректный endpoint URL."_q);
		}
		return;
	}

	auto request = QNetworkRequest(url);
	request.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/json"_q);
	request.setTransferTimeout(10000);

	auto body = QJsonObject();
	if (provider == u"gemini"_q) {
		auto parts = QJsonArray();
		parts.push_back(QJsonObject{ { u"text"_q, u"Reply OK"_q } });
		auto contents = QJsonArray();
		contents.push_back(QJsonObject{ { u"parts"_q, parts } });
		body.insert(u"contents"_q, contents);
		body.insert(
			u"generationConfig"_q,
			QJsonObject{ { u"maxOutputTokens"_q, 8 } });
	} else {
		request.setRawHeader(
			"Authorization",
			("Bearer " + apiKey).toUtf8());
		body.insert(u"model"_q, settings.aiModel());
		body.insert(u"max_tokens", 8);
		auto messages = QJsonArray();
		messages.push_back(QJsonObject{
			{ u"role"_q, u"user"_q },
			{ u"content"_q, u"Reply OK"_q },
		});
		body.insert(u"messages"_q, messages);
	}

	auto timer = std::make_shared<QElapsedTimer>();
	timer->start();
	const auto reply = _network.post(
		request,
		QJsonDocument(body).toJson(QJsonDocument::Compact));
	_pingReply = reply;

	const auto weak = base::make_weak(this);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		if (!weak || _pingReply != reply) {
			return;
		}
		_pingReply = nullptr;
		const auto ms = static_cast<int>(timer->elapsed());
		const auto raw = reply->readAll();
		if (reply->error() != QNetworkReply::NoError) {
			if (done) {
				done(false, ms, ExtractErrorDetail(reply, raw));
			}
			return;
		}
		const auto text = ExtractTextFromReply(provider, raw);
		if (done) {
			done(true, ms, text.isEmpty() ? u"OK"_q : u"Соединение установлено"_q);
		}
	});
}

} // namespace AvnTg

/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "avntg/avntg_logic.h"
#include "base/basic_types.h"
#include "base/weak_ptr.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtNetwork/QNetworkAccessManager>

class QNetworkReply;

namespace AvnTg {

class AiClient final : public base::has_weak_ptr {
public:
	AiClient();
	~AiClient();

	void cancelPending();

	void requestTransform(
		const QString &draft,
		const AiTheme &theme,
		Fn<void(QString)> onSuccess,
		Fn<void(QString)> onError);

	void testConnection(
		Fn<void(bool ok, int latencyMs, QString detail)> done);

private:
	[[nodiscard]] QString resolveEndpoint(
		const QString &provider,
		const QString &model,
		const QString &customEndpoint,
		const QString &apiKey) const;

	QNetworkAccessManager _network;
	QPointer<QNetworkReply> _activeReply;
	QPointer<QNetworkReply> _pingReply;

};

} // namespace AvnTg

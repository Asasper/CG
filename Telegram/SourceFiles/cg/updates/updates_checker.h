/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QTimer>
#include <QtNetwork/QNetworkAccessManager>

namespace Cg::Updates {

class Checker final {
public:
	Checker();

	void start();

private:
	struct Release {
		QString version;
		QString installerUrl;
		QString checksumUrl;
	};

	void check();
	void handleLatest(const QByteArray &json);
	void offer(const Release &release);
	void download(const Release &release);
	void install(const QByteArray &installer, const QByteArray &checksum);

	QNetworkAccessManager _network;
	QTimer _timer;
	bool _busy = false;
	QString _declinedVersion;

};

} // namespace Cg::Updates

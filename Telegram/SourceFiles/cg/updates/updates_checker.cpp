/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/updates/updates_checker.h"

#include "boxes/abstract_box.h"
#include "cg/cg_version.h"
#include "core/application.h"
#include "lang/lang_keys.h"
#include "ui/boxes/confirm_box.h"

#include <QtGui/QDesktopServices>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Cg::Updates {
namespace {

constexpr auto kFirstCheckDelay = 30 * 1000;
constexpr auto kCheckInterval = 6 * 60 * 60 * 1000;

[[nodiscard]] std::vector<int> ParseVersion(QString text) {
	if (text.startsWith('v')) {
		text = text.mid(1);
	}
	auto result = std::vector<int>();
	for (const auto &part : text.split('.')) {
		result.push_back(part.toInt());
	}
	result.resize(3, 0);
	return result;
}

[[nodiscard]] bool IsNewer(const QString &candidate, const QString &current) {
	return ParseVersion(candidate) > ParseVersion(current);
}

[[nodiscard]] bool IsTrustedUrl(const QString &url) {
	return url.startsWith(u"https://github.com/"_q
		+ QString::fromLatin1(kRepository)
		+ u"/releases/download/"_q);
}

[[nodiscard]] QNetworkRequest MakeRequest(const QString &url) {
	auto request = QNetworkRequest(QUrl(url));
	request.setRawHeader("User-Agent", "CG-Updater");
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::ManualRedirectPolicy);
	request.setTransferTimeout(15000);
	return request;
}

} // namespace

Checker::Checker() {
	_timer.setSingleShot(false);
	QObject::connect(&_timer, &QTimer::timeout, [=] { check(); });
}

void Checker::start() {
	if (ParseVersion(QString::fromLatin1(kVersion))
		== std::vector<int>{ 0, 0, 0 }) {
		return;
	}
	QTimer::singleShot(kFirstCheckDelay, &_timer, [=] { check(); });
	_timer.start(kCheckInterval);
}

void Checker::check() {
	if (_busy) {
		return;
	}
	_busy = true;
	const auto url = u"https://api.github.com/repos/"_q
		+ QString::fromLatin1(kRepository)
		+ u"/releases/latest"_q;
	const auto reply = _network.get(MakeRequest(url));
	constexpr auto kLimit = 1024 * 1024;
	reply->setReadBufferSize(kLimit + 1);
	QTimer::singleShot(30000, reply, [=] {
		if (reply->isRunning()) reply->abort();
	});
	QObject::connect(reply, &QNetworkReply::readyRead, reply, [=] {
		if (reply->bytesAvailable() > kLimit) reply->abort();
	});
	QObject::connect(reply, &QNetworkReply::finished, &_timer, [=] {
		reply->deleteLater();
		_busy = false;
		if (reply->error() == QNetworkReply::NoError
			&& reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200
			&& reply->bytesAvailable() <= kLimit) {
			handleLatest(reply->readAll());
		}
	});
}

void Checker::handleLatest(const QByteArray &json) {
	const auto release = QJsonDocument::fromJson(json).object();
	auto result = Release{
		.version = release.value(u"tag_name"_q).toString(),
	};
	const auto current = QString::fromLatin1(kVersion);
	if (!QRegularExpression(u"^v?[0-9]{1,6}([.][0-9]{1,6}){2}$"_q)
			.match(result.version).hasMatch()
		|| !IsNewer(result.version, current)
		|| result.version == _declinedVersion) {
		return;
	}
	for (const auto &value : release.value(u"assets"_q).toArray()) {
		const auto asset = value.toObject();
		const auto name = asset.value(u"name"_q).toString();
		const auto url = asset.value(u"browser_download_url"_q).toString();
		if (!IsTrustedUrl(url)) {
			continue;
		} else if (name.endsWith(u"-setup.exe"_q)) {
			result.installerUrl = url;
		} else if (name.endsWith(u"-setup.exe.sha256"_q)) {
			result.checksumUrl = url;
		}
	}
	if (!result.installerUrl.isEmpty() && !result.checksumUrl.isEmpty()) {
		offer(result);
	}
}

void Checker::offer(const Release &release) {
	_busy = true;
	const auto guard = QPointer<QTimer>(&_timer);
	Ui::show(Ui::MakeConfirmBox({
		.text = tr::lng_cg_update_available(
			tr::now,
			lt_version,
			release.version,
			lt_current,
			QString::fromLatin1(kVersion)),
		.confirmed = [=](Fn<void()> close) {
			if (guard) {
				_declinedVersion = release.version;
				_busy = false;
				QDesktopServices::openUrl(QUrl(u"https://github.com/"_q
					+ QString::fromLatin1(kRepository) + u"/releases/latest"_q));
			}
			close();
		},
		.cancelled = [=](Fn<void()> close) {
			if (!guard) return close();
			_declinedVersion = release.version;
			_busy = false;
			close();
		},
		.confirmText = tr::lng_cg_update_install(tr::now),
		.cancelText = tr::lng_cg_update_later(tr::now),
	}));
}

} // namespace Cg::Updates

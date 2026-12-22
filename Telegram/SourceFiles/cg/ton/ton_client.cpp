/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_session.h"

#include "gram/api/gram_api_nft.h"
#include "wallet/wallet_address.h"
#include "main/main_session.h"
#include "storage/storage_account.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QRegularExpression>
#include <QtNetwork/QNetworkReply>

namespace Cg {
namespace {

Asset ParseItem(const QJsonObject &object, const QString &raw) {
	const auto metadata = object.value(u"metadata"_q).toObject();
	auto item = Gram::NftItem();
	item.address = Wallet::CanonicalAddress(object.value(u"address"_q).toString());
	item.collection = Wallet::CanonicalAddress(object.value(u"collection"_q)
		.toObject().value(u"address"_q).toString());
	item.name = metadata.value(u"name"_q).toString();
	if (!object.value(u"verified"_q).toBool() || item.address.isEmpty()
		|| item.collection.isEmpty()) {
		return {};
	}
	Gram::ClassifyNftKind(item);
	auto result = Asset();
	result.owner = raw;
	result.address = item.address;
	result.wallet = true;
	if (item.kind == Gram::NftKind::TelegramUsername && !item.key.isEmpty()) {
		result.key = u"@"_q + item.key.toLower();
	} else if (item.kind == Gram::NftKind::TelegramNumber
		&& item.key.startsWith(u"888"_q)) {
		result.key = u"+"_q + item.key;
	} else if (item.kind == Gram::NftKind::Generic
		&& object.value(u"approved_by"_q).toArray().contains(u"tonkeeper"_q)) {
		const auto url = metadata.value(u"external_url"_q).toString();
		const auto match = QRegularExpression(
			u"^https://t[.]me/nft/([a-zA-Z0-9_]+-[0-9]+)$"_q).match(url);
		result.key = match.captured(1);
	}
	return result;
}

} // namespace

bool Session::setApiKey(const QString &value) {
	if (!value.isEmpty() && !QRegularExpression(
			u"^[A-Za-z0-9._~-]{1,512}\\z"_q).match(value).hasMatch()) {
		return false;
	}
	_account->local().writePref<QByteArray>("cg_tonapi_key", value.toLatin1());
	return true;
}

void Session::fetch(QString path, Fn<void(QJsonObject)> callback) {
	const auto url = QUrl(u"https://tonapi.io/v2/"_q + path);
	if (url.host() != u"tonapi.io"_q || !url.isValid()
		|| QDateTime::currentSecsSinceEpoch() < _retryAt) {
		callback({});
		return;
	}
	auto request = QNetworkRequest(url);
	request.setTransferTimeout(12000);
	const auto key = _account->local().readPref<QByteArray>("cg_tonapi_key");
	if (!key.isEmpty()) request.setRawHeader("Authorization", QByteArray("Bearer ") + key);
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::ManualRedirectPolicy);
	request.setAttribute(QNetworkRequest::CookieLoadControlAttribute,
		QNetworkRequest::Manual);
	request.setAttribute(QNetworkRequest::CookieSaveControlAttribute,
		QNetworkRequest::Manual);
	const auto reply = _network.get(request);
	constexpr auto kLimit = 2 * 1024 * 1024;
	reply->setReadBufferSize(kLimit + 1);
	QTimer::singleShot(20000, reply, [=] {
		if (reply->isRunning()) reply->abort();
	});
	connect(reply, &QNetworkReply::readyRead, reply, [=] {
		if (reply->bytesAvailable() > kLimit) reply->abort();
	});
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (status == 429) {
			const auto retry = reply->rawHeader("Retry-After");
			const auto deadline = QDateTime::currentSecsSinceEpoch()
				+ std::max(60, retry.toInt()) + 1;
			const auto date = QDateTime::fromString(
				QString::fromLatin1(retry), Qt::RFC2822Date);
			_retryAt = std::max<int64>(_retryAt, date.isValid()
				? std::max(deadline, date.toSecsSinceEpoch())
				: deadline);
			persistState();
		}
		callback((status == 200 && reply->error() == QNetworkReply::NoError
			&& reply->bytesAvailable() <= kLimit)
			? QJsonDocument::fromJson(reply->readAll()).object()
			: QJsonObject());
	});
}

void Session::refreshRate() {
	fetch(u"rates?tokens=ton&currencies=usd"_q, [=](QJsonObject result) {
		const auto rate = result.value(u"rates"_q).toObject().value(u"TON"_q)
			.toObject().value(u"prices"_q).toObject().value(u"USD"_q).toDouble();
		rateStale = !(rate > 0.);
		if (!rateStale) _rates.usdPerGram = rate;
		_repaint();
	});
}

bool Session::addWallet(QString address, QString label) {
	const auto parsed = Wallet::ParseAddress(address.trimmed());
	if (!parsed || parsed->testnet || wallets.contains(parsed->raw)
		|| wallets.size() >= 20) {
		return false;
	}
	wallets.insert(parsed->raw, label.trimmed().left(64));
	save();
	walletPage(parsed->raw, 0, _generation);
	return true;
}

void Session::removeWallet(const QString &raw) {
	if (!wallets.contains(raw)) return;
	wallets.remove(raw);
	_nfts.remove(raw);
	walletErrors.remove(raw);
	save();
	refreshWallets();
	rebuild();
}

void Session::refreshWallets() {
	++_generation;
	_candidates.clear();
	// Keep the in-flight head until finish() consumes it.
	auto retained = QQueue<QString>();
	for (const auto &key : std::as_const(_queue)) {
		if (key.startsWith('#') && (!_busy || !retained.isEmpty())) {
			_pending.remove(key);
		} else {
			retained.enqueue(key);
		}
	}
	_queue.swap(retained);
	_incoming.clear();
	_verified.clear();
	_remaining.clear();
	_loadingWallets.clear();
	for (const auto &raw : wallets.keys()) walletPage(raw, 0, _generation);
	_repaint();
}

void Session::completeWallet(const QString &raw) {
	if (!_remaining.contains(raw) || --_remaining[raw] > 0) return;
	_remaining.remove(raw);
	const auto verified = _verified.take(raw);
	if (wallets.contains(raw) && !walletErrors.contains(raw)) {
		_nfts[raw] = verified;
	}
}

void Session::walletPage(QString raw, int offset, int generation) {
	if (generation != _generation || !wallets.contains(raw)) return;
	_loadingWallets.insert(raw);
	fetch(u"accounts/"_q + raw + u"/nfts?limit=50&offset="_q
		+ QString::number(offset), [=](QJsonObject result) {
		if (generation != _generation || !wallets.contains(raw)) return;
		const auto items = result.value(u"nft_items"_q);
		if (!items.isArray() || offset >= 5000) {
			_loadingWallets.remove(raw);
			walletErrors.insert(raw);
			_incoming.remove(raw);
			_repaint();
			return;
		}
		for (const auto &value : items.toArray()) {
			const auto asset = ParseItem(value.toObject(), raw);
			if (!asset.key.isEmpty()) _incoming[raw].push_back(asset);
		}
		if (items.toArray().size() == 50) {
			QTimer::singleShot(1200, this, [=] {
				walletPage(raw, offset + 50, generation);
			});
		} else {
			_loadingWallets.remove(raw);
			walletErrors.remove(raw);
			// Publish a wallet snapshot only after all of its gifts have been checked.
			_remaining[raw] = 1;
			for (const auto &item : _incoming.take(raw)) {
				if (item.key.startsWith('@') || item.key.startsWith('+')) {
					_verified[raw].push_back(item);
				} else {
					++_remaining[raw];
					_candidates[item.key].push_back(item);
					const auto id = u"#"_q + item.key;
					if (!_pending.contains(id)) {
						_pending.insert(id);
						_queue.enqueue(id);
					}
				}
			}
			completeWallet(raw);
			pump();
			rebuild();
		}
	});
}

} // namespace Cg

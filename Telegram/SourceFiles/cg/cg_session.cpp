/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_session.h"

#include "api/api_premium.h"
#include "data/data_session.h"
#include "data/data_document_media.h"
#include "ui/image/image.h"
#include <QtCore/QJsonArray>
#include <QtCore/QDateTime>
#include <QtNetwork/QNetworkReply>
#include "data/data_document.h"
#include "data/data_star_gift.h"
#include "data/data_user.h"
#include "main/main_app_config.h"
#include "main/main_session.h"
#include "storage/storage_account.h"
#include "wallet/wallet_address.h"

#include <QtCore/QJsonDocument>

namespace Cg {
namespace {

Asset FromGift(const Data::UniqueGift &gift) {
	const auto media = gift.model.document->createMediaView();
	const auto image = media->thumbnail() ? media->thumbnail() : media->thumbnailInline();
	return {
		gift.slug,
		Wallet::CanonicalAddress(gift.giftAddress),
		gift.ownerAddress,
		gift.model.name,
		gift.initialGiftId,
		gift.model.document->id,
		(gift.value && gift.value->valuePriceUsd > 0)
			? gift.value->valuePriceUsd
			: -1,
		false,
		bool(gift.hostId),
		gift.backdrop.name,
		image ? image->original() : QImage(),
	};
}

} // namespace

Session::Session(not_null<Main::Session*> account, Fn<void()> repaint)
: _account(account)
, _repaint(std::move(repaint))
, _api(&account->mtp()) {
	const auto read = [&](std::string_view key) {
		return QJsonDocument::fromJson(
			account->local().readPref<QByteArray>(key)).object();
	};
	onboarded = !account->local().readPref<QByteArray>("cg_onboarded").isEmpty();
	const auto state = read("cg_alert_state");
	profileEnabled = state.value(u"profile"_q).toBool();
	_resume = state.value(u"resume"_q).toInteger();
	_retryAt = state.value(u"retry"_q).toInteger();
	unread = state.value(u"unread"_q).toInt();
	for (const auto &line : state.value(u"feed"_q).toArray()) {
		feed.push_back(line.toString());
	}
	wallets = read("cg_wallets");
	rules = read("cg_watchlist");
	quotes = read("cg_price_cache");
	for (const auto &key : quotes.keys()) restored.insert(key);
	_rates.usdPerStar = account->appConfig().starsSellRate() / 100.;
	_pause.setSingleShot(true);
	connect(&_pause, &QTimer::timeout, this, &Session::pump);
	_flush.setSingleShot(true);
	connect(&_flush, &QTimer::timeout, this, &Session::flush);
	connect(&_check, &QTimer::timeout, this, &Session::round);
	_check.start(300000);
}

Session::~Session() {
	for (const auto reply : _network.findChildren<QNetworkReply*>()) {
		disconnect(reply, nullptr, this, nullptr);
	}
	if (_flush.isActive()) flush();
}

void Session::persistState() {
	auto state = QJsonObject();
	state[u"profile"_q] = profileEnabled;
	state[u"resume"_q] = qint64(_resume);
	state[u"retry"_q] = qint64(_retryAt);
	state[u"unread"_q] = unread;
	state[u"feed"_q] = QJsonArray::fromStringList(feed);
	_account->local().writePref<QByteArray>(
		"cg_alert_state", QJsonDocument(state).toJson(QJsonDocument::Compact));
}

void Session::begin(bool profile) {
	if (profile && !profileEnabled) {
		profileEnabled = true;
		persistState();
	}
	if (!onboarded) {
		onboarded = true;
		_account->local().writePref<QByteArray>("cg_onboarded", QByteArray("1"));
	}
	if (profileEnabled) scan();
	if (!walletsLoading()) refreshWallets();
}

void Session::scan() {
	if (loading || !onboarded) return;
	loading = true;
	failed = false;
	_scanning.clear();
	_offsets.clear();
	const auto user = _account->user();
	for (const auto &name : user->usernames()) {
		if (name != user->editableUsername()) {
			_scanning.push_back(Asset{ u"@"_q + name.toLower() });
		}
	}
	const auto phone = user->phone();
	if (phone.startsWith(u"888"_q)) {
		_scanning.push_back(Asset{ u"+"_q + phone });
	}
	rebuild();
	_queue.insert(_busy ? 1 : 0, u"!"_q);
	pump();
}

void Session::page(QString offset) {
	_offsets.insert(offset);
	// Same filters as OwnedAndHosted, with an explicit failure path.
	using Flag = MTPpayments_GetSavedStarGifts::Flag;
	const auto peer = _account->user();
	_api.request(MTPpayments_GetSavedStarGifts(
		MTP_flags(Flag::f_exclude_upgradable
			| Flag::f_exclude_unupgradable
			| Flag::f_exclude_unlimited),
		peer->input(),
		MTP_int(0),
		MTP_string(offset),
		MTP_int(50)
	)).done([=](const MTPpayments_SavedStarGifts &result) {
		const auto &data = result.data();
		_account->data().processUsers(data.vusers());
		_account->data().processChats(data.vchats());
		for (const auto &entry : data.vgifts().v) {
			const auto saved = Api::FromTL(peer, entry);
			if (saved && saved->info.unique) {
				_scanning.push_back(FromGift(*saved->info.unique));
			}
		}
		const auto next = qs(data.vnext_offset().value_or_empty());
		failed = !next.isEmpty() && _offsets.contains(next);
		loading = !next.isEmpty() && !failed;
		if (loading) {
			_queue.insert(1, u"!"_q + next);
		} else {
			if (!failed) _profile.swap(_scanning);
			_scanning.clear();
		}
		rebuild();
		finish();
	}).fail([=](const MTP::Error &error) {
		loading = false;
		failed = true;
		_scanning.clear();
		rebuild();
		const auto type = error.type();
		finish(MTP::IsFloodError(error) ? type.mid(type.lastIndexOf('_') + 1).toInt() : 1);
	}).handleFloodErrors().send();
}

void Session::rememberPreview(const Data::UniqueGift &gift) {
	inspected.clear();
	inspected.insert(gift.slug, FromGift(gift));
}

void Session::inspect(const Data::UniqueGift &gift) {
	rememberPreview(gift);
	request(gift.slug);
}

void Session::rebuild() {
	assets.clear();
	auto addresses = QMap<QString, QString>();
	const auto insert = [&](const Asset &asset) {
		const auto key = asset.key.toLower();
		const auto existing = addresses.value(asset.address, key);
		const auto i = assets.constFind(existing);
		if (i != assets.cend() && Model::SameAsset(
				i->address, asset.address, existing, key)) {
			return;
		}
		if (!asset.address.isEmpty()) addresses.insert(asset.address, key);
		assets.insert(key, asset);
	};
	for (const auto &asset : _profile) insert(asset);
	for (const auto &list : _nfts) {
		for (const auto &asset : list) insert(asset);
	}
	_repaint();
}

void Session::save() {
	const auto write = [&](std::string_view key, const QJsonObject &data) {
		_account->local().writePref<QByteArray>(
			key, QJsonDocument(data).toJson(QJsonDocument::Compact));
	};
	write("cg_wallets", wallets);
	write("cg_watchlist", rules);
}

void Session::flush() {
	_account->local().writePref<QByteArray>(
		"cg_price_cache", QJsonDocument(quotes).toJson(QJsonDocument::Compact));
}

} // namespace Cg

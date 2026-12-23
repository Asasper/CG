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
	const auto now = QDateTime::currentSecsSinceEpoch();
	radar.restore(account->local().readPref<QByteArray>("cg_radar"), now);
	const auto data = account->local().readPref<QByteArray>("cg_value_history");
	if (data.size() <= 65536) {
		const auto rows = QJsonDocument::fromJson(data).array();
		for (const auto &row : rows) {
			const auto values = row.toArray();
			if (values.size() != 3) continue;
			history.append({ values.at(0).toInteger(), values.at(1).toInteger(-1),
				values.at(2).toInt() }, now);
		}
	}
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

void Session::requestRadar() {
	const auto now = QDateTime::currentSecsSinceEpoch();
	if (!onboarded || radarLoading || now < radarRetry) return;
	radarLoading = true;
	const auto key = u"$radar"_q;
	_pending.insert(key);
	_queue.insert(_busy ? 1 : 0, key);
	pump();
	_repaint();
}

void Session::fetchRadar() {
	_api.request(MTPpayments_GetStarGifts(
		MTP_int(0)
	)).done([=](const MTPpayments_StarGifts &result) {
		auto rows = RadarBook::Catalog();
		result.match([&](const MTPDpayments_starGifts &catalog) {
			for (const auto &gift : catalog.vgifts().v) {
				gift.match([&](const MTPDstarGift &item) {
					const auto stars = int64(item.vresell_min_stars().value_or_empty());
					const auto listed = int64(item.vavailability_resale().value_or_empty());
					if (stars <= 0 || listed <= 0 || !item.vid().v) return;
					const auto id = QString::number(qulonglong(item.vid().v));
					const auto title = qs(item.vtitle().value_or_empty()).trimmed();
					rows.insert(id, RadarQuote{ title.isEmpty() ? id : title, stars, listed });
				}, [](const MTPDstarGiftUnique &) {});
			}
		}, [](const MTPDpayments_starGiftsNotModified &) {});
		const auto now = QDateTime::currentSecsSinceEpoch();
		radarLoading = false;
		radarRetry = now + RadarBook::Cooldown;
		radarFailed = !radar.accept(std::move(rows), now);
		if (!radarFailed) {
			_account->local().writePref<QByteArray>("cg_radar", radar.serialize());
		}
		finish();
	}).fail([=](const MTP::Error &error) {
		const auto type = error.type();
		const auto wait = MTP::IsFloodError(error)
			? type.mid(type.lastIndexOf('_') + 1).toInt() : 1;
		radarLoading = false;
		radarFailed = true;
		radarRetry = QDateTime::currentSecsSinceEpoch() + std::max(wait, RadarBook::Cooldown);
		finish(wait);
	}).handleFloodErrors().send();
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
	_sampling = true;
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

Session::Estimate Session::estimate(const Asset &item, int64 now) const {
	const auto cached = quotes.value(item.key).toObject();
	const auto recent = Model::Classify(cached.value(u"time"_q).toInteger(),
		now);
	const auto useQuote = recent != Model::Freshness::Expired
		&& cached.value(u"unit"_q).toString() == u"USD"_q;
	const auto stale = useQuote && (recent == Model::Freshness::Stale
		|| restored.contains(item.key));
	if (stale && item.cents >= 0) return { item.cents, false };
	const auto cents = useQuote
		? int64(cached.value(u"value"_q).toInteger(item.cents))
		: item.cents;
	return { cents, stale };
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
	if (_sampling && !loading && !walletsLoading()) {
		_sampling = false;
		if (!failed && walletErrors.isEmpty()) {
			const auto now = QDateTime::currentSecsSinceEpoch();
			auto summary = Model::PortfolioSummary();
			for (const auto &item : assets) {
				const auto [cents, stale] = estimate(item, now);
				summary.add(item.key.startsWith('@'), item.key.startsWith('+'), cents, stale);
			}
			if (history.record(summary, now)) {
				auto rows = QJsonArray();
				for (const auto &point : history.points()) {
					rows.append(QJsonArray{ qint64(point.time), qint64(point.cents), point.gifts });
				}
				_account->local().writePref<QByteArray>(
					"cg_value_history", QJsonDocument(rows).toJson(QJsonDocument::Compact));
			}
		}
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

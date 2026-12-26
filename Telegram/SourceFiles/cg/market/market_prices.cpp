/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_session.h"

#include "api/api_premium.h"
#include "data/data_session.h"
#include "data/data_star_gift.h"
#include "main/main_session.h"
#include "ui/text/format_values.h"
#include "wallet/wallet_address.h"

#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>

namespace Cg {

void Session::request(const QString &key) {
	if (key.isEmpty() || _pending.contains(key) || purchases.contains(key)) return;
	if (!QRegularExpression(u"^(@[a-zA-Z0-9_]+|[+]888[0-9]+|[a-zA-Z0-9_]+-[0-9]+)$"_q)
			.match(key).hasMatch()) {
		return;
	}
	_pending.insert(key);
	// Interactive quotes and alerts precede background NFT verification.
	auto index = _busy ? 1 : 0;
	while (index < _queue.size() && !_queue.at(index).startsWith('#')) ++index;
	_queue.insert(index, key);
	pump();
}

void Session::finish(int seconds) {
	_pending.remove(_queue.dequeue());
	_busy = false;
	_resume = QDateTime::currentSecsSinceEpoch() + std::max(1, seconds);
	if (seconds > 1) {
		++_resume; // Avoid rounding a server wait down to the current second.
		persistState();
	}
	_pause.start(1000);
	_repaint();
}

void Session::requestOffers(const QString &id) {
	if (!onboarded || !radar.rows.contains(id)
		|| !offers.begin(id, QDateTime::currentSecsSinceEpoch())) return;
	const auto key = u"$offers"_q;
	_pending.insert(key);
	_queue.insert(_busy ? 1 : 0, key);
	pump();
	_repaint();
}

void Session::fetchOffers() {
	using Flag = MTPpayments_GetResaleStarGifts::Flag;
	_api.request(MTPpayments_GetResaleStarGifts(
		MTP_flags(Flag::f_sort_by_price | Flag::f_stars_only),
		MTP_long(0),
		MTP_long(offers.collection.toULongLong()),
		MTP_vector<MTPStarGiftAttributeId>(),
		MTP_string(QString()),
		MTP_int(10)
	)).done([=](const MTPpayments_ResaleStarGifts &result) {
		const auto &data = result.data();
		_account->data().processUsers(data.vusers());
		_account->data().processChats(data.vchats());
		for (const auto &entry : data.vgifts().v) {
			const auto parsed = Api::FromTL(_account, entry);
			if (!parsed || !parsed->unique) continue;
			const auto &gift = *parsed->unique;
			offers.add(gift.initialGiftId, gift.slug, gift.starsForResale);
		}
		offers.complete(QDateTime::currentSecsSinceEpoch());
		finish();
	}).fail([=](const MTP::Error &error) {
		const auto type = error.type();
		const auto wait = MTP::IsFloodError(error)
			? type.mid(type.lastIndexOf('_') + 1).toInt() : 1;
		offers.complete(QDateTime::currentSecsSinceEpoch(), std::max(wait, 5));
		finish(wait);
	}).handleFloodErrors().send();
}

void Session::pump() {
	if (_busy || _pause.isActive()) return;
	while (!_queue.isEmpty() && _queue.head().startsWith('#')
		&& !_candidates.contains(_queue.head().mid(1))) {
		_pending.remove(_queue.dequeue());
	}
	if (_queue.isEmpty()) return;
	const auto remaining = _resume - QDateTime::currentSecsSinceEpoch();
	if (remaining > 0) {
		_pause.start(int(std::min<int64>(remaining, 3600)) * 1000);
		return;
	}
	_busy = true;
	const auto key = _queue.head();
	if (key == u"$offers"_q) {
		fetchOffers();
		return;
	}
	if (key == u"$radar"_q) {
		fetchRadar();
		return;
	}
	if (key.startsWith('!')) {
		page(key.mid(1));
		return;
	}
	if (key.startsWith('#')) {
		verifyGift(key.mid(1));
		return;
	}
	errors.remove(key);
	const auto fail = [=](const MTP::Error &error) {
		errors.insert(key);
		const auto type = error.type();
		finish(type.startsWith(u"FLOOD_"_q)
			? type.mid(type.lastIndexOf('_') + 1).toInt()
			: 1);
	};
	if (key.startsWith('@') || key.startsWith('+')) {
		_api.request(MTPfragment_GetCollectibleInfo(
			key.startsWith('@')
				? MTP_inputCollectibleUsername(MTP_string(key.mid(1)))
				: MTP_inputCollectiblePhone(MTP_string(key))
		)).done([=](const MTPfragment_CollectibleInfo &result) {
			const auto &data = result.data();
			purchases.insert(key, Ui::FillAmountAndCurrency(
				data.vamount().v, qs(data.vcurrency()))
				+ u" · "_q + QDateTime::fromSecsSinceEpoch(
					data.vpurchase_date().v).date().toString(Qt::ISODate));
			finish();
		}).fail(fail).handleFloodErrors().send();
		return;
	}
	_api.request(MTPpayments_GetUniqueStarGiftValueInfo(
		MTP_string(key)
	)).done([=](const MTPpayments_UniqueStarGiftValueInfo &result) {
		const auto &data = result.data();
		auto q = QJsonObject();
		q[u"unit"_q] = qs(data.vcurrency());
		q[u"value"_q] = qint64(data.vvalue().v);
		q[u"initial"_q] = qint64(data.vinitial_sale_price().v);
		q[u"stars"_q] = qint64(data.vinitial_sale_stars().v);
		if (data.vfloor_price()) q[u"floor"_q] = qint64(data.vfloor_price().value_or_empty());
		if (data.vaverage_price()) q[u"average"_q] = qint64(data.vaverage_price().value_or_empty());
		if (data.vlast_sale_price()) q[u"last"_q] = qint64(data.vlast_sale_price().value_or_empty());
		q[u"sale"_q] = int(data.vlast_sale_date().value_or_empty());
		q[u"fragment"_q] = data.is_last_sale_on_fragment();
		if (data.vlisted_count()) q[u"count"_q] = int(data.vlisted_count().value_or_empty());
		if (data.vfragment_listed_count()) {
			q[u"external"_q] = int(data.vfragment_listed_count().value_or_empty());
		}
		q[u"time"_q] = QDateTime::currentSecsSinceEpoch();
		quotes.insert(key, q);
		restored.remove(key);
		if (quotes.size() > 2000) {
			auto oldest = quotes.keys().front();
			for (const auto &id : quotes.keys()) {
				if (quotes.value(id).toObject().value(u"time"_q).toInteger()
					< quotes.value(oldest).toObject().value(u"time"_q).toInteger()) {
					oldest = id;
				}
			}
			quotes.remove(oldest);
		}
		if (!_flush.isActive()) _flush.start(60000);
		_repaint();
		QTimer::singleShot(700, this, [=] { listing(key, fail); });
	}).fail(fail).handleFloodErrors().send();
}

void Session::verifyGift(const QString &key) {
	if (!_candidates.contains(key)) {
		finish();
		return;
	}
	_api.request(MTPpayments_GetUniqueStarGift(
		MTP_string(key)
	)).done([=](const MTPpayments_UniqueStarGift &result) {
		const auto &data = result.data();
		_account->data().processUsers(data.vusers());
		_account->data().processChats(data.vchats());
		const auto gift = Api::FromTL(_account, data.vgift());
		const auto candidates = _candidates.take(key);
		if (gift && gift->unique && gift->unique->slug == key) {
			const auto address = Wallet::CanonicalAddress(gift->unique->giftAddress);
			for (auto item : candidates) {
				if (item.address == address && wallets.contains(item.owner)) {
					item.model = gift->unique->model.name;
					item.backdrop = gift->unique->backdrop.name;
					const auto value = gift->unique->value;
					if (value && value->valuePriceUsd > 0) item.cents = value->valuePriceUsd;
					_verified[item.owner].push_back(item);
				}
			}
		}
		for (const auto &item : candidates) completeWallet(item.owner);
		rebuild();
		finish();
	}).fail([=](const MTP::Error &error) {
		for (const auto &item : _candidates.take(key)) {
			walletErrors.insert(item.owner);
			completeWallet(item.owner);
		}
		rebuild();
		const auto type = error.type();
		finish(MTP::IsFloodError(error) ? type.mid(type.lastIndexOf('_') + 1).toInt() : 1);
	}).handleFloodErrors().send();
}

void Session::listing(const QString &key, Fn<void(const MTP::Error&)> fail) {
	const auto partial = [=](const MTP::Error &error) {
		evaluate(key, quotes.value(key).toObject());
		fail(error);
	};
	_api.request(MTPpayments_GetUniqueStarGift(
		MTP_string(key)
	)).done([=](const MTPpayments_UniqueStarGift &result) {
		const auto &data = result.data();
		_account->data().processUsers(data.vusers());
		_account->data().processChats(data.vchats());
		const auto gift = Api::FromTL(_account, data.vgift());
		auto quote = quotes.value(key).toObject();
		if (!gift || !gift->unique || gift->unique->slug != key) {
			evaluate(key, quote);
			finish();
			return;
		}
		const auto &item = *gift->unique;
		if (key == previewKey) rememberPreview(item);
		quote[u"listed"_q] = int(item.nanoTonForResale > 0 || item.starsForResale > 0);
		quote[u"model"_q] = item.model.name;
		quotes.insert(key, quote);
		const auto collection = item.initialGiftId;
		const auto model = Data::IdFor(item.model).value;
		QTimer::singleShot(700, this, [=] {
			using Flag = MTPpayments_GetResaleStarGifts::Flag;
			_api.request(MTPpayments_GetResaleStarGifts(
				MTP_flags(Flag::f_sort_by_price | Flag::f_attributes | Flag::f_stars_only),
				MTP_long(0),
				MTP_long(collection),
				MTP_vector<MTPStarGiftAttributeId>(
					1, MTP_starGiftAttributeIdModel(MTP_long(model))),
				MTP_string(QString()),
				MTP_int(5)
			)).done([=](const MTPpayments_ResaleStarGifts &list) {
				auto updated = quote;
				_account->data().processUsers(list.data().vusers());
				_account->data().processChats(list.data().vchats());
				for (const auto &entry : list.data().vgifts().v) {
					const auto parsed = Api::FromTL(_account, entry);
					if (parsed && parsed->unique && parsed->unique->starsForResale > 0) {
						updated[u"modelFloor"_q] = parsed->unique->starsForResale;
						break;
					}
				}
				quotes.insert(key, updated);
				if (!_flush.isActive()) _flush.start(60000);
				evaluate(key, updated);
				finish();
			}).fail(partial).handleFloodErrors().send();
		});
	}).fail(partial).handleFloodErrors().send();
}

QString Session::price(int64 amount, const QString &unit) const {
	if (amount < 0) return u"—"_q;
	if (unit != u"USD"_q) return Ui::FillAmountAndCurrency(amount, unit);
	const auto money = Model::Convert(
		{ amount, Model::Currency::UsdCents }, currency, _rates);
	if (!money || currency == Model::Currency::UsdCents) {
		return Ui::FillAmountAndCurrency(amount, unit);
	}
	return (currency == Model::Currency::Stars)
		? QString::number(money->amount) + u" ★"_q
		: QString::number(money->amount / 1e9, 'f', 4)
			+ u" GRAM"_q + (rateStale ? u" ~"_q : QString());
}

} // namespace Cg

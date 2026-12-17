/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_session.h"

#include <QtCore/QDateTime>
#include "lang/lang_keys.h"

namespace Cg {

void Session::watch(
		const QString &key,
		Model::Rule rule,
		int64 threshold,
		bool model) {
	const auto quote = quotes.value(key).toObject();
	const auto price = rule == Model::Rule::Above || rule == Model::Rule::Below;
	if (price && (threshold <= 0
		|| (!model && quote.value(u"unit"_q).toString() != u"USD"_q))) {
		return;
	}
	const auto id = key + u":"_q + QString::number(int(rule))
		+ (model && price ? u":model"_q : QString());
	auto data = QJsonObject();
	data[u"key"_q] = key;
	data[u"type"_q] = int(rule);
	data[u"threshold"_q] = qint64(price ? threshold : 0);
	data[u"model"_q] = model && price;
	data[u"state"_q] = -1;
	rules.insert(id, data);
	save();
	request(key);
	_repaint();
}

void Session::removeRule(const QString &id) {
	rules.remove(id);
	save();
	_repaint();
}

void Session::evaluate(const QString &key, const QJsonObject &quote) {
	const auto now = QDateTime::currentSecsSinceEpoch();
	const auto freshness = Model::Classify(quote.value(u"time"_q).toInteger(), now);
	auto changed = false;
	for (const auto &id : rules.keys()) {
		auto rule = rules.value(id).toObject();
		if (rule.value(u"key"_q).toString() != key) continue;
		const auto model = rule.value(u"model"_q).toBool();
		const auto floor = model
			? quote.value(u"modelFloor"_q).toInteger(-1)
			: (quote.value(u"unit"_q).toString() == u"USD"_q)
			? quote.value(u"floor"_q).toInteger(-1)
			: -1;
		const auto data = Model::Observation{
			floor,
			quote.value(u"listed"_q).toInteger(-1),
			quote.value(u"sale"_q).toInteger(-1),
		};
		auto state = Model::Amount(rule.value(u"state"_q).toInteger(-1));
		const auto fire = Model::Evaluate(
			Model::Rule(rule.value(u"type"_q).toInt()),
			rule.value(u"threshold"_q).toInteger(),
			data,
			freshness,
			state);
		if (state != rule.value(u"state"_q).toInteger(-1)) {
			rule[u"state"_q] = qint64(state);
			rules.insert(id, rule);
			changed = true;
		}
		if (fire) {
			const auto labels = QStringList{
				tr::lng_cg_below(tr::now), tr::lng_cg_above(tr::now),
				tr::lng_cg_listed(tr::now), tr::lng_cg_sold(tr::now) };
			feed.prepend(QDateTime::currentDateTime().toString(Qt::ISODate)
				+ u" · "_q + key + u" · "_q
				+ labels.value(rule.value(u"type"_q).toInt()));
			if (feed.size() > 100) feed.removeLast();
			unread = std::min(unread + 1, 100);
			persistState();
		}
	}
	if (changed) save();
}

void Session::acknowledge() {
	unread = 0;
	persistState();
	_repaint();
}

void Session::round() {
	if (rules.isEmpty() || !onboarded) return;
	const auto ids = rules.keys();
	const auto count = std::min(int(ids.size()), 10);
	for (auto i = 0; i != count; ++i) {
		_cursor %= int(ids.size());
		request(rules.value(ids[_cursor++]).toObject().value(u"key"_q).toString());
	}
}

} // namespace Cg

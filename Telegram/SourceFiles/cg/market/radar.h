/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <iterator>
#include <optional>
#include <utility>

namespace Cg {

struct RadarOffer {
	QString slug;
	qint64 stars = 0;
};

struct RadarOffers {
	QString collection;
	QList<RadarOffer> rows;
	qint64 timestamp = 0;
	qint64 retry = 0;
	bool loading = false;
	bool failed = false;

	bool begin(const QString &id, qint64 now) {
		if (loading || !id.toULongLong() || now < retry) return false;
		collection = id;
		rows.clear();
		timestamp = 0;
		loading = true;
		failed = false;
		return true;
	}

	void add(quint64 id, const QString &slug, qint64 stars) {
		if (!loading || id != collection.toULongLong() || stars <= 0
			|| slug.isEmpty() || rows.size() >= 10) return;
		for (const auto &row : std::as_const(rows)) {
			if (row.slug == slug) return;
		}
		auto i = rows.begin();
		while (i != rows.end() && i->stars <= stars) ++i;
		rows.insert(i, RadarOffer{ slug, stars });
	}

	void complete(qint64 now, int wait = 0) {
		loading = false;
		failed = (wait > 0);
		if (failed) rows.clear();
		timestamp = failed ? 0 : now;
		retry = now + (failed ? wait : 2);
	}

	bool usable(const QString &id, qint64 now) const {
		return id == collection && !failed && !loading && timestamp > 0
			&& now >= timestamp && now - timestamp < 60;
	}
};

struct RadarQuote {
	QString title;
	qint64 stars = 0;
	qint64 listings = 0;
};

class RadarBook {
public:
	using Catalog = QMap<QString, RadarQuote>;
	using Prices = QMap<QString, qint64>;

	static constexpr auto MaxBytes = 4 * 1024 * 1024;
	static constexpr auto Retention = 8 * 86400;
	static constexpr auto Cooldown = 60;
	static constexpr auto Fresh = 300;

	bool accept(Catalog catalog, qint64 now) {
		if (catalog.isEmpty() || now <= timestamp) return false;
		auto prices = Prices();
		for (auto i = catalog.cbegin(); i != catalog.cend(); ++i) {
			if (!i.key().isEmpty() && i->stars > 0 && i->listings > 0) {
				prices.insert(i.key(), i->stars);
			}
		}
		if (prices.size() != catalog.size()) return false;
		if (!_series.isEmpty() && _series.lastKey() >= now) return false;
		while (!_series.isEmpty() && _series.firstKey() < now - Retention) {
			_breaks.remove(_series.firstKey());
			_series.erase(_series.begin());
		}
		_previous = _series.isEmpty() ? Prices() : _series.last();
		previousTime = _series.isEmpty() ? 0 : _series.lastKey();
		if (previousTime / 3600 == now / 3600 && previousTime) {
			_previousBreaks = _breaks.take(previousTime);
			// A missing collection may be hidden by a later refresh in this hour.
			auto gaps = QSet<QString>();
			for (auto i = prices.cbegin(); i != prices.cend(); ++i) {
				if (!_previous.contains(i.key()) || _previousBreaks.contains(i.key())) {
					gaps.insert(i.key());
				}
			}
			if (!gaps.isEmpty()) _breaks.insert(now, gaps);
			_series.remove(previousTime);
		}
		_series.insert(now, prices);
		timestamp = now;
		rows = std::move(catalog);
		return true;
	}

	// Choose a single baseline for the entire ranking, never one per row.
	qint64 baseline(int days) const {
		if (!days) return previousTime;
		if (days != 1 && days != 7) return 0;
		const auto target = timestamp - days * 86400;
		const auto after = _series.lowerBound(target);
		const auto next = (after != _series.cend() && after.key() <= target + 3600)
			? after.key() : 0;
		if (after == _series.cbegin()) return next;
		const auto before = std::prev(after).key();
		return (before >= target - 3600 && (!next || target - before <= next - target))
			? before : next;
	}

	std::optional<double> change(const QString &id, qint64 since) const {
		if (!since || since >= timestamp) return std::nullopt;
		const auto i = _series.constFind(since);
		const auto price = (since == previousTime) ? _previous.value(id)
			: (i == _series.cend()) ? 0 : i->value(id);
		const auto current = rows.value(id).stars;
		if (price <= 0 || current <= 0) return std::nullopt;
		return 100. * (current - price) / price;
	}

	struct Point {
		qint64 time = 0;
		qint64 stars = 0;
		bool connected = false;
	};

	QList<Point> history(const QString &id, int days) const {
		if (!timestamp || (days != 1 && days != 7)) return {};
		auto result = QList<Point>();
		const auto start = timestamp - days * 86400;
		const auto limit = (days == 1 ? 2 : 24) * 3600;
		auto last = qint64(0);
		const auto append = [&](qint64 time, const Prices &prices, bool gap) {
			const auto price = prices.value(id);
			if (!price) {
				last = 0;
				return;
			}
			result.push_back({ time, price, !gap && last > 0 && time - last <= limit });
			last = time;
		};
		for (auto i = _series.lowerBound(start); i != _series.cend(); ++i) {
			// Include the previous refresh even if the hour has not changed.
			const auto includePrevious = (i.key() == timestamp && previousTime >= start
					&& previousTime / 3600 == timestamp / 3600);
			if (includePrevious) {
				append(previousTime, _previous, _previousBreaks.contains(id));
			}
			append(i.key(), i.value(), !includePrevious && _breaks.value(i.key()).contains(id));
		}
		return result;
	}

	QByteArray serialize() const {
		auto result = QByteArray("]");
		for (auto i = _series.cend(); i != _series.cbegin();) {
			--i;
			auto entry = QJsonArray{ i.key() };
			for (auto j = i->cbegin(); j != i->cend(); ++j) {
				entry.append(j.key());
				// Wrap the price when an intra-hour absence broke the line.
				if (_breaks.value(i.key()).contains(j.key())) {
					entry.append(QJsonArray{ j.value() });
				} else {
					entry.append(j.value());
				}
			}
			const auto bytes = QJsonDocument(entry).toJson(QJsonDocument::Compact);
			if (result.size() + bytes.size() + 2 > MaxBytes) break;
			if (result.size() > 1) result.prepend(',');
			result.prepend(bytes);
		}
		return result.prepend('[');
	}

	void restore(const QByteArray &data, qint64 now) {
		if (data.isEmpty() || data.size() > MaxBytes) return;
		const auto samples = QJsonDocument::fromJson(data).array();
		for (const auto &sample : samples) {
			const auto entry = sample.toArray();
			const auto time = entry.at(0).toInteger();
			if (time <= 0 || time >= now || time < now - Retention
				|| entry.size() % 2 == 0) continue;
			auto prices = Prices();
			auto gaps = QSet<QString>();
			for (auto i = 1; i < entry.size(); i += 2) {
				const auto id = entry.at(i).toString();
				const auto value = entry.at(i + 1);
				const auto gap = value.isArray() && value.toArray().size() == 1;
				const auto stars = gap ? value.toArray().at(0).toInteger() : value.toInteger();
				if (gap && stars > 0) gaps.insert(id);
				if (id.size() <= 20 && id.toULongLong() && stars > 0) prices.insert(id, stars);
			}
			if (prices.isEmpty()) continue;
			if (!_series.isEmpty()) {
				if (time <= _series.lastKey()) continue;
				if (time / 3600 == _series.lastKey() / 3600) {
					_breaks.remove(_series.lastKey());
					_series.erase(std::prev(_series.end()));
				}
			}
			_series.insert(time, prices);
			if (!gaps.isEmpty()) _breaks.insert(time, gaps);
		}
	}

	Catalog rows;
	qint64 timestamp = 0;
	qint64 previousTime = 0;

private:
	QMap<qint64, Prices> _series;
	QMap<qint64, QSet<QString>> _breaks;
	QSet<QString> _previousBreaks;
	Prices _previous;
};

} // namespace Cg

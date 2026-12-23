/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <iterator>
#include <optional>
#include <utility>

namespace Cg {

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
			_series.erase(_series.begin());
		}
		_previous = _series.isEmpty() ? Prices() : _series.last();
		previousTime = _series.isEmpty() ? 0 : _series.lastKey();
		if (previousTime / 3600 == now / 3600 && previousTime) {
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

	QByteArray serialize() const {
		auto result = QByteArray("]");
		for (auto i = _series.cend(); i != _series.cbegin();) {
			--i;
			auto entry = QJsonArray{ i.key() };
			for (auto j = i->cbegin(); j != i->cend(); ++j) {
				entry.append(j.key());
				entry.append(j.value());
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
			for (auto i = 1; i < entry.size(); i += 2) {
				const auto id = entry.at(i).toString();
				const auto stars = entry.at(i + 1).toInteger();
				if (id.size() <= 20 && id.toULongLong() && stars > 0) prices.insert(id, stars);
			}
			if (prices.isEmpty()) continue;
			if (!_series.isEmpty()) {
				if (time <= _series.lastKey()) continue;
				if (time / 3600 == _series.lastKey() / 3600) _series.erase(std::prev(_series.end()));
			}
			_series.insert(time, prices);
		}
	}

	Catalog rows;
	qint64 timestamp = 0;
	qint64 previousTime = 0;

private:
	QMap<qint64, Prices> _series;
	Prices _previous;
};

} // namespace Cg

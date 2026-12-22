/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <limits>
#include <cstdint>
#include <optional>

namespace Cg::Model {

using Amount = std::int64_t;

struct PortfolioSummary {
	std::array<int, 3> counts = {};
	Amount cents = 0;
	int priced = 0;
	bool saved = false;

	void add(bool username, bool number, Amount value, bool stale) {
		++counts[username ? 1 : number ? 2 : 0];
		if (username || number || value < 0
			|| value > std::numeric_limits<Amount>::max() - cents) {
			return;
		}
		cents += value;
		++priced;
		saved = saved || stale;
	}

	Amount estimate() const {
		return priced ? cents : -1;
	}
};

struct PortfolioPoint {
	Amount time = 0;
	Amount cents = 0;
	int gifts = 0;
};

class ValueHistory {
public:
	static constexpr auto Window = 30 * 86400;

	bool append(PortfolioPoint point, Amount now) {
		if (point.time <= 0 || point.time > now || now - point.time > Window
			|| point.cents < 0 || point.gifts <= 0) {
			return false;
		}
		if (!_points.empty() && point.time < _points.back().time) return false;
		_points.erase(_points.begin(), std::lower_bound(
			_points.begin(), _points.end(), now - Window,
			[](PortfolioPoint entry, Amount cutoff) { return entry.time < cutoff; }));
		if (!_points.empty() && point.time / 3600 == _points.back().time / 3600) {
			_points.back() = point;
		} else {
			_points.push_back(point);
		}
		return true;
	}

	bool record(const PortfolioSummary &summary, Amount now) {
		if (summary.saved || summary.priced != summary.counts[0]) return false;
		return append({ now, summary.estimate(), summary.priced }, now);
	}

	const std::vector<PortfolioPoint> &points() const {
		return _points;
	}

private:
	std::vector<PortfolioPoint> _points;
};

enum class Freshness { Fresh, Stale, Expired };

constexpr Freshness Classify(Amount timestamp, Amount now) {
	return (timestamp <= 0 || timestamp > now || now - timestamp > 86400)
		? Freshness::Expired
		: (now - timestamp < 300)
		? Freshness::Fresh
		: Freshness::Stale;
}

enum class Currency { UsdCents, Nanogram, Stars };

struct Money {
	Amount amount;
	Currency currency;
};

struct Rates {
	double usdPerGram = 0.;
	double usdPerStar = 0.;
};

inline std::optional<Money> Convert(Money value, Currency to, Rates rates) {
	if (value.amount < 0) return std::nullopt;
	if (value.currency == to) return value;
	const auto unit = [&](Currency currency) {
		return (currency == Currency::Stars)
			? rates.usdPerStar
			: (currency == Currency::Nanogram)
			? rates.usdPerGram / 1e9
			: 0.01;
	};
	const auto fromRate = unit(value.currency);
	const auto toRate = unit(to);
	if (!(fromRate > 0 && toRate > 0)
		|| !std::isfinite(fromRate) || !std::isfinite(toRate)) {
		return std::nullopt;
	}
	const auto result = std::round(value.amount * fromRate / toRate);
	if (!std::isfinite(result) || result >= 0x1p63) return std::nullopt;
	return Money{ Amount(result), to };
}

enum class Rule { Below, Above, Listed, Sold };

struct Observation {
	Amount floor = -1;
	Amount listed = -1;
	Amount saleTime = -1;
};

inline bool Evaluate(
		Rule rule,
		Amount threshold,
		Observation quote,
		Freshness freshness,
		Amount &state) {
	if (freshness != Freshness::Fresh) return false;
	if (rule == Rule::Sold || rule == Rule::Listed) {
		const auto sale = (rule == Rule::Sold);
		const auto next = sale ? quote.saleTime : quote.listed;
		if (next < 0 || (sale && next < state)) return false;
		const auto fire = state >= 0 && next > state && (sale || !state);
		state = next;
		return fire;
	}
	if (quote.floor < 0 || threshold <= 0) return false;
	const auto below = (rule == Rule::Below);
	const auto delta = below
		? threshold - quote.floor
		: quote.floor - threshold;
	if (delta > 0 && state != 1) {
		state = 1;
		return true;
	}
	if (delta < 0 && -delta >= threshold / 100) state = 0;
	return false;
}

template <typename String>
bool SameAsset(const String &a, const String &b, const String &x, const String &y) {
	return (a.size() != 0 && a == b) || (x.size() != 0 && x == y);
}

} // namespace Cg::Model

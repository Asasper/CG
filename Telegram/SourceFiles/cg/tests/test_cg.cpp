/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "../model/model.h"
#include "../companion/companion_geometry.h"
#include "../companion/companion_visibility.h"

#include <cstdio>
#include <string_view>

#define CHECK(condition) do { if (!(condition)) { \
	std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
	return 1; } } while (false)

int main() {
	using namespace Cg::Model;
	using namespace Cg::Companion;
	using namespace std::literals;
	auto summary = PortfolioSummary();
	CHECK(summary.estimate() == -1);
	summary.add(true, false, 300, true);
	summary.add(false, true, 600, true);
	summary.add(false, false, -1, false);
	CHECK(summary.estimate() == -1 && !summary.saved);
	summary.add(false, false, 0, false);
	CHECK(summary.estimate() == 0 && summary.priced == 1);
	summary.add(false, false, 123, true);
	CHECK(summary.counts[0] == 3 && summary.counts[1] == 1 && summary.counts[2] == 1);
	CHECK(summary.estimate() == 123 && summary.priced == 2 && summary.saved);
	summary.add(false, false, std::numeric_limits<Amount>::max(), false);
	CHECK(summary.estimate() == 123 && summary.priced == 2);
	auto history = ValueHistory();
	auto sample = PortfolioSummary();
	CHECK(!history.record(sample, 3600));
	sample.add(false, false, 1200, false);
	CHECK(history.record(sample, 3600));
	CHECK(history.record(sample, 3700));
	CHECK(history.points().size() == 1 && history.points().front().time == 3700);
	CHECK(!history.append({ 3400, 900, 1 }, 3800));
	CHECK(!history.append({ 4000, 900, 1 }, 3800));
	CHECK(!history.append({ 3800, -1, 1 }, 3800));
	CHECK(!history.append({ 3800, 1200, 0 }, 3800));
	CHECK(!history.append({ 1, 1200, 1 }, ValueHistory::Window + 2));
	sample.saved = true;
	CHECK(!history.record(sample, 7200));
	sample.saved = false;
	sample.add(false, false, -1, false);
	CHECK(!history.record(sample, 7200));
	for (auto i = 2; i <= 800; ++i) {
		CHECK(history.append({ i * 3600, 1400, 2 }, i * 3600));
	}
	CHECK(history.points().size() == 721);
	CHECK(history.points().front().time == 80 * 3600);
	CHECK(history.change(800 * 3600, 30).has_value());
	CHECK(!history.change(800 * 3600, 2));
	auto trend = ValueHistory();
	const auto now = 1000000;
	auto latestOnly = ValueHistory();
	CHECK(latestOnly.append({ now, 900, 2 }, now));
	CHECK(!latestOnly.change(now, 7));
	CHECK(!trend.change(now, 7));
	CHECK(trend.append({ now - 7 * 86400 + 1800, 800, 2 }, now));
	CHECK(!trend.change(now, 7));
	CHECK(trend.append({ now, 1000, 2 }, now));
	const auto week = trend.change(now, 7);
	CHECK(week && week->difference() == 200 && week->percent() == 25.);
	CHECK(!trend.change(now, 1));
	CHECK(!trend.change(now + 3601, 7));
	CHECK(!trend.change(now - 1, 7));
	CHECK(trend.append({ now, 400, 2 }, now));
	CHECK(trend.change(now, 7)->percent() == -50.);
	CHECK(trend.append({ now, 1200, 3 }, now));
	CHECK(!trend.change(now, 7)->percent());
	auto zero = ValueHistory();
	CHECK(zero.append({ now - 86400, 0, 1 }, now));
	CHECK(zero.append({ now, 10, 1 }, now));
	CHECK(!zero.change(now, 1)->percent());
	auto panel = Visibility();
	CHECK(panel.visible(false, true));
	panel.dismissed = true;
	CHECK(!panel.visible(false, true));
	CHECK(Visibility{ panel.enabled }.visible(false, true));
	panel.toggle();
	CHECK(panel.visible(false, true));
	panel.toggle();
	CHECK(!Visibility{ panel.enabled }.visible(false, true));
	panel.toggle();
	CHECK(!panel.visible(true, true));
	CHECK(!panel.visible(false, false));
	CHECK(panel.visible(false, true));
	const auto mainRect = Rect{ 0, 0, 500, 600 };
	const auto monitors = [](Rect r) {
		return (r.x >= -400 && r.x + r.width <= 0)
			|| (r.x >= 0 && r.x + r.width <= 820);
	};
	CHECK(Dock(mainRect, 300, Side::Left, monitors) == Side::Left);
	CHECK(Dock(mainRect, 300, Side::Right, monitors) == Side::Right);
	CHECK(Dock(mainRect, 370, Side::Right, monitors) == Side::Left);
	CHECK(Dock(mainRect, 420, Side::Right, monitors) == Side::Free);
	CHECK(Snap(mainRect, {516, 0, 300, 600}, 16) == Side::Right);
	CHECK(Snap(mainRect, {517, 0, 300, 600}, 16) == Side::Free);
	CHECK(Snap(mainRect, {-310, 5, 300, 600}, 16) == Side::Left);
	CHECK(Snap(mainRect, {500, 700, 300, 600}, 16) == Side::Free);
	CHECK(Classify(1, 300) == Freshness::Fresh);
	CHECK(Classify(1, 301) == Freshness::Stale);
	CHECK(Classify(1, 86401) == Freshness::Stale);
	CHECK(Classify(1, 86402) == Freshness::Expired);
	CHECK(Classify(2, 1) == Freshness::Expired);
	CHECK(Classify(0, 1) == Freshness::Expired);
	const auto rates = Rates{ 2., .015 };
	CHECK(Convert({1, Currency::Stars}, Currency::UsdCents, rates)->amount == 2);
	CHECK(Convert({100, Currency::UsdCents}, Currency::Nanogram, rates)->amount == 500000000);
	CHECK(Convert({15000000, Currency::Nanogram}, Currency::Stars, rates)->amount == 2);
	CHECK(!Convert({1, Currency::UsdCents}, Currency::Stars, {}));
	CHECK(!Convert({INT64_MAX, Currency::Stars}, Currency::Nanogram, rates));
	CHECK(SameAsset("a"sv, "a"sv, ""sv, "x"sv));
	CHECK(SameAsset(""sv, ""sv, "x"sv, "x"sv));
	CHECK(!SameAsset(""sv, ""sv, "x"sv, "y"sv));
	auto state = Amount(-1);
	const auto fresh = Freshness::Fresh;
	CHECK(!Evaluate(Rule::Below, 1000, {990}, Freshness::Stale, state));
	CHECK(Evaluate(Rule::Below, 1000, {990}, fresh, state));
	CHECK(!Evaluate(Rule::Below, 1000, {1001}, fresh, state));
	CHECK(!Evaluate(Rule::Below, 1000, {990}, fresh, state));
	CHECK(!Evaluate(Rule::Below, 1000, {1010}, fresh, state));
	CHECK(Evaluate(Rule::Below, 1000, {999}, fresh, state));
	state = -1;
	CHECK(Evaluate(Rule::Above, 1000, {1001}, fresh, state));
	state = -1;
	CHECK(!Evaluate(Rule::Listed, 0, {-1, 0}, fresh, state));
	CHECK(Evaluate(Rule::Listed, 0, {-1, 1}, fresh, state));
	CHECK(!Evaluate(Rule::Listed, 0, {-1, 2}, fresh, state));
	state = -1;
	CHECK(!Evaluate(Rule::Sold, 0, {-1, -1, 1}, fresh, state));
	CHECK(Evaluate(Rule::Sold, 0, {-1, -1, 2}, fresh, state));
	CHECK(!Evaluate(Rule::Sold, 0, {-1, -1, 2}, fresh, state));
	CHECK(!Evaluate(Rule::Sold, 0, {-1, -1, 3}, Freshness::Expired, state));
	CHECK(state == 2);
	CHECK(!Evaluate(Rule::Sold, 0, {-1, -1, 1}, fresh, state));
	CHECK(state == 2);
	state = -1;
	CHECK(!Evaluate(Rule::Above, 50, {-1}, fresh, state));
	CHECK(!Evaluate(Rule::Above, 50, {50}, fresh, state));
	CHECK(Evaluate(Rule::Above, 50, {51}, fresh, state));
	CHECK(!Evaluate(Rule::Above, 50, {49}, fresh, state));
	CHECK(Evaluate(Rule::Above, 50, {52}, fresh, state));
	CHECK(!Convert({-1, Currency::Stars}, Currency::UsdCents, rates));
	CHECK(!SameAsset(""sv, ""sv, ""sv, ""sv));
	CHECK(Dock(mainRect, 300, Side::Free, monitors) == Side::Free);
	return 0;
}

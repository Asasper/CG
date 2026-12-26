/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "../market/radar.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
	auto offers = Cg::RadarOffers();
	const auto first = QString::number(1);
	const auto second = QString::number(2);
	CHECK(!offers.begin(QString(), 100));
	CHECK(offers.begin(first, 100));
	CHECK(!offers.begin(second, 101));
	offers.add(2, first, 3);
	offers.add(1, first, 0);
	offers.add(1, first, 80);
	offers.add(1, first, 90);
	offers.add(1, second, 50);
	offers.complete(110);
	CHECK(offers.rows.size() == 2 && offers.rows.first().stars == 50);
	CHECK(offers.usable(first, 110) && !offers.usable(second, 110));
	CHECK(!offers.usable(first, 109) && !offers.usable(first, 170));
	CHECK(!offers.begin(second, 111));
	CHECK(offers.begin(second, 112) && offers.rows.isEmpty());
	offers.complete(113, 90);
	CHECK(!offers.begin(first, 202) && offers.begin(first, 203));
	for (auto i = 1; i <= 20; ++i) offers.add(1, QString::number(i), i);
	CHECK(offers.rows.size() == 10);
	using Book = Cg::RadarBook;
	const auto id = QString::number(42);
	const auto other = QString::number(43);
	const auto sample = [&](qint64 price) {
		return Book::Catalog{ { id, { id, price, 5 } } };
	};
	constexpr auto Day = 86400;
	constexpr auto Target = Day * 100 + 16 * 3600 + 58 * 60;
	auto book = Book();
	CHECK(!book.accept({}, Target));
	CHECK(!book.accept(sample(0), Target));
	CHECK(book.accept(sample(50), Target - 59 * 60));
	CHECK(book.accept(sample(80), Target - 57 * 60));
	CHECK(book.accept(sample(100), Target + 120));
	CHECK(!book.accept(sample(90), Target + 120));
	auto copy = Book();
	copy.restore(book.serialize(), Target + Day);
	CHECK(copy.rows.isEmpty());
	CHECK(copy.accept(sample(125), Target + Day));
	CHECK(copy.baseline(1) == Target + 120);
	CHECK(copy.change(id, copy.baseline(1)) == 25.);
	CHECK(!copy.change(other, copy.baseline(1)));
	CHECK(!copy.baseline(7));
	CHECK(copy.accept(sample(100), Target + Day + 60));
	CHECK(copy.change(id, copy.baseline(0)) == -20.);
	CHECK(copy.accept(sample(110), Target + 7 * Day));
	CHECK(copy.baseline(7) == Target + 120);
	CHECK(!copy.baseline(1));
	auto restored = Book();
	restored.restore("invalid", Target);
	restored.restore(copy.serialize(), Target + 16 * Day);
	CHECK(restored.accept(sample(80), Target + 16 * Day));
	CHECK(!restored.baseline(0));
	auto chart = Book();
	constexpr auto Start = 100 * Day;
	CHECK(chart.history(id, 1).isEmpty());
	CHECK(chart.accept(sample(100), Start));
	CHECK(chart.accept(sample(110), Start + 90));
	CHECK(chart.history(id, 1).size() == 2);
	CHECK(chart.history(id, 1).last().connected);
	CHECK(chart.accept({ { other, { other, 50, 1 } } }, Start + 3600));
	CHECK(chart.accept(sample(140), Start + 7200));
	CHECK(!chart.history(id, 1).last().connected);
	CHECK(chart.accept(sample(100), Start + 6 * 3600));
	CHECK(!chart.history(id, 1).last().connected);
	CHECK(chart.history(id, 7).last().connected);
	CHECK(chart.accept(sample(100), Start + 2 * Day));
	CHECK(chart.history(id, 1).size() == 1);
	CHECK(chart.history(id, 7).size() == 4);
	CHECK(!chart.history(id, 7).last().connected);
	CHECK(chart.history(id, 2).isEmpty());
	auto gap = Book();
	CHECK(gap.accept(sample(100), Start + 3000));
	CHECK(gap.accept({ { other, { other, 50, 1 } } }, Start + 3600));
	CHECK(gap.accept(sample(105), Start + 4200));
	CHECK(gap.accept(sample(110), Start + 4800));
	const auto line = gap.history(id, 1);
	CHECK(line.size() == 3 && !line.at(1).connected && line.last().connected);
	auto reload = Book();
	reload.restore(gap.serialize(), Start + 7200);
	CHECK(reload.accept(sample(125), Start + 7200));
	const auto after = reload.history(id, 1);
	CHECK(after.size() == 3 && !after.at(1).connected && after.last().connected);
	auto large = Book();
	auto catalog = Book::Catalog();
	for (auto i = 1; i <= 1200; ++i) {
		catalog.insert(QString::number(1000000000000000000LL + i), { id, 100, 1 });
	}
	for (auto i = 0; i < 192; ++i) {
		const auto ok = large.accept(catalog, Target + i * 3600);
		CHECK(ok);
	}
	const auto bytes = large.serialize();
	CHECK(bytes.size() <= Book::MaxBytes);
	auto recent = Book();
	recent.restore(bytes, Target + 8 * Day);
	CHECK(recent.accept(sample(110), Target + 8 * Day));
	CHECK(recent.baseline(0) == Target + 191 * 3600);
}

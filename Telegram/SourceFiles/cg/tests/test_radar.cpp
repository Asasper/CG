/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "../market/radar.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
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

/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Cg::Companion {

enum class Side { Free, Left, Right };

struct Rect {
	int x, y, width, height;
};

constexpr Side Snap(Rect main, Rect panel, int distance) {
	if (main.y >= panel.y + panel.height
		|| panel.y >= main.y + main.height) {
		return Side::Free;
	}
	const auto withinThreshold = [=](int gap) {
		return gap >= -distance && gap <= distance;
	};
	return withinThreshold(panel.x - main.x - main.width)
		? Side::Right
		: withinThreshold(main.x - panel.x - panel.width)
		? Side::Left
		: Side::Free;
}

template <typename Fits>
constexpr Side Dock(Rect main, int width, Side preferred, Fits fits) {
	if (preferred == Side::Free) return preferred;
	const auto room = [&](Side side) {
		return fits(Rect{
			(side == Side::Left) ? main.x - width : main.x + main.width,
			main.y, width, main.height });
	};
	const auto other = (preferred == Side::Left) ? Side::Right : Side::Left;
	return room(preferred) ? preferred : room(other) ? other : Side::Free;
}

} // namespace Cg::Companion

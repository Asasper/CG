/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Cg::Companion {

// A menu choice survives restarts. The title bar only dismisses this window.
struct Visibility {
	bool enabled = true;
	bool dismissed = false;

	void toggle() {
		enabled = !enabled || dismissed;
		dismissed = false;
	}

	bool visible(bool locked, bool mainVisible) const {
		return enabled && !dismissed && mainVisible && !locked;
	}
};

} // namespace Cg::Companion

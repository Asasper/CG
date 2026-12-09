/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_hooks.h"

#include "cg/access/access_gate.h"
#include "cg/updates/updates_checker.h"

namespace Cg {
namespace {

std::unique_ptr<Updates::Checker> GlobalUpdates;

} // namespace

bool PassAccessGate() {
	return Access::Unlock();
}

void Start() {
	GlobalUpdates = std::make_unique<Updates::Checker>();
	GlobalUpdates->start();
}

void Finish() {
	GlobalUpdates = nullptr;
}

} // namespace Cg

/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/cg_hooks.h"

#include "cg/access/access_gate.h"
#include "cg/companion/companion_window.h"
#include "cg/updates/updates_checker.h"

namespace Cg {
namespace {

std::unique_ptr<Manager> GlobalManager;
std::unique_ptr<Updates::Checker> GlobalUpdates;

} // namespace

bool PassAccessGate() {
	return Access::Unlock();
}

void ReopenCompanion() {
	if (GlobalManager) GlobalManager->reopen();
}

void Toggle() {
	if (GlobalManager) GlobalManager->toggle();
}

void UniqueGiftShown(Main::Session *session, const Data::UniqueGift &gift) {
	if (GlobalManager) GlobalManager->follow(session, gift);
}

void Start() {
	LOG(("CG: started"));
	GlobalManager = std::make_unique<Manager>();
	GlobalUpdates = std::make_unique<Updates::Checker>();
	GlobalUpdates->start();
}

void Finish() {
	GlobalManager = nullptr;
	GlobalUpdates = nullptr;
}

} // namespace Cg

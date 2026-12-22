/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Main { class Session; }
namespace Data { struct UniqueGift; }

namespace Cg {

void Toggle();
void ReopenCompanion();
void UniqueGiftShown(Main::Session *session, const Data::UniqueGift &gift);

[[nodiscard]] bool PassAccessGate();
void Start();
void Finish();

} // namespace Cg

/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Cg {

#ifdef CG_VERSION_STR
inline constexpr auto kVersion = CG_VERSION_STR;
#else // CG_VERSION_STR
inline constexpr auto kVersion = "0.0.0";
#endif // CG_VERSION_STR

inline constexpr auto kRepository = "Asasper/CG";

} // namespace Cg

/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/access/access_gate.h"

#include "lang/lang_keys.h"
#include "settings.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>

namespace Cg::Access {
namespace {

constexpr auto kSalt = "7c93c11857a7334895cef245279608af";
constexpr auto kExpectedHash
	= "694a31758117344bdf1e0e435826f7eae1791931ed76f2e48c243d69ea9a2d86";
constexpr auto kIterations = 100000;

[[nodiscard]] QString Normalize(const QString &code) {
	return code.trimmed().toUpper();
}

[[nodiscard]] bool IsRight(const QString &code) {
	auto value = QByteArray(kSalt) + Normalize(code).toUtf8();
	for (auto i = 0; i != kIterations; ++i) {
		value = QCryptographicHash::hash(value, QCryptographicHash::Sha256);
	}
	return (value.toHex() == QByteArray(kExpectedHash));
}

[[nodiscard]] QString RememberedCodePath() {
	return cWorkingDir() + u"tdata/cg_access"_q;
}

[[nodiscard]] QString ReadRememberedCode() {
	auto file = QFile(RememberedCodePath());
	return file.open(QIODevice::ReadOnly)
		? QString::fromUtf8(file.readAll())
		: QString();
}

void RememberCode(const QString &code) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto file = QFile(RememberedCodePath());
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(Normalize(code).toUtf8());
	}
}

} // namespace

bool Unlock() {
	if (IsRight(ReadRememberedCode())) {
		return true;
	}
	while (true) {
		auto ok = false;
		const auto code = QInputDialog::getText(
			nullptr,
			u"CG"_q,
			tr::lng_cg_access_prompt(tr::now),
			QLineEdit::Normal,
			QString(),
			&ok);
		if (!ok) {
			return false;
		} else if (IsRight(code)) {
			RememberCode(code);
			return true;
		}
		QMessageBox::warning(
			nullptr,
			u"CG"_q,
			tr::lng_cg_access_wrong(tr::now));
	}
}

} // namespace Cg::Access

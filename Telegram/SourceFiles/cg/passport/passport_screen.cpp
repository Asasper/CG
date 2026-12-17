/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/companion/companion_window.h"

#include "cg/cg_session.h"
#include "lang/lang_keys.h"

#include <QtCore/QDateTime>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

namespace Cg {

void Manager::renderPassport() {
	if (!_session || _selected.isEmpty()) return;
	const auto &s = *_session;
	const auto gift = !_selected.startsWith('@') && !_selected.startsWith('+');
	const auto quote = s.quotes.value(_selected).toObject();
	const auto unit = quote.value(u"unit"_q).toString();
	const auto when = quote.value(u"time"_q).toInteger();
	const auto age = Model::Classify(when, QDateTime::currentSecsSinceEpoch());
	const auto expired = (age == Model::Freshness::Expired);
	const auto stale = (age == Model::Freshness::Stale) || s.restored.contains(_selected);
	_rule->setVisible(gift);
	_model->setVisible(gift);
	_threshold->setVisible(gift);
	_watch->setVisible(gift);
	_watch->setEnabled(!expired && (_rule->currentIndex() >= 2
		|| _model->isChecked() || unit == u"USD"_q));
	auto rows = QStringList{ _selected };
	const auto asset = s.assets.value(_selected.toLower(), s.inspected.value(_selected));
	if (!asset.owner.isEmpty()) rows << asset.owner;
	if (s.errors.contains(_selected)) rows << tr::lng_cg_failed(tr::now);
	if (!gift) {
		if (s.purchases.contains(_selected)) {
			rows << tr::lng_cg_buy(tr::now) + u"  "_q + s.purchases.value(_selected);
		} else if (!s.errors.contains(_selected)) {
			rows << tr::lng_cg_loading(tr::now);
		}
	} else if (expired) {
		rows << ((when || s.errors.contains(_selected))
			? tr::lng_cg_expired(tr::now) : tr::lng_cg_loading(tr::now));
	} else {
		rows << (stale ? tr::lng_cg_stale(tr::now) : tr::lng_cg_time(tr::now))
			+ u"  "_q + QDateTime::fromSecsSinceEpoch(when).toString(Qt::ISODate);
		const auto line = [&](QString label, QString key) {
			rows << label + u"  "_q + s.price(quote.value(key).toInteger(-1), unit);
		};
		line(tr::lng_cg_value(tr::now), u"value"_q);
		line(tr::lng_cg_floor(tr::now), u"floor"_q);
		line(tr::lng_cg_average(tr::now), u"average"_q);
		line(tr::lng_cg_last(tr::now), u"last"_q);
		if (quote.value(u"fragment"_q).toBool()) rows.last() += u" · Fragment"_q;
		line(tr::lng_cg_initial(tr::now), u"initial"_q);
		rows.last() += u" · %1 ★"_q.arg(quote.value(u"stars"_q).toInteger());
		const auto count = [&](QString label, QString key) {
			if (quote.contains(key)) rows << label + u"  "_q + QString::number(
				quote.value(key).toInteger());
		};
		count(tr::lng_cg_count(tr::now), u"count"_q);
		count(tr::lng_cg_external(tr::now), u"external"_q);
		rows << quote.value(u"model"_q).toString(asset.model);
		count(tr::lng_cg_model(tr::now), u"modelFloor"_q);
		if (s.rateStale && s.currency == Model::Currency::Nanogram) {
			rows << tr::lng_cg_rate(tr::now);
		}
	}
	_details->setText(rows.join(QChar('\n')));
}

} // namespace Cg

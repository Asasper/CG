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
	updatePreview();
	_title->setToolTip(_selected);
	_title->setText(_title->fontMetrics().elidedText(
		_selected, Qt::ElideMiddle, qMax(100, width() - 124)));
	_metrics->setVisible(gift && !expired);
	_note->setVisible(gift);
	auto rows = QStringList();
	const auto asset = s.assets.value(_selected.toLower(), s.inspected.value(_selected));
	const auto model = quote.value(u"model"_q).toString(asset.model);
	auto traits = QStringList();
	if (!model.isEmpty()) traits << model;
	if (!asset.backdrop.isEmpty()) traits << asset.backdrop;
	_attributes->setVisible(gift && !traits.isEmpty());
	_attributes->setText(traits.join(u"  ·  "_q));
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
			+ u"  "_q + QDateTime::fromSecsSinceEpoch(when).toString(u"dd MMM yyyy, HH:mm"_q);
		const auto line = [&](QString label, QString key) {
			rows << label + u"  "_q + s.price(quote.value(key).toInteger(-1), unit);
		};
		const auto fields = QStringList{ u"value"_q, u"floor"_q, u"average"_q, u"last"_q };
		for (auto i = 0; i != 4; ++i) {
			_prices[i]->setText(s.price(quote.value(fields[i]).toInteger(-1), unit));
		}
		if (quote.value(u"fragment"_q).toBool()) {
			rows << tr::lng_cg_last(tr::now) + u" · Fragment"_q;
		}
		line(tr::lng_cg_initial(tr::now), u"initial"_q);
		const auto stars = quote.value(u"stars"_q).toInteger(-1);
		if (stars > 0) rows.last() += u" · %1 ★"_q.arg(stars);
		const auto count = [&](QString label, QString key) {
			if (quote.contains(key)) rows << label + u"  "_q + QString::number(
				quote.value(key).toInteger());
		};
		count(tr::lng_cg_count(tr::now), u"count"_q);
		count(tr::lng_cg_external(tr::now), u"external"_q);
		count(tr::lng_cg_model(tr::now), u"modelFloor"_q);
		if (s.rateStale && s.currency == Model::Currency::Nanogram) {
			rows << tr::lng_cg_rate(tr::now);
		}
	}
	_details->setText(rows.join(QChar('\n')));
}

} // namespace Cg

/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/companion/companion_window.h"

#include "cg/cg_session.h"
#include "lang/lang_keys.h"

#include <limits>
#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

namespace Cg {
namespace {

QLabel *Label(QString text) {
	const auto result = new QLabel(text);
	result->setTextFormat(Qt::PlainText);
	result->setWordWrap(true);
	result->setTextInteractionFlags(Qt::TextSelectableByMouse);
	return result;
}

QStringList Rules() {
	return { tr::lng_cg_below(tr::now), tr::lng_cg_above(tr::now),
		tr::lng_cg_listed(tr::now), tr::lng_cg_sold(tr::now) };
}

QString Current(QListWidget *list) {
	const auto item = list->currentItem();
	return item ? item->data(Qt::UserRole).toString() : QString();
}

void Row(QListWidget *list, QString key, QString text, QString selected) {
	const auto item = new QListWidgetItem(text, list);
	item->setData(Qt::UserRole, key);
	if (key == selected) list->setCurrentItem(item);
}

} // namespace

void Manager::setup() {
	_content = std::make_unique<QWidget>();
	layout()->addWidget(_content.get());
	const auto root = new QVBoxLayout(_content.get());
	_stack = new QStackedWidget();
	root->addWidget(_stack);
	_stack->addWidget(Label(tr::lng_cg_login(tr::now)));
	const auto button = [&](QString title, Fn<void()> handler) {
		const auto result = new QPushButton(title);
		connect(result, &QPushButton::clicked, result, [=] { handler(); });
		return result;
	};
	const auto intro = new QWidget();
	const auto welcome = new QVBoxLayout(intro);
	welcome->addStretch();
	welcome->addWidget(Label(tr::lng_cg_intro(tr::now)));
	welcome->addWidget(button(tr::lng_cg_scan(tr::now), [=] { startScan(); }));
	welcome->addWidget(button(tr::lng_cg_add(tr::now), [=] {
		if (!_session) return;
		_session->begin(false);
		refresh();
		_tabs->setCurrentIndex(2);
		_address->setFocus();
	}));
	welcome->addStretch();
	_stack->addWidget(intro);
	_tabs = new QTabWidget();
	_stack->addWidget(_tabs);
	const auto tab = [&](QString name) {
		const auto page = new QWidget();
		_tabs->addTab(page, name);
		return new QVBoxLayout(page);
	};
	const auto assets = tab(tr::lng_cg_assets(tr::now));
	_status = Label({});
	assets->addWidget(_status);
	_currency = new QComboBox();
	_currency->addItems({ u"USD"_q, u"Gram"_q, u"Stars"_q });
	connect(_currency, &QComboBox::currentIndexChanged, this, [=](int index) {
		if (_moving || !_session) return;
		_session->currency = Model::Currency(index);
		if (index == 1) _session->refreshRate();
		save();
		refresh();
	});
	assets->addWidget(_currency);
	_filter = new QLineEdit();
	_filter->setPlaceholderText(tr::lng_cg_filter(tr::now));
	connect(_filter, &QLineEdit::textChanged, this, [=] { refresh(); });
	assets->addWidget(_filter);
	_portfolio = new QListWidget();
	connect(_portfolio, &QListWidget::itemClicked, this, [=] {
		showAsset(Current(_portfolio));
	});
	connect(_portfolio, &QListWidget::itemActivated, this, [=] {
		showAsset(Current(_portfolio));
	});
	assets->addWidget(_portfolio, 1);
	const auto slug = new QLineEdit();
	slug->setPlaceholderText(tr::lng_cg_slug(tr::now));
	assets->addWidget(slug);
	assets->addWidget(button(tr::lng_cg_open(tr::now), [=] {
		const auto text = slug->text().trimmed();
		showAsset(text.isEmpty() ? Current(_portfolio) : text);
	}));
	assets->addWidget(button(tr::lng_cg_scan(tr::now), [=] { startScan(); }));
	assets->addWidget(button(tr::lng_cg_refresh(tr::now), [=] {
		if (_session) _session->begin(false);
	}));

	const auto watch = tab(tr::lng_cg_watchlist(tr::now));
	_rules = new QListWidget();
	connect(_rules, &QListWidget::itemActivated, this, [=] {
		showAsset(Current(_rules).section(':', 0, 0));
	});
	watch->addWidget(_rules);
	watch->addWidget(button(tr::lng_cg_remove(tr::now), [=] {
		if (_session) _session->removeRule(Current(_rules));
	}));
	watch->addWidget(Label(tr::lng_cg_alerts(tr::now)));
	_feed = new QListWidget();
	watch->addWidget(_feed);
	watch->addWidget(button(tr::lng_cg_read(tr::now), [=] {
		if (_session) _session->acknowledge();
	}));

	const auto settingsPage = new QWidget();
	const auto settings = new QVBoxLayout(settingsPage);
	const auto settingsScroll = new QScrollArea();
	settingsScroll->setWidgetResizable(true);
	settingsScroll->setWidget(settingsPage);
	_tabs->addTab(settingsScroll, tr::lng_cg_settings(tr::now));
	_side = new QComboBox();
	_side->addItems({ tr::lng_cg_free(tr::now), tr::lng_cg_left(tr::now),
		tr::lng_cg_right(tr::now) });
	connect(_side, &QComboBox::currentIndexChanged, this, [=] {
		if (!_moving) { dock(); save(); }
	});
	settings->addWidget(_side);
	_follow = new QCheckBox(tr::lng_cg_follow(tr::now));
	connect(_follow, &QCheckBox::clicked, this, [=] { save(); });
	settings->addWidget(_follow);
	settings->addWidget(Label(tr::lng_cg_wallet_info(tr::now)));
	_wallets = new QListWidget();
	settings->addWidget(_wallets);
	settings->addWidget(button(tr::lng_cg_disconnect(tr::now), [=] {
		if (_session) _session->removeWallet(Current(_wallets));
	}));
	_address = new QLineEdit();
	_address->setPlaceholderText(tr::lng_cg_address(tr::now));
	_label = new QLineEdit();
	_label->setPlaceholderText(tr::lng_cg_label(tr::now));
	settings->addWidget(_address);
	settings->addWidget(_label);
	const auto warning = Label({});
	settings->addWidget(warning);
	settings->addWidget(button(tr::lng_cg_add(tr::now), [=] {
		if (!_session || !_session->addWallet(_address->text(), _label->text())) {
			warning->setText(tr::lng_cg_invalid(tr::now));
			return;
		}
		warning->clear();
		_address->clear();
		_label->clear();
		refresh();
	}));

	const auto key = new QLineEdit();
	key->setPlaceholderText(tr::lng_cg_optional_key(tr::now));
	key->setEchoMode(QLineEdit::Password);
	key->setMaxLength(512);
	settings->addWidget(key);
	settings->addWidget(button(tr::lng_cg_save_key(tr::now), [=] {
		if (!_session || key->text().isEmpty()) return;
		const auto ok = _session->setApiKey(key->text());
		key->clear();
		warning->setText(ok ? tr::lng_cg_saved(tr::now) : tr::lng_cg_bad_key(tr::now));
	}));
	settings->addWidget(button(tr::lng_cg_remove_key(tr::now), [=] {
		if (_session && _session->setApiKey({})) {
			key->clear();
			warning->setText(tr::lng_cg_removed(tr::now));
		}
	}));

	const auto page = new QWidget();
	const auto passport = new QVBoxLayout(page);
	passport->addWidget(button(tr::lng_cg_back(tr::now), [=] {
		_selected.clear();
		_stack->setCurrentIndex(2);
		_tabs->setCurrentIndex(_back);
	}));
	_details = Label({});
	passport->addWidget(_details);
	passport->addWidget(button(tr::lng_cg_refresh(tr::now), [=] {
		if (_session) _session->request(_selected);
	}));
	passport->addWidget(button(tr::lng_cg_market(tr::now), [=] {
		const auto path = _selected.startsWith('@')
			? u"username/"_q + _selected.mid(1)
			: _selected.startsWith('+')
			? u"number/"_q + _selected.mid(1)
			: u"gift/"_q + _selected.toLower();
		QDesktopServices::openUrl(QUrl(u"https://fragment.com/"_q + path));
	}));
	_rule = new QComboBox();
	_rule->addItems(Rules());
	_model = new QCheckBox(tr::lng_cg_model(tr::now));
	_threshold = new QDoubleSpinBox();
	_threshold->setRange(0.01, 100000000.);
	_threshold->setValue(1.);
	connect(_model, &QCheckBox::toggled, this, [=](bool model) {
		_threshold->setDecimals(model ? 0 : 2);
		_threshold->setMinimum(model ? 1. : .01);
		renderPassport();
	});
	connect(_rule, &QComboBox::currentIndexChanged, this, [=](int index) {
		_threshold->setEnabled(index < 2);
		_model->setEnabled(index < 2);
		renderPassport();
	});
	_watch = button(tr::lng_cg_watch(tr::now), [=] {
		if (!_session) return;
		const auto model = _model->isChecked() && _model->isEnabled();
		_session->watch(_selected, Model::Rule(_rule->currentIndex()),
			qRound64(_threshold->value() * (model ? 1 : 100)), model);
		_selected.clear();
		_stack->setCurrentIndex(2);
		_tabs->setCurrentIndex(1);
	});
	passport->addWidget(Label(tr::lng_cg_note(tr::now)));
	passport->addWidget(_rule);
	passport->addWidget(_model);
	passport->addWidget(_threshold);
	passport->addWidget(_watch);
	passport->addStretch();
	const auto scroll = new QScrollArea();
	scroll->setWidgetResizable(true);
	scroll->setWidget(page);
	_stack->addWidget(scroll);
}

void Manager::showAsset(QString key) {
	if (!_session || !QRegularExpression(
		u"^(@[a-zA-Z0-9_]+|[+]888[0-9]+|[a-zA-Z0-9_]+-[0-9]+)$"_q)
			.match(key).hasMatch()) {
		return;
	}
	if (!_selected.isEmpty() && _selected == key) return;
	_back = _tabs->currentIndex();
	_selected = key;
	_stack->setCurrentIndex(3);
	renderPassport();
	_session->request(key);
}

void Manager::refresh() {
	if (!_session || !_session->onboarded) {
		_stack->setCurrentIndex(_session ? 1 : 0);
		return;
	}
	const auto &s = *_session;
	if (_selected.isEmpty()) _stack->setCurrentIndex(2);
	const auto asset = Current(_portfolio);
	_portfolio->clear();
	auto sum = int64(0);
	auto priced = 0;
	for (const auto &item : s.assets) {
		const auto origin = item.wallet ? tr::lng_cg_wallet(tr::now)
			: item.hosted ? tr::lng_cg_hosted(tr::now) : tr::lng_cg_profile(tr::now);
		const auto description = item.key + u"  "_q + item.model + u"  "_q + item.backdrop;
		const auto cached = s.quotes.value(item.key).toObject();
		const auto recent = Model::Classify(cached.value(u"time"_q).toInteger(),
			QDateTime::currentSecsSinceEpoch());
		const auto useQuote = recent != Model::Freshness::Expired
			&& cached.value(u"unit"_q).toString() == u"USD"_q;
		const auto stale = useQuote && (recent == Model::Freshness::Stale
			|| s.restored.contains(item.key));
		const auto cents = useQuote
			? int64(cached.value(u"value"_q).toInteger(item.cents))
			: item.cents;
		if (cents >= 0 && cents <= std::numeric_limits<int64>::max() - sum) {
			sum += cents;
			++priced;
		}
		if (!description.contains(_filter->text(), Qt::CaseInsensitive)) continue;
		Row(_portfolio, item.key, description + u"\n"_q + origin
			+ u"  "_q + s.price(cents, u"USD"_q)
			+ (stale ? u" · "_q + tr::lng_cg_stale(tr::now) : QString()), asset);
		if (!item.thumbnail.isNull()) {
			_portfolio->item(_portfolio->count() - 1)->setIcon(
				QIcon(QPixmap::fromImage(item.thumbnail)));
		}
	}
	auto status = s.loading ? tr::lng_cg_loading(tr::now)
		: s.failed ? tr::lng_cg_failed(tr::now)
		: s.assets.isEmpty() ? tr::lng_cg_empty(tr::now)
		: tr::lng_cg_total(tr::now) + u"  "_q + QString::number(priced)
			+ u" / "_q + QString::number(s.assets.size()) + u"\n"_q
			+ s.price(priced ? sum : -1, u"USD"_q);
	if (s.rateStale && _currency->currentIndex() == 1) {
		status += u"\n"_q + tr::lng_cg_rate(tr::now);
	}
	if (!s.walletErrors.isEmpty()) status += u"\n"_q + tr::lng_cg_failed(tr::now);
	_status->setText(status);
	const auto address = Current(_wallets);
	_wallets->clear();
	for (const auto &raw : s.wallets.keys()) {
		Row(_wallets, raw, s.wallets.value(raw).toString() + u"  "_q + raw
			+ (s.walletErrors.contains(raw) ? u"\n"_q + tr::lng_cg_failed(tr::now)
				: QString()), address);
	}
	const auto selected = Current(_rules);
	_rules->clear();
	for (const auto &id : s.rules.keys()) {
		const auto rule = s.rules.value(id).toObject();
		const auto type = rule.value(u"type"_q).toInt();
		const auto amount = rule.value(u"threshold"_q).toInteger();
		const auto threshold = (type >= 2) ? QString()
			: rule.value(u"model"_q).toBool()
			? QString::number(amount) + u" ★"_q
			: QString::number(amount / 100., 'f', 2) + u" USD"_q;
		Row(_rules, id, rule.value(u"key"_q).toString() + u"\n"_q
			+ Rules().value(type) + u" "_q + threshold, selected);
	}
	_feed->clear();
	_feed->addItems(s.feed);
	if (s.unread > _badge) QApplication::alert(this);
	_badge = s.unread;
	setWindowTitle(_badge ? u"CG (%1)"_q.arg(_badge) : u"CG"_q);
	if (!_selected.isEmpty()) renderPassport();
}

} // namespace Cg

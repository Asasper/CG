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
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QScrollBar>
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

QLabel *Heading(QString text) {
	const auto result = Label(text);
	result->setObjectName(u"heading"_q);
	return result;
}

QVBoxLayout *Card(QLayout *parent) {
	const auto card = new QFrame();
	card->setObjectName(u"card"_q);
	parent->addWidget(card);
	return new QVBoxLayout(card);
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
	_content->setObjectName(u"panel"_q);
	_content->setAttribute(Qt::WA_StyledBackground);
	layout()->addWidget(_content.get());
	const auto root = new QVBoxLayout(_content.get());
	_stack = new QStackedWidget();
	root->addWidget(_stack);
	const auto login = new QWidget();
	const auto signIn = new QVBoxLayout(login);
	signIn->addStretch();
	signIn->addWidget(Heading(tr::lng_cg_welcome(tr::now)));
	Card(signIn)->addWidget(Label(tr::lng_cg_login(tr::now)));
	signIn->addStretch();
	_stack->addWidget(login);
	const auto button = [&](QString title, Fn<void()> handler) {
		const auto result = new QPushButton(title);
		result->setCursor(Qt::PointingHandCursor);
		connect(result, &QPushButton::clicked, result, [=] { handler(); });
		return result;
	};
	const auto intro = new QWidget();
	const auto welcome = new QVBoxLayout(intro);
	welcome->addStretch();
	welcome->setSpacing(14);
	const auto icon = new QLabel();
	icon->setPixmap(windowIcon().pixmap(48, 48));
	welcome->addWidget(icon);
	welcome->addWidget(Heading(tr::lng_cg_welcome(tr::now)));
	Card(welcome)->addWidget(Label(tr::lng_cg_intro(tr::now)));
	const auto scan = button(tr::lng_cg_scan(tr::now), [=] { startScan(); });
	scan->setObjectName(u"primary"_q);
	welcome->addWidget(scan);
	const auto addWallet = [=] {
		if (!_session) return;
		if (!_session->onboarded) _session->begin(false);
		refresh();
		_tabs->setCurrentIndex(2);
		_address->setFocus();
	};
	welcome->addWidget(button(tr::lng_cg_add(tr::now), addWallet));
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
	const auto summary = Card(assets);
	const auto top = new QHBoxLayout();
	summary->addLayout(top);
	_total = Heading({});
	top->addWidget(_total, 1);
	_currency = new QComboBox();
	_currency->addItems({ u"USD"_q, u"Gram"_q, u"Stars"_q });
	connect(_currency, &QComboBox::currentIndexChanged, this, [=](int index) {
		if (_moving || !_session) return;
		_session->currency = Model::Currency(index);
		if (index == 1) _session->refreshRate();
		save();
		refresh();
	});
	top->addWidget(_currency);
	_coverage = Label({});
	summary->addWidget(_coverage);
	_status = Label({});
	summary->addWidget(_status);
	_filter = new QLineEdit();
	_filter->setClearButtonEnabled(true);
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
	_empty = Label({});
	_empty->setAlignment(Qt::AlignCenter);
	_empty->setObjectName(u"hint"_q);
	assets->addWidget(_empty);
	_space = new QWidget();
	assets->addWidget(_space, 1);
	_addWallet = button(tr::lng_cg_add(tr::now), addWallet);
	assets->addWidget(_addWallet);
	const auto lookup = new QHBoxLayout();
	assets->addLayout(lookup);
	const auto slug = new QLineEdit();
	slug->setPlaceholderText(tr::lng_cg_slug(tr::now));
	lookup->addWidget(slug, 1);
	const auto invalid = Label(tr::lng_cg_invalid_slug(tr::now));
	assets->addWidget(invalid);
	invalid->hide();
	connect(slug, &QLineEdit::textChanged, invalid, &QWidget::hide);
	const auto open = button(tr::lng_cg_open(tr::now), [=] {
		const auto text = slug->text().trimmed();
		showAsset(text.isEmpty() ? Current(_portfolio) : text);
		invalid->setVisible(_selected.isEmpty());
	});
	lookup->addWidget(open);
	connect(slug, &QLineEdit::returnPressed, open, &QPushButton::click);
	const auto actions = new QHBoxLayout();
	assets->addLayout(actions);
	_scan = button(tr::lng_cg_scan(tr::now), [=] { startScan(); });
	_scan->setObjectName(u"primary"_q);
	actions->addWidget(_scan);
	_refresh = button(tr::lng_cg_refresh(tr::now), [=] {
		if (_session) _session->begin(false);
	});
	_refresh->setObjectName(u"primary"_q);
	actions->addWidget(_refresh);

	const auto watch = tab(tr::lng_cg_watchlist(tr::now));
	const auto following = Card(watch);
	following->addWidget(Heading(tr::lng_cg_watchlist(tr::now)));
	_noRules = Label(tr::lng_cg_no_rules(tr::now));
	following->addWidget(_noRules);
	const auto find = button(tr::lng_cg_find(tr::now), [=] {
		_tabs->setCurrentIndex(0);
		slug->setFocus();
	});
	find->setObjectName(u"primary"_q);
	following->addWidget(find);
	_rules = new QListWidget();
	connect(_rules, &QListWidget::itemActivated, this, [=] {
		showAsset(Current(_rules).section(':', 0, 0));
	});
	following->addWidget(_rules);
	_removeRule = button(tr::lng_cg_remove(tr::now), [=] {
		if (_session) _session->removeRule(Current(_rules));
	});
	following->addWidget(_removeRule);
	_removeRule->setEnabled(false);
	connect(_rules, &QListWidget::currentItemChanged, _removeRule, [=](QListWidgetItem *item) {
		_removeRule->setEnabled(item != nullptr);
	});
	const auto alerts = Card(watch);
	alerts->addWidget(Heading(tr::lng_cg_alerts(tr::now)));
	_noAlerts = Label(tr::lng_cg_no_alerts(tr::now));
	alerts->addWidget(_noAlerts);
	_feed = new QListWidget();
	alerts->addWidget(_feed);
	_read = button(tr::lng_cg_read(tr::now), [=] {
		if (_session) _session->acknowledge();
	});
	alerts->addWidget(_read);
	watch->addStretch();

	const auto settingsPage = new QWidget();
	const auto groups = new QVBoxLayout(settingsPage);
	auto settings = Card(groups);
	settings->addWidget(Heading(tr::lng_cg_position(tr::now)));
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
	settings = Card(groups);
	settings->addWidget(Heading(tr::lng_cg_wallets(tr::now)));
	settings->addWidget(Label(tr::lng_cg_wallet_info(tr::now)));
	_wallets = new QListWidget();
	settings->addWidget(_wallets);
	_removeWallet = button(tr::lng_cg_disconnect(tr::now), [=] {
		if (_session) _session->removeWallet(Current(_wallets));
	});
	settings->addWidget(_removeWallet);
	_removeWallet->setEnabled(false);
	connect(_wallets, &QListWidget::currentItemChanged, _removeWallet, [=](QListWidgetItem *item) {
		_removeWallet->setEnabled(item != nullptr);
	});
	_address = new QLineEdit();
	_address->setPlaceholderText(tr::lng_cg_address(tr::now));
	_label = new QLineEdit();
	_label->setPlaceholderText(tr::lng_cg_label(tr::now));
	settings->addWidget(_address);
	settings->addWidget(_label);
	const auto warning = Label({});
	settings->addWidget(warning);
	warning->hide();
	settings->addWidget(button(tr::lng_cg_add(tr::now), [=] {
		if (!_session || !_session->addWallet(_address->text(), _label->text())) {
			warning->show();
			warning->setText(tr::lng_cg_invalid(tr::now));
			return;
		}
		warning->hide();
		_address->clear();
		_label->clear();
		refresh();
	}));

	settings = Card(groups);
	settings->addWidget(Heading(tr::lng_cg_access(tr::now)));
	const auto keyStatus = Label({});
	settings->addWidget(keyStatus);
	keyStatus->hide();
	const auto key = new QLineEdit();
	key->setPlaceholderText(tr::lng_cg_optional_key(tr::now));
	key->setEchoMode(QLineEdit::Password);
	key->setMaxLength(512);
	settings->addWidget(key);
	settings->addWidget(button(tr::lng_cg_save_key(tr::now), [=] {
		if (!_session || key->text().isEmpty()) return;
		const auto ok = _session->setApiKey(key->text());
		key->clear();
		keyStatus->show();
		keyStatus->setText(ok ? tr::lng_cg_saved(tr::now) : tr::lng_cg_bad_key(tr::now));
	}));
	settings->addWidget(button(tr::lng_cg_remove_key(tr::now), [=] {
		if (_session && _session->setApiKey({})) {
			key->clear();
			keyStatus->show();
			keyStatus->setText(tr::lng_cg_removed(tr::now));
		}
	}));

	const auto page = new QWidget();
	const auto passport = new QVBoxLayout(page);
	passport->addWidget(button(tr::lng_cg_back(tr::now), [=] {
		_selected.clear();
		_stack->setCurrentIndex(2);
		_tabs->setCurrentIndex(_back);
	}));
	_title = Heading({});
	passport->addWidget(_title);
	_metrics = new QWidget();
	const auto grid = new QGridLayout(_metrics);
	grid->setContentsMargins(0, 0, 0, 0);
	const auto names = QStringList{ tr::lng_cg_value(tr::now), tr::lng_cg_floor(tr::now),
		tr::lng_cg_average(tr::now), tr::lng_cg_last(tr::now) };
	for (auto i = 0; i != 4; ++i) {
		const auto card = new QFrame();
		card->setObjectName(u"card"_q);
		grid->addWidget(card, i / 2, i % 2);
		const auto metric = new QVBoxLayout(card);
		metric->addWidget(Label(names[i]));
		_prices[i] = Heading({});
		metric->addWidget(_prices[i]);
	}
	passport->addWidget(_metrics);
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
	_watch->setObjectName(u"primary"_q);
	_note = Label(tr::lng_cg_note(tr::now));
	passport->addWidget(_note);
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
	const auto position = _portfolio->verticalScrollBar()->value();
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
	_portfolio->verticalScrollBar()->setValue(position);
	const auto busy = s.loading || s.walletsLoading();
	const auto failed = s.failed || !s.walletErrors.isEmpty();
	const auto empty = s.assets.isEmpty();
	const auto prompt = !s.profileEnabled && s.wallets.isEmpty();
	_total->setText(empty ? tr::lng_cg_welcome(tr::now)
		: s.price(priced ? sum : -1, u"USD"_q));
	_coverage->setVisible(!empty);
	_coverage->setText(tr::lng_cg_total(tr::now) + u"  %1 / %2"_q.arg(priced).arg(s.assets.size()));
	auto status = QStringList();
	if (busy) status << tr::lng_cg_loading(tr::now);
	if (failed) status << tr::lng_cg_failed(tr::now);
	if (s.rateStale && _currency->currentIndex() == 1) status << tr::lng_cg_rate(tr::now);
	_status->setText(status.join(QChar('\n')));
	_status->setVisible(!status.isEmpty());
	_filter->setVisible(!empty || !_filter->text().isEmpty());
	_portfolio->setVisible(_portfolio->count() > 0);
	_space->setVisible(!_portfolio->count());
	_empty->setVisible(!_portfolio->count() && (!empty || (!busy && !failed)));
	_empty->setText(!empty ? tr::lng_cg_no_match(tr::now)
		: busy || failed ? QString()
		: prompt ? tr::lng_cg_sources(tr::now) : tr::lng_cg_empty(tr::now));
	_scan->setVisible(!s.profileEnabled);
	_scan->setEnabled(!s.loading);
	_refresh->setVisible(!s.wallets.isEmpty() || s.profileEnabled);
	_refresh->setEnabled(!busy);
	_addWallet->setVisible(empty && !busy);
	_wallets->setVisible(!s.wallets.isEmpty());
	_removeWallet->setVisible(!s.wallets.isEmpty());
	_rules->setVisible(!s.rules.isEmpty());
	_removeRule->setVisible(!s.rules.isEmpty());
	_noRules->setVisible(s.rules.isEmpty());
	_feed->setVisible(!s.feed.isEmpty());
	_noAlerts->setVisible(s.feed.isEmpty());
	_read->setVisible(s.unread > 0);
	const auto address = Current(_wallets);
	const auto walletsPosition = _wallets->verticalScrollBar()->value();
	_wallets->clear();
	for (const auto &raw : s.wallets.keys()) {
		Row(_wallets, raw, s.wallets.value(raw).toString() + u"  "_q + raw
			+ (s.walletErrors.contains(raw) ? u"\n"_q + tr::lng_cg_failed(tr::now)
				: QString()), address);
	}
	const auto selected = Current(_rules);
	const auto rulesPosition = _rules->verticalScrollBar()->value();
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
	const auto feedPosition = _feed->verticalScrollBar()->value();
	_feed->clear();
	_feed->addItems(s.feed);
	_wallets->verticalScrollBar()->setValue(walletsPosition);
	_rules->verticalScrollBar()->setValue(rulesPosition);
	_feed->verticalScrollBar()->setValue(feedPosition);
	if (s.unread > _badge) QApplication::alert(this);
	_badge = s.unread;
	setWindowTitle(_badge ? u"CG (%1)"_q.arg(_badge) : u"CG"_q);
	if (!_selected.isEmpty()) renderPassport();
}

} // namespace Cg

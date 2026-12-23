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
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QTabBar>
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

QString Dollars(Model::Amount cents) {
	return u"$%1.%2"_q.arg(qint64(cents / 100)).arg(int(cents % 100), 2, 10, QChar('0'));
}

void StyleChange(QLabel *label, Model::Amount delta) {
	const auto positive = (delta > 0);
	const auto dark = label->palette().color(QPalette::Window).lightness() < 128;
	const auto color = positive
		? (dark ? u"#43ddb0"_q : u"#00644f"_q)
		: (dark ? u"#ff9b91"_q : u"#a02c24"_q);
	const auto style = delta
		? u"QLabel { color: %1; font-weight: 600; }"_q.arg(color)
		: QString();
	if (label->styleSheet() != style) label->setStyleSheet(style);
}

QString ChangeText(const Model::ValueChange &change, const QString &period) {
	const auto delta = change.difference();
	const auto sign = delta < 0 ? u"−"_q : delta > 0 ? u"+"_q : QString();
	auto text = tr::lng_cg_change(tr::now) + u" · "_q + period + u"    "_q
		+ sign + Dollars(delta < 0 ? -delta : delta);
	if (const auto percent = change.percent()) {
		text += u"   "_q + sign + QString::number(std::abs(*percent), 'f', 1) + u"%"_q;
	} else if (change.first.gifts != change.last.gifts) {
		text += u"\n"_q + tr::lng_cg_gifts(tr::now)
			+ u"   %1 → %2"_q.arg(change.first.gifts).arg(change.last.gifts);
	}
	return text;
}

class ValueChart final : public QWidget {
public:
	std::vector<Model::PortfolioPoint> points;

protected:
	void paintEvent(QPaintEvent *) override {
		if (points.size() < 2) return;
		const auto [low, high] = std::minmax_element(
			points.begin(), points.end(), [](const auto &a, const auto &b) {
				return a.cents < b.cents;
			});
		const auto span = points.back().time - points.front().time;
		const auto range = high->cents - low->cents;
		const auto area = QRectF(rect()).adjusted(6, 8, -6, -25);
		auto painter = QPainter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		const auto dark = palette().color(QPalette::WindowText).lightness() >= 128;
		const auto accent = dark ? QColor(25, 200, 156) : QColor(0, 115, 90);
		painter.setPen(QColor(132, 150, 170, 55));
		for (auto i = 0; i != 4; ++i) {
			const auto y = area.top() + area.height() * i / 3;
			painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
		}
		const auto format = span < 86400 ? u"HH:mm"_q : u"dd MMM"_q;
		const auto labels = QRect(5, height() - 20, width() - 10, 20);
		painter.setPen(palette().color(QPalette::WindowText));
		painter.drawText(labels, Qt::AlignLeft | Qt::AlignVCenter,
			QDateTime::fromSecsSinceEpoch(points.front().time).toString(format));
		painter.drawText(labels, Qt::AlignRight | Qt::AlignVCenter,
			QDateTime::fromSecsSinceEpoch(points.back().time).toString(format));
		auto previous = QPointF();
		auto time = Model::Amount(0);
		auto fill = accent;
		fill.setAlpha(30);
		for (const auto &point : points) {
			const auto x = area.left() + area.width() * (point.time - points.front().time) / span;
			const auto y = range
				? area.bottom() - area.height() * (point.cents - low->cents) / range
				: area.center().y();
			const auto next = QPointF(x, y);
			if (time && point.time - time <= 86400) {
				auto path = QPainterPath(previous);
				path.lineTo(next);
				path.lineTo(x, area.bottom());
				path.lineTo(previous.x(), area.bottom());
				painter.fillPath(path, fill);
				painter.setPen(QPen(accent, 2));
				painter.drawLine(previous, next);
			}
			painter.setPen(Qt::NoPen);
			painter.setBrush(accent);
			const auto radius = (points.size() < 40 || point.time == points.back().time) ? 3. : 1.;
			painter.drawEllipse(next, radius, radius);
			previous = next;
			time = point.time;
		}
	}
};

QString LookupKey(QString input) {
	if (input.size() > 256) return {};
	const auto text = input.trimmed();
	static const auto link = QRegularExpression(
		u"\\A(?:https://)?t[.]me/nft/([a-zA-Z0-9_]+-[0-9]+)/?\\z"_q);
	const auto match = link.match(text);
	return match.hasMatch() ? match.captured(1) : text;
}

QPixmap AssetIcon(const Asset &asset, int size, qreal ratio) {
	auto result = QPixmap(QSize(size, size) * ratio);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::transparent);
	auto painter = QPainter(&result);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setRenderHint(QPainter::SmoothPixmapTransform);
	painter.setPen(Qt::NoPen);
	painter.setBrush(QColor::fromHsv(155 + (asset.key.size() * 13 % 115), 150, 126));
	painter.drawRoundedRect(QRectF(0, 0, size, size), size / 4., size / 4.);
	if (!asset.thumbnail.isNull()) {
		const auto bounds = asset.thumbnail.size().scaled(size - 4, size - 4, Qt::KeepAspectRatio);
		auto rect = QRect(QPoint(), bounds);
		rect.moveCenter(QPoint(size / 2, size / 2));
		painter.drawImage(rect, asset.thumbnail);
	} else {
		auto font = QApplication::font();
		font.setFamily(u"Segoe UI"_q);
		font.setPixelSize(size / 2);
		font.setBold(true);
		painter.setFont(font);
		painter.setPen(Qt::white);
		painter.drawText(QRect(0, 0, size, size), Qt::AlignCenter, asset.key.left(1).toUpper());
	}
	painter.end();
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
	_assetIcons.clear();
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
	welcome->addWidget(button(tr::lng_cg_radar_start(tr::now), [=] {
		if (!_session) return;
		if (!_session->onboarded) _session->begin(false);
		refresh();
		_tabs->setCurrentWidget(_radarPage);
	}));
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
		const auto scroll = new QScrollArea();
		scroll->setWidgetResizable(true);
		scroll->setWidget(page);
		_tabs->addTab(scroll, name);
		return new QVBoxLayout(page);
	};
	const auto assets = tab(tr::lng_cg_assets(tr::now));
	const auto summary = Card(assets);
	summary->parentWidget()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	const auto top = new QHBoxLayout();
	summary->addLayout(top);
	top->addWidget(Label(tr::lng_cg_total(tr::now)), 1);
	_currency = new QTabBar();
	_currency->setDrawBase(false);
	_currency->setObjectName(u"currency"_q);
	_currency->addTab(u"USD"_q);
	_currency->addTab(u"Gram"_q);
	_currency->addTab(u"Stars"_q);
	connect(_currency, &QTabBar::currentChanged, this, [=](int index) {
		if (_moving || !_session) return;
		_session->currency = Model::Currency(index);
		if (index == 1) _session->refreshRate();
		save();
		refresh();
	});
	top->addWidget(_currency);
	const auto valuation = new QHBoxLayout();
	summary->addLayout(valuation);
	_total = Heading({});
	_total->setObjectName(u"balance"_q);
	valuation->addWidget(_total, 1);
	_coverage = Label({});
	valuation->addWidget(_coverage);
	_weekChange = Label({});
	_weekChange->setToolTip(tr::lng_cg_history_note(tr::now));
	summary->addWidget(_weekChange);
	_historyButton = button(tr::lng_cg_history(tr::now), [=] {
		_stack->setCurrentIndex(4);
		renderHistory();
	});
	summary->addWidget(_historyButton);
	const auto counts = new QHBoxLayout();
	assets->addLayout(counts);
	const auto categories = QStringList{ tr::lng_cg_gifts(tr::now),
		tr::lng_cg_handles(tr::now), tr::lng_cg_numbers(tr::now) };
	for (auto i = 0; i != 3; ++i) {
		const auto cell = Card(counts);
		cell->parentWidget()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
		cell->setSpacing(0);
		cell->addWidget(Label(categories[i]));
		_counts[i] = Heading({});
		cell->addWidget(_counts[i]);
		counts->setStretch(i, 1);
	}
	_status = Label({});
	summary->addWidget(_status);
	_filter = new QLineEdit();
	_filter->setClearButtonEnabled(true);
	_filter->setPlaceholderText(tr::lng_cg_filter(tr::now));
	connect(_filter, &QLineEdit::textChanged, this, [=] { refresh(); });
	assets->addWidget(_filter);
	_portfolio = new QListWidget();
	_portfolio->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
	_portfolio->setMinimumHeight(116);
	_portfolio->setIconSize(QSize(36, 36));
	connect(_portfolio, &QListWidget::itemClicked, this, [=] {
		showAsset(Current(_portfolio));
	});
	connect(_portfolio, &QListWidget::itemActivated, this, [=] {
		showAsset(Current(_portfolio));
	});
	assets->addWidget(_portfolio, 1);
	_empty = Label({});
	assets->addWidget(_empty);
	const auto lookup = [&](QVBoxLayout *parent) {
		const auto row = new QHBoxLayout();
		parent->addLayout(row);
		const auto slug = new QLineEdit();
		slug->setPlaceholderText(tr::lng_cg_slug(tr::now));
		row->addWidget(slug, 1);
		const auto invalid = Label(tr::lng_cg_invalid_slug(tr::now));
		parent->addWidget(invalid);
		invalid->hide();
		connect(slug, &QLineEdit::textChanged, invalid, &QWidget::hide);
		const auto open = button(tr::lng_cg_open(tr::now), [=] {
			showAsset(LookupKey(slug->text()));
			invalid->setVisible(_selected.isEmpty());
		});
		open->setObjectName(u"primary"_q);
		row->addWidget(open);
		connect(slug, &QLineEdit::returnPressed, open, &QPushButton::click);
	};
	const auto search = Card(assets);
	search->parentWidget()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	_explore = new QWidget();
	const auto introSearch = new QVBoxLayout(_explore);
	introSearch->setContentsMargins(0, 0, 0, 0);
	introSearch->addWidget(Heading(tr::lng_cg_explore(tr::now)));
	introSearch->addWidget(Label(tr::lng_cg_hint(tr::now)));
	search->addWidget(_explore);
	lookup(search);
	const auto wallets = Card(assets);
	_walletCard = wallets->parentWidget();
	wallets->addWidget(Heading(tr::lng_cg_wallets(tr::now)));
	wallets->addWidget(Label(tr::lng_cg_wallet_hint(tr::now)));
	_addWallet = button(tr::lng_cg_add(tr::now), addWallet);
	wallets->addWidget(_addWallet);

	const auto actions = new QHBoxLayout();
	assets->addLayout(actions);
	_scan = button(tr::lng_cg_scan(tr::now), [=] { startScan(); });
	_scan->setObjectName(u"primary"_q);
	actions->addWidget(_scan);
	_refresh = button(tr::lng_cg_refresh(tr::now), [=] {
		if (_session) _session->begin(false);
	});
	actions->addWidget(_refresh);

	const auto watch = tab(tr::lng_cg_watchlist(tr::now));
	const auto following = Card(watch);
	following->addWidget(Heading(tr::lng_cg_watchlist(tr::now)));
	_noRules = Label(tr::lng_cg_no_rules(tr::now));
	following->addWidget(_noRules);
	lookup(following);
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
	setupRadar();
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
	passport->setSpacing(5);
	const auto toolbar = new QHBoxLayout();
	passport->addLayout(toolbar);
	toolbar->addWidget(button(tr::lng_cg_back(tr::now), [=] {
		_selected.clear();
		_stack->setCurrentIndex(2);
		_tabs->setCurrentIndex(_back);
	}));
	toolbar->addWidget(button(tr::lng_cg_refresh(tr::now), [=] {
		if (_session) _session->request(_selected);
	}));
	const auto identity = new QHBoxLayout();
	passport->addLayout(identity);
	_preview = new QLabel();
	identity->addWidget(_preview);
	_title = Heading({});
	identity->addWidget(_title, 1);
	_attributes = Label({});
	passport->addWidget(_attributes);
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

	const auto history = new QWidget();
	const auto historyLayout = new QVBoxLayout(history);
	historyLayout->addWidget(button(tr::lng_cg_back(tr::now), [=] {
		_stack->setCurrentIndex(2);
	}));
	const auto card = Card(historyLayout);
	card->parentWidget()->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	const auto header = new QHBoxLayout();
	card->addLayout(header);
	header->addWidget(Heading(tr::lng_cg_history(tr::now)), 1);
	_period = new QTabBar();
	_period->setDrawBase(false);
	_period->setObjectName(u"currency"_q);
	_period->addTab(tr::lng_cg_history_day(tr::now));
	_period->addTab(tr::lng_cg_history_week(tr::now));
	_period->addTab(tr::lng_cg_history_month(tr::now));
	_period->setCurrentIndex(1);
	header->addWidget(_period);
	_historyValue = Heading({});
	card->addWidget(_historyValue);
	_periodChange = Label({});
	card->addWidget(_periodChange);
	_chart = new ValueChart();
	_chart->setObjectName(u"historyPlot"_q);
	_chart->setFixedHeight(120);
	card->addWidget(_chart);
	_historyHint = Label({});
	card->addWidget(_historyHint);
	_observations = new QListWidget();
	historyLayout->addWidget(_observations, 1);
	historyLayout->addStretch(0);
	_stack->addWidget(history);
	connect(_period, &QTabBar::currentChanged, this, [=] { renderHistory(); });
}

void Manager::renderHistory() {
	if (!_session || _stack->currentIndex() != 4) return;
	const auto chart = static_cast<ValueChart*>(_chart);
	const auto now = QDateTime::currentSecsSinceEpoch();
	const auto days = (_period->currentIndex() == 0) ? 1
		: (_period->currentIndex() == 1) ? 7 : 30;
	const auto position = _observations->verticalScrollBar()->value();
	_observations->clear();
	chart->points.clear();
	for (const auto &point : _session->history.points()) {
		if (point.time >= now - days * 86400 && point.time <= now) {
			chart->points.push_back(point);
		}
	}
	const auto change = _session->history.change(now, days);
	StyleChange(_periodChange, change ? change->difference() : 0);
	_periodChange->setVisible(chart->points.size() > 1);
	_periodChange->setText(change
		? ChangeText(*change, _period->tabText(_period->currentIndex()))
		: tr::lng_cg_history_gap(tr::now));
	const auto count = chart->points.size();
	_historyValue->setVisible(count > 0);
	if (count) {
		_historyValue->setText(Dollars(chart->points.back().cents)
			+ u"  ·  "_q + tr::lng_cg_history_latest(tr::now));
	}
	_historyHint->setText(!count ? tr::lng_cg_history_intro(tr::now)
		: count == 1 ? tr::lng_cg_history_one(tr::now)
		: tr::lng_cg_history_note(tr::now));
	_observations->setVisible(count > 0);
	chart->setVisible(count > 1);
	chart->update();
	for (auto i = chart->points.rbegin(); i != chart->points.rend(); ++i) {
		const auto date = QDateTime::fromSecsSinceEpoch(i->time);
		_observations->addItem(date.toString(u"dd MMM, HH:mm"_q)
			+ u"    "_q + Dollars(i->cents) + u"\n"_q
			+ tr::lng_cg_gifts(tr::now) + u"  "_q + QString::number(i->gifts));
	}
	_observations->verticalScrollBar()->setValue(position);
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
	_session->previewKey = key;
	_stack->setCurrentIndex(3);
	renderPassport();
	_session->request(key);
}

void Manager::updatePreview() {
	auto asset = _session->assets.value(_selected.toLower());
	if (asset.thumbnail.isNull()) asset = _session->inspected.value(_selected);
	asset.key = _selected;
	_preview->setPixmap(AssetIcon(asset, 48, devicePixelRatioF()));
}

void Manager::refresh() {
	if (!_session || !_session->onboarded) {
		_stack->setCurrentIndex(_session ? 1 : 0);
		return;
	}
	const auto &s = *_session;
	if (_selected.isEmpty() && _stack->currentIndex() != 4) _stack->setCurrentIndex(2);
	renderHistory();
	renderRadar();
	const auto position = _portfolio->verticalScrollBar()->value();
	const auto asset = Current(_portfolio);
	_portfolio->clear();
	auto summary = Model::PortfolioSummary();
	const auto &counts = summary.counts;
	const auto now = QDateTime::currentSecsSinceEpoch();
	for (const auto &item : s.assets) {
		const auto origin = item.wallet ? tr::lng_cg_wallet(tr::now)
			: item.hosted ? tr::lng_cg_hosted(tr::now) : tr::lng_cg_profile(tr::now);
		const auto description = item.key + u"  "_q + item.model + u"  "_q + item.backdrop;
		const auto [cents, stale] = s.estimate(item, now);
		summary.add(item.key.startsWith('@'), item.key.startsWith('+'), cents, stale);
		if (!description.contains(_filter->text(), Qt::CaseInsensitive)) continue;
		Row(_portfolio, item.key, description + u"\n"_q + origin
			+ u"  "_q + s.price(cents, u"USD"_q)
			+ (stale ? u" · "_q + tr::lng_cg_stale(tr::now) : QString()), asset);
		const auto ratio = devicePixelRatioF();
		const auto iconKey = QString::number(ratio) + u":"_q
			+ QString::number(item.key.size()) + u":"_q
			+ (item.thumbnail.isNull() ? u"letter:"_q + item.key.left(1)
				: QString::number(item.thumbnail.cacheKey()));
		const auto row = _portfolio->item(_portfolio->count() - 1);
		if (const auto icon = _assetIcons.object(iconKey)) {
			row->setIcon(*icon);
		} else {
			const auto created = QIcon(AssetIcon(item, 36, ratio));
			row->setIcon(created);
			_assetIcons.insert(iconKey, new QIcon(created));
		}
	}
	_portfolio->verticalScrollBar()->setValue(position);
	const auto busy = s.loading || s.walletsLoading();
	const auto failed = s.failed || !s.walletErrors.isEmpty();
	const auto empty = s.assets.isEmpty();
	const auto prompt = !s.profileEnabled && s.wallets.isEmpty();
	const auto unknown = empty && (busy || failed || prompt);
	_total->setText(s.price(summary.estimate(), u"USD"_q));
	const auto week = s.history.change(now, 7);
	const auto comparable = week && !busy && !failed && !summary.saved
		&& s.currency == Model::Currency::UsdCents
		&& summary.priced == counts[0] && counts[0] == week->last.gifts
		&& summary.estimate() == week->last.cents;
	_weekChange->setVisible(comparable);
	if (comparable) {
		StyleChange(_weekChange, week->difference());
		_weekChange->setText(ChangeText(*week, tr::lng_cg_history_week(tr::now)));
	}
	_historyButton->setVisible(counts[0] > 0
		|| (!s.history.points().empty()
			&& s.history.points().back().time >= now - Model::ValueHistory::Window));
	_coverage->setVisible(counts[0] > 0);
	_coverage->setText(tr::lng_cg_priced(tr::now) + u"  %1 / %2"_q.arg(summary.priced).arg(counts[0]));
	for (auto i = 0; i != 3; ++i) {
		_counts[i]->setText(unknown ? u"—"_q : QString::number(counts[i]));
	}
	auto status = QStringList();
	if (summary.saved) status << tr::lng_cg_stale(tr::now);
	if (busy) status << tr::lng_cg_loading(tr::now);
	if (failed) status << tr::lng_cg_failed(tr::now);
	if (s.rateStale && _currency->currentIndex() == 1) status << tr::lng_cg_rate(tr::now);
	_status->setText(status.join(QChar('\n')));
	_status->setVisible(!status.isEmpty());
	_filter->setVisible(!empty || !_filter->text().isEmpty());
	_portfolio->setVisible(_portfolio->count() > 0);
	_explore->setVisible(empty);
	_empty->setVisible(!_portfolio->count() && (!empty || (!busy && !failed)));
	_empty->setText(!empty ? tr::lng_cg_no_match(tr::now)
		: busy || failed ? QString()
		: prompt ? tr::lng_cg_sources(tr::now) : tr::lng_cg_empty(tr::now));
	_scan->setVisible(!s.profileEnabled);
	_scan->setEnabled(!s.loading);
	_refresh->setVisible(!s.wallets.isEmpty() || s.profileEnabled);
	_refresh->setEnabled(!busy);
	_walletCard->setVisible(empty && !busy);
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

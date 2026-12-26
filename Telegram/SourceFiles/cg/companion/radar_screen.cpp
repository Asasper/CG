/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/companion/companion_window.h"

#include "cg/cg_session.h"
#include "lang/lang_keys.h"

#include <algorithm>
#include <QtCore/QDateTime>
#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

namespace Cg {
namespace {

struct RadarRow {
	QString id;
	RadarQuote quote;
	std::optional<double> change;
};

class RadarDelegate final : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
		return QSize(100, 62);
	}

	void paint(QPainter *p, const QStyleOptionViewItem &option,
			const QModelIndex &index) const override {
		p->save();
		const auto dark = option.palette.color(QPalette::Text).lightness() > 128;
		const auto rect = option.rect.adjusted(0, 2, -2, -2);
		const auto selected = option.state & QStyle::State_Selected;
		p->setPen(Qt::NoPen);
		p->setBrush(selected
			? (dark ? QColor(16, 56, 49) : QColor(204, 243, 231))
			: (dark ? QColor(20, 29, 40) : QColor(255, 255, 255)));
		p->setRenderHint(QPainter::Antialiasing);
		p->drawRoundedRect(rect, 10, 10);
		auto font = option.font;
		font.setBold(true);
		p->setFont(font);
		p->setPen(dark ? QColor(238, 244, 250) : QColor(18, 35, 53));
		const auto top = rect.adjusted(12, 6, -12, -30);
		const auto bottom = rect.adjusted(12, 29, -12, -6);
		const auto price = index.data(Qt::UserRole + 1).toString();
		const auto available = top.width() - p->fontMetrics().horizontalAdvance(price) - 12;
		p->drawText(top, Qt::AlignVCenter | Qt::AlignLeft, p->fontMetrics().elidedText(
			index.data().toString(), Qt::ElideRight, std::max(0, available)));
		p->drawText(top, Qt::AlignVCenter | Qt::AlignRight, price);
		font.setBold(false);
		p->setFont(font);
		const auto delta = index.data(Qt::UserRole + 3);
		const auto value = delta.toDouble();
		p->setPen(dark ? QColor(174, 191, 210) : QColor(72, 96, 120));
		p->drawText(bottom, Qt::AlignVCenter | Qt::AlignLeft,
			index.data(Qt::UserRole + 2).toString());
		if (value > 0) p->setPen(dark ? QColor(67, 221, 176) : QColor(0, 100, 79));
		if (value < 0) p->setPen(dark ? QColor(255, 155, 145) : QColor(160, 44, 36));
		p->drawText(bottom, Qt::AlignVCenter | Qt::AlignRight,
			index.data(Qt::UserRole + 4).toString());
		p->restore();
	}
};

} // namespace

class FloorChart final : public QWidget {
public:
	FloorChart() {
		setMinimumHeight(155);
	}

	void setPoints(QList<RadarBook::Point> points) {
		_points = std::move(points);
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override {
		if (_points.isEmpty()) return;
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto dark = palette().color(QPalette::Text).lightness() > 128;
		const auto ink = dark ? QColor(174, 191, 210) : QColor(72, 96, 120);
		const auto accent = dark ? QColor(43, 216, 173) : QColor(0, 115, 98);
		const auto range = std::minmax_element(_points.cbegin(), _points.cend(),
			[](const auto &a, const auto &b) { return a.stars < b.stars; });
		const auto low = range.first->stars;
		const auto high = range.second->stars;
		const auto begin = _points.front().time;
		const auto end = _points.back().time;
		const auto box = QRectF(rect()).adjusted(6, 24, -6, -46);
		p.setPen(QPen(dark ? QColor(48, 65, 83) : QColor(207, 220, 230), 1, Qt::DashLine));
		for (auto i = 0; i <= 2; ++i) {
			const auto y = box.top() + i * box.height() / 2;
			p.drawLine(QPointF(box.left(), y), QPointF(box.right(), y));
		}
		p.setPen(ink);
		p.drawText(rect(), Qt::AlignTop | Qt::AlignLeft, QString::number(high) + u" ★"_q);
		if (low != high) {
			p.drawText(rect().adjusted(0, 0, 0, -21), Qt::AlignBottom | Qt::AlignLeft,
				QString::number(low) + u" ★"_q);
		}
		const auto date = [](qint64 t) {
			return QDateTime::fromSecsSinceEpoch(t).toString(u"dd MMM HH:mm"_q);
		};
		p.drawText(rect(), Qt::AlignBottom | Qt::AlignLeft, date(begin));
		if (end > begin) p.drawText(rect(), Qt::AlignBottom | Qt::AlignRight, date(end));
		auto prev = QPointF();
		for (const auto &point : _points) {
			const auto x = (begin == end) ? box.center().x()
				: box.left() + box.width() * (point.time - begin) / (end - begin);
			const auto y = (low == high) ? box.center().y()
				: box.bottom() - box.height() * (point.stars - low) / (high - low);
			const auto pos = QPointF(x, y);
			p.setPen(QPen(accent, 2));
			if (point.connected) p.drawLine(prev, pos);
			p.setBrush(accent);
			const auto radius = (point.time == end) ? 3.5 : 1.5;
			p.drawEllipse(pos, radius, radius);
			prev = pos;
		}
	}

private:
	QList<RadarBook::Point> _points;
};

class CollectionPanel final : public QWidget {
public:
	CollectionPanel() {
		const auto body = new QVBoxLayout(this);
		const auto top = new QHBoxLayout();
		body->addLayout(top);
		back = new QPushButton(tr::lng_cg_back(tr::now));
		top->addWidget(back);
		refresh = new QPushButton(tr::lng_cg_refresh(tr::now));
		top->addWidget(refresh);
		top->addStretch();
		period = new QTabBar();
		period->setObjectName(u"currency"_q);
		period->setDrawBase(false);
		period->addTab(tr::lng_cg_history_day(tr::now));
		period->addTab(tr::lng_cg_history_week(tr::now));
		top->addWidget(period);
		const auto card = new QFrame();
		card->setObjectName(u"card"_q);
		body->addWidget(card);
		const auto layout = new QVBoxLayout(card);
		_title = new QLabel();
		_title->setObjectName(u"heading"_q);
		_title->setTextFormat(Qt::PlainText);
		_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		layout->addWidget(_title);
		_value = new QLabel();
		_value->setWordWrap(true);
		layout->addWidget(_value);
		_chart = new FloorChart();
		layout->addWidget(_chart);
		_hint = new QLabel();
		_hint->setWordWrap(true);
		layout->addWidget(_hint);
		section = new QTabBar();
		section->setObjectName(u"currency"_q);
		section->setDrawBase(false);
		section->addTab(tr::lng_cg_collection_samples(tr::now));
		section->addTab(tr::lng_cg_offers(tr::now));
		body->addWidget(section);
		_status = new QLabel();
		_status->setWordWrap(true);
		body->addWidget(_status);
		_samples = new QListWidget();
		_samples->setSelectionMode(QAbstractItemView::NoSelection);
		body->addWidget(_samples, 1);
		listings = new QListWidget();
		listings->setTextElideMode(Qt::ElideMiddle);
		body->addWidget(listings, 1);
	}

	void renderOffers(const RadarOffers &offers, qint64 now, bool available) {
		const auto active = (section->currentIndex() == 1);
		_samples->setVisible(!active);
		listings->setVisible(active);
		_status->setVisible(active);
		if (!active) return;
		refresh->setEnabled(available && !pendingOffers && !offers.loading && now >= offers.retry);
		const auto usable = available && offers.usable(id, now);
		const auto message = (pendingOffers || offers.loading) ? tr::lng_cg_loading(tr::now)
			: offers.failed && offers.collection == id ? tr::lng_cg_offers_error(tr::now)
			: !available ? tr::lng_cg_offers_empty(tr::now)
			: !usable ? tr::lng_cg_offers_refresh(tr::now)
			: offers.rows.isEmpty() ? tr::lng_cg_offers_empty(tr::now)
			: tr::lng_cg_offers_asof(tr::now) + u" · "_q
				+ QDateTime::fromSecsSinceEpoch(offers.timestamp).toString(u"HH:mm:ss"_q);
		_status->setText(message);
		if (!usable) {
			listings->clear();
			_rendered = 0;
			return;
		}
		if (_rendered == offers.timestamp && _renderedId == id) return;
		_rendered = offers.timestamp;
		_renderedId = id;
		listings->clear();
		for (const auto &row : offers.rows) {
			const auto text = row.slug + u"    ·    "_q + QString::number(row.stars) + u" ★"_q;
			const auto item = new QListWidgetItem(text, listings);
			item->setData(Qt::UserRole, row.slug);
		}
	}

	void render(const RadarBook &book, bool fresh) {
		const auto days = period->currentIndex() ? 7 : 1;
		const auto points = book.history(id, days);
		const auto current = book.rows.constFind(id);
		const auto available = current != book.rows.cend();
		if (available) name = current->title;
		_title->setText(_title->fontMetrics().elidedText(name, Qt::ElideRight,
			std::max(100, width() - 48)));
		_title->setToolTip(name.toHtmlEscaped());
		_value->setText(!available ? tr::lng_cg_collection_missing(tr::now)
			: tr::lng_cg_collection_floor(tr::now) + u" · "_q
				+ QString::number(current->stars) + u" ★\n"_q
				+ QString::number(current->listings) + u" "_q
				+ tr::lng_cg_radar_listings(tr::now) + u" · Telegram"_q);
		if (fresh && available) {
			if (const auto delta = book.change(id, book.baseline(days))) {
				_value->setText(_value->text() + u"  ·  "_q
					+ (*delta > 0 ? u"+"_q : QString())
					+ QString::number(*delta, 'f', 2) + u"%"_q);
			}
		}
		_chart->setVisible(!points.isEmpty());
		_chart->setPoints(points);
		_hint->setText(!available ? tr::lng_cg_collection_gap(tr::now)
			: !fresh ? tr::lng_cg_radar_old(tr::now)
			: points.isEmpty() ? tr::lng_cg_collection_empty(tr::now)
			: points.size() == 1 ? tr::lng_cg_collection_single(tr::now)
			: tr::lng_cg_collection_gap(tr::now));
		const auto position = _samples->verticalScrollBar()->value();
		_samples->clear();
		for (auto i = points.crbegin(); i != points.crend(); ++i) {
			_samples->addItem(QDateTime::fromSecsSinceEpoch(i->time)
				.toString(u"dd MMM HH:mm:ss"_q) + u"     ·     "_q
				+ QString::number(i->stars) + u" ★"_q);
		}
		_samples->verticalScrollBar()->setValue(position);
	}

	QString id;
	QString name;
	QPushButton *back = nullptr;
	QPushButton *refresh = nullptr;
	QTabBar *period = nullptr;
	QTabBar *section = nullptr;
	QListWidget *listings = nullptr;
	bool pendingOffers = false;

private:
	QLabel *_status = nullptr;
	qint64 _rendered = 0;
	QString _renderedId;
	QLabel *_title = nullptr;
	QLabel *_value = nullptr;
	QLabel *_hint = nullptr;
	FloorChart *_chart = nullptr;
	QListWidget *_samples = nullptr;
};

void Manager::setupRadar() {
	_radarPage = new QWidget();
	_tabs->addTab(_radarPage, tr::lng_cg_radar(tr::now));
	const auto outer = new QVBoxLayout(_radarPage);
	outer->setContentsMargins(0, 0, 0, 0);
	_radarStack = new QStackedWidget();
	outer->addWidget(_radarStack);
	const auto list = new QWidget();
	_radarStack->addWidget(list);
	_collection = new CollectionPanel();
	_radarStack->addWidget(_collection);
	const auto body = new QVBoxLayout(list);
	const auto card = new QFrame();
	card->setObjectName(u"card"_q);
	body->addWidget(card);
	const auto header = new QVBoxLayout(card);
	const auto top = new QHBoxLayout();
	header->addLayout(top);
	const auto title = new QLabel(tr::lng_cg_radar_title(tr::now));
	title->setObjectName(u"heading"_q);
	top->addWidget(title, 1);
	_radarRefresh = new QPushButton(tr::lng_cg_refresh(tr::now));
	_radarRefresh->setObjectName(u"primary"_q);
	top->addWidget(_radarRefresh);
	const auto source = new QLabel(tr::lng_cg_radar_source(tr::now));
	source->setWordWrap(true);
	header->addWidget(source);
	_radarTime = new QLabel();
	_radarTime->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
	header->addWidget(_radarTime);
	_radarSearch = new QLineEdit();
	_radarSearch->setClearButtonEnabled(true);
	_radarSearch->setPlaceholderText(tr::lng_cg_radar_search(tr::now));
	body->addWidget(_radarSearch);
	const auto controls = new QHBoxLayout();
	body->addLayout(controls);
	_radarPeriod = new QTabBar();
	_radarPeriod->setDrawBase(false);
	_radarPeriod->setObjectName(u"currency"_q);
	_radarPeriod->addTab(tr::lng_cg_radar_previous(tr::now));
	_radarPeriod->addTab(tr::lng_cg_history_day(tr::now));
	_radarPeriod->addTab(tr::lng_cg_history_week(tr::now));
	controls->addWidget(_radarPeriod);
	_radarSort = new QComboBox();
	_radarSort->addItems({ tr::lng_cg_radar_listed(tr::now), tr::lng_cg_radar_cheap(tr::now),
		tr::lng_cg_radar_up(tr::now), tr::lng_cg_radar_down(tr::now) });
	controls->addWidget(_radarSort, 1);
	_radarMessage = new QLabel();
	_radarMessage->setWordWrap(true);
	body->addWidget(_radarMessage);
	_radarRows = new QListWidget();
	_radarRows->setItemDelegate(new RadarDelegate(_radarRows));
	body->addWidget(_radarRows, 1);
	const auto open = [=](QListWidgetItem *item) {
		if (!_session || !item || _radarStack->currentWidget() != list) return;
		_collection->pendingOffers = false;
		_collection->section->setCurrentIndex(0);
		_collection->id = item->data(Qt::UserRole).toString();
		_collection->name = item->text();
		_radarStack->setCurrentWidget(_collection);
		_collection->period->setCurrentIndex(_radarPeriod->currentIndex() == 2 ? 1 : 0);
		renderRadar();
		_collection->back->setFocus();
	};
	connect(_radarRows, &QListWidget::itemClicked, _radarPage, open);
	connect(_radarRows, &QListWidget::itemActivated, _radarPage, open);
	connect(_collection->refresh, &QPushButton::clicked, _radarPage, [=] {
		if (!_session) return;
		if (_collection->section->currentIndex() == 1) {
			_session->requestOffers(_collection->id);
		} else {
			_session->requestRadar();
		}
	});
	connect(_collection->section, &QTabBar::currentChanged, _radarPage, [=](int index) {
		if (!_session || _radarStack->currentWidget() != _collection) return;
		_collection->pendingOffers = false;
		if (index == 1 && !_session->offers.usable(
				_collection->id, QDateTime::currentSecsSinceEpoch())) {
			const auto &offers = _session->offers;
			if (offers.collection != _collection->id && (offers.loading
					|| (!offers.failed && QDateTime::currentSecsSinceEpoch() < offers.retry))) {
				_collection->pendingOffers = true;
			} else {
				_session->requestOffers(_collection->id);
			}
		}
		renderRadar();
	});
	const auto timer = new QTimer(_collection);
	connect(timer, &QTimer::timeout, _collection, [=] {
		if (!_session || !_collection->isVisible()
			|| _collection->section->currentIndex() != 1) return;
		const auto now = QDateTime::currentSecsSinceEpoch();
		const auto &offers = _session->offers;
		if (_collection->pendingOffers && !offers.loading) {
			if (offers.failed || !_session->radar.rows.contains(_collection->id)) {
				_collection->pendingOffers = false;
			} else if (now >= offers.retry) {
				_collection->pendingOffers = false;
				_session->requestOffers(_collection->id);
				return;
			}
		}
		_collection->renderOffers(offers, now, _session->radar.rows.contains(_collection->id));
	});
	timer->start(1000);
	const auto inspect = [=](QListWidgetItem *item) {
		if (!item || !_session || !_session->offers.usable(
				_collection->id, QDateTime::currentSecsSinceEpoch())) return;
		showAsset(item->data(Qt::UserRole).toString());
	};
	connect(_collection->listings, &QListWidget::itemClicked, _collection, inspect);
	connect(_collection->listings, &QListWidget::itemActivated, _collection, inspect);
	connect(_collection->back, &QPushButton::clicked, _radarPage, [=] {
		_collection->pendingOffers = false;
		_radarStack->setCurrentWidget(list);
		renderRadar();
		_radarRows->setFocus();
	});
	connect(_collection->period, &QTabBar::currentChanged, _radarPage, [=] {
		renderRadar();
	});
	connect(_tabs, &QTabWidget::currentChanged, _radarPage, [=] {
		if (_moving || !_session) return;
		if (_tabs->currentWidget() != _radarPage) {
			_collection->pendingOffers = false;
			return;
		}
		_session->requestRadar();
		renderRadar();
	});
	connect(_radarRefresh, &QPushButton::clicked, _radarPage, [=] {
		if (_session) _session->requestRadar();
	});
	connect(_radarSearch, &QLineEdit::textChanged, _radarPage, [=] { renderRadar(); });
	connect(_radarSort, &QComboBox::currentIndexChanged, _radarPage, [=] { renderRadar(); });
	connect(_radarPeriod, &QTabBar::currentChanged, _radarPage, [=] { renderRadar(); });
}

void Manager::renderRadar() {
	if (!_session || _tabs->currentWidget() != _radarPage) return;
	const auto &s = *_session;
	const auto &book = s.radar;
	const auto now = QDateTime::currentSecsSinceEpoch();
	const auto fresh = !s.radarFailed && book.timestamp > 0
		&& now >= book.timestamp && now - book.timestamp < RadarBook::Fresh;
	if (_radarStack->currentWidget() == _collection) {
		_collection->refresh->setEnabled(!s.radarLoading && now >= s.radarRetry);
		_collection->render(book, fresh);
		_collection->renderOffers(s.offers, now, book.rows.contains(_collection->id));
		return;
	}
	const auto period = _radarPeriod->currentIndex();
	const auto since = fresh ? book.baseline(period == 0 ? 0 : period == 1 ? 1 : 7) : 0;
	const auto date = [](qint64 time) {
		return QDateTime::fromSecsSinceEpoch(time).toString(u"dd MMM HH:mm"_q);
	};
	_radarRefresh->setEnabled(!s.radarLoading && now >= s.radarRetry);
	_radarTime->setVisible(book.timestamp > 0);
	_radarTime->setText(tr::lng_cg_radar_time(tr::now) + u"  "_q + date(book.timestamp)
		+ (since ? u"\n"_q + tr::lng_cg_radar_vs(tr::now) + u"  "_q + date(since) : QString()));
	_radarTime->setMinimumHeight(_radarTime->sizeHint().height());
	const auto filter = _radarSearch->text().trimmed();
	const auto sort = _radarSort->currentIndex();
	auto matched = false;
	auto comparable = false;
	auto rows = std::vector<RadarRow>();
	for (auto i = book.rows.cbegin(); i != book.rows.cend(); ++i) {
		if (!i->title.contains(filter, Qt::CaseInsensitive)) continue;
		matched = true;
		const auto delta = book.change(i.key(), since);
		comparable |= delta.has_value();
		if (sort == 2 && (!delta || *delta <= 0)) continue;
		if (sort == 3 && (!delta || *delta >= 0)) continue;
		rows.push_back({ i.key(), i.value(), delta });
	}
	std::stable_sort(rows.begin(), rows.end(), [=](const RadarRow &a, const RadarRow &b) {
		if (sort == 0) return a.quote.listings > b.quote.listings;
		if (sort == 1) return a.quote.stars < b.quote.stars;
		return sort == 2 ? a.change > b.change : a.change < b.change;
	});
	const auto message = s.radarLoading ? tr::lng_cg_loading(tr::now)
		: s.radarFailed ? tr::lng_cg_radar_error(tr::now)
		: !fresh ? tr::lng_cg_radar_old(tr::now)
		: !matched ? tr::lng_cg_no_match(tr::now)
		: !comparable ? tr::lng_cg_radar_first(tr::now)
		: rows.empty() ? tr::lng_cg_radar_none(tr::now)
		: QString();
	_radarMessage->setText(message);
	_radarMessage->setVisible(!message.isEmpty());
	const auto selected = _radarRows->currentItem()
		? _radarRows->currentItem()->data(Qt::UserRole).toString() : QString();
	const auto position = _radarRows->verticalScrollBar()->value();
	_radarRows->clear();
	for (const auto &row : rows) {
		const auto price = QString::number(row.quote.stars) + u" ★"_q;
		const auto count = QString::number(row.quote.listings)
			+ u" "_q + tr::lng_cg_radar_listings(tr::now);
		const auto change = row.change
			? (*row.change > 0 ? u"+"_q : QString()) + QString::number(*row.change, 'f', 2) + u"%"_q
			: u"—"_q;
		const auto item = new QListWidgetItem(row.quote.title, _radarRows);
		item->setData(Qt::UserRole, row.id);
		item->setData(Qt::UserRole + 1, price);
		item->setData(Qt::UserRole + 2, count);
		if (row.change) item->setData(Qt::UserRole + 3, *row.change);
		item->setData(Qt::UserRole + 4, change);
		item->setData(Qt::AccessibleTextRole,
			row.quote.title + u", "_q + price + u", "_q + count + u", "_q + change);
		if (row.id == selected) _radarRows->setCurrentItem(item);
	}
	_radarRows->verticalScrollBar()->setValue(position);
}

} // namespace Cg

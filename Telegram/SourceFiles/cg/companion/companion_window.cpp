/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "cg/companion/companion_window.h"

#include "cg/cg_session.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_star_gift.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "window/window_controller.h"
#include "styles/palette.h"
#include "styles/style_cg.h"

#include <QtCore/QJsonDocument>
#include <QtGui/QCloseEvent>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>

namespace Cg {
namespace {

Companion::Rect ToRect(QRect r) {
	return { r.x(), r.y(), r.width(), r.height() };
}

bool Locked() {
	return Core::App().passcodeLocked() || Core::App().screenIsLocked();
}

} // namespace

Manager::Manager() {
	setWindowTitle(u"CG"_q);
	setAttribute(Qt::WA_QuitOnClose, false);
	setAttribute(Qt::WA_ShowWithoutActivating);
	setWindowIcon(QApplication::windowIcon());
	const auto layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	resize(st::cgPanelWidth, st::cgPanelHeight);
	setup();
	const auto prefs = QJsonDocument::fromJson(
		Core::App().settings().readPref<QByteArray>("cg_companion_placement")).object();
	restoreGeometry(QByteArray::fromBase64(
		prefs.value(u"geometry"_q).toString().toLatin1()));
	// The previous visible flag also recorded accidental title-bar closes.
	_visibility.enabled = prefs.value(u"enabled"_q).toBool(true);
	_moving = true;
	_side->setCurrentIndex(std::clamp(prefs.value(u"side"_q).toInt(2), 0, 2));
	_follow->setChecked(prefs.value(u"follow"_q).toBool(true));
	_currency->setCurrentIndex(std::clamp(prefs.value(u"currency"_q).toInt(), 0, 2));
	_moving = false;
	Core::App().domain().activeSessionValue() | rpl::on_next([=](
			Main::Session *account) {
		bind(account);
	}, _lifetime);
	Core::App().passcodeLockChanges() | rpl::on_next([=](bool) {
		bind(_account);
	}, _lifetime);
	Core::App().screenIsLockedValue() | rpl::on_next([=](bool) {
		if (_account && (Locked() == bool(_session))) bind(_account);
		else sync();
	}, _lifetime);
	const auto clock = new QTimer(this);
	connect(clock, &QTimer::timeout, this, [=] {
		sync();
		if (isVisible()) refresh();
	});
	clock->start(30000);
	const auto rates = new QTimer(this);
	connect(rates, &QTimer::timeout, this, [=] {
		if (isVisible() && _session && _session->onboarded
			&& _currency->currentIndex() == 1) {
			_session->refreshRate();
		}
	});
	rates->start(600000);
	sync();
}

Manager::~Manager() {
	_lifetime.destroy();
	save();
	if (_main) _main->removeEventFilter(this);
	_session.reset();
}

void Manager::bind(Main::Session *account) {
	if (_session) {
		LOG(("CG: session off"));
	}
	if (Locked()) hide();
	_session.reset();
	_account = account;
	_selected.clear();
	_badge = 0;
	setWindowTitle(u"CG"_q);
	const auto side = _side->currentIndex();
	const auto follow = _follow->isChecked();
	const auto currency = _currency->currentIndex();
	_moving = true;
	setup();
	_side->setCurrentIndex(side);
	_follow->setChecked(follow);
	_currency->setCurrentIndex(currency);
	_moving = false;
	if (account && !Locked()) {
		LOG(("CG: session on"));
		_session = std::make_unique<Session>(account, [=] { refresh(); });
		_session->currency = Model::Currency(currency);
		const auto guard = QPointer<Manager>(this);
		const auto current = QPointer<Session>(_session.get());
		account->lifetime().add([=] {
			if (guard && current) guard->bind(nullptr);
		});
		if (_session->onboarded) {
			_session->begin(_session->profileEnabled);
			if (currency == 1) _session->refreshRate();
		}
	}
	refresh();
	sync();
}

void Manager::startScan() {
	if (!_session) return;
	_session->begin();
	if (_currency->currentIndex() == 1) _session->refreshRate();
	refresh();
}

void Manager::save() {
	if (_moving) return;
	auto prefs = QJsonObject();
	prefs[u"geometry"_q] = QString::fromLatin1(saveGeometry().toBase64());
	prefs[u"enabled"_q] = _visibility.enabled;
	prefs[u"side"_q] = _side->currentIndex();
	prefs[u"follow"_q] = _follow->isChecked();
	prefs[u"currency"_q] = _currency->currentIndex();
	Core::App().settings().writePref<QByteArray>(
		"cg_companion_placement", QJsonDocument(prefs).toJson(QJsonDocument::Compact));
}

void Manager::toggle() {
	if (isMinimized() && _visibility.enabled) {
		reopen();
		return;
	}
	_visibility.toggle();
	reopen();
	save();
}

void Manager::reopen() {
	_visibility.dismissed = false;
	if (isMinimized()) _minimized = true;
	sync();
	if (isVisible() && !isMinimized()) raise();
}

void Manager::closeEvent(QCloseEvent *event) {
	event->ignore();
	_visibility.dismissed = true;
	hide();
	save();
}

void Manager::follow(Main::Session *account, const Data::UniqueGift &gift) {
	if (!Locked() && _session && _session->owns(account) && _session->onboarded
		&& _follow->isChecked() && isVisible()) {
		_session->inspect(gift);
		showAsset(gift.slug);
	}
}

bool Manager::eventFilter(QObject *object, QEvent *event) {
	if (object == _main) {
		switch (event->type()) {
		case QEvent::Hide: hide(); break;
		case QEvent::Show:
			_visibility.dismissed = false;
			[[fallthrough]];
		case QEvent::WindowStateChange:
		case QEvent::Move:
		case QEvent::Resize:
			QTimer::singleShot(0, this, [=] { sync(); });
			break;
		default: break;
		}
	}
	return QWidget::eventFilter(object, event);
}

void Manager::sync() {
	const auto primary = Core::App().activePrimaryWindow();
	const auto window = primary ? primary->widget()->bodyWidget()->window() : nullptr;
	if (_main != window) {
		if (_main) _main->removeEventFilter(this);
		_main = window;
		if (_main) _main->installEventFilter(this);
	}
	if (!_visibility.visible(Locked(), _main && _main->isVisible())) {
		hide();
		return;
	}
	if (_main->isMinimized()) {
		if (!_minimized && isVisible()) {
			_minimized = true;
			showMinimized();
		}
		return;
	}
	_moving = true;
	if (_minimized) showNormal();
	_minimized = false;
	updateTheme();
	if (!isVisible()) show();
	_moving = false;
	dock();
}

void Manager::updateTheme() {
	const auto dark = st::windowBg->c.lightness() < 128;
	const auto theme = dark ? 1 : 2;
	if (_content->property("cgTheme").toInt() == theme) return;
	_content->setProperty("cgTheme", theme);
	const auto sheet = uR"(
		QWidget { color: %1; font-family: "Segoe UI"; font-size: 13px; }
		#panel, QScrollArea, QScrollArea > QWidget > QWidget { background: %2; }
		QScrollArea, QTabWidget::pane { border: none; }
		QFrame#card { background: %3; border: 1px solid %4; border-radius: 14px; }
		QLabel { color: %5; background: transparent; padding: 2px; }
		QWidget#historyPlot { color: %1; }
		QLabel#balance { font-size: 23px; font-weight: 700; color: %1; }
		QTabBar#currency::tab { padding: 5px 7px; background: %8; border-radius: 6px; }
		QTabBar#currency::tab:selected { background: %9; color: #04251e; }
		QLabel#heading { font-size: 18px; font-weight: 700; color: %1; }
		QTabBar::tab { background: %3; padding: 9px 12px; margin-right: 3px;
			color: %5; border-radius: 9px; font-weight: 600; }
		QTabBar::tab:selected { background: %6; color: %7; }
		QPushButton, QLineEdit, QComboBox, QDoubleSpinBox {
			min-height: 32px; padding: 0 10px; background: %8;
			border: 1px solid %4; border-radius: 9px; }
		QPushButton { font-weight: 600; }
		QPushButton:hover, QTabBar::tab:hover, QListWidget::item:hover { background: %4; }
		QPushButton#primary { background: %9; color: #04251e; border-color: %9; }
		QPushButton#primary:hover { background: #45d9ae; }
		QPushButton:pressed, QPushButton#primary:pressed { background: #10ad88; }
		QPushButton:disabled, QPushButton#primary:disabled { background: %3; color: %5; border-color: %4; }
		QLineEdit:focus, QComboBox:focus, QDoubleSpinBox:focus, QPushButton:focus {
			border: 1px solid %7; }
		QListWidget { background: transparent; border: none; }
		QListWidget::item { background: %3; padding: 9px; margin: 2px 0; border-radius: 9px; }
		QListWidget::item:selected { background: %6; color: %7; }
		QCheckBox { spacing: 8px; padding: 4px; }
		QScrollBar:vertical { width: 7px; background: transparent; }
		QScrollBar::handle:vertical { background: %4; min-height: 22px; border-radius: 3px; }
		QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
	)"_q;
	_content->setStyleSheet(dark
		? sheet.arg(u"#eef4fa"_q, u"#0d1118"_q, u"#141d28"_q, u"#2a3848"_q,
			u"#aebfd2"_q, u"#103831"_q, u"#54e4b7"_q, u"#1b2634"_q, u"#19c89c"_q)
		: sheet.arg(u"#122335"_q, u"#eff3f7"_q, u"#ffffff"_q, u"#d3dee8"_q,
			u"#486078"_q, u"#ccf3e7"_q, u"#00644f"_q, u"#f4f7fa"_q, u"#19c89c"_q));
	auto colors = palette();
	for (auto role : { QPalette::Window, QPalette::Button, QPalette::Base }) {
		colors.setColor(role, st::windowBg->c);
	}
	for (auto role : { QPalette::WindowText, QPalette::ButtonText, QPalette::Text }) {
		colors.setColor(role, st::windowFg->c);
	}
	colors.setColor(QPalette::Highlight, st::windowActiveTextFg->c);
	colors.setColor(QPalette::HighlightedText, st::windowBg->c);
	setPalette(colors);
}

void Manager::moveEvent(QMoveEvent *event) {
	QWidget::moveEvent(event);
	if (_moving || !_main || !isVisible() || _main->isMaximized()
		|| isMinimized() || isMaximized()) {
		return;
	}
	const auto side = Companion::Snap(
		ToRect(_main->frameGeometry()), ToRect(frameGeometry()), st::cgDockThreshold);
	_moving = true;
	_side->setCurrentIndex(int(side));
	_moving = false;
	dock();
	save();
}

void Manager::dock() {
	using namespace Companion;
	if (_moving || !_main || _main->isMaximized() || isMinimized() || isMaximized()) return;
	const auto main = _main->frameGeometry();
	const auto width = frameGeometry().width();
	const auto side = Dock(ToRect(main), width, Side(_side->currentIndex()), [](Rect r) {
		for (const auto screen : QGuiApplication::screens()) {
			if (screen->availableGeometry().contains(QRect(r.x, r.y, r.width, r.height))) {
				return true;
			}
		}
		return false;
	});
	_moving = true;
	_side->setCurrentIndex(int(side));
	if (side != Side::Free) {
		const auto border = frameGeometry().height() - height();
		resize(this->width(), std::max(1, main.height() - border));
		move((side == Side::Left) ? main.left() - width : main.right() + 1, main.top());
	}
	_moving = false;
}

} // namespace Cg

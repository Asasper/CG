/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "cg/companion/companion_geometry.h"

#include <QtCore/QPointer>
#include <QtWidgets/QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabWidget;

namespace Main { class Session; }
namespace Data { struct UniqueGift; }

namespace Cg {

class Session;

class Manager final : public QWidget {
public:
	Manager();
	~Manager();
	void toggle();
	void follow(Main::Session *account, const Data::UniqueGift &gift);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;
	void moveEvent(QMoveEvent *event) override;
	void closeEvent(QCloseEvent *event) override;

private:
	void setup();
	void bind(Main::Session *account);
	void refresh();
	void showAsset(QString key);
	void renderPassport();
	void save();
	void sync();
	void dock();
	void updateTheme();
	void startScan();

	QPointer<QWidget> _main;
	Main::Session *_account = nullptr;
	std::unique_ptr<Session> _session;
	std::unique_ptr<QWidget> _content;
	QStackedWidget *_stack = nullptr;
	QTabWidget *_tabs = nullptr;
	QLabel *_status = nullptr;
	QLabel *_details = nullptr;
	QListWidget *_portfolio = nullptr;
	QListWidget *_wallets = nullptr;
	QListWidget *_rules = nullptr;
	QListWidget *_feed = nullptr;
	QLineEdit *_filter = nullptr;
	QLineEdit *_address = nullptr;
	QLineEdit *_label = nullptr;
	QCheckBox *_follow = nullptr;
	QCheckBox *_model = nullptr;
	QComboBox *_side = nullptr;
	QComboBox *_currency = nullptr;
	QComboBox *_rule = nullptr;
	QDoubleSpinBox *_threshold = nullptr;
	QPushButton *_watch = nullptr;
	QString _selected;
	bool _visible = true;
	bool _moving = false;
	bool _minimized = false;
	int _badge = 0;
	int _back = 0;
	rpl::lifetime _lifetime;

};

} // namespace Cg

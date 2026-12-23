/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "cg/companion/companion_geometry.h"
#include "cg/companion/companion_visibility.h"

#include <QtCore/QCache>
#include <QtCore/QPointer>
#include <QtGui/QIcon>
#include <QtWidgets/QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QTabWidget;

namespace Main { class Session; }
namespace Data { struct UniqueGift; }

namespace Cg {

class CollectionPanel;
class Session;

class Manager final : public QWidget {
public:
	Manager();
	~Manager();
	void toggle();
	void reopen();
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
	void setupRadar();
	void renderRadar();
	void renderHistory();
	void updatePreview();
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
	QPushButton *_historyButton = nullptr;
	QTabBar *_period = nullptr;
	QLabel *_weekChange = nullptr;
	QLabel *_periodChange = nullptr;
	QLabel *_historyValue = nullptr;
	QLabel *_historyHint = nullptr;
	QListWidget *_observations = nullptr;
	QWidget *_chart = nullptr;
	CollectionPanel *_collection = nullptr;
	QStackedWidget *_radarStack = nullptr;
	QWidget *_radarPage = nullptr;
	QLineEdit *_radarSearch = nullptr;
	QTabBar *_radarPeriod = nullptr;
	QComboBox *_radarSort = nullptr;
	QListWidget *_radarRows = nullptr;
	QLabel *_radarTime = nullptr;
	QLabel *_radarMessage = nullptr;
	QPushButton *_radarRefresh = nullptr;
	QLabel *_total = nullptr;
	QLabel *_coverage = nullptr;
	QLabel *_counts[3] = {};
	QWidget *_explore = nullptr;
	QWidget *_walletCard = nullptr;
	QLabel *_preview = nullptr;
	QLabel *_attributes = nullptr;
	QLabel *_empty = nullptr;
	QLabel *_noRules = nullptr;
	QLabel *_noAlerts = nullptr;
	QLabel *_title = nullptr;
	QLabel *_note = nullptr;
	QWidget *_metrics = nullptr;
	QLabel *_prices[4] = {};
	QPushButton *_scan = nullptr;
	QPushButton *_refresh = nullptr;
	QPushButton *_addWallet = nullptr;
	QPushButton *_removeWallet = nullptr;
	QPushButton *_removeRule = nullptr;
	QPushButton *_read = nullptr;
	QLabel *_status = nullptr;
	QLabel *_details = nullptr;
	QCache<QString, QIcon> _assetIcons{ 256 };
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
	QTabBar *_currency = nullptr;
	QComboBox *_rule = nullptr;
	QDoubleSpinBox *_threshold = nullptr;
	QPushButton *_watch = nullptr;
	QString _selected;
	Companion::Visibility _visibility;
	bool _moving = false;
	bool _minimized = false;
	int _badge = 0;
	int _back = 0;
	rpl::lifetime _lifetime;

};

} // namespace Cg

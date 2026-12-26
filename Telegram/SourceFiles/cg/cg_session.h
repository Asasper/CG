/*
This file is part of CG, an unofficial Telegram client
based on Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "cg/model/model.h"
#include "cg/market/radar.h"
#include "mtproto/sender.h"

#include <QtCore/QJsonObject>
#include <QtCore/QQueue>
#include <QtCore/QMap>
#include <QtGui/QImage>
#include <QtCore/QSet>
#include <QtCore/QTimer>
#include <QtNetwork/QNetworkAccessManager>

namespace Main { class Session; }
namespace Data { struct UniqueGift; }

namespace Cg {

struct Asset {
	QString key;
	QString address;
	QString owner;
	QString model;
	uint64 collection = 0;
	uint64 modelId = 0;
	int64 cents = -1;
	bool wallet = false;
	bool hosted = false;
	QString backdrop;
	QImage thumbnail;
};

class Session final : public QObject {
public:
	Session(not_null<Main::Session*> account, Fn<void()> repaint);
	~Session() override;

	void requestRadar();
	void requestOffers(const QString &id);
	RadarOffers offers;
	RadarBook radar;
	bool radarLoading = false;
	bool radarFailed = false;
	qint64 radarRetry = 0;

	void scan();
	void inspect(const Data::UniqueGift &gift);
	void request(const QString &key);
	void watch(const QString &key, Model::Rule rule, int64 threshold, bool model);
	void removeRule(const QString &id);
	void acknowledge();
	bool addWallet(QString address, QString label);
	void removeWallet(const QString &address);
	void refreshRate();
	bool setApiKey(const QString &value);
	void refreshWallets();
	void begin(bool profile = true);
	[[nodiscard]] QString price(int64 amount, const QString &unit) const;
	[[nodiscard]] bool owns(Main::Session *account) const { return _account == account; }

	struct Estimate {
		int64 cents = -1;
		bool stale = false;
	};
	Estimate estimate(const Asset &item, int64 now) const;
	Model::ValueHistory history;
	bool profileEnabled = false;
	bool onboarded = false;
	[[nodiscard]] bool walletsLoading() const {
		return !_loadingWallets.isEmpty() || !_candidates.isEmpty();
	}
	bool loading = false;
	bool failed = false;
	bool rateStale = true;
	int unread = 0;
	Model::Currency currency = Model::Currency::UsdCents;
	QMap<QString, Asset> assets;
	QString previewKey;
	QMap<QString, Asset> inspected;
	QMap<QString, QString> purchases;
	QSet<QString> errors;
	QSet<QString> restored;
	QSet<QString> walletErrors;
	QStringList feed;
	QJsonObject wallets;
	QJsonObject rules;
	QJsonObject quotes;

private:
	void page(QString offset);
	void rebuild();
	void fetchRadar();
	void fetchOffers();
	void pump();
	void listing(const QString &key, Fn<void(const MTP::Error&)> fail);
	void finish(int seconds = 1);
	void evaluate(const QString &key, const QJsonObject &quote);
	void round();
	void save();
	void fetch(QString path, Fn<void(QJsonObject)> callback);
	void walletPage(QString raw, int offset, int generation);
	void flush();
	void persistState();
	void completeWallet(const QString &raw);
	void rememberPreview(const Data::UniqueGift &gift);
	void verifyGift(const QString &key);

	const not_null<Main::Session*> _account;
	const Fn<void()> _repaint;
	Model::Rates _rates;
	QList<Asset> _profile;
	QMap<QString, QList<Asset>> _nfts;
	QMap<QString, QList<Asset>> _incoming;
	QMap<QString, QList<Asset>> _verified;
	QMap<QString, int> _remaining;
	QMap<QString, QList<Asset>> _candidates;
	QQueue<QString> _queue;
	QSet<QString> _pending;
	QSet<QString> _offsets;
	QSet<QString> _loadingWallets;
	QTimer _pause;
	QTimer _check;
	QTimer _flush;
	int _cursor = 0;
	int _generation = 0;
	int64 _retryAt = 0;
	bool _sampling = false;
	bool _busy = false;
	QNetworkAccessManager _network;
	QList<Asset> _scanning;
	int64 _resume = 0;
	MTP::Sender _api;

};

} // namespace Cg

#pragma once
#include<QObject>
#include<QTimer>
#include<QString>
#include<QHash>
#include"OrderBookFeatureHistoryManager.h"
#include"ui/charts/orderbook/OrderBookModel.h"
#include<QPointer>

class MarketDataManager;

class DatasetCollector : public QObject
{
	Q_OBJECT
public:
	explicit DatasetCollector(MarketDataManager* dataManager, const QString& exchange, const QString& symbol, QObject* parent = nullptr);
	~DatasetCollector()override;
public slots:
	void onOrderBookReceived(const QString& exchange, const QString& symbol, const OrderBookSnapshot& snapshot, bool isDelta);
	void onTickSizesLoaded(const QString& exchange, const QHash<QString, double>& tickSizes);
	void onExportTimer();
private:
	QPointer<MarketDataManager> m_dataManager;
	MarketInstrument m_instrument;

	OrderBookModel m_currentOrderBook;
	OrderBookHistoryFeatureManager m_featureHistoryManager;
	QTimer m_exportTimer;
	QString m_runDirectory;
	qint64 m_exportCounter = 0;
	qint64 m_exportedRows = 0;
};

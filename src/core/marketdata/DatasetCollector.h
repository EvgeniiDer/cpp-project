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
public slots:
	void onOrderBookReceived(const QString& exchange, const QString& symbol, const OrderBookSnapshot& snapshot, bool isDelta);
	void onTickSizesLoaded(const QString& exchange, const QHash<QString, double>& tickSizes);
	void onExportTimer();
private:
	QPointer<MarketDataManager> m_dataManager;
	QString m_exchange;
	QString m_symbol;

	OrderBookModel m_currentOrderBook;
	OrderBookHistoryFeatureManager m_featureHistoryManager;
	QTimer m_exportTimer;
	QString m_runDirectory;
	int m_exportCounter = 0;

};
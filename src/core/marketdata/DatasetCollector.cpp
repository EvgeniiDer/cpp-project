#include"DatasetCollector.h"
#include"OrderBookCsvExporter.h"
#include"core/events/EventBus.h"
#include"core/managers/MarketDataManager.h"
#include<QDebug>
#include<QDir>
#include<QTemporaryDir>

namespace 
{
	QString createRunDirectory()
	{
		const QString rootPath = QDir::current().absoluteFilePath(QStringLiteral("dataset"));
		if (!QDir().mkpath(rootPath))
		{
			qWarning() << "[DatasetCollector] Cannot create dataset directory: " << rootPath;
			return QString{};/// \return пустая строка (null) при ошибке
		}
		QTemporaryDir runDirectory(QDir(rootPath).filePath(QStringLiteral("run-xxxxxx")));
		if (!runDirectory.isValid())
		{
			qWarning() << "[DatasetCollectory] Cannot create run directory in" << rootPath << runDirectory.errorString();
			return QString{};
		}
		runDirectory.setAutoRemove(false);
		return runDirectory.path();
	}
	
}
DatasetCollector::DatasetCollector(MarketDataManager* dataManager, const QString& exchange, const QString& symbol, QObject* parent)
	:QObject(parent)
	,m_dataManager(dataManager)
	,m_exchange(exchange)
	,m_symbol(symbol)
	,m_featureHistoryManager(5, 5LL * 60 * 1000, this)
{
	double tickSize = m_dataManager ? m_dataManager->getTickSize(exchange, symbol) : 0.0; //
	qDebug() << "[DatasetTestCollector] tickSize at start" << tickSize;
	m_featureHistoryManager.watch(exchange, symbol, tickSize);
	QObject::connect(&EventBus::instance(), &EventBus::orderBookReceived, this, &DatasetCollector::onOrderBookReceived, Qt::UniqueConnection);
	QObject::connect(&EventBus::instance(), &EventBus::instrumentTickSizesLoaded, this, &DatasetCollector::onTickSizesLoaded, Qt::UniqueConnection);
	QObject::connect(&m_exportTimer, &QTimer::timeout, this, &DatasetCollector::onExportTimer);
	m_exportTimer.start(60 * 1000);
	qDebug() << "[DatasetTestCollector] started for" << exchange << symbol;

	MarketContext ctx;
	ctx.exchange = exchange;
	ctx.symbol = symbol;
	ctx.marketType = "PERP";
	ctx.streamType = StreamType::OrderBook;
	if (m_dataManager)
	{
		m_dataManager->subscribeToStream(ctx);
	}
	MarketContext tradesCtx;
	tradesCtx.exchange = exchange;
	tradesCtx.symbol = symbol;
	tradesCtx.marketType = "PERP";
	tradesCtx.streamType = StreamType::Trades;
	if (m_dataManager)
	{
		m_dataManager->subscribeToStream(tradesCtx);
	}
	qDebug() << "[DatasetTestCollector] working dir:" << QDir::currentPath();
}

void DatasetCollector::onOrderBookReceived(const QString& exchange, const QString& symbol, const OrderBookSnapshot& snapshot, bool isDelta)
{
	if (exchange != m_exchange || symbol != m_symbol)
	{
		return;
	}
	if (isDelta)
	{
		m_currentOrderBook.applyDelta(snapshot);
	}
	else
	{
		m_currentOrderBook.setData(snapshot);
	}
	m_featureHistoryManager.recordState(snapshot.timestamp, m_currentOrderBook.snapshot());
}
void DatasetCollector::onTickSizesLoaded(const QString& exchange, const QHash<QString, double>& tickSizes)
{
	if (exchange != m_exchange)
	{
		return;
	}
	if (tickSizes.contains(m_symbol))
	{
		m_featureHistoryManager.watch(m_exchange, m_symbol, tickSizes.value(m_symbol));
		qDebug() << "[DatasetTestCollector] tickSize updated:  " << tickSizes.value(m_symbol);
	}
}
void DatasetCollector::onExportTimer()
{
	QVector<OrderBookFeatureRow> rows = m_featureHistoryManager.takeHistory();
	qDebug() << "[DatasetTestCollector] rows in window: " << rows.size();

	if (rows.size() < 2)
	{
		return;
	}
	const QString path = QString("dataset_test_%1.csv").arg(++m_exportCounter);
	bool ok = OrderBookCsvExporter::exportToCsv(rows, path, 60 * 1000);
	qDebug() << "[DatasetTestCollector] export" << path << (ok ? "Ok" : "FAILED");
}



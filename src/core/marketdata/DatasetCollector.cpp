#include"DatasetCollector.h"
#include"OrderBookCsvExporter.h"
#include"core/events/EventBus.h"
#include"core/managers/MarketDataManager.h"
#include<QDebug>
#include<QDir>
#include<QFileInfo>
#include<QTemporaryDir>
#include<deque>

namespace 
{
	constexpr  qint64 kTargetHorizonsMs = 60'000;
	
	QString createRunDirectory()
	{
		const QString rootPath = QDir::current().absoluteFilePath(QStringLiteral("dataset"));
		if (!QDir().mkpath(rootPath))
		{
			qWarning() << "[DatasetCollector] Cannot create dataset directory: " << rootPath;
			return QString{};/// \return пустая строка (null) при ошибке
		}
		QTemporaryDir runDirectory(QDir(rootPath).filePath(QStringLiteral("run-XXXXXX")));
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
	,m_instrument{exchange, symbol, QStringLiteral("PERP")}
	,m_featureHistoryManager(5,this)
{
	double tickSize = m_dataManager ? m_dataManager->getTickSize(exchange, symbol) : 0.0; //
	qDebug() << "[DatasetTestCollector] tickSize at start" << tickSize;
	m_featureHistoryManager.watch(m_instrument, tickSize);
	QObject::connect(&EventBus::instance(), &EventBus::orderBookReceived, this, &DatasetCollector::onOrderBookReceived, Qt::UniqueConnection);
	QObject::connect(&EventBus::instance(), &EventBus::instrumentTickSizesLoaded, this, &DatasetCollector::onTickSizesLoaded, Qt::UniqueConnection);
	QObject::connect(&m_exportTimer, &QTimer::timeout, this, &DatasetCollector::onExportTimer);
	m_exportTimer.start(60 * 1000);
	qDebug() << "[DatasetTestCollector] started for" << exchange << symbol;

	MarketContext ctx;
	ctx.exchange = exchange;
	ctx.symbol = symbol;
	ctx.marketType = m_instrument.marketType;
	ctx.streamType = StreamType::OrderBook;
	if (m_dataManager)
	{
		m_dataManager->subscribeToStream(ctx);
	}
	MarketContext tradesCtx;
	tradesCtx.exchange = exchange;
	tradesCtx.symbol = symbol;
	tradesCtx.marketType = m_instrument.marketType;
	tradesCtx.streamType = StreamType::Trades;
	if (m_dataManager)
	{
		m_dataManager->subscribeToStream(tradesCtx);
	}
	qDebug() << "[DatasetTestCollector] working dir:" << QDir::currentPath();
}
DatasetCollector::~DatasetCollector() = default;
void DatasetCollector::onOrderBookReceived(const QString& exchange, const QString& symbol, const OrderBookSnapshot& snapshot, bool isDelta)
{
	if (exchange != m_instrument.exchange || symbol != m_instrument.symbol)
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
	if (exchange != m_instrument.exchange)
	{
		return;
	}
	if (const auto tickSize = tickSizes.constFind(m_instrument.symbol); tickSize != tickSizes.cend())
	{
		m_featureHistoryManager.watch(m_instrument, tickSize.value());
		qDebug() << "[DatasetTestCollector] tickSize updated:  " << tickSize.value();
	}
}
void DatasetCollector::onExportTimer()
{
	const std::deque<OrderBookFeatureRow>& rows = m_featureHistoryManager.pendingExportRows();
	qDebug() << "[DatasetTestCollector] rows in window: " << rows.size();

	if (rows.size() < 2)//target нужно хотя бы 2 значения
	{
		return;
	}
	if (m_runDirectory.isEmpty())
	{
		m_runDirectory = createRunDirectory();
		if (m_runDirectory.isEmpty())
		{
			return;
		}
	}
	const QString path = QDir(m_runDirectory).filePath(QStringLiteral("dataset_test_%1.csv").arg(m_exportCounter + 1));
	const auto written = OrderBookCsvExporter::exportToCsv(rows, path, kTargetHorizonsMs, m_instrument);

	if (!written)
	{
		qWarning() << "[DatasetTestCollector] export failed:" << path;
		return;
	}

	if (*written == 0)
	{
		return;
	}
	m_featureHistoryManager.discardExportedRows(*written);
	++m_exportCounter;
	qDebug() << "[DatasetTestCollector] export" << *written << "rows to" << path;
}



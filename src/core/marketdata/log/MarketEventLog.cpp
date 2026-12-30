#include"MarketEventLog.h"
#include<QFile>
#include<QFileInfo>
#include<QTextStream>
#include<QStringList>
#include<QDebug>
#include<QDir>
#include<QStandardPaths>
#include<cmath>
#include<iterator>
#include<utility>

namespace
{
	constexpr int kPricePrecision = 17;
}

MarketEventLog::MarketEventLog(const QString& logFilePath, qint64 retentionMs, EventHandler onEvent)
	:m_logFilePath(logFilePath), m_retentionMs(retentionMs), m_onEvent(std::move(onEvent))
{
	const QString logDirectory = QFileInfo(m_logFilePath).absolutePath();
	if (!QDir().mkpath(logDirectory))
	{
		qWarning() << "[MarketEventLog] Cannot create log directory:" << logDirectory;
	}
	loadFromDisk();
}

QString MarketEventLog::eventLogPath(const QString& exchange, const QString& symbol)
{
#ifdef PROJECT_LOG_DIR
	const QDir dir(QString::fromUtf8(PROJECT_LOG_DIR));
#else
	const QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/event_logs");
#endif
	return dir.filePath(exchange + "_" + symbol + "_events.csv");
}

QString MarketEventLog::typeToString(const MarketEventType& event)
{
	switch (event)
	{
	case MarketEventType::Sweep:
		return QStringLiteral("sweep");
	case MarketEventType::SpoofBurst:
		return QStringLiteral("spoof");
	}
	return QStringLiteral("unknown");
}
std::optional<MarketEventType> MarketEventLog::typeFromString(const QString& text)
{
	if (text == QStringLiteral("sweep"))
	{
		return MarketEventType::Sweep;
	}
	if (text == QStringLiteral("spoof"))
	{
		return MarketEventType::SpoofBurst;
	}
	qWarning() << "[MarketEventLog] Unknown event type in log file: " << text;
	return std::nullopt;
}

std::vector<MarketEvent> MarketEventLog::readEvents(const QString& logFilePath)
{
	QFile file(logFilePath);
	if (!file.exists())
	{
		return {};
	}
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		qWarning() << "[MarketEventLog] Failed to open for reading: " << logFilePath;
		return {};
	}

	std::vector<MarketEvent> events;
	QTextStream in(&file);
	while (!in.atEnd())
	{
		const QString line = in.readLine().trimmed();
		if (line.isEmpty())
		{
			continue;
		}

		const QStringList parts = line.split(',');
		if (parts.size() != kLogLineFieldCount)
		{
			qWarning() << "[MarketEventLog] Skipping malformed line: " << line;
			continue;
		}
		const std::optional<MarketEventType> type = typeFromString(parts[2]);
		if (!type)
		{
			continue;
		}
		MarketEvent event;
		bool timestampOk = false;
		bool priceOk = false;
		bool magnitudeOk = false;

		event.timestamp = parts[0].toLongLong(&timestampOk);
		event.side = parts[1];
		event.type = *type;
		event.price = parts[3].toDouble(&priceOk);
		event.magnitude = parts[4].toFloat(&magnitudeOk);

		if (!timestampOk || !priceOk || !magnitudeOk)
		{
			qWarning() << "[MarketEventLog] Skipping line with bad numbers:" << line;
			continue;
		}
		events.push_back(std::move(event));
	}
	return events;
}

void MarketEventLog::loadFromDisk()
{
	auto events = readEvents(m_logFilePath);
	m_events.assign(std::make_move_iterator(events.begin()), std::make_move_iterator(events.end()));
	if (!m_events.empty())
	{
		evictStale(m_events.back().timestamp);
	}

}

void MarketEventLog::appendToDisk(const MarketEvent& event) const
{
	QFile file(m_logFilePath);
	if (!file.open(QIODevice::Append | QIODevice::Text))
	{
		qWarning() << "[MarketEventLog] Failed to open for appending: " << m_logFilePath;
		return;
	}

	QTextStream out(&file);
	out << event.timestamp << ','
		<< event.side << ','
		<< typeToString(event.type) << ','
		<< QString::number(event.price, 'g', kPricePrecision) << ','
		<< event.magnitude << '\n';
	file.close();
}

void MarketEventLog::evictStale(qint64 currentTimestamp)
{
	const qint64 cutoff = currentTimestamp - m_retentionMs;
	while (!m_events.empty() && m_events.front().timestamp < cutoff)
	{
		m_events.pop_front();
	}
}

void MarketEventLog::record(const MarketEvent& event)
{
	m_events.push_back(event);
	evictStale(event.timestamp);
	appendToDisk(event);
	if (m_onEvent)
	{
		m_onEvent(event);
	}
}

int MarketEventLog::countNear(MarketEventType type, const QString& side, double price, double priceTolerance) const
{
	int count = 0;
	for (const MarketEvent& event : m_events)
	{
		if (event.type != type || event.side != side)
		{
			continue;
		}
		if (std::fabs(event.price - price) <= priceTolerance)
		{
			++count;
		}
	}
	return count;
}





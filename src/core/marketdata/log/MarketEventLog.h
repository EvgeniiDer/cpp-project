#pragma once
#include<QString>
#include<QMetaType>
#include<deque>
#include<functional>
#include<optional>
#include<cstdint>
#include<vector>

enum class MarketEventType : std::uint8_t
{
	Sweep,
	SpoofBurst,
};

struct MarketEvent
{
	qint64 timestamp = 0; //(mc)
	QString side; //bid ask
	double price = 0.0; //price
	MarketEventType type = MarketEventType::Sweep;
	float magnitude = 0.0f; //насколько большое пока в разработке!!
};
Q_DECLARE_METATYPE(MarketEvent)

class MarketEventLog
{
public:
	using EventHandler = std::function<void(const MarketEvent&)>;

	explicit MarketEventLog(const QString& logFilePath, qint64 retentionMs, EventHandler onEvent = {});
	void record(const MarketEvent& event);

	[[nodiscard]] static QString eventLogPath(const QString& exchange, const QString& symbol);
	[[nodiscard]] static std::vector<MarketEvent> readEvents(const QString& logFilePath);

	void evictStale(qint64 currentTimestamp);
	[[nodiscard]] int countNear(MarketEventType type, const QString& side, double price, double priceTolerance)const;
private:
	void loadFromDisk();
	void appendToDisk(const MarketEvent& event)const;

	static QString typeToString(const MarketEventType& event);
	static std::optional<MarketEventType> typeFromString(const QString& text);

	static constexpr int kLogLineFieldCount = 5;

	QString m_logFilePath;
	qint64 m_retentionMs; // СРОК ХРАНЕНИЯ НЕ УСТАНОВЛЕН УСТАНОВИТЬ!!!!!!
	std::deque<MarketEvent> m_events;
	EventHandler m_onEvent;

};

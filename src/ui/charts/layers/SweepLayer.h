#pragma once

#include "IChartLayer.h"
#include "core/marketdata/log/MarketEventLog.h"

#include "vector"


class CandleLayer;
class QPainter;

class SweepLayer : public IChartLayer
{
public:
	explicit  SweepLayer(const CandleLayer& candleLayer);

	void initializeGL() override;
	void paintGL(const chart::ChartContext& context) override;
	void paintUI(const chart::ChartContext& context) override;

	void setEvents(const std::vector<MarketEvent>& events);
	void addEvent(const MarketEvent& event);
	void setMinQty(float minQty)
	{
		m_minQty = minQty;
	}
private:
	struct Marker
	{
		qint64 timestamp;
		double price;
		float qty;
		bool isAsk;
	};

	static Marker toMarker(const MarketEvent& event);
	static bool earlier(const Marker& a, const Marker& b);

	const CandleLayer* m_candleLayer = nullptr;
	std::vector<Marker> m_markers;
	float m_minQty = 0.0f;
};
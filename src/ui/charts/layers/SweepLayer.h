#pragma once

#include "IChartLayer.h"
#include "core/marketdata/log/MarketEventSeries.h"

class SweepLayer : public IChartLayer
{
public:
	enum class MarkerStyle { Point, CandleWidthLine };

	void initializeGL() override {}
	void paintGL(const chart::ChartContext&) override {}
	void paintUI(const chart::ChartContext& context) override;

	void setEvents(std::vector<MarketEvent> events);
	bool addEvent(const MarketEvent& event);
	void setMarkerStyle(MarkerStyle style) { m_markerStyle = style; }
	void setMinQty(float minQty)
	{
		m_minQty = minQty;
	}
private:
	MarketEventSeries m_events;
	MarkerStyle m_markerStyle = MarkerStyle::Point;
	float m_minQty = 0.0f;
};

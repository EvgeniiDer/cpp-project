#include "SweepLayer.h"
#include "../CandleTimeAxis.h"
#include "../Projection.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	constexpr qreal kMarkerRadius = 3.0;
	const QColor kAskColor(248, 177, 64);
	const QColor kBidColor(77, 194, 245);

	bool isSweepMarker(const MarketEvent& event)
	{
		return event.type == MarketEventType::Sweep && event.timestamp > 0
			&& (event.side == QStringLiteral("ask") || event.side == QStringLiteral("bid"))
			&& std::isfinite(event.price) && event.price > 0.0
			&& std::isfinite(event.magnitude) && event.magnitude >= 0.0f;
	}

	void drawMarker(QPainter& painter, SweepLayer::MarkerStyle style, const chart::Projection& projection,
		double candleIndex, const MarketEvent& event)
	{
		const QColor& color = event.side == QStringLiteral("ask") ? kAskColor : kBidColor;
		const QPointF center = projection.toPixel(candleIndex, event.price);
		switch (style)
		{
		case SweepLayer::MarkerStyle::Point:
			painter.setPen(Qt::NoPen);
			painter.setBrush(color);
			painter.drawEllipse(center, kMarkerRadius, kMarkerRadius);
			break;
		case SweepLayer::MarkerStyle::CandleWidthLine:
		{
			const double candleCenter = std::floor(candleIndex + 0.5);
			painter.setPen(QPen(color, 2.0));
			painter.drawLine(QPointF(projection.indexToX(candleCenter - 0.5), center.y()),
				QPointF(projection.indexToX(candleCenter + 0.5), center.y()));
			break;
		}
		}
	}
}

void SweepLayer::setEvents(std::vector<MarketEvent> events)
{
	std::erase_if(events, [](const MarketEvent& event) { return !isSweepMarker(event); });
	m_events.assign(std::move(events));
}

bool SweepLayer::addEvent(const MarketEvent& event)
{
	return isSweepMarker(event) && m_events.add(event);
}

void SweepLayer::paintUI(const chart::ChartContext& context)
{
	const chart::CandleTimeAxis timeAxis(context.candles, context.candleInterval);
	const chart::Projection projection(context);
	if (!context.painter || m_events.empty() || !timeAxis.isValid()
		|| !projection.isValid() || projection.plotArea().isEmpty())
	{
		return;
	}

	const auto [from, to] = timeAxis.visibleTimeRange(context.viewport);
	const auto [first, last] = m_events.between(from, to);
	QPainter& painter = *context.painter;
	painter.save();
	painter.setClipRect(projection.plotArea(), Qt::IntersectClip);
	for (auto event = first; event != last; ++event)
	{
		if (event->magnitude >= m_minQty)
		{
			if (const auto index = timeAxis.indexAt(event->timestamp))
			{
				drawMarker(painter, m_markerStyle, projection, *index, *event);
			}
		}
	}
	painter.restore();
}

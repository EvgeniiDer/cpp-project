#pragma once

#include "ChartTypes.h"
#include <QPointF>
#include <QRectF>


namespace chart
{
	class Projection
	{
	public:
		explicit Projection(const ChartContext& context)
		: m_viewport(context.viewport)
		, m_width(context.widgetWidth)
		, m_height(context.widgetHeight)
		, m_plotArea(0, 0, static_cast<qreal>(context.widgetWidth) - context.priceAxisWidth, static_cast<qreal>(context.widgetHeight) - context.timeAxisHeight){}

		[[nodiscard]] bool isValid()const noexcept
		{
			return m_width > 0 && m_height > 0 && m_viewport.width() > 0.0f && m_viewport.height() > 0.0f;
		};
		[[nodiscard]] double indexToX(double index)const noexcept
		{
			return(index - m_viewport.candleIndexMin) / m_viewport.width() * m_width;
		}
		[[nodiscard]] double priceToY(double price)const noexcept
		{
			return m_height - (price - m_viewport.priceMin) / m_viewport.height() * m_height;
		}
		[[nodiscard]] double xToIndex(double x)const noexcept
		{
			return m_viewport.candleIndexMin + x / m_width * m_viewport.width();
		}
		[[nodiscard]] double yToPrice(double y)const noexcept
		{
			return m_viewport.priceMin + (m_height - y) / m_height * m_viewport.height();
		}
		[[nodiscard]] QPointF toPixel(double index, double price)const noexcept
		{
			return { indexToX(index), priceToY(price) };
		}
		[[nodiscard]] const QRectF& plotArea()const noexcept { return m_plotArea; }
		[[nodiscard]] const Viewport& viewport()const noexcept { return m_viewport; }
	private:
		Viewport m_viewport;
		int m_width;
		int m_height;
		QRectF m_plotArea;
	};
}
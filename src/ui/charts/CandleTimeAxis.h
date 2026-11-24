#pragma once
#include "ChartTypes.h"
#include "core/models/Candle.h"
#include <QtGlobal>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <utility>


namespace chart
{
	class CandleTimeAxis
	{
	public:
		CandleTimeAxis(const std::span<const Candle> candles,const qint64 candleDurationSec) noexcept
			: m_candles(candles)
			, m_durationMs(candleDurationSec* kMsPerSec)
		{}
		[[nodiscard]] bool isValid() const noexcept
		{
			return !m_candles.empty() && m_durationMs > 0;
		}
		[[nodiscard]] std::optional<double> indexAt(qint64 eventMs)const;
		[[nodiscard]] std::pair<qint64, qint64> visibleTimeRange(const Viewport& viewport)const;
		
	private:
		static constexpr qint64 kMsPerSec = 1000;
		static qint64 candleOpenTimestampMs(const Candle&c)noexcept
		{
			return c.timestamp * kMsPerSec;
		}
		std::span<const Candle> m_candles;
		qint64 m_durationMs;
	};
}
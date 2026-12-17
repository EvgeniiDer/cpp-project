#pragma once
#include "ChartTypes.h"
#include "core/models/Candle.h"
#include "core/network/common/NetworkTypes.h"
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
		CandleTimeAxis(std::span<const Candle> candles, const ChartInterval& interval) noexcept
			: m_candles(candles)
			, m_durationMs(interval.unit == ChartInterval::Unit::Month ? 0 : interval.toSeconds() * kMsPerSec)
			, m_calendarMonths(interval.unit == ChartInterval::Unit::Month ? interval.count : 0)
		{}
		[[nodiscard]] bool isValid() const noexcept
		{
			return !m_candles.empty() && (m_durationMs > 0 || m_calendarMonths > 0);
		}
		[[nodiscard]] std::optional<double> indexAt(qint64 eventMs)const;
		[[nodiscard]] std::pair<qint64, qint64> visibleTimeRange(const Viewport& viewport)const;
		
	private:
		static constexpr qint64 kMsPerSec = 1000;
		static qint64 candleOpenTimestampMs(const Candle&c)noexcept
		{
			return c.timestamp * kMsPerSec;
		}
		[[nodiscard]] qint64 candleCloseTimestampMs(const Candle& candle) const;
		std::span<const Candle> m_candles;
		qint64 m_durationMs;
		int m_calendarMonths;
	};
}

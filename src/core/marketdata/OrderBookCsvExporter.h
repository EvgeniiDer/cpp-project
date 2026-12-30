#pragma once

#include<cstddef>
#include<optional>
#include<deque>
#include "core/network/common/NetworkTypes.h"
#include"OrderBookFeatureHistoryManager.h"


class OrderBookCsvExporter
{
public:
	[[nodiscard]]	static std::optional<std::size_t> exportToCsv(
		const std::deque<OrderBookFeatureRow>& rows,
		const QString& filePath,
		qint64 horizonMs,
		const MarketInstrument& instrument);
};


#pragma once

#include<cstddef>
#include<optional>
#include<deque>
#include"OrderBookFeatureHistoryManager.h"


class OrderBookCsvExporter
{
public:
	[[nodiscard]]	static std::optional<std::size_t> exportToCsv(const std::deque<OrderBookFeatureRow>& rows, const QString& filePath, qint64 horizonMs);
};


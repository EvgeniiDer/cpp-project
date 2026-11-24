#pragma once
#include"MarketEventLog.h"
#include"TimeSortedSeries.h"



struct SameMarketEvent
{
	bool operator()(const MarketEvent& a, const MarketEvent& b)const
	{
		return a.timestamp == b.timestamp && a.type == b.type && a.side == b.side && a.price == b.price;
	}
};


using MarketEventSeries = TimeSortedSeries<MarketEvent, SameMarketEvent>;
#include"OrderBookCsvExporter.h"
#include<QSaveFile>
#include<algorithm>
#include<QTextStream>
#include<QDateTime>
#include"CsvColumns.h"

namespace
{
	int computeTarget(const std::deque<OrderBookFeatureRow>& rows, std::size_t currentIndex, qint64 horizonMs)
	{
		const OrderBookFeatureRow& current = rows[currentIndex];

		if (current.timestamp > std::numeric_limits<qint64>::max() - horizonMs)
		{
			return -1;
		}
		const qint64 targetTs = current.timestamp + horizonMs;

		const std::deque<OrderBookFeatureRow>::difference_type offset = static_cast<std::deque<OrderBookFeatureRow>::difference_type>(currentIndex + 1);
		const auto it = std::lower_bound(
		rows.back() + offset,
		rows.end(),
		)
	
	}
	const std::vector<CsvColumn>& featureColumns()
	{
		static const std::vector<CsvColumn> columns = {
		 CsvColumns::make("best_bid",        &OrderBookFeatureRow::bestBid),
		CsvColumns::make("best_ask",        &OrderBookFeatureRow::bestAsk),
		CsvColumns::make("spread",          &OrderBookFeatureRow::spread),
		CsvColumns::make("imbalance_l1",    &OrderBookFeatureRow::imbalanceL1),
		CsvColumns::make("imbalance_sma3",  &OrderBookFeatureRow::imbalanceSma3),
		CsvColumns::make("bid_spoof_drop",  &OrderBookFeatureRow::bidSpoofDrop),
		CsvColumns::make("ask_spoof_drop",  &OrderBookFeatureRow::askSpoofDrop),
		CsvColumns::make("bid_fake_ratio",  &OrderBookFeatureRow::bidFakeRatio),
		CsvColumns::make("ask_fake_ratio",  &OrderBookFeatureRow::askFakeRatio),
		CsvColumns::make("vol_depth_bids",  &OrderBookFeatureRow::volumeDepthBids),
		CsvColumns::make("vol_depth_asks",  &OrderBookFeatureRow::volumeDepthAsks),

		CsvColumns::timeColumn("hour", [](const QDateTime& dt)
		{
			return dt.time().hour();
		}),
	    CsvColumns::timeColumn("day_of_week", [](const QDateTime& dt)
	    {
			return dt.date().dayOfWeek();
	    }),
		CsvColumns::timeColumn("minute",      [](const QDateTime& dt)
		{
			return dt.time().minute();
		}),


		CsvColumns::make("bid_sweep_levels",        &OrderBookFeatureRow::bidSweepLevels),
		CsvColumns::make("ask_sweep_levels",        &OrderBookFeatureRow::askSweepLevels),
		CsvColumns::make("bid_sweep_qty",           &OrderBookFeatureRow::bidSweepQty),
		CsvColumns::make("ask_sweep_qty",           &OrderBookFeatureRow::askSweepQty),
		CsvColumns::make("bid_sweep_repeat_wide",   &OrderBookFeatureRow::bidSweepRepeatCount),
		CsvColumns::make("bid_sweep_repeat_narrow", &OrderBookFeatureRow::bidSweepRepeatCountNarrow),
		CsvColumns::make("ask_sweep_repeat_wide",   &OrderBookFeatureRow::askSweepRepeatCount),
		CsvColumns::make("ask_sweep_repeat_narrow", &OrderBookFeatureRow::askSweepRepeatCountNarrow)
		};
		return columns;
	}
	QString rowToCsvLine(const OrderBookFeatureRow& row, int target)
	{
		QStringList fields;
		CsvColumns::appendValues(fields, featureColumns(), row);
		fields << QString::number(target);
		return fields.join(",") + "\n";
	}
}

bool OrderBookCsvExporter::exportToCsv(const QVector<OrderBookFeatureRow>& rows, const QString& filePath, qint64 horizonMs)
{
	if (rows.size() < 2) return false;
	QFile file(filePath);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		return false;
	}

	QTextStream out(&file);
    out << CsvColumns::header(featureColumns())
    << ",target\n";

	for (int i = 0; i < rows.size(); ++i)
	{
		int target = computeTarget(rows, i, horizonMs);
		if (target < 0)
		{
			continue; //данных нету
		}
		out << rowToCsvLine(rows[i], target);
	}

	if (out.status() != QTextStream::Ok)
	{
		return false;
	}
	file.close();
	return (file.error() == QFile::NoError);
}




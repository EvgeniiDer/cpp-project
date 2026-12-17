#include "CandleTimeAxis.h"
#include <QDateTime>
#include <QTimeZone>

qint64 chart::CandleTimeAxis::candleCloseTimestampMs(const Candle& candle) const
{
	if (m_calendarMonths > 0)
	{
		return QDateTime::fromSecsSinceEpoch(candle.timestamp, QTimeZone::UTC)
			.addMonths(m_calendarMonths).toMSecsSinceEpoch();
	}
	return candleOpenTimestampMs(candle) + m_durationMs;
}

std::optional<double> chart::CandleTimeAxis::indexAt(qint64 eventMs) const
{
	// 1. Для поиска нужна хотя бы одна свеча и положительная длительность.
	if (!isValid())
	{
		return std::nullopt;
	}
	// 2. Ищем первую свечу, открывшуюся строго после события.
    //    upper_bound вызывает лямбду как compare(eventMs, проверяемая
    //    Свеча).
	const auto nextCandle = std::upper_bound(m_candles.begin(), m_candles.end(), eventMs, [](qint64 t, const Candle& c)
		{
			return t < candleOpenTimestampMs(c);
	
		});
	// 3. Если это первая свеча, событие произошло раньше всей истории.
	if (nextCandle == m_candles.begin())
	{
		return std::nullopt;
	}
	// 4. Берём свечу слева. Если nextCandle == end(), это последняя свеча.
	const auto prevCandle = std::prev(nextCandle);
	// 5. Если свеча уже закончилась, событие попало в пропуск или за конец истории.
	const qint64 openMs = candleOpenTimestampMs(*prevCandle);
	const qint64 closeMs = candleCloseTimestampMs(*prevCandle);
	if (eventMs >= closeMs)
	{
		return std::nullopt;
	}
	// 6. Разность итераторов даёт индекс свечи. На графике это её центр.
	//    Отступаем на полшага влево и прибавляем долю времени от открытия.
	//    Пример: индекс 1, прошло 15 из 60 секунд → 1 - 0.5 + 0.25 = 0.75.
	const double index = static_cast<double>(prevCandle - m_candles.begin());
	// Пример: свеча с индексом 1 открылась в 12:01:00.
	// Sweep случился в 12:01:15, через 15 секунд после открытия.
	//
	// Прошло    0 с           15 с          30 с                       60 с
	//           |--------------*-------------|---------------------------|
	// X         0.50           0.75          1.00                        1.50
	//           начало         sweep         центр                       конец
	//
	// 1. index = 1.0 — центр свечи.
	// 2. index - 0.5 = 0.50 — начало её временного участка.
	// 3. 15 000 / 60 000 = 0.25 — прошла четверть свечи.
	// 4. X = 0.50 + 0.25 = 0.75 — сюда ставим точку sweep.
	return index - 0.5 + static_cast<double>(eventMs - openMs) / static_cast<double>(closeMs - openMs);
}
// Возвращает диапазон времени в мс от открытия первой выбранной свечи
// до конца последней. Индексы ограничиваются загруженной историей.
std::pair<qint64, qint64> chart::CandleTimeAxis::visibleTimeRange(const Viewport& viewport) const
{
	if (!isValid())
	{
		return {};
	}
	const int last = static_cast<int>(m_candles.size()) - 1;
	// Для начала диапазона времени округляем координату левого края окна вниз.
    // Если окно уходит левее загруженных свечей, берём время первой свечи.
	const auto first = static_cast<std::size_t>(std::clamp(static_cast<int>(std::floor(viewport.candleIndexMin)), 0, last));
	const auto end = static_cast<std::size_t>(std::clamp(static_cast<int>(std::ceil(viewport.candleIndexMax)), 0, last));
	return { candleOpenTimestampMs(m_candles[first]), candleCloseTimestampMs(m_candles[end]) };
}


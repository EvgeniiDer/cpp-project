#include "ui/charts/CandleTimeAxis.h"
#include "ui/charts/Projection.h"
#include "ui/charts/layers/SweepLayer.h"
#include <QDateTime>
#include <QImage>
#include <QTimeZone>
#include <QVector4D>
#include <QtTest>

namespace
{
	constexpr qint64 kFirstOpen = 1800000000;
	constexpr qint64 kMinute = 60;
	const ChartInterval kMinuteInterval(ChartInterval::Unit::Minute, 1);

	Candle candleAt(qint64 timestamp)
	{
		return { timestamp, 100.0, 110.0, 90.0, 101.0, 1.0 };
	}

	MarketEvent sweepAt(qint64 timestamp, double price, float quantity = 1.0f)
	{
		return { timestamp, QStringLiteral("ask"), price, MarketEventType::Sweep, quantity };
	}
}

class SweepLayerTest : public QObject
{
	Q_OBJECT

private slots:
	void markerCenterMatchesCandleMvpAtTightZoom();
	void timeAxisRejectsGapsAndUsesCalendarMonths();
	void seriesSortsAndDeduplicatesFileAndLiveEvents();
	void paintUsesTimePriceClipAndMinimumQuantity();
};

void SweepLayerTest::markerCenterMatchesCandleMvpAtTightZoom()
{
	const std::vector<Candle> candles{ candleAt(kFirstOpen) };
	const chart::Viewport viewport{ 73999.953125f, 74000.046875f, -3.0f, 7.0f };
	QMatrix4x4 mvp;
	mvp.ortho(viewport.candleIndexMin, viewport.candleIndexMax, viewport.priceMin, viewport.priceMax, -1.0f, 1.0f);
	const chart::ChartContext context{ mvp, viewport, {}, false, nullptr, 1000, 600, 60.0f, 30.0f, candles, kMinuteInterval };
	const chart::CandleTimeAxis timeAxis(candles, kMinuteInterval);
	const chart::Projection projection(context);
	const auto index = timeAxis.indexAt((kFirstOpen + 30) * 1000);
	QVERIFY(index.has_value());
	QCOMPARE(*index, 0.0);

	const auto clip = mvp * QVector4D(0.0f, 74000.01f, 0.0f, 1.0f);
	const QPointF candlePixel((1.0 + clip.x()) * 500, (1.0 - clip.y()) * 300);
	QCOMPARE(projection.toPixel(*index, 74000.01), candlePixel);
	QCOMPARE(projection.plotArea(), QRectF(0, 0, 940, 570));
}

void SweepLayerTest::timeAxisRejectsGapsAndUsesCalendarMonths()
{
	const std::vector<Candle> candles{ candleAt(kFirstOpen), candleAt(kFirstOpen + 2 * kMinute) };
	const chart::CandleTimeAxis minutes(candles, kMinuteInterval);
	QVERIFY(!minutes.indexAt((kFirstOpen + kMinute) * 1000));
	QCOMPARE(minutes.indexAt((kFirstOpen + 2 * kMinute) * 1000).value(), 0.5);

	const QDateTime december(QDate(2026, 12, 1), QTime(0, 0), QTimeZone::UTC);
	const auto january = december.addMonths(1);
	const std::vector<Candle> monthlyCandles{ candleAt(december.toSecsSinceEpoch()) };
	const chart::CandleTimeAxis months(monthlyCandles, ChartInterval(ChartInterval::Unit::Month, 1));
	QVERIFY(months.indexAt(january.toMSecsSinceEpoch() - 1).has_value());
	QVERIFY(!months.indexAt(january.toMSecsSinceEpoch()));
}

void SweepLayerTest::seriesSortsAndDeduplicatesFileAndLiveEvents()
{
	const auto earlier = sweepAt(1000, 100.0);
	const auto later = sweepAt(2000, 101.0);
	MarketEventSeries series;
	series.assign({ later, earlier, later });
	QVERIFY(!series.add(later));
	QVERIFY(series.add(sweepAt(1500, 99.0)));
	const auto [first, last] = series.between(1000, 1500);
	QCOMPARE(std::distance(first, last), 2);
	QCOMPARE(first->timestamp, 1000);
	QCOMPARE(std::next(first)->timestamp, 1500);
}

void SweepLayerTest::paintUsesTimePriceClipAndMinimumQuantity()
{
	const qint64 firstOpenMs = kFirstOpen * 1000;
	const std::vector<Candle> candles{ candleAt(kFirstOpen), candleAt(kFirstOpen + 2 * kMinute) };
	const chart::Viewport viewport{ 50.0f, 150.0f, -2.0f, 2.0f };
	QMatrix4x4 mvp;
	mvp.ortho(-2.0f, 2.0f, 50.0f, 150.0f, -1.0f, 1.0f);
	QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	QPainter painter(&image);
	const chart::ChartContext context{ mvp, viewport, {}, false, &painter, 200, 200, 50.0f, 20.0f, candles, kMinuteInterval };

	SweepLayer layer;
	auto spoof = sweepAt(firstOpenMs + 30000, 115.0);
	spoof.type = MarketEventType::SpoofBurst;
	layer.setEvents({
		sweepAt(firstOpenMs + 30000, 100.0),
		sweepAt(firstOpenMs + 30000, 90.0, 0.1f),
		sweepAt(firstOpenMs + 30000, 56.0),
		sweepAt(firstOpenMs + 90000, 105.0),
		spoof
	});
	layer.setMinQty(0.5f);
	QVERIFY(!layer.addEvent(sweepAt(firstOpenMs + 30000, 100.0)));
	QVERIFY(layer.addEvent(sweepAt(firstOpenMs + 165000, 110.0)));
	layer.setMarkerStyle(SweepLayer::MarkerStyle::CandleWidthLine);
	layer.paintUI(context);
	painter.end();

	QVERIFY(image.pixelColor(100, 100).alpha() > 0);
	QVERIFY(image.pixelColor(146, 80).alpha() > 0);
	QCOMPARE(image.pixelColor(154, 80).alpha(), 0);
	QCOMPARE(image.pixelColor(100, 120).alpha(), 0);
	QCOMPARE(image.pixelColor(100, 188).alpha(), 0);
	QCOMPARE(image.pixelColor(125, 90).alpha(), 0);
	QCOMPARE(image.pixelColor(100, 70).alpha(), 0);
}

QTEST_APPLESS_MAIN(SweepLayerTest)
#include "SweepLayerTest.moc"

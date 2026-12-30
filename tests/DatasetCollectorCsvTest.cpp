#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTextStream>
#include <QRegularExpression>
#include "core/marketdata/DatasetCollector.h"


namespace
{
	constexpr  qint64 kStartTimestampMs = 1'700'000'000'000LL;
	const QString exchange = QStringLiteral("Bybit");
	const QString symbol = QStringLiteral("TESTUDT");


	void sendBook(DatasetCollector& collector, qint64 elapsedMs, double bid)
	{
		OrderBookSnapshot book;
		book.exchange = exchange;
		book.symbol = symbol;
		book.timestamp = kStartTimestampMs + elapsedMs;
		book.bids.push_back({ bid, 1.0 });
		book.asks.push_back({ bid + 1.0, 1.0 });


		collector.onOrderBookReceived(exchange, symbol, book, false);
	}
	QString expectedRow(qint64 elapsedMs, const QString& bidAndTarget)
	{
		return QString::number(kStartTimestampMs + elapsedMs) + "," + bidAndTarget;
	}
	void checkCsv(const QString& path, const QStringList& expectedRows)
	{
		QFile file(path);
		QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(file.errorString()));

		QTextStream input(&file);
		const QStringList header = input.readLine().split(',');
		QCOMPARE(header.first(), QStringLiteral("timestamp"));
		const auto bidIndex = header.indexOf("best_bid");
		QVERIFY(bidIndex >= 0);
		QCOMPARE(header.last(), QStringLiteral("target"));

		QVERIFY(header.size() >= 5);
		const auto exchangeIndex = header.size() - 4;
		QCOMPARE(header.at(exchangeIndex), QStringLiteral("exchange"));
		QCOMPARE(header.at(exchangeIndex + 1), QStringLiteral("market_type"));
		QCOMPARE(header.at(exchangeIndex + 2), QStringLiteral("symbol"));;
		QStringList actualRows;
		while (!input.atEnd())
		{
			const QStringList fields = input.readLine().split(',');
			QCOMPARE(fields.size(), header.size());
			QCOMPARE(fields.at(exchangeIndex), exchange);
			QCOMPARE(fields.at(exchangeIndex + 1), QStringLiteral("PERP"));
			QCOMPARE(fields.at(exchangeIndex + 2), symbol);
			actualRows.append(fields.first() + "," + fields.at(bidIndex) + "," + fields.last());
		}

		QCOMPARE(actualRows, expectedRows);
	}
}

class DatasetCollectorCvTest : public QObject
{
	Q_OBJECT
private slots:
	void consecutiveFilesDoNotRepeatRows()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());

		const QString previousDir = QDir::currentPath();
		QVERIFY(QDir::setCurrent(dir.path()));

		const auto restoreDir = qScopeGuard([previousDir]()
		{
				QDir::setCurrent(previousDir);
		});

		DatasetCollector collector(nullptr, exchange, symbol);
		collector.onTickSizesLoaded(exchange, { { symbol, 0.1 } });

		sendBook(collector, 0, 100);
		sendBook(collector, 30000, 101);
		sendBook(collector, 60000, 102);
		sendBook(collector, 90000, 99);
		collector.onExportTimer();

		const QDir root(dir.filePath("dataset"));
		const auto runs = root.entryList({ "run-*" }, QDir::Dirs | QDir::NoDotAndDotDot);
		QCOMPARE(runs.size(), 1);

		const QDir run(root.filePath(runs.first()));
		const QString first = run.filePath("dataset_test_1.csv");
		const QString second = run.filePath("dataset_test_2.csv");

		checkCsv(first, {expectedRow(0, "100.0000,1"), expectedRow(30'000,"101.0000,0")  });

		collector.onExportTimer();
		QVERIFY(!QFileInfo::exists(second));

		sendBook(collector, 120'000, 103);
		sendBook(collector, 150'000, 104);
		collector.onExportTimer();


		checkCsv(first, {expectedRow(0, "100.0000,1"),expectedRow(30'000, "101.0000,0") });
		checkCsv(second, {expectedRow(60'000, "102.0000,1") , expectedRow(90'000,"99.0000,1") });

		collector.onExportTimer();
		QCOMPARE(run.entryList({ "*.csv" }, QDir::Files).size(), 2);

	}
	void failedWriteKeepsRowAndFileNumber()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString previouDir = QDir::currentPath();
		QVERIFY(QDir::setCurrent(dir.path()));
		const auto restoreDir = qScopeGuard([previouDir]()
			{
				QDir::setCurrent(previouDir);
			});

		DatasetCollector collector(nullptr, exchange, symbol);
		collector.onTickSizesLoaded(exchange, { { symbol, 0.1 } });

		sendBook(collector, 0, 100);
		sendBook(collector, 60'000, 101);
		collector.onExportTimer();

		const QDir root(dir.filePath("dataset"));
		const auto runs = root.entryList(
			{ "run-*" }, QDir::Dirs | QDir::NoDotAndDotDot);
		QCOMPARE(runs.size(), 1);

		const QDir run(root.filePath(runs.first()));
		const QString first = run.filePath("dataset_test_1.csv");
		checkCsv(first, {expectedRow(0,"100.0000,1" ) });

		// ДОБАВЛЕНО: занимаем путь второго CSV папкой с тем же именем.
		const QString second = run.filePath("dataset_test_2.csv");
		QVERIFY(QDir().mkdir(second));

		// ДОБАВЛЕНО: теперь для кадра B можно вычислить target.
		sendBook(collector, 120'000, 102);

		// ДОБАВЛЕНО: проверяем, что коллектор сообщил об ошибке записи.
		QTest::ignoreMessage(QtWarningMsg,
			QRegularExpression(R"(export failed:.*dataset_test_2\.csv)"));
		collector.onExportTimer();

		QVERIFY(QFileInfo(second).isDir());
		QVERIFY(!QFileInfo::exists(run.filePath("dataset_test_3.csv")));

		// ДОБАВЛЕНО: убираем папку, которая мешала записать второй CSV.
		QVERIFY(QDir().rmdir(second));

		// ДОБАВЛЕНО: повторяем выгрузку без новых кадров.
		collector.onExportTimer();

		// ДОБАВЛЕНО: проверяем сохранность первого файла и повтор записи под номером 2.
		checkCsv(first, {expectedRow(0, "100.0000,1") });
		checkCsv(second, {expectedRow(60'000, "101.0000,1" )});
		QVERIFY(!QFileInfo::exists(run.filePath("dataset_test_3.csv")));
	}

	void seprateRunsPreserveBothFiles()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());

		const QString previousDir = QDir::currentPath();
		QVERIFY(QDir::setCurrent(dir.path()));

		const auto restoreDir = qScopeGuard([previousDir]()
			{
				QDir::setCurrent(previousDir);
			});
		{
			DatasetCollector collector(nullptr, exchange, symbol);
			collector.onTickSizesLoaded(exchange, { { symbol, 0.1 } });

			sendBook(collector, 0, 100);
			sendBook(collector, 60'000, 101);
			collector.onExportTimer();
		}
		const QDir root(dir.filePath("dataset"));
		const auto firstRuns = root.entryList(
			{ "run-*" }, QDir::Dirs | QDir::NoDotAndDotDot);
		QCOMPARE(firstRuns.size(), 1);

		const QDir firstRun(root.filePath(firstRuns.first()));
		const QString firstCsv = firstRun.filePath("dataset_test_1.csv");
		checkCsv(firstCsv, {expectedRow(0, "100.0000,1" )});

		{
			DatasetCollector collector(nullptr, exchange, symbol);
			collector.onTickSizesLoaded(exchange, { { symbol, 0.1 } });

			sendBook(collector, 0, 200);
			sendBook(collector, 60'000, 199);
			collector.onExportTimer();
		}

		// ДОБАВЛЕНО: находим папку, которую создал второй коллектор.
		auto newRuns = root.entryList(
			{ "run-*" }, QDir::Dirs | QDir::NoDotAndDotDot);
		QCOMPARE(newRuns.size(), 2);
		QCOMPARE(newRuns.removeAll(firstRuns.first()), 1);

		const QDir secondRun(root.filePath(newRuns.first()));
		const QString secondCsv = secondRun.filePath("dataset_test_1.csv");

		// ДОБАВЛЕНО: после второго запуска проверяем содержимое обоих файлов.
		checkCsv(firstCsv, {expectedRow(0, "100.0000,1") });
		checkCsv(secondCsv, {expectedRow(0, "200.0000,0") });

	}

};

	QTEST_GUILESS_MAIN(DatasetCollectorCvTest);
	#include "DatasetCollectorCsvTest.moc"



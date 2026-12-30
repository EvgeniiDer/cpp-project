# QuantumTrader — структура, отложенные решения, дорожная карта

## 1. Структура проекта

```
cpp-project/
├── CMakeLists.txt
├── CMakePresets.json
├── reading_list.md
├── docs/
│   ├── ROADMAP.md           этот файл
│   └── diagrams/            Diagram.pdf, Diagrams.png, plantuml_export.puml
├── external/                ads, catboost, simdjson
├── ml/
│   ├── train_catboost.py
│   ├── train.sh
│   ├── models/              catboost_model.cbm
│   └── catboost_info/       логи обучения CatBoost
├── tests/                   Qt Test (add_qt_test в CMakeLists.txt)
│   ├── AggressiveIcebergDetectorTest.cpp
│   ├── DetectorMathTest.cpp
│   └── MarketEventLogTest.cpp
└── src/
    ├── main.cpp
    ├── README.md
    ├── core/
    │   ├── events/          EventBus
    │   ├── managers/        LinkManager, MarketDataManager
    │   ├── marketdata/
    │   │   ├── DatasetTestCollector
    │   │   ├── OrderBookCsvExporter
    │   │   ├── OrderBookHistoryManager
    │   │   ├── detectors/   IOrderBookFeatureDetector.h, DetectorMath.h,
    │   │   │                SpoofDetector, IcebergDetector,
    │   │   │                AggressiveIcebergDetector
    │   │   ├── log/         MarketEventLog
    │   │   └── types/       OrderBookDataTypes.h, OrderBookFeatureRow.h
    │   ├── ml/              MarketPredictor
    │   ├── models/          Candle.h, ChartDependencies.h
    │   ├── network/
    │   │   ├── common/      IExchangeConnector.h, NetworkTypes.h
    │   │   └── bybit/       BybitConnector, ByBitParser,
    │   │                    WebSocketPool, WebSocketWorker
    │   └── storage/         CandleHistoryManager
    ├── ui/
    │   ├── frame/           MainWindow, WindowManager, ActionManager
    │   ├── components/      SymbolLineEdit, TimeFrameWidget,
    │   │   └── theme_editor/  CssHighlighter, QssEditor, ThemeEditorWidget
    │   └── charts/
    │       ├── FastChart, ChartContainer, ChartTypes.h
    │       ├── layers/        Axis, Candle, Crosshair, Grid, IChartLayer.h
    │       ├── orderbook/     Base, Classic, Cluster (отключён),
    │       │                  Container, Model, RenderTypes.h
    │       └── timeandsales/  Container, Widget, DataTypes.h
    ├── resources/           resources.qrc, styles/dark_theme.qss
    └── utils/               AppInitializer, ThemeManager, MockDataGenerator.h
```

В планах по src/README.md, но в коде пока нет: core/indicators,
core/storage/BinaryStorage.h, core/network/finam, ui/watchlist, ui/portfolio.

## 2. Отложенные решения

### Журнал событий (MarketEventLog)
- [ ] Срок хранения (kEventLogRetentionMs) не выбран (MarketEventLog.h:38)
- [ ] Файл журнала только дописывается, не чистится (удаление идёт только из памяти).
      Решить: перезаписывать при загрузке или чистить периодически
- [x] Неизвестный тип события в файле раньше превращался в Sweep. Исправлено:
      typeFromString возвращает std::optional, loadFromDisk пропускает такую строку
      (тест load_unknownType_behavesAsDecided)
- [ ] Устаревание при загрузке: комментарий говорит "от текущего момента",
      код считает от timestamp последней записи (loadFromDisk)
- [x] Потеря точности цены в файле: QTextStream писал 6 значащих цифр,
      67123.45 -> 67123.5. Исправлено: QString::number(price, 'g', kPricePrecision),
      kPricePrecision = 17 (тест record_price_keepsPrecisionAfterReload)
- [ ] События, пришедшие не по порядку времени (меньший timestamp после большего),
      не вытесняются: evictStale смотрит только на начало деки. Сейчас такое событие
      остаётся и считается в countNear. Решить: игнорировать или вытеснять сразу.
      Зафиксировать тестом record_outOfOrderEvent_behavesAsDecided
- [ ] magnitude события: "насколько большое, пока в разработке" (MarketEventLog.h:17)
- [ ] Мелочи: <Qfile>/<QTextstream> с неверным регистром, нет <cstdint> для uint8_t

### Время (timestamp)
- [x] DatasetTestCollector: recordState получает snapshot.timestamp (время Bybit,
      поле ts), а не QDateTime::currentMSecsSinceEpoch()
- [x] OrderBookModel::applyDelta обновляет m_snapshot.timestamp = delta.timestamp
      (раньше после дельт в модели оставалось время последнего полного снимка)
- [ ] Правило: парсер каждой биржи обязан отдавать время в миллисекундах UTC
      (для MOEX проверить единицы и часовой пояс: время может приходить по Москве
      без указания пояса). Остальной код про биржи не знает
- [ ] Допущение: время идёт вперёд в одном потоке стакана, нарушение порядка не
      обрабатывается. Учесть при подключении через WebSocketPool (несколько
      соединений) и при смене источника времени
- [ ] DatasetTestCollector.cpp: убрать лишний #include<QDateTime>

### Детектор AggressiveIcebergDetector
- [ ] restedQty: остаток агрессора ложится на ПРОТИВОПОЛОЖНУЮ сторону
      (код закомментирован в processSide, поля restedQty пока всегда 0)
- [ ] ГИПОТЕЗА проверить на данных: restedQty может быть шумом. Айсберг показывает
      в стакане только видимую часть (объём 1 или 1 + случайная добавка), реальный
      размер скрыт, поэтому признак может не нести информации.
      Как проверить: включить блок (с исправлением стороны: смотреть противоположную
      сторону, новый лучший уровень лучше прежнего), выгрузить restedQty в CSV, обучить
      CatBoost с признаком и без него, сравнить важность признака и качество.
      Не помогает: удалить закомментированный блок и поля bid/askSweepRestedQty.
      Помогает: оставить, исправить сторону и написать тесты на restedQty
- [ ] Ограничение: sweep пропускается, если съеденный уровень повторно выставили в том
      же промежутке между двумя снимками стакана. В текущем снимке на этой цене есть
      объём, поэтому fullyDepleted ложно (currentQty > kPriceEpsilon) и цепочка уровней
      обрывается, даже если сделки объясняют 100% объёма уровня.
      Идея исправления (нужно менять логику processSide): считать уровень зачищенным,
      когда traded >= prevQty * kExplainedRatioThreshold, а не когда уровень исчез;
      частичное исполнение при этом остаётся не sweep (traded < prevQty).
      Риск: можно перепутать с дозаправкой айсберга (IcebergDetector), проверить на
      живых данных (шаг 6) до изменения логики.
      Порядок: сначала тесты на текущее поведение, потом правка отдельным коммитом.
      Зафиксировать тестом detect_levelRefilledInSameFrame_behavesAsDecided
- [ ] Константы детектора одинаковы для всех инструментов: kMinSweepLevels = 2,
      kSweepScanDepth = 10, kExplainedRatioThreshold = 0.9, kRepeatZoneTicks = 3.
      Два уровня у ликвидного и у неликвидного актива значат разное.
      Порог kMinSweepLevels влияет только на журнал событий и repeatCount;
      bidSweepLevels/askSweepLevels пишутся в outRow при любом значении.
      Идеи: вынести константы в структуру настроек детектора (значения по умолчанию
      как сейчас, можно задавать для каждого инструмента); мерить объёмом
      относительно глубины стакана или расстоянием в тиках; подбирать по данным.
      Если в один датасет смешать разные активы, CatBoost не отличит их смысл
      без колонки инструмента или нормализованных признаков
- [x] repeatCount: зона ±3.5 тика была слишком широкой. При тренде следующий sweep
      оказывался в 3 тиках от прошлого и считался повтором, хотя это продолжение
      движения, а не повторный удар по тому же месту. Определять тренд автоматически
      не стали: на таком масштабе рынок ходит пилой, правило будет ошибаться.
      Сделано: два счётчика на каждую сторону. bidSweepRepeatCount/askSweepRepeatCount
      это широкая зона (kRepeatZoneTicks = 3, как раньше), а
      bidSweepRepeatCountNarrow/askSweepRepeatCountNarrow это узкая зона
      (kNarrowRepeatZoneTicks = 0, почти та же цена, "интересные зоны").
      Подсчёт и запись вынесены в countRepeatsAndRecord (сначала countNear, потом
      record), общий для bid и ask. Тест: detect_repeatSweep_narrowAndWideZones
      (якоря 100.0, 99.7, 100.0 дают wide 0/1/2 и narrow 0/0/1).
      Осталось: колонки Narrow в OrderBookCsvExporter, оценка на живых данных
      (распределение значений в CSV, важность признаков в CatBoost, лишний признак
      убрать); возможный третий признак "широкий минус узкий"; третью ширину зоны
      добавлять одним полем в RepeatCounts и одной строкой в countRepeatsAndRecord
- [ ] ИДЕЯ (подумать): хранить в MarketEvent не одну цену, а диапазон снятых уровней
      (от верхнего до нижнего зачищенного). Новый sweep, который пересекается с
      диапазоном прошлого, это повторный удар по тому же месту; sweep за пределами
      диапазона это продолжение движения. Допуск по цене тогда почти не нужен
      (0-1 тик на дрожание). Цена: меняются MarketEvent, формат файла журнала,
      countNear и их тесты, поэтому решать до шага 5. Альтернатива двум счётчикам
      или дополнение к ним. Решение пока не принято
- [x] ОШИБКА ПОРЯДКА (исправлено): detect вызывал countNear ДО record, а старые
      события вытесняет только record (evictStale внутри него); countNear время не
      смотрит. Из-за этого sweep видел устаревшие события, и repeatCount никогда не
      возвращался к 0 после первого sweep в зоне.
      Исправление (вариант 2): evictStale стал публичным методом MarketEventLog,
      детектор вызывает ctx.eventLog->evictStale(ctx.currentTimestamp) перед
      countNear. Вариант 1 (время в countNear) отвергнут: пришлось бы менять 28
      вызовов countNear в тестах.
      Тест: detect_repeatSweep_oldEventsAreForgotten (срок 1000: sweep в 1400 даёт 0,
      в 1500 даёт 1, в 5000 после паузы снова 0)
- [ ] Переименовать tickTolerance в tickSize
- [ ] Имя параметра в .h (tolerance) и в .cpp (priceEpsilon) не совпадает

### Прочие пометки из кода
- [ ] SymbolLineEdit.cpp:54: setMaxVisibleItems(13) вывести в настройки
- [ ] TimeFrameWidget.cpp:8: убрать магические цифры
- [ ] ChartTypes.h:33: initialCandleCount = 500 сделать настройкой пользователя
- [ ] FastChart.cpp:24: использовать указатель m_gridLayer вместо m_layers[0]
- [ ] OrderBookCluster.h/.cpp: временно отключён, будет переделан
- [ ] train_catboost.py:46: заполнить реальными часами сессий MOEX

## 3. Дорожная карта

### Тесты (Qt Test), снизу вверх
- [x] 1. Каркас: tests/, add_qt_test, пустой тест
- [x] 2. DetectorMath: sumTradedQtyAtPriceByAggressor
- [x] 3. MarketEventLog: countNear, запись/чтение файла, evictStale, грязный файл
- [x] 4. AggressiveIcebergDetector: 11 тестов (14 прогонов, порог 90% таблицей),
      включая ask repeatCount и забывание старых событий
- [x] 5. Подключить детектор в OrderBookHistoryManager (#include, push_back
      в конструкторе, MarketEventLog в watch(), m_eventLog.get() 8-м элементом
      в DetectionContext). Путь журнала: PROJECT_LOG_DIR из CMake (logs/ в проекте)
- [~] 6. Проверить в живом приложении через DatasetTestCollector
      Сделано 11.11: tickSize теперь грузится, dataset_test_N.csv пишется,
      23 колонки, sweep-колонки заполняются (см. раздел 4).
      Осталось: дождаться событий в logs/*_events.csv, прогнать 2-3 монеты,
      оценить repeat-счётчики (в первом файле все нули)

### Этап 4: Order Flow / ML (по src/README.md)
- [x] Интерфейс IOrderBookFeatureDetector
- [x] SpoofDetector, IcebergDetector
- [x] OrderBookHistoryManager работает через вектор детекторов
- [x] AggressiveIcebergDetector (в src/README.md ещё помечен как "в планах")
- [x] OrderBookCsvExporter: sweep-поля (8 колонок, таблица CsvColumns)
- [ ] OrderBookCsvExporter: поля Iceberg (в таблице featureColumns() это 1 строка на поле)
- [ ] `ml/train_catboost.py`: перейти от меток спуфинга (`SPOOF_SIDES`) к прогнозу
      движения цены. Использовать сигналы детекторов как признаки. Исключить
      `target_timestamp`, `price_change_pct` и `target` из входных признаков.
- [ ] ALOR/MOEX-коннектор (JWT, часы сессий)

### Этапы 1-3 (по src/README.md)
- Этап 1: умная сетка окон (слева направо, перенос строкой, потом вкладки),
  контекстное меню графика
- Этап 2: движок таймфреймов (агрегация свечей), индикаторы через TA-Lib,
  скрипты Lua (sol2)
- Этап 3: QSS-редактор в ADS, локальные стили по ID окна, цветовые группы
  связи (Red/Blue/Green), привязка к DockArea

### Идеи
- LOD при отзуме: на один пиксель одна линия High-Low (таймфрейм не меняется)
- Свечи как компактные POD-структуры в бинарных буферах (std::byte),
  агрегация 5 минуток из минуток прямо в памяти
- Масштабирование: правый край остаётся у границы графика, левый смещается
- Пользовательские индикаторы: Lua, Compute Shaders или визуальные ноды

## 4. Как это работает (шаги 5-6): карта для себя

### Путь данных от биржи до файлов
Bybit WebSocket -> EventBus (orderBookReceived, tradeReceived)
 -> DatasetCollector (Bybit BTCUSDT PERP, создаётся в MainWindow)
 -> OrderBookHistoryFeatureManager::recordState (на каждый кадр стакана)
 -> детекторы (SpoofDetector, IcebergDetector, AggressiveIcebergDetector)
 -> заполняют OrderBookFeatureRow (одна строка признаков на кадр)
 -> раз в минуту DatasetCollector::onExportTimer -> OrderBookCsvExporter
 -> dataset/run-XXXXXX/dataset_test_N.csv (относительно рабочей папки процесса)
Отдельная ветка: AggressiveIcebergDetector -> MarketEventLog -> logs/<биржа>_<символ>_events.csv

### За что отвечает каждый класс
- DatasetCollector: подписки на потоки, таймер экспорта и нумерация файлов.
- OrderBookHistoryFeatureManager: передаёт кадры и сделки детекторам, хранит очередь строк до подтверждения записи.
- Детекторы: каждый считает свои поля строки признаков (IOrderBookFeatureDetector).
- MarketEventLog: журнал событий для счётчиков повторов (память + файл). Не знает про CSV.
- OrderBookFeatureRow: одна строка признаков. Это НЕ события и НЕ файл, а данные.
- CsvColumns.h: фабрика колонок: make (поле структуры), timeColumn (из timestamp).
- OrderBookCsvExporter: `featureColumns()` задаёт колонки исходного кадра.
  `exportToCsv()` формирует заголовок, `rowToCsvLine()` добавляет к признакам
  инструмент и метку. `computeTarget()` находит первый кадр с временем
  `timestamp >= время исходного кадра + 60 000 мс` и сравнивает середины стакана.

### Три разных файла, не путать
1. dataset_test_N.csv - признаки на каждый кадр, для обучения CatBoost
2. logs/..._events.csv - только события sweep (для счётчиков повторов)
3. ROADMAP/логи консоли - для людей

### Что было сломано и починено 11.11
Симптом: rows in window: 0, файлов нет. Причина: tickSize = 0, recordState выбрасывал
каждый кадр. В BybitConnector::fetchAvailableSymbols хэш accumulateTickSizes никто не
наполнял (парсер parseInstrumentTickSizes был, но не вызывался). Теперь наполняется,
в консоли: Cched tick size..., tickSize updated: 0.1.

### Первый живой результат (dataset_test_2.csv, ~2560 строк, 5 минут BTCUSDT)
- Колонок 23. Sweep: bid 7 строк, ask 2 строки. Все repeat-счётчики = 0.
- target=1 всего около 5%. Стоит проверить: сравнение строгое (>), цена без
  изменения даёт 0; плюс одно 5-минутное окно может быть в нисходящем движении.

### Новые отложенные решения
- [ ] ВАЖНО: tickSize хранится хэшем symbol -> шаг, и одинаковые тикеры из разных
      категорий (spot/linear) перезаписывают друг друга. 4 запроса идут параллельно,
      побеждает тот, кто ответил последним: для BTCUSDT может выйти 0.01 (spot) вместо
      0.1 (linear), и пороги детектора станут в 10 раз уже без единой ошибки.
      Признак: Cched tick size 1389 при 1547 символах. Быстрое решение: писать шаги
      только из категории linear (if category == "linear" перед insert в
      BybitConnector::fetchAvailableSymbols). Правильное: ключ "рынок|символ"
      (меняет сигнал, кэш MarketDataManager и getTickSize).
- [ ] fetchAvailableSymbols: instruments-info для linear/inverse отдаёт по умолчанию
      500 записей (макс. 1000, дальше cursor); пагинации нет. Добавить limit=1000 в запрос
      и проверить, сколько символов пришло из linear.
- [ ] fetchAvailableSymbols: pendingRequests = 4 зашит числом, взять
      SYMBOL_CATEGORIES.size().
- [ ] fetchAvailableSymbols: при ошибке сети категория пропадает молча (будет снова
      tickSize = 0 и rows in window: 0). Добавить qWarning с категорией и errorString.
- [ ] ByBitParser: один и тот же JSON парсится дважды (символы и шаги цены); можно
      объединить в один проход.
- [ ] ИДЕЯ (11.11): детектор "степпера": повторяющаяся серия сметаний у одной цены
      или ступенчатое движение заявки вслед за ценой. Сейчас этого нет: AggressiveIceberg
      ловит только факт "съедено 2+ уровня подряд" и считает повторы рядом по цене
      (repeat_wide/narrow), но не определяет, один ли это участник.
- [ ] Первые результаты 2-часового прогона BTCUSDT (11.11): 905 sweep-событий (464 bid,
      441 ask), 1.15 млн строк в 114 файлах; sweep-строк около 0.36%; repeat-счётчики
      ненулевые (wide ~730, narrow 150-210). target=1 в 45.9% строк. После sweep по аскам
      цена через 60 с выше в 53.9%, после sweep по бидам в 43.9% (сдвиг небольшой, строки
      внутри одного события коррелируют, нужна оценка на уровне событий).
- [ ] Событие в logs/*_events.csv: цена пишется как 74092.100000000006; вывести через
      QString::number(price, 'f', N).
- [ ] Коллектор создан только на BTCUSDT; для 2-3 монет нужен список символов в MainWindow.
- [ ] Путь logs/ через PROJECT_LOG_DIR годится для разработки; перед релизом перенести в AppData.
- [ ] DatasetTestCollector.cpp: убрать лишний #include<QDateTime>

## 5. Следующий этап: слой sweep на графике (план на 12.11)

Цель: видеть события sweep прямо на свечном графике (сначала история, потом онлайн),
чтобы глазами оценить шум, дробление объёма и повторы.

### Схема
AggressiveIcebergDetector -> MarketEventLog::record(event)
 -> обработчик (std::function) в журнале -> OrderBookHistoryFeatureManager
 -> EventBus::marketEventDetected(MarketInstrument, MarketEvent)
 -> FastChart (фильтр по бирже, символу и рынку) -> SweepLayer::addEvent -> update()
В шину идут только события (около 8 в минуту), а не строки датасета.

### Шаги (код пишу сам, помощник предлагает фрагменты в чате и проверяет)
- [x] Сверить координаты со свечами. `Projection` использует общую MVP-матрицу,
      `CandleTimeAxis::indexAt()` учитывает пропуски и длину календарного месяца.
- [x] 1. Использовать для метки существующий `MarketEvent` с типом `Sweep`.
- [x] 2. `SweepLayer` рисует метку через `QPainter` в `paintUI`. По умолчанию
      точка, в `MarkerStyle` также есть линия шириной в одну свечу. События
      выбираются бинарным поиском, метки обрезаются по области графика.
- [x] 3. `FastChart` создаёт слой между свечами и осями и заменяет набор меток
      при смене биржи, символа или рынка.
- [x] 4. История читается статическим методом `MarketEventLog::readEvents()`
      без создания журнала. Формат `logs/<биржа>_<символ>_events.csv` относится к PERP.
- [x] 5. `MarketEventLog::record()` вызывает необязательный обработчик после
      попытки записи. Вызов проверен в `MarketEventLogTest`.
- [x] 6. `OrderBookHistoryFeatureManager::watch()` передаёт событие через
      `EventBus::marketEventDetected` вместе с инструментом.
- [x] 7. `FastChart` фильтрует события по бирже, символу и рынку. История и
      новые события проверены на графике с тестовым коннектором.
- [ ] Проверить отображение на живом потоке Bybit и определить меру яркости метки.

### Порядок открытия графика (история + онлайн)
График подписывается на шину перед чтением файла. Чтение истории выполняется
синхронно в потоке графика, затем тот же слой принимает новые события.
`MarketEventSeries` упорядочивает историю и отбрасывает дубли по времени, типу,
стороне и цене. Один и тот же ключ применяется к файлу и сигналу.

### Заметки
- Маркеры появляются на свечах, для которых в журнале есть события.
- Символ графика должен совпадать с символом лога (сейчас только BTCUSDT PERP).
- Агрегация маркеров по свече при сильном отдалении понадобится, когда событий станет
  много (недели данных).
- Параметр "минимальный объём" в слое: убираем мелочь и сразу видим, что остаётся.
  Связано с темой шума и дробления (см. ниже).

### Принцип: шаблоны и концепты (решено 14.11)
Шаблон и концепт (concept/requires) вводим только там, где код реально работает с
несколькими типами. Если тип один, пишем обычный класс: CandleTimeAxis и Projection
остаются простыми классами в .h без шаблона. Оправданное место: TimeSortedSeries<T> с
концептом Timestamped (сегодня события, потом сделки и другое). Концепты учим по мере
появления таких мест, наперёд не обобщаем.

### Шум и дробление объёма (обсуждали 11.11)
На 905 событиях BTCUSDT: 54% событий меньше 0.05 BTC, но это всего 7.8 из 470.7 BTC
(около 1.7% объёма). Серии одной стороны с паузой до 3 с: 204 события, 62 серии в сумме
дают 0.5 BTC и больше; серий, где ВСЕ части меньше 0.05, нет. Идеи, не удалять, а
добавлять признаки для CatBoost: сумма объёма sweep по стороне за последние N секунд,
число sweep за окно, объём относительно обычного на этой цене. Порог должен быть
относительным (связан с масштабированием констант под инструмент).
- [ ] Оценка на уровне событий (изменение цены через 60 с после каждого sweep), а не по
      строкам датасета (строки внутри события сильно коррелируют)

### DatasetCollector — выгрузка CSV и разделение выборок
- [x] Сохранять CSV каждого прогона в отдельной папке `dataset/run-XXXXXX/`.
      Правило `dataset_test_*.csv` в .gitignore охватывает и эти файлы.
- [x] Устранить повторную выгрузку строк из пятиминутного окна (P1 №3,
      [ревью DatasetCollector](DatasetCollectorReview.md), коммит `309f767`).
      Экспортёр возвращает число строк после успешного `QSaveFile::commit()`.
      Коллектор удаляет столько строк с начала очереди и увеличивает номер файла.
      Кадры, ожидающие target, остаются в очереди.
- [x] Выделить `MarketDataCore` для приложения и `DatasetCollectorCsvTest`,
      зарегистрировать тест в CMake и настроить поиск DLL Qt для CTest в Windows.
- [x] Проверить в [DatasetCollectorCsvTest](../tests/DatasetCollectorCsvTest.cpp)
      соседние CSV без повторов, таймер без новых кадров, повтор после ошибки
      записи с тем же номером и сохранность файлов двух запусков.
- [x] Выгружать `timestamp`, `exchange`, `market_type` и `symbol`. Убрать пробел
      перед `target`. Проверять заголовок и значения в каждой строке CSV.
- [x] Проверять обе лучшие цены перед расчётом середины стакана. Пропускать
      кадры с неположительными и неконечными ценами.
- [x] Перенести создание каталога журнала в `MarketEventLog` и предупреждать
      при ошибке создания каталога.
- [x] Вернуть из `computeTarget()` фактическое время будущего кадра и процент
      изменения `midPrice` в `std::optional<PriceTarget>` (коммит `153e060`).
      Бинарный `target` равен 1 при росте и 0 при снижении или без движения.

**На чём остановились — [ревью DatasetCollector, P1 №3](DatasetCollectorReview.md#3-csv-перезаписываются-а-train-и-test-получают-общие-строки).**
На коммите `153e060` прошли 5 из 5 тестов CTest. В CSV пока записывается только
бинарная метка. Время и процент уже есть в `PriceTarget`.

- [ ] **Следующий шаг.** В [OrderBookCsvExporter.cpp](../src/core/marketdata/OrderBookCsvExporter.cpp)
      передать в `rowToCsvLine()` весь `PriceTarget` через `*result`. Обновить
      заголовок и порядок значений в конце строки CSV:
      `exchange,market_type,symbol,target_timestamp,price_change_pct,target`.
      Записать `result.timestamp` в миллисекундах и `result.priceChangedPct` со знаком.
- [ ] В `checkCsv()` находить `exchange` по имени вместо `header.size() - 4`.
      Проверить новые колонки и добавить сценарий с кадрами на 0-й, 59-й и 70-й
      секундах. При `midPrice` 100 → 110 → 98 для первой строки ожидаем
      `target_timestamp = kStartTimestampMs + 70'000`, `price_change_pct = -2`,
      `target = 0`. Запустить `DatasetCollectorCsvTest`, затем весь CTest.
- [ ] В [train_catboost.py](../ml/train_catboost.py) читать файлы из
      `dataset/run-*/`, различать одноимённые CSV разных прогонов и делить
      выборки по биржевому времени. Для обучения на движении цены оставлять
      только строки с `target_timestamp < начало проверочного периода`.
      Проверить, что обучающая и проверочная выборки не пересекаются по
      идентификаторам строк и времени.

---
Статусы взяты из src/README.md и из работы над тестами; README мог устареть,
сверяйте с кодом.

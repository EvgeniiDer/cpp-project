cmake_minimum_required(VERSION 3.16)

# Имя проекта и версия
project(QuantumTrader VERSION 1.0 LANGUAGES CXX)

# Стандарт C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- ЖЕСТКИЙ ФИКС ДЛЯ ОШИБОК АНАЛИЗАТОРА MSVC ---
# Говорим компилятору MSVC полностью игнорировать любые предупреждения/ошибки анализа кода 
# во внешних библиотеках (включая Qt и сторонние папки)
if(MSVC)
    add_compile_options("/external:W0" "/external:I" "${CMAKE_CURRENT_SOURCE_DIR}/external")
    set(CMAKE_INCLUDE_SYSTEM_FLAG_CXX "/external:I ")
endif()

# Включаем автоматическую генерацию MOC, UIC, RCC для Qt
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
# set(CMAKE_PREFIX_PATH "E:/Qt/6.12.0/msvc2022_64") 
if(DEFINED ENV{QT_ROOT})
    list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_ROOT}")
endif()
# Находим пакеты Qt6
find_package(Qt6 REQUIRED COMPONENTS 
    Core 
    Gui 
    Widgets 
    OpenGLWidgets
    Network
    WebSockets
    Test
)

set(BUILD_QA_WITH_QT6 ON CACHE BOOL "Build ADS with Qt6" FORCE)
set(ADS_VERSION "4.4.1" CACHE STRING "Qt-ADS version" FORCE)
# 2. Отключаем примеры, чтобы не тратить время на их компиляцию
set(BUILD_EXAMPLES OFF CACHE BOOL "Disable ADS examples" FORCE)
add_subdirectory("external/ads")

# --- НАСТРОЙКА ИМПОРТИРУЕМОЙ БИБЛИОТЕКИ CATBOOST ---
add_library(catboost_lib SHARED IMPORTED)
if(WIN32)
    set_target_properties(catboost_lib PROPERTIES
        IMPORTED_IMPLIB "${CMAKE_CURRENT_SOURCE_DIR}/external/catboost/lib/catboostmodel.lib"
        IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/external/catboost/lib/catboostmodel.dll"
    )
else()
    set_target_properties(catboost_lib PROPERTIES
        IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/external/catboost/lib/libcatboostmodel.so"
    )
endif()

# --- ПОИСК ФАЙЛОВ ---
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/*.h"
    "src/*.ui"
    "src/*.qrc"
)

# --- Путь к SIMDJSON ---
set(SIMDJSON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/external/simdjson/simdjson.cpp")
# ДОБАВЛЕНО: список исходников для общей библиотеки приложения и тестов.
set(MARKET_DATA_SOURCES
    src/core/marketdata/DatasetCollector.cpp
    src/core/marketdata/DatasetCollector.h
    src/core/marketdata/OrderBookCsvExporter.cpp
    src/core/marketdata/OrderBookFeatureHistoryManager.cpp
    src/core/marketdata/OrderBookFeatureHistoryManager.h

    src/core/marketdata/detectors/AggressiveIcebergDetector.cpp
    src/core/marketdata/detectors/IcebergDetector.cpp
    src/core/marketdata/detectors/SpoofDetector.cpp

    src/core/events/EventBus.cpp
    src/core/events/EventBus.h
    src/core/managers/MarketDataManager.cpp
    src/core/managers/MarketDataManager.h
    src/core/storage/CandleHistoryManager.cpp
    src/core/storage/CandleHistoryManager.h
    src/core/network/common/IExchangeConnector.h
    src/ui/charts/orderbook/OrderBookModel.cpp
)
# ДОБАВЛЕНО: собираем общий код в статическую библиотеку.
add_library(MarketDataCore STATIC ${MARKET_DATA_SOURCES})

# ДОБАВЛЕНО: подключаем Qt Core к библиотеке и её потребителям.
target_link_libraries(MarketDataCore PUBLIC Qt6::Core)

# ДОБАВЛЕНО: пути для поиска заголовков проекта.
target_include_directories(MarketDataCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
)

# ДОБАВЛЕНО: IcebergDetector.cpp подключает simdjson.h.
target_include_directories(MarketDataCore SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/external/simdjson"
)
# ДОБАВЛЕНО: делаем пути в MARKET_DATA_SOURCES абсолютными для сравнения.
list(TRANSFORM MARKET_DATA_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

# ДОБАВЛЕНО: исключаем файлы библиотеки из списка исходников приложения.
list(REMOVE_ITEM PROJECT_SOURCES ${MARKET_DATA_SOURCES})

# --- СОЗДАНИЕ ПРИЛОЖЕНИЯ ---
add_executable(QuantumTrader 
    ${PROJECT_SOURCES}
    ${SIMDJSON_SOURCES}
)

# --- НАСТРОЙКА INCLUDE ПУТЕЙ ---
# Изменено на SYSTEM для внешних библиотек (ads и simdjson), 
# чтобы компилятор не проверял их на варнинги своими внутренними линтерами.
target_include_directories(QuantumTrader PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(QuantumTrader SYSTEM PRIVATE 
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ads/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/simdjson"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/catboost/include"
)
target_compile_definitions(QuantumTrader PRIVATE
    PROJECT_LOG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/logs"
)
if(WIN32)
    add_custom_command(TARGET QuantumTrader POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/external/catboost/lib/catboostmodel.dll"
            $<TARGET_FILE_DIR:QuantumTrader>
    )
endif()
# --- ЛИНКОВКА БИБЛИОТЕК ---
target_link_libraries(QuantumTrader PRIVATE
    MarketDataCore
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Network
    Qt6::WebSockets
    qtadvanceddocking-qt6
    catboost_lib
)

enable_testing()

function(add_qt_test name)
    add_executable(${name} tests/${name}.cpp ${ARGN})
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${name} PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # ДОБАВЛЕНО: при запуске каждого теста CTest ищет DLL в папке Qt.
if(WIN32)
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
endif()
endfunction()

add_qt_test(AggressiveIcebergDetectorTest
            src/core/marketdata/detectors/AggressiveIcebergDetector.cpp
            src/core/marketdata/log/MarketEventLog.cpp)
add_qt_test(DetectorMathTest)
add_qt_test(MarketEventLogTest
            src/core/marketdata/log/MarketEventLog.cpp)
add_qt_test(SweepLayerTest
            src/ui/charts/CandleTimeAxis.cpp
            src/ui/charts/Projection.cpp
            src/ui/charts/layers/SweepLayer.cpp)
# ДОБАВЛЕНО: регистрируем тест и собираем журнал с тестовым путём.
add_qt_test(DatasetCollectorCsvTest
    src/core/marketdata/log/MarketEventLog.cpp
)
target_link_libraries(DatasetCollectorCsvTest PRIVATE MarketDataCore)
target_compile_definitions(DatasetCollectorCsvTest PRIVATE PROJECT_LOG_DIR=".")
target_link_libraries(SweepLayerTest PRIVATE Qt6::Gui)

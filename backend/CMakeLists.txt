cmake_minimum_required(VERSION 3.20)

project(StockMarketSimulator
    VERSION 0.1.0
    DESCRIPTION "Real-Time Stock Market Order Book Simulator backend"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

find_path(MYSQL_INCLUDE_DIR mysql/mysql.h)
find_library(MYSQLCLIENT_LIBRARY mysqlclient)
if(NOT MYSQL_INCLUDE_DIR OR NOT MYSQLCLIENT_LIBRARY)
    message(FATAL_ERROR "MySQL client library not found")
endif()

include(FetchContent)

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------
#
# Both libraries are header-only and are fetched at configure time, so no
# system-wide package installation is required.

# Standalone ASIO — the asynchronous I/O library Crow is built on.
FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG asio-1-28-0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(asio)

# Crow locates ASIO through its Findasio module, which reads ASIO_INCLUDE_DIR.
# Point it at the fetched standalone ASIO headers.
set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include"
    CACHE PATH "ASIO include directory"
    FORCE
)

# Crow — header-only C++ web framework.
FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG v1.2.0
    GIT_SHALLOW TRUE
)
set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "Build Crow examples" FORCE)
set(CROW_BUILD_TESTS OFF CACHE BOOL "Build Crow tests" FORCE)
set(CROW_INSTALL OFF CACHE BOOL "Add install step for Crow" FORCE)
FetchContent_MakeAvailable(crow)

# ---------------------------------------------------------------------------
# Application source files
# ---------------------------------------------------------------------------

add_executable(stock_simulator
    src/main.cpp
    src/app/Application.cpp
    src/config/Config.cpp
    src/routes/health/HealthRoutes.cpp
    src/routes/orders/OrderRoutes.cpp
    src/routes/market/MarketRoutes.cpp
    src/routes/replay/ReplayRoutes.cpp
    src/serialization/Json.cpp
    src/util/TimeUtil.cpp
    src/util/Sha256.cpp
    src/websocket/WebSocketManager.cpp
    src/websocket/WebSocketRoutes.cpp
    src/database/connection/Database.cpp
    src/database/config/DatabaseConfig.cpp
    src/database/schema/Schema.cpp
    src/database/repositories/order/OrderRepository.cpp
    src/database/repositories/trade/TradeRepository.cpp
    src/database/repositories/notification/NotificationRepository.cpp
    src/database/repositories/price_alert/PriceAlertRepository.cpp
    src/orderbook/OrderBook.cpp
    src/matching/MatchingEngine.cpp
    src/market/HistoricalDataStore.cpp
    src/market/ReplayEngine.cpp
    src/market/MarketData.cpp
    src/trading/TradingService.cpp
    src/trading/PortfolioService.cpp
    src/trading/FxRateService.cpp
    src/routes/portfolio/PortfolioRoutes.cpp
    src/routes/notification/NotificationRoutes.cpp
    src/simulation/LiquidityBots.cpp
)

# Default instrument list; INSTRUMENTS_FILE in the environment overrides it.
target_compile_definitions(stock_simulator
    PRIVATE
        STOCKSIM_INSTRUMENTS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/config/instruments.json"
        STOCKSIM_HISTORICAL_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/historical"
)

target_include_directories(stock_simulator
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${MYSQL_INCLUDE_DIR}
)

target_link_libraries(stock_simulator
    PRIVATE
        Crow::Crow
        Threads::Threads
        ${MYSQLCLIENT_LIBRARY}
)

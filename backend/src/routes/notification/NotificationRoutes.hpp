#pragma once

#include "crow.h"
#include "database/connection/Database.hpp"
#include "database/repositories/notification/NotificationRepository.hpp"
#include "database/repositories/price_alert/PriceAlertRepository.hpp"
#include "websocket/WebSocketManager.hpp"

namespace routes {

class NotificationRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app,
                               database::Database& db,
                               database::NotificationRepository& notifications,
                               database::PriceAlertRepository& priceAlerts,
                               websocket::WebSocketManager& ws);
};

}  // namespace routes
#pragma once

#include "lab7/models.h"
#include "lab7/stations_catalog.h"
#include "lab7/yandex_rasp_client.h"

#include <memory>
#include <string>
#include <vector>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// интерфейс IRouteService — граница между CLI и прикладной логикой поиска:
// приложению не важно, как именно получаются маршруты, ему важен только результат.
class IRouteService {
public:
    virtual ~IRouteService() = default;

    [[nodiscard]] virtual std::vector<Route> find_routes_between_cities(
        const std::string& from_city,
        const std::string& to_city,
        const std::string& date,
        std::size_t max_routes = 20
    ) const = 0;
};

// сервис RouteService склеивает каталог станций и клиент поиска:
// сначала разрешает города в коды, потом запрашивает маршруты и применяет правила отбора.
class RouteService : public IRouteService {
public:
    RouteService(
        std::shared_ptr<StationsCatalog> stations_catalog,
        std::shared_ptr<YandexRaspClient> yandex_client
    );

    [[nodiscard]] std::vector<Route> find_routes_between_cities(
        const std::string& from_city,
        const std::string& to_city,
        const std::string& date,
        std::size_t max_routes = 20
    ) const override;

private:
    std::shared_ptr<StationsCatalog> stations_catalog_;
    std::shared_ptr<YandexRaspClient> yandex_client_;
};

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

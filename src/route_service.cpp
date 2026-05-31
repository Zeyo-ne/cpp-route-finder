// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/route_service.h"
#include "lab7/errors.h"
#include "lab7/time_utils.h"

#include <algorithm>

namespace lab7 {

RouteService::RouteService(
    std::shared_ptr<StationsCatalog> stations_catalog,
    std::shared_ptr<YandexRaspClient> yandex_client
) : stations_catalog_(stations_catalog),
    yandex_client_(yandex_client) {}

std::vector<Route> RouteService::find_routes_between_cities(
    const std::string& from_city,
    const std::string& to_city,
    const std::string& date,
    std::size_t max_routes
) const {
    // здесь стоит бизнес-правило уровня сервиса:
    // пользователь вводит только календарную дату, поэтому ее валидируем до запроса в API.
    if (!is_valid_iso_date(date)) {
        throw ValidationError("Дата должна быть в формате YYYY-MM-DD");
    }

    const auto from = stations_catalog_->resolve_city(from_city);
    const auto to = stations_catalog_->resolve_city(to_city);

    auto result =
        yandex_client_->search_routes(from.code, to.code, date, true).routes;
    // в выдаче могут попадаться техзаписи без сегментов (например, после неполного ответа API),
    // поэтому их отбрасываем. Маршруты с любым числом пересадок оставляем.
    result.erase(
        std::remove_if(
            result.begin(),
            result.end(),
            [](const Route& route) {
                return route.segments.empty();
            }
        ),
        result.end()
    );

    // сортировка тоже прикладная: сначала меньше пересадок, потом меньшее время в пути.
    std::sort(
        result.begin(),
        result.end(),
        [](const Route& lhs, const Route& rhs) {
            if (lhs.transfers_count() != rhs.transfers_count()) {
                return lhs.transfers_count() < rhs.transfers_count();
            }

            return lhs.total_duration() < rhs.total_duration();
        }
    );

    if (result.size() > max_routes) {
        result.resize(max_routes);
    }

    return result;
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

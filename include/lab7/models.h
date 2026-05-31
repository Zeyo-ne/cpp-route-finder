#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// структура StationRef и связанные типы описывают "сырой" объект маршрута:
// откуда едем, куда едем, кем едем и сколько это стоит.
struct StationRef {
    std::string code;
    std::string title;
    std::string type;
    std::string station_type;
    std::string transport_type;
};

struct CarrierInfo {
    std::string title;
    std::string url;
    std::string phone;
};

struct TicketInfo {
    std::optional<double> price;
    std::string currency;
};

struct RouteSegment {
    StationRef from;
    StationRef to;
    std::string transport_type;
    std::string thread_uid;
    std::string thread_title;
    std::string number;
    std::string vehicle;
    std::chrono::system_clock::time_point departure;
    std::chrono::system_clock::time_point arrival;
    std::chrono::seconds duration{0};
    bool has_transfers{false};
    CarrierInfo carrier;
    TicketInfo tickets;
};

struct Route {
    std::string from_code;
    std::string to_code;
    std::string date;
    std::vector<RouteSegment> segments;

    // общая длительность вычисляется по первой и последней точке маршрута:
    // так учитываются и сами сегменты, и ожидание на пересадках.
    [[nodiscard]] std::chrono::seconds total_duration() const {
        if (segments.empty()) {
            return std::chrono::seconds{0};
        }
        return std::chrono::duration_cast<std::chrono::seconds>(
            segments.back().arrival - segments.front().departure
        );
    }

    // количество пересадок выводится из числа сегментов:
    // один сегмент == без пересадки, два сегмента == одна пересадка и так далее.
    [[nodiscard]] std::size_t transfers_count() const {
        return segments.empty() ? 0U : segments.size() - 1U;
    }
};

// агрегаты SearchResult и CityInfo нужны для API:
// один описывает выдачу поиска, другой — найденный город со станциями.
struct SearchResult {
    std::vector<Route> routes;
    int total{0};
};

struct CityInfo {
    std::string code;
    std::string title;
    std::vector<StationRef> stations;
};

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

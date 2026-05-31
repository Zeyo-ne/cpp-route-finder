// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/yandex_rasp_client.h"
#include "lab7/errors.h"
#include "lab7/json_utils.h"
#include "lab7/time_utils.h"

#include <algorithm>

namespace lab7 {
namespace {

// эти функции помощники нужны, потому что ответы апи местами неполные:
// вместо того чтобы везде писать длинные проверки, здесь даем безопасные значения по умолчанию.
std::string string_field_or_default(
    const nlohmann::json& node,
    const char* key,
    std::string default_value = {}
) {
    if (const auto value = json_string(node, key); value.has_value()) {
        return *value;
    }
    return default_value;
}

int int_field_or_default(
    const nlohmann::json& node,
    const char* key,
    int default_value = 0
) {
    const auto it = node.find(key);
    if (it == node.end() || it->is_null()) {
        return default_value;
    }
    return it->get<int>();
}

bool bool_field_or_default(
    const nlohmann::json& node,
    const char* key,
    bool default_value = false
) {
    const auto it = node.find(key);
    if (it == node.end() || it->is_null()) {
        return default_value;
    }
    return it->get<bool>();
}

const nlohmann::json* object_field_or_null(
    const nlohmann::json& node,
    const char* key
) {
    const auto it = node.find(key);
    if (it == node.end() || it->is_null() || !it->is_object()) {
        return nullptr;
    }
    return &(*it);
}

const nlohmann::json* array_field_or_null(
    const nlohmann::json& node,
    const char* key
) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_array()) {
        return nullptr;
    }
    return &(*it);
}

bool looks_like_segment(const nlohmann::json& node) {
    if (!node.is_object()) {
        return false;
    }

    return object_field_or_null(node, "from") != nullptr
        && object_field_or_null(node, "to") != nullptr
        && object_field_or_null(node, "thread") != nullptr
        && json_string(node, "departure").has_value()
        && json_string(node, "arrival").has_value();
}

StationRef parse_station_ref(const nlohmann::json& node) {
    return StationRef{
        string_field_or_default(node, "code"),
        string_field_or_default(node, "title"),
        string_field_or_default(node, "type"),
        string_field_or_default(node, "station_type"),
        string_field_or_default(node, "transport_type")
    };
}

CarrierInfo parse_carrier(const nlohmann::json& node) {
    if (node.is_null()) {
        return {};
    }

    return CarrierInfo{
        string_field_or_default(node, "title"),
        string_field_or_default(node, "url"),
        string_field_or_default(node, "phone")
    };
}

TicketInfo parse_tickets(const nlohmann::json& node) {
    TicketInfo info;
    const auto* places = array_field_or_null(node, "places");
    if (places == nullptr || places->empty()) {
        return info;
    }

    const auto& place = places->front();
    const auto price_it = place.find("price");
    if (price_it != place.end() && !price_it->is_null()) {
        if (price_it->is_number()) {
            info.price = price_it->get<double>();
        } else if (price_it->is_object()) {
            const auto whole = json_number(*price_it, "whole").value_or(0.0);
            const auto cents = json_number(*price_it, "cents").value_or(0.0);
            info.price = whole + cents / 100.0;
        }
    }
    info.currency = string_field_or_default(place, "currency");
    return info;
}

RouteSegment parse_segment(const nlohmann::json& node) {
    const auto& from = node.at("from");
    const auto& to = node.at("to");
    const auto& thread = node.at("thread");

    // transport_type может лежать либо в thread, либо в from,
    // поэтому подхватываем запасной источник, если основной пустой.
    auto transport_type = string_field_or_default(thread, "transport_type");
    if (transport_type.empty()) {
        transport_type = string_field_or_default(from, "transport_type");
    }

    const auto* carrier = object_field_or_null(thread, "carrier");
    const auto* tickets = object_field_or_null(node, "tickets_info");

    return RouteSegment{
        .from = parse_station_ref(from),
        .to = parse_station_ref(to),
        .transport_type = transport_type,
        .thread_uid = string_field_or_default(thread, "uid"),
        .thread_title = string_field_or_default(thread, "title"),
        .number = string_field_or_default(thread, "number"),
        .vehicle = string_field_or_default(thread, "vehicle"),
        .departure = parse_iso8601(node.at("departure").get<std::string>()),
        .arrival = parse_iso8601(node.at("arrival").get<std::string>()),
        .duration = std::chrono::seconds{int_field_or_default(node, "duration")},
        .has_transfers = bool_field_or_default(node, "has_transfers"),
        .carrier = carrier == nullptr ? CarrierInfo{} : parse_carrier(*carrier),
        .tickets = tickets == nullptr ? TicketInfo{} : parse_tickets(*tickets)
    };
}

std::string build_search_cache_request(
    const std::string& from_code,
    const std::string& to_code,
    const std::string& date,
    bool include_transfers,
    int limit,
    int offset
) {
    std::string normalized = "from=" + from_code;
    normalized += "&to=" + to_code;
    normalized += "&date=" + date;
    normalized += "&transfers=";
    normalized += include_transfers ? "true" : "false";
    normalized += "&limit=" + std::to_string(limit);
    normalized += "&offset=" + std::to_string(offset);
    return normalized;
}

}  // namespace

YandexRaspClient::YandexRaspClient(
    std::shared_ptr<IHttpClient> http,
    std::shared_ptr<ResponseCache> cache,
    std::string api_key,
    std::string base_url
) : http_(http),
    cache_(cache),
    api_key_(api_key),
    base_url_(base_url) {}

SearchResult YandexRaspClient::search_routes(
    const std::string& from_code,
    const std::string& to_code,
    const std::string& date,
    bool include_transfers,
    int limit,
    int offset
) const {
    // ключ кэша строим из "логической" формы запроса:
    // откуда, куда, когда, нужны ли пересадки, limit и offset.
    const auto key = make_cache_key(
        "search",
        build_search_cache_request(
            from_code,
            to_code,
            date,
            include_transfers,
            limit,
            offset
        )
    );

    if (const auto cached = cache_->get(key); cached.has_value()) {
        return parse_search_response(from_code, to_code, date, *cached);
    }

    const auto response = http_->get(
        base_url_ + "search/",
        {
            {"apikey", api_key_},
            {"format", "json"},
            {"lang", "ru_RU"},
            {"from", from_code},
            {"to", to_code},
            {"date", date},
            {"transfers", include_transfers ? "true" : "false"},
            {"limit", std::to_string(limit)},
            {"offset", std::to_string(offset)}
        },
        {}
    );

    if (response.status_code < 200 || response.status_code >= 300) {
        throw HttpError(
            "Поиск маршрутов завершился с HTTP кодом: "
            + std::to_string(response.status_code)
        );
    }

    cache_->put(key, response.text);
    return parse_search_response(from_code, to_code, date, response.text);
}

SearchResult YandexRaspClient::parse_search_response(
    const std::string& from_code,
    const std::string& to_code,
    const std::string& date,
    const std::string& body
) const {
    const auto json = parse_json(body);
    SearchResult result;

    if (const auto* pagination = object_field_or_null(json, "pagination");
        pagination != nullptr) {
        result.total = int_field_or_default(*pagination, "total");
    }

    const auto* segments = array_field_or_null(json, "segments");
    if (segments == nullptr) {
        return result;
    }

    for (const auto& segment_node : *segments) {
        Route route;
        route.from_code = from_code;
        route.to_code = to_code;
        route.date = date;

        // у Yandex Rasp маршрут может быть либо одним segment,
        // либо набором details, среди которых отдельно лежат пересадки-переходы.
        if (const auto* details = array_field_or_null(segment_node, "details");
            details != nullptr) {
            for (const auto& part : *details) {
                if (bool_field_or_default(part, "is_transfer")) {
                    continue;
                }

                if (const auto* detail_segment = object_field_or_null(part, "segment");
                    detail_segment != nullptr && looks_like_segment(*detail_segment)) {
                    route.segments.push_back(parse_segment(*detail_segment));
                    continue;
                }

                if (looks_like_segment(part)) {
                    route.segments.push_back(parse_segment(part));
                }
            }
        } else {
            route.segments.push_back(parse_segment(segment_node));
        }

        if (!route.segments.empty()) {
            result.routes.push_back(route);
        }
    }

    std::sort(
        result.routes.begin(),
        result.routes.end(),
        [](const Route& lhs, const Route& rhs) {
            return lhs.segments.front().departure < rhs.segments.front().departure;
        }
    );

    return result;
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

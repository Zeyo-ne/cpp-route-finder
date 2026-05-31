// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/stations_catalog.h"
#include "lab7/errors.h"
#include "lab7/json_utils.h"

#include <algorithm>
#include <cctype>

namespace lab7 {

StationsCatalog::StationsCatalog(
    std::shared_ptr<IHttpClient> http,
    std::shared_ptr<ResponseCache> cache,
    std::string api_key,
    std::string base_url
) : http_(http),
    cache_(cache),
    api_key_(api_key),
    base_url_(base_url) {}

CityInfo StationsCatalog::resolve_city(const std::string& city_name) {
    const auto normalized = normalize_city_name(city_name);
    const auto stations_json = load_all_stations();

    // сервис Yandex Rasp хранит города глубоко внутри дерева countries -> regions -> settlements,
    // поэтому разрешение имени в код города — это именно проход по всему справочнику.
    for (const auto& country : stations_json.at("countries")) {
        for (const auto& region : country.at("regions")) {
            for (const auto& settlement : region.at("settlements")) {
                const auto title = normalize_city_name(
                    settlement.at("title").get<std::string>()
                );
                if (title != normalized) {
                    continue;
                }

                CityInfo city;
                city.code = settlement.at("codes").at("yandex_code").get<std::string>();
                city.title = settlement.at("title").get<std::string>();

                for (const auto& station : settlement.at("stations")) {
                    city.stations.push_back(StationRef{
                        station.at("codes").at("yandex_code").get<std::string>(),
                        station.at("title").get<std::string>(),
                        station.value("type", "station"),
                        station.value("station_type", ""),
                        station.value("transport_type", "")
                    });
                }

                return city;
            }
        }
    }

    throw NotFoundError("Город не найден в каталоге станций: " + city_name);
}

nlohmann::json StationsCatalog::load_all_stations() {
    static const std::string kCacheRequest = "stations_list?format=json&lang=ru_RU";
    const auto key = make_cache_key("stations", kCacheRequest);
    // справочник станций почти не меняется в рамках одного запуска,
    // поэтому его особенно выгодно кэшировать и не дергать сеть повторно.
    if (const auto cached = cache_->get(key); cached.has_value()) {
        return parse_json(*cached);
    }

    const auto response = http_->get(
        base_url_ + "stations_list/",
        {
            {"format", "json"},
            {"lang", "ru_RU"},
            {"apikey", api_key_}
        },
        {}
    );

    if (response.status_code < 200 || response.status_code >= 300) {
        throw HttpError(
            "Не удалось получить список станций, HTTP код: "
            + std::to_string(response.status_code)
        );
    }

    cache_->put(key, response.text);
    return parse_json(response.text);
}

std::string StationsCatalog::normalize_city_name(std::string city_name) {
    // нормализация здесь простая и прагматичная:
    // приводим строку к нижнему регистру и схлопываем лишние пробелы.
    std::transform(
        city_name.begin(),
        city_name.end(),
        city_name.begin(),
        [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        }
    );

    std::string compact;
    compact.reserve(city_name.size());
    bool prev_space = false;
    for (unsigned char ch : city_name) {
        if (std::isspace(ch)) {
            if (!prev_space) {
                compact.push_back(' ');
            }
            prev_space = true;
        } else {
            compact.push_back(static_cast<char>(ch));
            prev_space = false;
        }
    }

    if (!compact.empty() && compact.front() == ' ') {
        compact.erase(compact.begin());
    }

    if (!compact.empty() && compact.back() == ' ') {
        compact.pop_back();
    }

    return compact;
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

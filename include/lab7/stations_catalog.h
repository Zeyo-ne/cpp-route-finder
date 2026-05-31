#pragma once

#include "lab7/cache.h"
#include "lab7/http.h"
#include "lab7/models.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// каталог станций — это отдельный слой над API:
// он решает задачу "из названия города получить его код и список станций".
class StationsCatalog {
public:
    StationsCatalog(
        std::shared_ptr<IHttpClient> http,
        std::shared_ptr<ResponseCache> cache,
        std::string api_key,
        std::string base_url = "https://api.rasp.yandex-net.ru/v3.0/"
    );

    virtual ~StationsCatalog() = default;

    [[nodiscard]] virtual CityInfo resolve_city(const std::string& city_name);

private:
    // внутренне каталог либо берет весь справочник из кэша, либо тянет его из API,
    // а название города нормализует, чтобы пользовательский ввод был менее хрупким.
    [[nodiscard]] nlohmann::json load_all_stations();
    [[nodiscard]] static std::string normalize_city_name(std::string city_name);

    std::shared_ptr<IHttpClient> http_;
    std::shared_ptr<ResponseCache> cache_;
    std::string api_key_;
    std::string base_url_;
};

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

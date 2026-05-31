#pragma once

#include "lab7/cache.h"
#include "lab7/http.h"
#include "lab7/models.h"

#include <memory>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// этот клиент отвечает только за endpoint поиска маршрутов:
// он формирует параметры запроса, работает с кэшем и превращает JSON в SearchResult.
class YandexRaspClient {
public:
    YandexRaspClient(
        std::shared_ptr<IHttpClient> http,
        std::shared_ptr<ResponseCache> cache,
        std::string api_key,
        std::string base_url = "https://api.rasp.yandex-net.ru/v3.0/"
    );

    virtual ~YandexRaspClient() = default;

    [[nodiscard]] virtual SearchResult search_routes(
        const std::string& from_code,
        const std::string& to_code,
        const std::string& date,
        bool include_transfers,
        int limit = 100,
        int offset = 0
    ) const;

private:
    [[nodiscard]] SearchResult parse_search_response(
        const std::string& from_code,
        const std::string& to_code,
        const std::string& date,
        const std::string& body
    ) const;

    std::shared_ptr<IHttpClient> http_;
    std::shared_ptr<ResponseCache> cache_;
    std::string api_key_;
    std::string base_url_;
};

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

#pragma once

#include <map>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// минимальная модель HTTP-ответа: для бизнес-логики нам нужен только код и тело.
struct HttpResponse {
    int status_code{0};
    std::string text;
};

// интерфейс HTTP-клиента отделяет прикладную логику от конкретной библиотеки запросов.
class IHttpClient {
public:
    virtual ~IHttpClient() = default;

    virtual HttpResponse get(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const std::map<std::string, std::string>& headers
    ) = 0;
};

// реализация через cpr вынесена в отдельный класс, чтобы верхние слои не знали,
// как именно собирается запрос и откуда приходит ошибка транспорта.
class CprHttpClient : public IHttpClient {
public:
    HttpResponse get(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const std::map<std::string, std::string>& headers
    ) override;

protected:
    // промежуточная модель RawHttpResult нужна для разделения слоев:
    // сначала разбираем транспортный результат, потом превращаем его в доменный HttpResponse.
    struct RawHttpResult {
        int status_code{0};
        std::string text;
        bool ok{true};
        std::string error_message;
    };

    virtual RawHttpResult perform_get_request(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const std::map<std::string, std::string>& headers
    );
};

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

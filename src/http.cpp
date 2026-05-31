// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/http.h"
#include "lab7/errors.h"

#include <cpr/cpr.h>

namespace lab7 {

// метод get превращает транспортный результат в доменный ответ:
// если cpr вернул сетевую ошибку, наружу отдаём уже наш HttpError.
HttpResponse CprHttpClient::get(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    const std::map<std::string, std::string>& headers
) {
    const auto response = perform_get_request(url, params, headers);
    if (!response.ok) {
        throw HttpError("Ошибка HTTP-клиента: " + response.error_message);
    }

    return HttpResponse{response.status_code, response.text};
}

// GCOVR_EXCL_START
CprHttpClient::RawHttpResult CprHttpClient::perform_get_request(
    const std::string& url,
    const std::map<std::string, std::string>& params,
    const std::map<std::string, std::string>& headers
) {
    // здесь идет "низкий" уровень интеграции с cpr:
    // собираем query/header-структуры и выполняем реальный HTTP-запрос.
    cpr::Parameters cpr_params;
    for (const auto& [key, value] : params) {
        cpr_params.Add({key, value});
    }

    cpr::Header cpr_headers;
    for (const auto& [key, value] : headers) {
        cpr_headers.emplace(key, value);
    }

    const auto response = cpr::Get(
        cpr::Url{url},
        cpr_params,
        cpr_headers,
        cpr::Timeout{15000},
        cpr::ConnectTimeout{5000}
    );

    return RawHttpResult{
        .status_code = static_cast<int>(response.status_code),
        .text = response.text,
        .ok = response.error.code == cpr::ErrorCode::OK,
        .error_message = response.error.message
    };
}
// GCOVR_EXCL_STOP

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

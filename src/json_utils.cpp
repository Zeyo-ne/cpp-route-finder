// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/json_utils.h"
#include "lab7/errors.h"

namespace lab7 {

// parse_json централизует обработку ошибок парсинга,
// чтобы остальные модули не зависели от конкретных исключений nlohmann::json.
nlohmann::json parse_json(const std::string& text) {
    try {
        return nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        throw ParseError(std::string("Некорректный JSON: ") + e.what());
    }
}

std::optional<std::string> json_string(const nlohmann::json& obj, const char* key) {
    // optional здесь удобен тем, что отсутствие поля и null обрабатываются одинаково.
    if (!obj.contains(key) || obj.at(key).is_null()) {
        return std::nullopt;
    }

    return obj.at(key).get<std::string>();
}

std::optional<double> json_number(const nlohmann::json& obj, const char* key) {
    if (!obj.contains(key) || obj.at(key).is_null()) {
        return std::nullopt;
    }

    return obj.at(key).get<double>();
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

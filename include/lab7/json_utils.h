#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// эти helper-функции централизуют разбор JSON:
// мы либо безопасно достаем значение, либо получаем единый тип ошибки ParseError.
nlohmann::json parse_json(const std::string& text);
std::optional<std::string> json_string(const nlohmann::json& obj, const char* key);
std::optional<double> json_number(const nlohmann::json& obj, const char* key);

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

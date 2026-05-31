#pragma once

#include <chrono>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// утилиты времени вынесены отдельно, потому что в проекте есть две разные задачи:
// строго проверить пользовательскую дату и корректно разобрать время из ответа API.
std::chrono::system_clock::time_point parse_iso8601(const std::string& value);
std::string format_time(const std::chrono::system_clock::time_point& tp);
std::string format_duration(std::chrono::seconds duration);
bool is_valid_iso_date(const std::string& date);

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

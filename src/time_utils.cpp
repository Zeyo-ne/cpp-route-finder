// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/time_utils.h"
#include "lab7/errors.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace lab7 {
namespace {

// parse_int вытащен отдельно, чтобы ошибки преобразования не размазывались по коду
// и везде превращались в один и тот же ParseError с исходной строкой.
int parse_int(
    const std::string& s,
    std::size_t pos,
    std::size_t len,
    const std::string& whole
) {
    try {
        return std::stoi(s.substr(pos, len));
    } catch (...) {
        throw ParseError("Некорректная дата-время: " + whole);
    }
}

bool is_leap(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int days_in_month(int year, int month) {
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }

    if (month == 2) {
        return is_leap(year) ? 29 : 28;
    }

    return kDays[month - 1];
}

bool valid_date_parts(int year, int month, int day) {
    const int dim = days_in_month(year, month);
    return dim > 0 && day >= 1 && day <= dim;
}

// для Windows и POSIX функции перевода tm -> UTC разные,
// поэтому делаем единый portable-wrapper и прячем различия здесь.
std::time_t timegm_portable(std::tm* tm) {
#if defined(_WIN32)
    return _mkgmtime(tm);
#else
    return timegm(tm);
#endif
}

}  // namespace

std::chrono::system_clock::time_point parse_iso8601(const std::string& value) {
    if (value.size() < 19) {
        throw ParseError("Некорректная дата-время: " + value);
    }

    if (value[4] != '-' || value[7] != '-' || value[10] != 'T'
        || value[13] != ':' || value[16] != ':') {
        throw ParseError("Некорректная дата-время: " + value);
    }

    const int year = parse_int(value, 0, 4, value);
    const int month = parse_int(value, 5, 2, value);
    const int day = parse_int(value, 8, 2, value);
    const int hour = parse_int(value, 11, 2, value);
    const int minute = parse_int(value, 14, 2, value);
    const int second = parse_int(value, 17, 2, value);

    if (!valid_date_parts(year, month, day)
        || hour < 0 || hour > 23
        || minute < 0 || minute > 59
        || second < 0 || second > 59) {
        throw ParseError("Некорректная дата-время: " + value);
    }

    int tz_sign = 1;
    int tz_hour = 0;
    int tz_minute = 0;

    if (value.size() == 20 && value[19] == 'Z') {
        tz_sign = 1;
    } else if (value.size() == 25
               && (value[19] == '+' || value[19] == '-')
               && value[22] == ':') {
        tz_sign = value[19] == '+' ? 1 : -1;
        tz_hour = parse_int(value, 20, 2, value);
        tz_minute = parse_int(value, 23, 2, value);
        if (tz_hour < 0 || tz_hour > 23 || tz_minute < 0 || tz_minute > 59) {
            throw ParseError("Некорректная дата-время: " + value);
        }
    } else {
        throw ParseError("Некорректная дата-время: " + value);
    }

    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_sec = second;

    const std::time_t utc = timegm_portable(&tm);
    if (utc == static_cast<std::time_t>(-1)) {
        throw ParseError("Некорректная дата-время: " + value);
    }

    const int offset_seconds = tz_sign * (tz_hour * 3600 + tz_minute * 60);
    return std::chrono::system_clock::from_time_t(utc)
        - std::chrono::seconds(offset_seconds);
}

std::string format_time(const std::chrono::system_clock::time_point& tp) {
    const std::time_t tt = std::chrono::system_clock::to_time_t(tp);
    const std::tm local_tm = *std::localtime(&tt);
    std::ostringstream out;
    out << std::put_time(&local_tm, "%d.%m.%Y %H:%M");
    return out.str();
}

std::string format_duration(std::chrono::seconds duration) {
    const auto hours = std::chrono::duration_cast<std::chrono::hours>(duration);
    const auto minutes =
        std::chrono::duration_cast<std::chrono::minutes>(duration - hours);
    return std::to_string(hours.count())
        + " ч " + std::to_string(minutes.count()) + " мин";
}

bool is_valid_iso_date(const std::string& date) {
    // для пользовательского ввода нам не нужна полная дата-время зона,
    // поэтому отдельно проверяем именно формат YYYY-MM-DD и корректность дня месяца.
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }

    try {
        const int year = parse_int(date, 0, 4, date);
        const int month = parse_int(date, 5, 2, date);
        const int day = parse_int(date, 8, 2, date);
        return valid_date_parts(year, month, day);
    } catch (...) {
        return false;
    }
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

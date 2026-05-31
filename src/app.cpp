// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/app.h"
#include "lab7/errors.h"
#include "lab7/stations_catalog.h"
#include "lab7/time_utils.h"
#include "lab7/yandex_rasp_client.h"

#include <cstdlib>
#include <cctype>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>

namespace lab7 {
namespace {

// фабрика по умолчанию поднимает "боевой" HTTP-клиент:
// она спрятана в cpp, чтобы верхний уровень видел только абстракцию IHttpClient.
std::shared_ptr<IHttpClient> default_http_factory() {
    return std::make_shared<CprHttpClient>();
}

// для CLI важнее всего рано отловить неполные аргументы:
// так пользователь получает понятную ошибку еще до запуска сети и кэша.
std::string consume_required_arg(
    int argc,
    char** argv,
    int& index,
    std::string_view name
) {
    if (index + 1 >= argc) {
        throw ValidationError("Аргумент требует значение: " + std::string(name));
    }

    ++index;
    return argv[index];
}

std::string read_required_value(
    std::string value,
    std::string_view prompt,
    std::istream& input,
    std::ostream& output
) {
    if (!value.empty()) {
        return value;
    }

    output << prompt;
    std::getline(input, value);
    if (value.empty()) {
        throw ValidationError("Значение не может быть пустым");
    }
    return value;
}

std::string trim(std::string_view value) {
    std::size_t first = 0;
    while (first < value.size()
           && std::isspace(static_cast<unsigned char>(value[first])) != 0) {
        ++first;
    }

    std::size_t last = value.size();
    while (last > first
           && std::isspace(static_cast<unsigned char>(value[last - 1])) != 0) {
        --last;
    }

    return std::string(value.substr(first, last - first));
}

std::string printable_value(const std::string& value) {
    return value.empty() ? "<не задано>" : value;
}

void print_current_query(
    const std::string& from_city,
    const std::string& to_city,
    const std::string& date,
    std::ostream& output
) {
    output << "Текущие параметры: from=" << printable_value(from_city)
        << ", to=" << printable_value(to_city)
        << ", date=" << printable_value(date) << '\n';
}

bool try_apply_set_command(
    const std::string& command,
    std::string& from_city,
    std::string& to_city,
    std::string& date
) {
    std::istringstream parser(command);
    std::string action;
    parser >> action;
    if (action != "set") {
        return false;
    }

    std::string field;
    parser >> field;
    std::string raw_value;
    std::getline(parser, raw_value);
    const auto value = trim(raw_value);

    if (field.empty()) {
        throw ValidationError("Формат команды: set from|to|date <значение>");
    }
    if (value.empty()) {
        throw ValidationError("Значение не может быть пустым");
    }

    if (field == "from") {
        from_city = value;
        return true;
    }

    if (field == "to") {
        to_city = value;
        return true;
    }

    if (field == "date") {
        if (!is_valid_iso_date(value)) {
            throw ValidationError("Дата должна быть в формате YYYY-MM-DD");
        }
        date = value;
        return true;
    }

    throw ValidationError("Неизвестный параметр для set: " + field);
}

// вторая фабрика собирает прикладной граф зависимостей:
// каталог станций и клиент поиска используют общий HTTP-клиент и общий кэш.
std::shared_ptr<IRouteService> default_route_service_factory(
    std::shared_ptr<IHttpClient> http,
    std::shared_ptr<ResponseCache> cache,
    const std::string& api_key
) {
    auto catalog = std::make_shared<StationsCatalog>(http, cache, api_key);
    auto yandex = std::make_shared<YandexRaspClient>(http, cache, api_key);
    return std::make_shared<RouteService>(catalog, yandex);
}

std::string segment_transport_label(const RouteSegment& segment) {
    if (segment.transport_type.empty()) {
        return "unknown";
    }
    return segment.transport_type;
}

// разбиваем печать сегмента на заголовок и детали:
// так формат вывода проще менять и легче объяснять на защите.
void print_segment_header(
    std::size_t index,
    const RouteSegment& segment,
    std::ostream& out
) {
    out << "  [" << (index + 1) << "] "
        << segment.from.title << " -> " << segment.to.title
        << " | " << segment_transport_label(segment)
        << " | " << format_time(segment.departure)
        << " - " << format_time(segment.arrival)
        << " | нитка: " << segment.thread_title;
}

void print_segment_details(const RouteSegment& segment, std::ostream& out) {
    if (!segment.number.empty()) {
        out << " (" << segment.number << ")";
    }

    if (!segment.carrier.title.empty()) {
        out << " | перевозчик: " << segment.carrier.title;
    }

    if (segment.tickets.price.has_value()) {
        out << " | цена от: " << *segment.tickets.price
            << ' ' << segment.tickets.currency;
    }
}

void print_route_section(
    std::string_view title,
    const std::vector<Route>& routes,
    std::ostream& output
) {
    output << "\n=== " << title << " ===\n";
    if (routes.empty()) {
        output << "Маршруты не найдены.\n";
        return;
    }

    for (const auto& route : routes) {
        print_route(route, output);
    }
}

}  // namespace

AppArgs parse_args(int argc, char** argv) {
    AppArgs args;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--from-city") {
            args.from_city = consume_required_arg(argc, argv, i, arg);
            continue;
        }

        if (arg == "--to-city") {
            args.to_city = consume_required_arg(argc, argv, i, arg);
            continue;
        }

        if (arg == "--home-city") {
            args.home_city = consume_required_arg(argc, argv, i, arg);
            if (args.from_city.empty()) {
                args.from_city = "Санкт-Петербург";
            }
            if (args.to_city.empty()) {
                args.to_city = args.home_city;
            }
            continue;
        }

        if (arg == "--date") {
            args.date = consume_required_arg(argc, argv, i, arg);
            continue;
        }

        if (arg == "--cache-dir") {
            args.cache_dir = consume_required_arg(argc, argv, i, arg);
            continue;
        }

        throw ValidationError("Неизвестный аргумент: " + std::string(arg));
    }

    return args;
}

void print_route(const Route& route, std::ostream& out) {
    if (route.segments.empty()) {
        return;
    }

    out << "Маршрут: " << route.segments.front().from.title
        << " -> " << route.segments.back().to.title << '\n';
    out << "Пересадок: " << route.transfers_count()
        << ", в пути: " << format_duration(route.total_duration()) << '\n';

    for (std::size_t i = 0; i < route.segments.size(); ++i) {
        const auto& segment = route.segments[i];
        print_segment_header(i, segment, out);
        print_segment_details(segment, out);
        out << '\n';
    }

    out << "------------------------------------------------------------\n";
}

int run_interactive_app(
    const AppArgs& args,
    IRouteService& service,
    std::istream& input,
    std::ostream& output,
    std::ostream& error
) {
    auto current_from_city = args.from_city;
    auto current_to_city = args.to_city;
    auto current_date = args.date;
    if (!args.home_city.empty()
        && current_from_city.empty()
        && current_to_city.empty()) {
        current_from_city = "Санкт-Петербург";
        current_to_city = args.home_city;
    }

    output << "Интерактивный режим. Команды: search, set from, set to, set date, show, exit\n";
    while (true) {
        output << "> ";

        std::string command;
        if (!std::getline(input, command)) {
            break;
        }

        if (command == "exit") {
            break;
        }

        try {
            if (command == "show") {
                print_current_query(
                    current_from_city,
                    current_to_city,
                    current_date,
                    output
                );
                continue;
            }

            if (try_apply_set_command(
                    command,
                    current_from_city,
                    current_to_city,
                    current_date
                )) {
                print_current_query(
                    current_from_city,
                    current_to_city,
                    current_date,
                    output
                );
                continue;
            }

            if (command != "search") {
                output << "Неизвестная команда. Используйте search, set, show или exit.\n";
                continue;
            }

            auto from_city = read_required_value(
                current_from_city,
                "Введите город отправления: ",
                input,
                output
            );
            auto to_city = read_required_value(
                current_to_city,
                "Введите город прибытия: ",
                input,
                output
            );
            const auto date = read_required_value(
                current_date,
                "Введите дату (YYYY-MM-DD): ",
                input,
                output
            );

            output << "Маршрут запроса: " << from_city << " -> " << to_city << '\n';
            const auto routes = service.find_routes_between_cities(from_city, to_city, date);
            print_route_section("Найденные маршруты", routes, output);
        } catch (const AppError& e) {
            error << "Ошибка запроса: " << e.what() << '\n';
        }
    }

    return 0;
}

int run_app(
    int argc,
    char** argv,
    std::istream& input,
    std::ostream& output,
    std::ostream& error,
    HttpFactory http_factory,
    RouteServiceFactory route_service_factory
) {
    try {
        // run_app — это точка сборки всей программы:
        // здесь стыкуются argv, env, кэш, HTTP и интерактивный цикл.
        auto args = parse_args(argc, argv);
        const char* api_key = std::getenv("YANDEX_RASP_API_KEY");
        if (api_key == nullptr || std::string(api_key).empty()) {
            throw ValidationError(
                "Нужно задать переменную окружения YANDEX_RASP_API_KEY"
            );
        }

        if (!http_factory) {
            http_factory = default_http_factory;
        }

        if (!route_service_factory) {
            route_service_factory = default_route_service_factory;
        }

        auto http = http_factory();
        auto cache = std::make_shared<ResponseCache>(ResponseCache::Config{
            .directory = args.cache_dir,
            .max_entries = 256,
            .ttl = std::chrono::hours(12)
        });
        auto service = route_service_factory(http, cache, api_key);

        return run_interactive_app(args, *service, input, output, error);
    } catch (const AppError& e) {
        error << "Ошибка: " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        error << "Непредвиденная ошибка: " << e.what() << '\n';
        return 2;
    }
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

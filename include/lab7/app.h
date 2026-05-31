#pragma once

#include "lab7/cache.h"
#include "lab7/http.h"
#include "lab7/route_service.h"

#include <functional>
#include <iosfwd>
#include <memory>
#include <string>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// аргументы приложения описывают только пользовательский ввод:
// города отправления и прибытия, дату поездки и путь до директории кэша.
struct AppArgs {
    std::string from_city;
    std::string to_city;
    std::string home_city;
    std::string date;
    std::filesystem::path cache_dir{".cache"};
};

// фабрики вынесены в std::function, чтобы в рантайме подключать реальную сеть,
// а в тестах подменять ее стабами без изменения логики приложения.
using HttpFactory = std::function<std::shared_ptr<IHttpClient>()>;
using RouteServiceFactory = std::function<std::shared_ptr<IRouteService>(
    std::shared_ptr<IHttpClient>,
    std::shared_ptr<ResponseCache>,
    const std::string&)>;

// эти функции образуют внешний интерфейс CLI-слоя:
// парсим аргументы, печатаем маршрут и запускаем интерактивный сценарий.
[[nodiscard]] AppArgs parse_args(int argc, char** argv);
void print_route(const Route& route, std::ostream& out);
int run_interactive_app(
    const AppArgs& args,
    IRouteService& service,
    std::istream& input,
    std::ostream& output,
    std::ostream& error
);
int run_app(
    int argc,
    char** argv,
    std::istream& input,
    std::ostream& output,
    std::ostream& error,
    HttpFactory http_factory = {},
    RouteServiceFactory route_service_factory = {}
);

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

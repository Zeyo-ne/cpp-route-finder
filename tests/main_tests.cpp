// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/app.h"
#include "lab7/errors.h"
#include "lab7/http.h"
#include "lab7/json_utils.h"
#include "lab7/stations_catalog.h"
#include "lab7/time_utils.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>

namespace lab7 {
namespace {

// стабы StubHttpClient и StubRouteService — это учебные double-объекты:
// они позволяют тестировать прикладной код без реальных сетевых вызовов.
class StubHttpClient final : public IHttpClient {
public:
    using Handler = std::function<HttpResponse(
        const std::string&,
        const std::map<std::string, std::string>&,
        const std::map<std::string, std::string>&
    )>;

    explicit StubHttpClient(Handler handler) : handler_(handler) {}

    HttpResponse get(
        const std::string& url,
        const std::map<std::string, std::string>& params,
        const std::map<std::string, std::string>& headers
    ) override {
        return handler_(url, params, headers);
    }

private:
    Handler handler_;
};

class StubRouteService final : public IRouteService {
public:
    using Handler = std::function<std::vector<Route>(
        const std::string&,
        const std::string&,
        const std::string&,
        std::size_t
    )>;

    explicit StubRouteService(Handler handler) : handler_(handler) {}

    std::vector<Route> find_routes_between_cities(
        const std::string& from_city,
        const std::string& to_city,
        const std::string& date,
        std::size_t max_routes
    ) const override {
        return handler_(from_city, to_city, date, max_routes);
    }

private:
    Handler handler_;
};

class TestableCprHttpClient final : public CprHttpClient {
public:
    RawHttpResult next_result;

protected:
    RawHttpResult perform_get_request(
        const std::string&,
        const std::map<std::string, std::string>&,
        const std::map<std::string, std::string>&
    ) override {
        return next_result;
    }
};

class ScopedEnvVar {
public:
    // через этот guard тесты временно меняют переменные окружения
    // и гарантированно возвращают исходное состояние после завершения.
    explicit ScopedEnvVar(std::string key) : key_(key) {
        if (const char* value = std::getenv(key_.c_str()); value != nullptr) {
            had_value_ = true;
            value_ = value;
        }
    }

    ~ScopedEnvVar() {
        if (had_value_) {
            setenv(key_.c_str(), value_.c_str(), 1);
        } else {
            unsetenv(key_.c_str());
        }
    }

private:
    std::string key_;
    bool had_value_{false};
    std::string value_;
};

std::filesystem::path temp_dir(std::string_view prefix) {
    // каждый тест получает отдельную временную директорию,
    // чтобы сценарии с файловым кэшем не влияли друг на друга.
    auto path = std::filesystem::temp_directory_path()
        / (std::string(prefix) + "_"
           + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::remove_all(path);
    return path;
}

Route make_route(
    std::string transport_type = {},
    std::string from_title = "Санкт-Петербург",
    std::string to_title = "Псков"
) {
    // генератор тестового маршрута нужен как компактная "болванка":
    // на его основе удобно проверять печать, сортировку и интерактивный режим.
    Route route;
    RouteSegment segment;
    segment.from = StationRef{"s1", from_title, "", "", ""};
    segment.to = StationRef{"s2", to_title, "", "", ""};
    segment.transport_type = transport_type;
    segment.thread_uid = "uid-1";
    segment.thread_title = "Ласточка";
    segment.number = "803";
    segment.vehicle = "train";
    segment.departure = parse_iso8601("2026-03-19T08:00:00+03:00");
    segment.arrival = parse_iso8601("2026-03-19T11:15:00+03:00");
    segment.duration = std::chrono::minutes(195);
    segment.carrier = CarrierInfo{"РЖД", "", ""};
    segment.tickets = TicketInfo{1234.0, "RUB"};
    route.segments.push_back(segment);
    return route;
}

TEST(Lab7Tests, HelpersValidateArgsJsonTimeHttpAndPrinting) {
    const char* argv[] = {
        "app",
        "--from-city",
        "Москва",
        "--to-city",
        "Псков",
        "--date",
        "2026-03-19",
        "--cache-dir",
        "/tmp/cache"
    };
    const auto args = parse_args(9, const_cast<char**>(argv));
    EXPECT_EQ(args.from_city, "Москва");
    EXPECT_EQ(args.to_city, "Псков");
    EXPECT_EQ(args.date, "2026-03-19");
    EXPECT_EQ(args.cache_dir, "/tmp/cache");

    const char* home_argv[] = {"app", "--home-city", "Псков"};
    const auto home_args = parse_args(3, const_cast<char**>(home_argv));
    EXPECT_EQ(home_args.from_city, "Санкт-Петербург");
    EXPECT_EQ(home_args.to_city, "Псков");
    EXPECT_EQ(home_args.home_city, "Псков");

    EXPECT_TRUE(is_valid_iso_date("2024-02-29"));
    EXPECT_FALSE(is_valid_iso_date("2026-02-29"));
    EXPECT_FALSE(is_valid_iso_date("2026/03/19"));
    EXPECT_EQ(format_duration(std::chrono::minutes(125)), "2 ч 5 мин");
    EXPECT_NO_THROW(parse_iso8601("2026-03-19T08:00:00+03:00"));
    EXPECT_THROW(parse_iso8601("2026-02-30T08:00:00+03:00"), ParseError);
    EXPECT_THROW(parse_iso8601("2026-03-19 08:00:00"), ParseError);

    const char* bad_argv[] = {"app", "--wat"};
    EXPECT_THROW((void)parse_args(2, const_cast<char**>(bad_argv)), ValidationError);
    EXPECT_THROW((void)parse_args(2, const_cast<char**>(argv)), ValidationError);

    const auto json = parse_json(R"({"name":"abc","value":12.5,"none":null})");
    EXPECT_EQ(json_string(json, "name"), std::optional<std::string>{"abc"});
    EXPECT_EQ(json_string(json, "none"), std::nullopt);
    EXPECT_EQ(json_number(json, "value"), std::optional<double>{12.5});
    EXPECT_EQ(json_number(json, "none"), std::nullopt);
    EXPECT_THROW((void)parse_json("{"), ParseError);

    TestableCprHttpClient http_client;
    http_client.next_result = {.status_code = 200, .text = "ok", .ok = true, .error_message = ""};
    const auto response = http_client.get("https://example.com", {}, {});
    EXPECT_EQ(response.status_code, 200);
    EXPECT_EQ(response.text, "ok");

    http_client.next_result = {
        .status_code = 0,
        .text = "",
        .ok = false,
        .error_message = "network down"
    };
    EXPECT_THROW((void)http_client.get("https://example.com", {}, {}), HttpError);

    std::ostringstream rich_output;
    print_route(make_route(), rich_output);
    const auto rich_text = rich_output.str();
    EXPECT_NE(rich_text.find("Маршрут: Санкт-Петербург -> Псков"), std::string::npos);
    EXPECT_NE(rich_text.find("unknown"), std::string::npos);
    EXPECT_NE(rich_text.find("Ласточка"), std::string::npos);
    EXPECT_NE(rich_text.find("перевозчик: РЖД"), std::string::npos);
    EXPECT_NE(rich_text.find("цена от: 1234"), std::string::npos);

    auto bare_route = make_route("train");
    bare_route.segments.front().number.clear();
    bare_route.segments.front().carrier = {};
    bare_route.segments.front().tickets = {};
    std::ostringstream bare_output;
    print_route(bare_route, bare_output);
    const auto bare_text = bare_output.str();
    EXPECT_EQ(bare_text.find("unknown"), std::string::npos);
    EXPECT_EQ(bare_text.find("перевозчик:"), std::string::npos);
    EXPECT_EQ(bare_text.find("цена от:"), std::string::npos);

    std::ostringstream empty_output;
    print_route(Route{}, empty_output);
    EXPECT_TRUE(empty_output.str().empty());
}

TEST(Lab7Tests, RouteServiceUsesRealCacheAndAllowsAnyTransferCount) {
    int stations_calls = 0;
    int search_calls = 0;
    auto http = std::make_shared<StubHttpClient>(
        [&](const std::string& url,
            const std::map<std::string, std::string>& params,
            const std::map<std::string, std::string>&) {
            if (url.find("stations_list/") != std::string::npos) {
                ++stations_calls;
                return HttpResponse{
                    200,
                    R"({"countries":[{"regions":[{"settlements":[{"title":"Санкт-Петербург","codes":{"yandex_code":"c2"},"stations":[]},{"title":"Псков","codes":{"yandex_code":"c25"},"stations":[]}]}]}]})"
                };
            }

            ++search_calls;
            EXPECT_EQ(params.at("from"), "c2");
            EXPECT_EQ(params.at("to"), "c25");
            return HttpResponse{
                200,
                R"({"segments":[{"from":{"code":"c2","title":"Санкт-Петербург","transport_type":"train"},"to":{"code":"c25","title":"Псков","transport_type":"train"},"thread":{"uid":"u1","title":"Прямой","number":"1","transport_type":"train","carrier":{"title":"РЖД"}},"departure":"2026-03-19T06:00:00+03:00","arrival":"2026-03-19T08:30:00+03:00","duration":9000,"tickets_info":{"places":[{"price":{"whole":700,"cents":50},"currency":"RUB"}]}},{"details":[{"is_transfer":false,"segment":{"from":{"code":"c2","title":"Санкт-Петербург","transport_type":"train"},"to":{"code":"m1","title":"Луга","transport_type":"train"},"thread":{"uid":"u2","title":"Ласточка","number":"803","transport_type":"train"},"departure":"2026-03-19T04:00:00+03:00","arrival":"2026-03-19T05:00:00+03:00","duration":3600}},{"is_transfer":true},{"is_transfer":false,"segment":{"from":{"code":"m1","title":"Луга","transport_type":"bus"},"to":{"code":"c25","title":"Псков","transport_type":"bus"},"thread":{"uid":"u3","title":"Автобус","transport_type":"bus","carrier":{"title":"Авто"}},"departure":"2026-03-19T05:30:00+03:00","arrival":"2026-03-19T07:00:00+03:00","duration":5400,"tickets_info":{"places":[{"price":900.0,"currency":"RUB"}]}}}]},{"details":[{"is_transfer":false,"segment":{"from":{"code":"c2","title":"Санкт-Петербург","transport_type":"train"},"to":{"code":"x1","title":"A","transport_type":"train"},"thread":{"uid":"u4","title":"A","transport_type":"train"},"departure":"2026-03-19T03:00:00+03:00","arrival":"2026-03-19T04:00:00+03:00","duration":3600}},{"is_transfer":true},{"is_transfer":false,"segment":{"from":{"code":"x1","title":"A","transport_type":"bus"},"to":{"code":"x2","title":"B","transport_type":"bus"},"thread":{"uid":"u5","title":"B","transport_type":"bus"},"departure":"2026-03-19T04:15:00+03:00","arrival":"2026-03-19T05:00:00+03:00","duration":2700}},{"is_transfer":true},{"is_transfer":false,"segment":{"from":{"code":"x2","title":"B","transport_type":"bus"},"to":{"code":"c25","title":"Псков","transport_type":"bus"},"thread":{"uid":"u6","title":"C","transport_type":"bus"},"departure":"2026-03-19T05:15:00+03:00","arrival":"2026-03-19T06:00:00+03:00","duration":2700}}]}]})"
            };
        }
    );

    const auto cache_dir = temp_dir("lab7_route_service");
    auto cache = std::make_shared<ResponseCache>(ResponseCache::Config{
        .directory = cache_dir,
        .max_entries = 8,
        .ttl = std::chrono::hours(12)
    });
    // в этом тесте специально собираем реальную цепочку модулей,
    // чтобы проверить не только RouteService, но и связку каталог -> клиент -> кэш.
    auto catalog = std::make_shared<StationsCatalog>(http, cache, "key");
    auto client = std::make_shared<YandexRaspClient>(http, cache, "key");
    RouteService service(catalog, client);

    const auto first = service.find_routes_between_cities(
        "Санкт-Петербург", "Псков", "2026-03-19"
    );
    const auto second = service.find_routes_between_cities(
        "Санкт-Петербург", "Псков", "2026-03-19"
    );

    ASSERT_EQ(first.size(), 3U);
    EXPECT_EQ(first.front().transfers_count(), 0U);
    ASSERT_TRUE(first.front().segments.front().tickets.price.has_value());
    EXPECT_DOUBLE_EQ(*first.front().segments.front().tickets.price, 700.5);
    EXPECT_EQ(first[1].transfers_count(), 1U);
    EXPECT_EQ(first[1].segments.size(), 2U);
    EXPECT_EQ(first[1].segments.back().carrier.title, "Авто");
    EXPECT_EQ(first.back().transfers_count(), 2U);
    EXPECT_EQ(first.back().segments.size(), 3U);
    EXPECT_EQ(second.size(), first.size());
    EXPECT_EQ(stations_calls, 1);
    EXPECT_EQ(search_calls, 1);

    EXPECT_THROW(
        (void)service.find_routes_between_cities("Санкт-Петербург", "Псков", "2026-02-29"),
        ValidationError
    );
    EXPECT_THROW(
        (void)service.find_routes_between_cities("Москва", "Псков", "2026-03-19"),
        NotFoundError
    );

    cache->put(
        make_cache_key(
            "search",
            "from=c2&to=c25&date=2026-03-19&transfers=true&limit=100&offset=0"
        ),
        "not-json"
    );
    EXPECT_THROW(
        (void)client->search_routes("c2", "c25", "2026-03-19", true),
        ParseError
    );

    std::filesystem::remove_all(cache_dir);
}

TEST(Lab7Tests, YandexClientParsesDetailsWithoutNestedSegmentObject) {
    int search_calls = 0;
    auto http = std::make_shared<StubHttpClient>(
        [&](const std::string&,
            const std::map<std::string, std::string>&,
            const std::map<std::string, std::string>&) {
            ++search_calls;
            return HttpResponse{
                200,
                R"({"segments":[{"details":[{"thread":{"uid":"u1","title":"Пхеньян — Москва","number":"N4 6108","transport_type":"plane","carrier":{"title":"Nordwind"}},"from":{"code":"c10617","title":"Пхеньян","transport_type":"plane"},"to":{"code":"c213","title":"Москва","transport_type":"plane"},"departure":"2026-05-30T23:55:00+09:00","arrival":"2026-05-31T02:45:00+03:00","duration":31800},{"is_transfer":true},{"thread":{"uid":"u2","title":"Москва — Стамбул","number":"SU 2172","transport_type":"plane","carrier":{"title":"Аэрофлот"}},"from":{"code":"c213","title":"Москва","transport_type":"plane"},"to":{"code":"c11508","title":"Стамбул","transport_type":"plane"},"departure":"2026-05-31T07:20:00+03:00","arrival":"2026-05-31T12:20:00+03:00","duration":18000},{"is_transfer":true},{"thread":{"uid":"u3","title":"Стамбул — Тегеран","number":"EP 513","transport_type":"plane","carrier":{"title":"Iran Aseman Airlines"}},"from":{"code":"c11508","title":"Стамбул","transport_type":"plane"},"to":{"code":"c11495","title":"Тегеран","transport_type":"plane"},"departure":"2026-05-31T19:30:00+03:00","arrival":"2026-05-31T23:00:00+03:30","duration":10800}]}]})"
            };
        }
    );

    const auto cache_dir = temp_dir("lab7_details_shape");
    auto cache = std::make_shared<ResponseCache>(ResponseCache::Config{
        .directory = cache_dir,
        .max_entries = 8,
        .ttl = std::chrono::hours(12)
    });
    YandexRaspClient client(http, cache, "key");

    const auto result = client.search_routes("c10617", "c11495", "2026-05-30", true);
    ASSERT_EQ(result.routes.size(), 1U);
    const auto& route = result.routes.front();
    ASSERT_EQ(route.segments.size(), 3U);
    EXPECT_EQ(route.transfers_count(), 2U);
    EXPECT_EQ(route.segments.front().from.title, "Пхеньян");
    EXPECT_EQ(route.segments.front().to.title, "Москва");
    EXPECT_EQ(route.segments[1].from.title, "Москва");
    EXPECT_EQ(route.segments[1].to.title, "Стамбул");
    EXPECT_EQ(route.segments.back().from.title, "Стамбул");
    EXPECT_EQ(route.segments.back().to.title, "Тегеран");
    EXPECT_EQ(route.segments.back().carrier.title, "Iran Aseman Airlines");
    EXPECT_EQ(search_calls, 1);

    std::filesystem::remove_all(cache_dir);
}

TEST(Lab7Tests, ResponseCacheRebuildsExpiresAndEvictsEntries) {
    const auto cache_dir = temp_dir("lab7_cache");
    ResponseCache::Config config{
        .directory = cache_dir,
        .max_entries = 1,
        .ttl = std::chrono::hours(1)
    };

    ResponseCache cache(config);
    cache.put("first", "one");
    cache.put("second", "two");
    EXPECT_EQ(cache.get("first"), std::nullopt);
    EXPECT_EQ(cache.get("second"), std::optional<std::string>{"two"});

    ResponseCache rebuilt(config);
    EXPECT_EQ(rebuilt.get("second"), std::optional<std::string>{"two"});

    rebuilt.put("stale", "payload");
    const auto stale_path = cache_dir / "stale.cache";
    std::filesystem::last_write_time(
        stale_path,
        std::filesystem::file_time_type::clock::now() - std::chrono::hours(24)
    );
    ResponseCache expired(config);
    EXPECT_EQ(expired.get("stale"), std::nullopt);

    std::filesystem::remove(stale_path);
    EXPECT_EQ(expired.get("stale"), std::nullopt);
    std::filesystem::remove_all(cache_dir);
}

TEST(Lab7Tests, InteractiveModeAndRunAppHandleErrorsAndFactories) {
    auto route = make_route("train");
    StubRouteService service(
        [&](const std::string& from,
            const std::string& to,
            const std::string& date,
            std::size_t) {
            if (date == "bad") {
                throw ValidationError("Дата должна быть в формате YYYY-MM-DD");
            }
            return from == "Санкт-Петербург" && to == "Псков"
                ? std::vector<Route>{route}
                : std::vector<Route>{};
        }
    );

    AppArgs args;
    std::istringstream input(
        "noop\n"
        "search\nСанкт-Петербург\nПсков\n2026-03-19\n"
        "search\nМосква\nПсков\nbad\n"
        "exit\n"
    );
    std::ostringstream output;
    std::ostringstream error;
    EXPECT_EQ(run_interactive_app(args, service, input, output, error), 0);
    EXPECT_NE(output.str().find("Введите город отправления"), std::string::npos);
    EXPECT_NE(output.str().find("Введите город прибытия"), std::string::npos);
    EXPECT_NE(output.str().find("Неизвестная команда"), std::string::npos);
    EXPECT_NE(output.str().find("Маршрут запроса: Санкт-Петербург -> Псков"), std::string::npos);
    EXPECT_NE(output.str().find("Маршрут: Санкт-Петербург -> Псков"), std::string::npos);
    EXPECT_NE(error.str().find("Дата должна быть в формате YYYY-MM-DD"), std::string::npos);

    std::istringstream blank_city("search\n\n");
    std::ostringstream blank_out;
    std::ostringstream blank_err;
    EXPECT_EQ(run_interactive_app(AppArgs{}, service, blank_city, blank_out, blank_err), 0);
    EXPECT_NE(blank_err.str().find("Значение не может быть пустым"), std::string::npos);

    ScopedEnvVar guard("YANDEX_RASP_API_KEY");
    unsetenv("YANDEX_RASP_API_KEY");
    const char* argv[] = {"app", "--home-city", "Псков"};
    std::istringstream empty_input("exit\n");
    std::ostringstream empty_output;
    std::ostringstream empty_error;
    EXPECT_EQ(
        run_app(3, const_cast<char**>(argv), empty_input, empty_output, empty_error),
        1
    );
    EXPECT_NE(empty_error.str().find("YANDEX_RASP_API_KEY"), std::string::npos);

    setenv("YANDEX_RASP_API_KEY", "key", 1);
    std::istringstream ok_input("exit\n");
    std::ostringstream ok_output;
    std::ostringstream ok_error;
    auto route_service = std::make_shared<StubRouteService>(
        [](const std::string&, const std::string&, const std::string&, std::size_t) {
            return std::vector<Route>{};
        }
    );
    const auto http_factory = []() -> std::shared_ptr<IHttpClient> {
        return std::make_shared<StubHttpClient>(
            [](const std::string&,
               const std::map<std::string, std::string>&,
               const std::map<std::string, std::string>&) {
                return HttpResponse{};
            }
        );
    };
    const auto route_factory =
        [route_service](std::shared_ptr<IHttpClient>,
                        std::shared_ptr<ResponseCache>,
                        const std::string&) {
            return std::static_pointer_cast<IRouteService>(route_service);
        };
    EXPECT_EQ(
        run_app(
            3,
            const_cast<char**>(argv),
            ok_input,
            ok_output,
            ok_error,
            http_factory,
            route_factory
        ),
        0
    );
    EXPECT_TRUE(ok_error.str().empty());

    std::istringstream boom_input("exit\n");
    std::ostringstream boom_output;
    std::ostringstream boom_error;
    EXPECT_EQ(
        run_app(
            3,
            const_cast<char**>(argv),
            boom_input,
            boom_output,
            boom_error,
            []() -> std::shared_ptr<IHttpClient> {
                throw std::runtime_error("boom");
            }
        ),
        2
    );
    EXPECT_NE(boom_error.str().find("boom"), std::string::npos);
}

TEST(Lab7Tests, InteractiveModeSupportsSetCommandsForRouteParameters) {
    std::vector<std::string> requests;
    StubRouteService service(
        [&](const std::string& from,
            const std::string& to,
            const std::string& date,
            std::size_t) {
            requests.push_back(from + "|" + to + "|" + date);
            return std::vector<Route>{};
        }
    );

    AppArgs args;
    args.from_city = "Пхеньян";
    args.to_city = "Тегеран";
    args.date = "2026-05-30";
    std::istringstream input(
        "show\n"
        "search\n"
        "set from Сеул\n"
        "set to Каир\n"
        "set date 2026-06-01\n"
        "search\n"
        "set date 2026-02-29\n"
        "set kind value\n"
        "set from\n"
        "exit\n"
    );
    std::ostringstream output;
    std::ostringstream error;
    EXPECT_EQ(run_interactive_app(args, service, input, output, error), 0);

    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0], "Пхеньян|Тегеран|2026-05-30");
    EXPECT_EQ(requests[1], "Сеул|Каир|2026-06-01");

    EXPECT_NE(output.str().find("Текущие параметры"), std::string::npos);
    EXPECT_NE(output.str().find("from=Сеул"), std::string::npos);
    EXPECT_NE(output.str().find("to=Каир"), std::string::npos);
    EXPECT_NE(output.str().find("date=2026-06-01"), std::string::npos);

    EXPECT_NE(error.str().find("Дата должна быть в формате YYYY-MM-DD"), std::string::npos);
    EXPECT_NE(error.str().find("Неизвестный параметр для set"), std::string::npos);
    EXPECT_NE(error.str().find("Значение не может быть пустым"), std::string::npos);
}

}  // namespace
}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

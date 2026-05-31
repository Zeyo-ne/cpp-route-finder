#pragma once

#include <chrono>
#include <filesystem>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>

// NOLINTBEGIN(readability-identifier-naming)
namespace lab7 {

// кэш хранит ответы API на диске и поднимает поверх них небольшой LRU-индекс:
// так ответы переживают перезапуск программы, но размер каталога остается ограниченным.
class ResponseCache {
public:
    struct Config {
        std::filesystem::path directory{".cache"};  // где лежат файлы кэша
        std::size_t max_entries{256};  // сколько записей разрешаем хранить одновременно
        std::chrono::seconds ttl{std::chrono::hours(6)};  // сколько живет запись до протухания
    };

    explicit ResponseCache(Config config);

    [[nodiscard]] std::optional<std::string> get(const std::string& key);
    void put(const std::string& key, std::string value);
    void prune();

private:
    struct EntryMeta {
        std::string key;
        std::filesystem::path path;
        std::chrono::system_clock::time_point created_at;
    };

    // внутренние методы разбиты по ролям:
    // вычисление пути, проверка срока жизни, восстановление индекса и вытеснение записей.
    [[nodiscard]] std::filesystem::path path_for_key(const std::string& key) const;
    [[nodiscard]] bool is_expired(const EntryMeta& meta) const;
    void touch(const std::string& key);
    void rebuild_index_from_disk();
    void evict_if_needed();
    void remove_entry(const std::string& key);

    Config config_;
    std::list<std::string> lru_;
    std::unordered_map<
        std::string,
        std::pair<EntryMeta, std::list<std::string>::iterator>
    > index_;
};

// ключ кэша строим не из "сырой" строки запроса, а из ее нормализованной формы:
// это избавляет от лишних промахов кэша при одинаковых запросах.
std::string make_cache_key(
    const std::string& prefix,
    const std::string& normalized_request
);

}  // namespace lab7
// NOLINTEND(readability-identifier-naming)

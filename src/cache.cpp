// NOLINTBEGIN(misc-include-cleaner, readability-identifier-naming)
#include "lab7/cache.h"
#include "lab7/errors.h"

#include <chrono>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>

namespace lab7 {
namespace {

// file_time_type и system_clock живут в разных часах,
// поэтому для TTL сначала приводим время файла к системному времени.
std::chrono::system_clock::time_point to_sys_time(
    const std::filesystem::file_time_type& ftp
) {
    using namespace std::chrono;
    const auto now_sys = system_clock::now();
    const auto now_file = std::filesystem::file_time_type::clock::now();
    return now_sys + duration_cast<system_clock::duration>(ftp - now_file);
}

}  // namespace

ResponseCache::ResponseCache(Config config) : config_(config) {
    // при старте кэш не только создает каталог, но и восстанавливает индекс с диска:
    // это важно, потому что сам кэш переживает перезапуск приложения.
    std::filesystem::create_directories(config_.directory);
    rebuild_index_from_disk();
    prune();
}

std::optional<std::string> ResponseCache::get(const std::string& key) {
    const auto it = index_.find(key);
    if (it == index_.end()) {
        return std::nullopt;
    }

    if (is_expired(it->second.first)) {
        remove_entry(key);
        return std::nullopt;
    }

    std::ifstream input(it->second.first.path, std::ios::binary);
    if (!input) {
        remove_entry(key);
        return std::nullopt;
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    touch(key);
    return buffer.str();
}

void ResponseCache::put(const std::string& key, std::string value) {
    const auto path = path_for_key(key);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw AppError("Не удалось записать кэш: " + path.string());
    }

    output << value;
    output.close();

    const EntryMeta meta{key, path, std::chrono::system_clock::now()};
    auto iter = lru_.insert(lru_.begin(), key);

    // если ключ уже был, мы не дублируем запись, а переставляем ее как самую свежую.
    const auto existing = index_.find(key);
    if (existing != index_.end()) {
        lru_.erase(existing->second.second);
    }

    index_[key] = {meta, iter};
    evict_if_needed();
}

void ResponseCache::prune() {
    std::vector<std::string> expired;
    for (const auto& [key, pair] : index_) {
        if (is_expired(pair.first)) {
            expired.push_back(key);
        }
    }

    for (const auto& key : expired) {
        remove_entry(key);
    }

    evict_if_needed();
}

std::filesystem::path ResponseCache::path_for_key(const std::string& key) const {
    return config_.directory / (key + ".cache");
}

bool ResponseCache::is_expired(const EntryMeta& meta) const {
    return std::chrono::system_clock::now() - meta.created_at > config_.ttl;
}

void ResponseCache::touch(const std::string& key) {
    auto it = index_.find(key);
    if (it == index_.end()) {
        return;
    }

    lru_.erase(it->second.second);
    it->second.second = lru_.insert(lru_.begin(), key);
}

void ResponseCache::rebuild_index_from_disk() {
    index_.clear();
    lru_.clear();

    for (const auto& entry : std::filesystem::directory_iterator(config_.directory)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        if (entry.path().extension() != ".cache") {
            continue;
        }

        const auto key = entry.path().stem().string();
        const auto created_at = to_sys_time(
            std::filesystem::last_write_time(entry.path())
        );
        auto iter = lru_.insert(lru_.end(), key);
        index_[key] = {EntryMeta{key, entry.path(), created_at}, iter};
    }
}

void ResponseCache::evict_if_needed() {
    // вытесняем записи с хвоста LRU-списка:
    // именно там лежат элементы, к которым дольше всего не обращались.
    while (index_.size() > config_.max_entries && !lru_.empty()) {
        remove_entry(lru_.back());
    }
}

void ResponseCache::remove_entry(const std::string& key) {
    const auto it = index_.find(key);
    if (it == index_.end()) {
        return;
    }

    std::error_code ec;
    std::filesystem::remove(it->second.first.path, ec);
    lru_.erase(it->second.second);
    index_.erase(it);
}

std::string make_cache_key(
    const std::string& prefix,
    const std::string& normalized_request
) {
    const auto hash = std::hash<std::string>{}(normalized_request);
    return prefix + "_" + std::to_string(hash);
}

}  // namespace lab7
// NOLINTEND(misc-include-cleaner, readability-identifier-naming)

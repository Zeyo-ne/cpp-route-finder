# Route Finder

Консольное приложение на C++ для поиска маршрутов между городами через API Яндекс Расписаний с локальным кэшированием и обработкой сетевых ошибок.

## Что реализовано

- Поиск прямых маршрутов и маршрутов с одной пересадкой.
- Интерактивный режим с несколькими запросами за один запуск.
- CLI-режим с параметрами города отправления, города назначения и даты.
- Клиент Яндекс Расписаний на `cpr`.
- JSON-парсинг через `nlohmann/json`.
- Файловый кэш с TTL, ограничением размера и LRU-вытеснением.
- Тесты с моками сетевого слоя через GoogleTest/GoogleMock.

## Технические акценты

Проект показывает работу с внешним API как с ненадежной зависимостью: отдельные слои HTTP, JSON, кэша, каталога станций и route-service, плюс сценарии для ошибок сети, некорректного JSON и фильтрации неподходящих маршрутов.

## Структура

- `include/lab7/` - публичные заголовки модулей.
- `src/` - CLI, HTTP-клиент, кэш, маршрутизация и утилиты времени.
- `tests/main_tests.cpp` - интеграционные модульные сценарии с моками.
- `tests/coverage.cmake` - генерация покрытия.

## Зависимости

- C++23 compiler.
- CMake 3.20+.
- `cpr` 1.11+.
- `nlohmann_json`.
- GoogleTest/GoogleMock.

`cpr` может быть загружен через CMake FetchContent, а `nlohmann_json` и GTest ожидаются как установленные CMake packages.

## Сборка

```bash
cmake -S . -B build -DCPR_USE_SYSTEM_CURL=ON
cmake --build build
```

## Запуск

```bash
export YANDEX_RASP_API_KEY=<your_api_key>
./build/labwork7 --from-city "Санкт-Петербург" --to-city "Псков" --date 2026-03-25
```

Без параметров приложение запросит недостающие значения в интерактивном режиме.

## Тесты

```bash
ctest --test-dir build --output-on-failure
```

Покрытие:

```bash
cmake -S . -B build-coverage -DWITH_COVERAGE=ON -DCPR_USE_SYSTEM_CURL=ON
cmake --build build-coverage --target coverage
cmake --build build-coverage --target coverage_quality
```

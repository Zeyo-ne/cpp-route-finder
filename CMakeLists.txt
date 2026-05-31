cmake_minimum_required(VERSION 3.20)

project(
    labwork7
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LAB7_FETCH_MISSING_DEPS "Fetch missing third-party dependencies during configure" ON)

find_package(cpr CONFIG QUIET)
if(NOT cpr_FOUND)
    if(NOT LAB7_FETCH_MISSING_DEPS)
        message(FATAL_ERROR "Could not find cpr and LAB7_FETCH_MISSING_DEPS is OFF")
    endif()

    include(FetchContent)

    set(CPR_USE_SYSTEM_CURL "${CPR_USE_SYSTEM_CURL}" CACHE BOOL "Use system libcurl for cpr" FORCE)
    set(CPR_BUILD_TESTS OFF CACHE BOOL "Disable cpr tests" FORCE)
    set(CPR_BUILD_TESTS_SSL OFF CACHE BOOL "Disable cpr SSL tests" FORCE)

    FetchContent_Declare(
        cpr
        GIT_REPOSITORY https://github.com/libcpr/cpr.git
        GIT_TAG 1.11.2
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(cpr)
endif()

find_package(nlohmann_json CONFIG REQUIRED)
find_package(GTest REQUIRED)

# основная библиотека собирает прикладную логику по слоям:
# слой CLI, кэш, HTTP, JSON, каталог станций, поиск маршрутов и утилиты времени.
add_library(labwork7_core
    src/app.cpp
    src/cache.cpp
    src/http.cpp
    src/json_utils.cpp
    src/route_service.cpp
    src/stations_catalog.cpp
    src/time_utils.cpp
    src/yandex_rasp_client.cpp
)

target_include_directories(labwork7_core PUBLIC include)

target_link_libraries(labwork7_core
    PUBLIC
        cpr::cpr
        nlohmann_json::nlohmann_json
)

target_compile_options(labwork7_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror>
)

add_executable(labwork7 src/main.cpp)
target_link_libraries(labwork7 PRIVATE labwork7_core)
target_compile_options(labwork7 PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror>
)

enable_testing()

# тестовый бинарник оставлен единым: так проще гонять интеграционные сценарии
# и проверять связку модулей, а не отдельные функции в вакууме.
add_executable(labwork7_tests tests/main_tests.cpp)


target_link_libraries(labwork7_tests
    PRIVATE
        labwork7_core
        GTest::gtest
        GTest::gmock
        GTest::gtest_main
)

target_compile_options(labwork7_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror>
)

target_compile_definitions(labwork7_tests PRIVATE
    LAB7_APP_PATH="$<TARGET_FILE:labwork7>"
)

include(GoogleTest)
gtest_discover_tests(labwork7_tests)

include(tests/coverage.cmake)

if(WITH_COVERAGE)
    add_custom_target(coverage_quality
        COMMENT "Generating quality-focused coverage report..."
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure || true
        COMMAND gcovr -r "${CMAKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}"
            --exclude "${CMAKE_BINARY_DIR}"
            --exclude ".*/tests/.*"
            --txt "${CMAKE_BINARY_DIR}/coverage-quality.txt"
            --json-summary "${CMAKE_BINARY_DIR}/coverage-quality.json"
            --html-self-contained
            --html-theme green
            --html-details "${CMAKE_BINARY_DIR}/coverage-quality.html"
            --exclude-throw-branches
            --exclude-unreachable-branches
            --gcov-delete
        COMMAND ${CMAKE_COMMAND} -E cmake_echo_color --cyan
            "Quality-focused coverage report was saved at ${CMAKE_BINARY_DIR}/coverage-quality.html"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
        VERBATIM
    )
endif()

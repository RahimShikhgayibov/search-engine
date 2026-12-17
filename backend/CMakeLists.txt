cmake_minimum_required(VERSION 3.25)

project(search_engine
    DESCRIPTION "Personal search engine: indexing, ranking and fuzzy search from scratch"
    LANGUAGES CXX)

# ── Language ────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)  # standard C++, no GNU extensions
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # for editors and clang-tidy

option(SEARCH_BUILD_TESTS "Build the unit tests" ON)
option(SEARCH_SANITIZE "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(SEARCH_TSAN "Build with ThreadSanitizer (finds data races between threads)" OFF)

# Strict warnings, treated as errors: small mistakes (narrowing conversions,
# shadowed names, unused values) stop the build instead of hiding.
set(SEARCH_WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)

# Sanitizers add run-time checks: reading freed memory, buffer overflows,
# signed overflow... A test that hits one of these fails instead of passing
# by luck. CI always runs the tests this way.
if(SEARCH_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# ThreadSanitizer can't be combined with AddressSanitizer: a separate build.
if(SEARCH_TSAN)
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()

# ── Dependencies ────────────────────────────────────────────────────────────
# utf8proc: small, well-known C library for Unicode (decoding, categories,
# normalization). Installed from the system package manager.
find_package(PkgConfig REQUIRED)
pkg_check_modules(UTF8PROC REQUIRED IMPORTED_TARGET libutf8proc)
# Poppler: reads the text out of PDF files.
pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-cpp)
# nlohmann/json: reading and writing JSON (storage on disk, later the API).
find_package(nlohmann_json 3 REQUIRED)
# Threads: the background indexing thread.
find_package(Threads REQUIRED)
# libcurl: downloads web pages (crawler). gumbo: parses HTML like a browser.
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
pkg_check_modules(GUMBO REQUIRED IMPORTED_TARGET gumbo)
# cpp-httplib: the HTTP server (API, and a local test site for the crawler).
pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)

# ── Core library: the search engine itself ──────────────────────────────────
add_library(search_core
    src/text/normalizer.cpp
    src/text/tokenizer.cpp
    src/text/unicode.cpp
    src/text/english_stemmer.cpp
    src/text/azerbaijani_stemmer.cpp
    src/text/stemming.cpp
    src/ingest/document.cpp
    src/ingest/markdown.cpp
    src/ingest/pdf.cpp
    src/index/inverted_index.cpp
    src/ranking/bm25.cpp
    src/engine/engine.cpp
    src/engine/highlighting.cpp
    src/engine/query.cpp
    src/fuzzy/levenshtein.cpp
    src/fuzzy/vocabulary.cpp
    src/crawl/url.cpp
    src/crawl/robots.cpp
    src/crawl/html.cpp
    src/crawl/fetch.cpp
    src/crawl/crawler.cpp
    src/watch/folder_scan.cpp
    src/watch/folder_watcher.cpp
)
target_include_directories(search_core PUBLIC include PRIVATE src)
target_link_libraries(search_core PRIVATE PkgConfig::UTF8PROC PkgConfig::POPPLER PkgConfig::CURL PkgConfig::GUMBO nlohmann_json::nlohmann_json PUBLIC Threads::Threads)
target_compile_options(search_core PRIVATE ${SEARCH_WARNINGS})

# ── HTTP API and the server program ──────────────────────────────────────────
add_library(search_api
    src/api/server.cpp
    src/api/json.cpp
)
target_include_directories(search_api PUBLIC include PRIVATE src)
target_link_libraries(search_api PUBLIC search_core PkgConfig::HTTPLIB nlohmann_json::nlohmann_json)
target_compile_options(search_api PRIVATE ${SEARCH_WARNINGS})

add_executable(search-server src/api/main.cpp)
target_link_libraries(search-server PRIVATE search_api)
target_compile_options(search-server PRIVATE ${SEARCH_WARNINGS})

# ── Tests ───────────────────────────────────────────────────────────────────
if(SEARCH_BUILD_TESTS)
    enable_testing()
    find_package(GTest REQUIRED)

    add_executable(search_core_tests
        tests/text/normalizer_test.cpp
        tests/text/tokenizer_test.cpp
        tests/text/unicode_test.cpp
        tests/text/english_stemmer_test.cpp
        tests/text/stemming_test.cpp
        tests/text/azerbaijani_stemmer_test.cpp
        tests/ingest/ingest_test.cpp
        tests/index/inverted_index_test.cpp
        tests/ranking/bm25_test.cpp
        tests/engine/highlighting_test.cpp
        tests/engine/query_test.cpp
        tests/engine/engine_test.cpp
        tests/engine/live_folder_test.cpp
        tests/fuzzy/fuzzy_test.cpp
        tests/crawl/crawl_units_test.cpp
        tests/crawl/crawler_test.cpp
        tests/api/api_test.cpp
        tests/watch/folder_scan_test.cpp
        tests/watch/folder_watcher_test.cpp
    )
    target_link_libraries(search_core_tests PRIVATE search_core search_api GTest::gtest_main PkgConfig::HTTPLIB)
    target_compile_options(search_core_tests PRIVATE ${SEARCH_WARNINGS})
    # Where tests find their data files (e.g. the Snowball word list).
    target_compile_definitions(search_core_tests PRIVATE SEARCH_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")

    include(GoogleTest)
    gtest_discover_tests(search_core_tests)
endif()

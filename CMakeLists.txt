cmake_minimum_required(VERSION 3.24)
project(SmartNotes VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

find_package(nlohmann_json 3.11.3 EXACT CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_library(smartnotes_core STATIC
    src/Note.cpp
    src/NoteService.cpp
    src/FileNoteRepository.cpp
    src/TextProcessor.cpp
    src/TfIdfSearchEngine.cpp
)
target_include_directories(smartnotes_core PUBLIC include)
target_link_libraries(smartnotes_core PRIVATE nlohmann_json::nlohmann_json)

add_executable(SmartNotes main.cpp src/ConsoleUI.cpp)
target_link_libraries(SmartNotes PRIVATE smartnotes_core)

function(ConfigureTarget iTarget)
    if(MSVC)
        target_compile_options(${iTarget} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${iTarget} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${iTarget} PRIVATE -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8)
    endif()
    if(MINGW)
        target_link_options(${iTarget} PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endfunction()

ConfigureTarget(smartnotes_core)
ConfigureTarget(SmartNotes)

include(CTest)
if(BUILD_TESTING)
    find_package(GTest 1.17.0 EXACT CONFIG QUIET)
    if(NOT GTest_FOUND)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_Declare(googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
            URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(SmartNotesTests
        tests/TextProcessorTests.cpp
        tests/TfIdfSearchEngineTests.cpp
        tests/NoteServiceTests.cpp
        tests/FileNoteRepositoryTests.cpp
        tests/ConsoleUITests.cpp
        src/ConsoleUI.cpp
    )
    target_link_libraries(SmartNotesTests PRIVATE smartnotes_core GTest::gtest_main nlohmann_json::nlohmann_json)
    ConfigureTarget(SmartNotesTests)
    include(GoogleTest)
    gtest_discover_tests(SmartNotesTests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 20)
endif()

cmake_minimum_required(VERSION 3.24)
project(SmartNotes VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(nlohmann_json 3.11.3 EXACT CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_executable(SmartNotes
    main.cpp
    src/Note.cpp
    src/NoteService.cpp
    src/FileNoteRepository.cpp
    src/TextProcessor.cpp
    src/TfIdfSearchEngine.cpp
    src/ConsoleUI.cpp
)
target_include_directories(SmartNotes PRIVATE include)
target_link_libraries(SmartNotes PRIVATE nlohmann_json::nlohmann_json)
if(MSVC)
    target_compile_options(SmartNotes PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(SmartNotes PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(SmartNotes PRIVATE -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8)
    if(MINGW)
        target_link_options(SmartNotes PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

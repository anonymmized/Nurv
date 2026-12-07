
cmake_minimum_required(VERSION 3.20)

project(Nurv VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(nurv_core STATIC
    src/app.cpp
    src/parse_cmd_line.cpp
    src/scanner.cpp
    src/saver.cpp
    src/search.cpp
    src/stats.cpp
)

target_include_directories(nurv_core PUBLIC src)

target_link_libraries(nurv_core PUBLIC
    Threads::Threads
    nlohmann_json::nlohmann_json
)

add_executable(nurv src/main.cpp)

target_link_libraries(nurv PRIVATE nurv_core)

function(enable_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endfunction()

enable_warnings(nurv_core)
enable_warnings(nurv)

include(CTest)

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    add_executable(unit_search tests/unit_search.cpp)

    target_link_libraries(unit_search PRIVATE nurv_core)

    enable_warnings(unit_search)

    add_test(
        NAME unit_search
        COMMAND unit_search
    )

    add_test(
        NAME integration
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.py
                $<TARGET_FILE:nurv>
    )

    add_test(
        NAME stress
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/stress.py
                $<TARGET_FILE:nurv>
    )
endif()

install(TARGETS nurv RUNTIME DESTINATION bin)


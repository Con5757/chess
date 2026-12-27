cmake_minimum_required(VERSION 3.20)

project(chessEngine VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

function(enable_project_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wstrict-prototypes
        )
    endif()
endfunction()

add_library(chessEngine STATIC
    src/core/position.c
    src/attacks/attacks.c
)

target_include_directories(chessEngine
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/attacks"
)

enable_project_warnings(chessEngine)

include(CTest)

if(BUILD_TESTING)

    add_executable(chessTests
        tests/positionTests.c
    )

    target_link_libraries(chessTests PRIVATE chessEngine)

    enable_project_warnings(chessTests)

    add_test(NAME positionTests COMMAND chessTests)

endif()
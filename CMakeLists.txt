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
    src/core/move.c
    src/attacks/attacks.c
    src/movegen/movegen.c
    src/makemove/makemove.c
    src/perft/perft.c
    src/evaluation/evaluation.c
    src/search/search.c
    src/search/staticExchangeEvaluation.c
    src/search/transpositionTable.c
)

target_include_directories(chessEngine
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/attacks"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/movegen"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/makemove"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/perft"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/evaluation"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/search"
)

enable_project_warnings(chessEngine)
add_executable(chessApp
    src/main.c
    src/uci/uci.c
)

target_link_libraries(chessApp PRIVATE chessEngine)
enable_project_warnings(chessApp)

set_target_properties(chessApp PROPERTIES
    OUTPUT_NAME chess
)

include(CTest)

if(BUILD_TESTING)

    add_executable(positionTests
        tests/positionTests.c
    )

    target_link_libraries(positionTests PRIVATE chessEngine)
    enable_project_warnings(positionTests)
    add_test(NAME positionTests COMMAND positionTests)


    add_executable(attackTests
        tests/attackTests.c
    )

    target_link_libraries(attackTests PRIVATE chessEngine)
    enable_project_warnings(attackTests)
    add_test(NAME attackTests COMMAND attackTests)


    add_executable(moveTests
        tests/moveTests.c
    )

    target_link_libraries(moveTests PRIVATE chessEngine)
    enable_project_warnings(moveTests)
    add_test(NAME moveTests COMMAND moveTests)


    add_executable(movegenTests
        tests/movegenTests.c
    )

    target_link_libraries(movegenTests PRIVATE chessEngine)
    enable_project_warnings(movegenTests)
    add_test(NAME movegenTests COMMAND movegenTests)

    add_executable(makemoveTests
        tests/makemoveTests.c
    )

    target_link_libraries(makemoveTests PRIVATE chessEngine)
    enable_project_warnings(makemoveTests)
    add_test(NAME makemoveTests COMMAND makemoveTests)

    add_executable(legalMoveTests
        tests/legalMoveTests.c
    )

    target_link_libraries(legalMoveTests PRIVATE chessEngine)
    enable_project_warnings(legalMoveTests)
    add_test(NAME legalMoveTests COMMAND legalMoveTests)

    add_executable(perftTests
        tests/perftTests.c
    )

    target_link_libraries(perftTests PRIVATE chessEngine)
    enable_project_warnings(perftTests)
    add_test(NAME perftTests COMMAND perftTests)

    add_executable(evaluationTests
        tests/evaluationTests.c
    )

    target_link_libraries(evaluationTests PRIVATE chessEngine)
    enable_project_warnings(evaluationTests)
    add_test(NAME evaluationTests COMMAND evaluationTests)


    add_executable(searchTests
        tests/searchTests.c
    )

    target_link_libraries(searchTests PRIVATE chessEngine)
    enable_project_warnings(searchTests)
    add_test(NAME searchTests COMMAND searchTests)

    add_executable(staticExchangeEvaluationTests
        tests/staticExchangeEvaluationTests.c
    )

    target_link_libraries(staticExchangeEvaluationTests PRIVATE chessEngine)
    enable_project_warnings(staticExchangeEvaluationTests)
    add_test(
        NAME staticExchangeEvaluationTests
        COMMAND staticExchangeEvaluationTests
    )

endif()
cmake_minimum_required(VERSION 3.20)

project(MatchLab
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(matchlab_core
    src/Match.cpp
    src/Team.cpp
    src/League.cpp
    src/CsvMatchReader.cpp
    src/GoalExpectationModel.cpp
    src/PoissonOutcomeModel.cpp
    src/ChronologicalEvaluator.cpp
)

target_include_directories(matchlab_core PUBLIC include)

add_executable(matchlab_evaluate apps/evaluate_main.cpp)
target_link_libraries(matchlab_evaluate PRIVATE matchlab_core)

add_executable(matchlab_predict apps/predict_main.cpp)
target_link_libraries(matchlab_predict PRIVATE matchlab_core)

include(CTest)

if(BUILD_TESTING)
    add_executable(matchlab_tests tests/LeagueTests.cpp)
    target_link_libraries(matchlab_tests PRIVATE matchlab_core)
    target_compile_definitions(matchlab_tests PRIVATE
        MATCHLAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    add_test(NAME matchlab_tests COMMAND matchlab_tests)
    add_test(NAME matchlab_predict_smoke
        COMMAND matchlab_predict
            "${CMAKE_CURRENT_SOURCE_DIR}/data/epl_2024-25.csv"
            "Arsenal FC" "Liverpool FC" 1790000000
    )
    set_tests_properties(matchlab_predict_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "expected_goals"
    )
endif()

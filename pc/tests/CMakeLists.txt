# Builds the rules of the PC version without Unreal, and checks them against the JavaScript. See README.md.
cmake_minimum_required(VERSION 3.24)
project(KombatRulesTests LANGUAGES CXX)

option(SANITIZE "Look for memory errors and undefined behaviour while the tests run" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /WX /permissive- /utf-8 /fp:precise)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -ffp-contract=off)
endif()
if(SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -g)
    add_link_options(-fsanitize=address,undefined)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_compile_options(-Wno-array-bounds -Wno-stringop-overread) # g++ 13 sees faults in lists of one entry that are not there. The sanitizer itself finds the real ones
    endif()
endif()

set(RULES ${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Source/KombatRules)
file(GLOB_RECURSE RULE_SOURCES CONFIGURE_DEPENDS ${RULES}/Private/*.cpp)
list(FILTER RULE_SOURCES EXCLUDE REGEX "KombatRulesModule.cpp$") # only for Unreal

add_library(KombatRules STATIC ${RULE_SOURCES})
target_include_directories(KombatRules PUBLIC ${RULES}/Public PRIVATE ${RULES}/Private)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS *.cpp)
list(FILTER TEST_SOURCES EXCLUDE REGEX "(Campaigns|Skirmishes|DistrictBattles).cpp$") # programs of their own
add_executable(kombat-tests ${TEST_SOURCES})
target_include_directories(kombat-tests PRIVATE ${RULES}/Private) # the tests also look inside
target_link_libraries(kombat-tests PRIVATE KombatRules)
target_compile_definitions(kombat-tests PRIVATE
    MAP_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Content/MapData"
    RECORD_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/records")

add_executable(kombat-campaigns Campaigns.cpp Maps.cpp)
target_link_libraries(kombat-campaigns PRIVATE KombatRules)
target_compile_definitions(kombat-campaigns PRIVATE MAP_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Content/MapData")

add_executable(kombat-missions Skirmishes.cpp Players.cpp Maps.cpp)
target_include_directories(kombat-missions PRIVATE ${RULES}/Private)
target_link_libraries(kombat-missions PRIVATE KombatRules)
target_compile_definitions(kombat-missions PRIVATE MAP_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Content/MapData")

add_executable(kombat-district DistrictCampaigns.cpp DistrictPlayers.cpp PaperBattle.cpp RealBattle.cpp Players.cpp Maps.cpp)
target_include_directories(kombat-district PRIVATE ${RULES}/Private)
target_link_libraries(kombat-district PRIVATE KombatRules)
target_compile_definitions(kombat-district PRIVATE MAP_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Content/MapData")

add_executable(kombat-battles DistrictBattles.cpp DistrictPlayers.cpp RealBattle.cpp PaperBattle.cpp Players.cpp Maps.cpp)
target_include_directories(kombat-battles PRIVATE ${RULES}/Private)
target_link_libraries(kombat-battles PRIVATE KombatRules)
target_compile_definitions(kombat-battles PRIVATE MAP_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/../KombatWar/Content/MapData")

enable_testing()
add_test(NAME rules COMMAND kombat-tests)

# Tests for the shared and game libraries. See TESTING.md.
include(FetchContent)

find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
  FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.8.1 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

add_subdirectory(support)

add_executable(test_game
  support/catch/Main.cpp
)
target_link_libraries(test_game PRIVATE test_support Catch2::Catch2)


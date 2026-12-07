# INTERFACE so ServerGlobals.cpp is compiled into each test executable itself;
# a static library would be linked before libgame and its symbols dropped.
add_library(test_support INTERFACE)
# game sets this for its own sources only, and it changes the size of dtPolyRef in the Detour
# headers game includes. Tests that include them must see the same size.
target_compile_definitions(test_support INTERFACE DT_POLYREF64)
target_sources(test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/world/ServerGlobals.cpp)
target_include_directories(test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
# Detour: game links it PRIVATE, but MoveMap.h (needed to switch mmaps off) includes its headers.
target_link_libraries(test_support INTERFACE game shared Detour)

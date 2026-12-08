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
  framework/GameSystem/GridTest.cpp
  framework/GameSystem/NGridTest.cpp
  framework/GameSystem/TypeContainerTest.cpp
  framework/Utilities/EventProcessorTest.cpp
  framework/Utilities/LinkedListTest.cpp
  framework/Utilities/LinkedReference/RefManagerTest.cpp
  game/AI/ScriptDevAI/scripts/eastern_kingdoms/molten_core/boss_lucifron_test.cpp
  game/Combat/CombatManagerTest.cpp
  game/Combat/HostileRefManagerTest.cpp
  game/Combat/ThreatManagerTest.cpp
  game/Entities/ObjectTest.cpp
  game/Entities/ObjectGuidTest.cpp
  game/Entities/StatSystemTest.cpp
  game/Entities/UnitTest.cpp
  game/Globals/SharedDefinesTest.cpp
  game/Maps/GridDefinesTest.cpp
  game/Maps/MapTest.cpp
  game/MotionGenerators/TargetedMovementGeneratorTest.cpp
  game/Server/DBCStructureTest.cpp
  game/Server/OpcodesTest.cpp
  game/Server/WorldSessionTest.cpp
  game/Spells/SpellAurasTest.cpp
  game/Spells/SpellMgrTest.cpp
  game/Tools/FormulasTest.cpp
  shared/Auth/BigNumberTest.cpp
  shared/Auth/base32Test.cpp
  shared/Auth/CryptoHashTest.cpp
  shared/Auth/HMACSHA1Test.cpp
  shared/Auth/SRP6Test.cpp
  shared/Config/ConfigTest.cpp
  shared/Util/ByteBufferTest.cpp
  shared/Util/ByteConverterTest.cpp
  shared/Util/ProducerConsumerQueueTest.cpp
  shared/Util/TimerTest.cpp
  shared/Util/UniqueTrackablePtrTest.cpp
  shared/Util/UtilTest.cpp
  support/catch/Main.cpp
)
target_link_libraries(test_game PRIVATE test_support Catch2::Catch2)

include(Catch)
# On Windows the MySQL and OpenSSL DLLs sit in dep/lib, not next to the executable.
catch_discover_tests(test_game ADD_TAGS_AS_LABELS DL_PATHS "${CMAKE_SOURCE_DIR}/dep/lib/${DEP_ARCH}_release")

if(COVERAGE)
  # Runs every test once in one process, then writes an HTML report of the game, shared and
  # framework code the tests reached. Third-party code and the tests themselves are left out.
  set(COVERAGE_DIR ${CMAKE_BINARY_DIR}/coverage)
  # A character that cannot be in a file name stands for the path separator, so the pattern
  # works with "/" and "\" and needs no backslash, which CMake would read as an escape.
  set(COVERAGE_IGNORE "(^|[^A-Za-z0-9_.-])(dep|_deps|tests)[^A-Za-z0-9_.-]")
  add_custom_target(coverage
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${COVERAGE_DIR}
    COMMAND ${CMAKE_COMMAND} -E env --modify PATH=path_list_prepend:${CMAKE_SOURCE_DIR}/dep/lib/${DEP_ARCH}_release
            LLVM_PROFILE_FILE=${COVERAGE_DIR}/test_game.profraw $<TARGET_FILE:test_game> --allow-running-no-tests
    COMMAND ${LLVM_PROFDATA} merge -sparse ${COVERAGE_DIR}/test_game.profraw -o ${COVERAGE_DIR}/test_game.profdata
    COMMAND ${LLVM_COV} show $<TARGET_FILE:test_game> -instr-profile=${COVERAGE_DIR}/test_game.profdata
            -format=html -output-dir=${COVERAGE_DIR}/html -show-line-counts-or-regions
            -ignore-filename-regex=${COVERAGE_IGNORE}
    COMMAND ${LLVM_COV} report $<TARGET_FILE:test_game> -instr-profile=${COVERAGE_DIR}/test_game.profdata
            -ignore-filename-regex=${COVERAGE_IGNORE} -summary-only
    COMMAND ${CMAKE_COMMAND} -E echo "Coverage report: ${COVERAGE_DIR}/html/index.html"
    DEPENDS test_game
    VERBATIM)
endif()

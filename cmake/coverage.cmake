# Clang source-based coverage for the test run. Instruments every target, so it must be
# included before add_subdirectory(src). The report target lives in tests/.
if(NOT COVERAGE)
  return()
endif()

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "COVERAGE needs Clang or clang-cl, found ${CMAKE_CXX_COMPILER_ID}")
endif()
if(CMAKE_VERSION VERSION_LESS 3.25)
  message(FATAL_ERROR "COVERAGE needs CMake 3.25 or newer")
endif()
if(NOT BUILD_TESTS)
  message(FATAL_ERROR "COVERAGE needs BUILD_TESTS=ON")
endif()

add_compile_options(-fprofile-instr-generate -fcoverage-mapping)

if(MSVC)
  # CMake links with lld-link or link.exe directly, which does not add the profile runtime the
  # way the clang driver does.
  execute_process(COMMAND ${CMAKE_CXX_COMPILER} /clang:-print-resource-dir
    OUTPUT_VARIABLE CLANG_RESOURCE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
  find_library(CLANG_PROFILE_RUNTIME NAMES clang_rt.profile-x86_64 clang_rt.profile
    HINTS "${CLANG_RESOURCE_DIR}/lib/windows" "${CLANG_RESOURCE_DIR}/lib/x86_64-pc-windows-msvc" REQUIRED)
  link_libraries(${CLANG_PROFILE_RUNTIME})
else()
  add_link_options(-fprofile-instr-generate)
endif()

get_filename_component(LLVM_BIN_DIR ${CMAKE_CXX_COMPILER} DIRECTORY)
find_program(LLVM_PROFDATA llvm-profdata HINTS ${LLVM_BIN_DIR} REQUIRED)
find_program(LLVM_COV llvm-cov HINTS ${LLVM_BIN_DIR} REQUIRED)

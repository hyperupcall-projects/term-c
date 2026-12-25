cmake_minimum_required(VERSION 3.15)
project(termc VERSION 0.1.0 LANGUAGES C
  DESCRIPTION "Terminal string styling, measuring, slicing and wrapping"
  HOMEPAGE_URL "https://github.com/hyperupcall-projects/term-c")

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(termc_top_level ON)
else()
  set(termc_top_level OFF)
endif()
option(BUILD_SHARED_LIBS "Build a shared library" OFF)
option(TERMC_BUILD_CLI "Build the strip-ansi program" ${termc_top_level})
option(TERMC_BUILD_TESTS "Build the tests" ${termc_top_level})
option(TERMC_INSTALL "Generate install rules" ${termc_top_level})

include(GNUInstallDirs)

add_library(termc
  src/ansi.c src/detect.c src/regex.c src/slice.c
  src/style.c src/unicode.c src/util.c src/wrap.c)
add_library(termc::termc ALIAS termc)
target_include_directories(termc PUBLIC
  "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_compile_definitions(termc PRIVATE TERMC_BUILDING)
set_target_properties(termc PROPERTIES
  C_STANDARD 99
  C_VISIBILITY_PRESET hidden
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR})
get_target_property(termc_type termc TYPE)
set(termc_pc_cflags "")
if(termc_type STREQUAL "SHARED_LIBRARY")
  target_compile_definitions(termc PUBLIC TERMC_SHARED)
  set(termc_pc_cflags "-DTERMC_SHARED")
endif()

if(termc_top_level)
  # Lets the programs find the DLL on Windows.
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
  set_target_properties(termc PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
  if(MSVC)
    target_compile_options(termc PRIVATE /W3)
    target_compile_definitions(termc PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(termc PRIVATE -Wall -Wextra)
  endif()
endif()

if(TERMC_BUILD_CLI)
  add_executable(strip-ansi cli/strip-ansi.c)
  set_target_properties(strip-ansi PROPERTIES C_STANDARD 99)
  target_link_libraries(strip-ansi PRIVATE termc)
endif()

if(TERMC_BUILD_TESTS)
  enable_testing()
  set(cases "${PROJECT_SOURCE_DIR}/tests/parity/cases.txt")
  set(tests termc parity)
  if(NOT WIN32) # needs <regex.h>
    list(APPEND tests regex)
  endif()
  foreach(name IN LISTS tests)
    add_executable(test_${name} tests/test_${name}.c)
    target_link_libraries(test_${name} PRIVATE termc)
    if(MSVC)
      target_compile_definitions(test_${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME ${name} COMMAND test_${name} "${cases}")
  endforeach()
  if(NOT WIN32)
    add_test(NAME regex_utf8 COMMAND test_regex "${cases}" C.UTF-8)
    add_test(NAME regex_en_us COMMAND test_regex "${cases}" en_US.UTF-8)
    set_tests_properties(regex_utf8 regex_en_us PROPERTIES SKIP_RETURN_CODE 77)
  endif()
endif()

if(TERMC_INSTALL)
  include(CMakePackageConfigHelpers)
  set(termc_cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/termc")
  install(TARGETS termc EXPORT termc-targets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  if(TERMC_BUILD_CLI)
    install(TARGETS strip-ansi RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  endif()
  install(FILES include/termc.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  # The exported targets have no dependencies, so they can be the config file.
  install(EXPORT termc-targets NAMESPACE termc:: FILE termc-config.cmake
    DESTINATION "${termc_cmake_dir}")
  write_basic_package_version_file(termc-config-version.cmake COMPATIBILITY SameMinorVersion)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/termc-config-version.cmake"
    DESTINATION "${termc_cmake_dir}")

  # Variables for termc.pc.in
  set(prefix "${CMAKE_INSTALL_PREFIX}")
  if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
    set(libdir "${CMAKE_INSTALL_LIBDIR}")
  else()
    set(libdir "\${prefix}/${CMAKE_INSTALL_LIBDIR}")
  endif()
  if(IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}")
    set(includedir "${CMAKE_INSTALL_INCLUDEDIR}")
  else()
    set(includedir "\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  set(version "${PROJECT_VERSION}")
  set(cflags "${termc_pc_cflags}")
  configure_file(termc.pc.in termc.pc @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/termc.pc"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
endif()

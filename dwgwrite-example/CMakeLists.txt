cmake_minimum_required(VERSION 3.16)
project(dwgwrite_example C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Where is libredwg?
#
# Pass -DLIBREDWG_ROOT=<dir>, where <dir> is either
#   * an installed prefix:                <dir>/include/dwg.h
#                                         <dir>/lib/libredwg.{lib,so,a}
#   * a CMake build dir of its source:    <dir>/libredwg.dll <dir>/libredwg.lib
#                                         (or <dir>/Debug/, <dir>/Release/)
# Default: the libredwg source tree next to this directory, using the build
# dir that build.ps1 creates.
#
# NOTE: the example must use the same run-time library as libredwg
#       (both /MD Release, or both /MDd Debug), otherwise the UCRT heaps
#       differ and freeing a Dwg_Data allocated inside the DLL crashes.
# ---------------------------------------------------------------------------
if(NOT LIBREDWG_ROOT)
  set(LIBREDWG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.build-ninja")
endif()

find_path(LIBREDWG_INCLUDE_DIR
  NAMES dwg.h dwg_api.h
  HINTS "${LIBREDWG_ROOT}/include" "${LIBREDWG_ROOT}/../include"
  NO_DEFAULT_PATH)
if(NOT LIBREDWG_INCLUDE_DIR)
  message(FATAL_ERROR "dwg.h/dwg_api.h not found below ${LIBREDWG_ROOT}; "
                      "pass -DLIBREDWG_ROOT=<libredwg prefix or build dir>")
endif()

find_library(LIBREDWG_LIBRARY
  NAMES redwg libredwg
  HINTS "${LIBREDWG_ROOT}" "${LIBREDWG_ROOT}/lib"
        "${LIBREDWG_ROOT}/Debug" "${LIBREDWG_ROOT}/Release"
  NO_DEFAULT_PATH)
if(NOT LIBREDWG_LIBRARY)
  message(FATAL_ERROR "the libredwg library not found below ${LIBREDWG_ROOT}; "
                      "pass -DLIBREDWG_ROOT=<libredwg prefix or build dir>")
endif()

message(STATUS "libredwg headers: ${LIBREDWG_INCLUDE_DIR}")
message(STATUS "libredwg library: ${LIBREDWG_LIBRARY}")

set(DWG_EXAMPLES dwgwrite_example dwgrewrite_example)

# The DLL has to sit next to the .exe when running it.
if(WIN32)
  file(GLOB _libredwg_dlls
    "${LIBREDWG_ROOT}/libredwg.dll"
    "${LIBREDWG_ROOT}/bin/libredwg.dll"
    "${LIBREDWG_ROOT}/lib/libredwg.dll"
    "${LIBREDWG_ROOT}/Debug/libredwg.dll"
    "${LIBREDWG_ROOT}/Release/libredwg.dll")
endif()

foreach(_ex ${DWG_EXAMPLES})
  add_executable(${_ex} ${_ex}.c)
  target_include_directories(${_ex} PRIVATE "${LIBREDWG_INCLUDE_DIR}")
  # On Windows this makes EXPORT resolve to __declspec(dllimport) for the DLL
  target_compile_definitions(${_ex} PRIVATE ENABLE_SHARED)
  target_link_libraries(${_ex} PRIVATE "${LIBREDWG_LIBRARY}")
  if(MSVC)
    # dwg_api.h and the DWG strings are UTF-8
    target_compile_options(${_ex} PRIVATE /utf-8)
  endif()
  if(WIN32 AND _libredwg_dlls)
    add_custom_command(TARGET ${_ex} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
              ${_libredwg_dlls} "$<TARGET_FILE_DIR:${_ex}>"
      COMMENT "Copying libredwg.dll next to ${_ex}")
  endif()
endforeach()


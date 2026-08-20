cmake_minimum_required(VERSION 3.16)

# CMake 4.x: allow FetchContent deps (cJSON) that still declare cmake_minimum_required < 3.5
if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

project(lmfwc-sdk-c VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
  cjson
  GIT_REPOSITORY https://github.com/DaveGamble/cJSON.git
  GIT_TAG v1.7.18
)
# Build only cJSON.c (skip cJSON's test targets — they break MSVC /std:c11 + /Za)
FetchContent_GetProperties(cjson)
if(NOT cjson_POPULATED)
  FetchContent_Populate(cjson)
endif()
add_library(cjson STATIC "${cjson_SOURCE_DIR}/cJSON.c")
target_include_directories(cjson PUBLIC "${cjson_SOURCE_DIR}")
if(MSVC)
  target_compile_definitions(cjson PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

find_package(CURL REQUIRED)

add_library(lmfwc
  src/encoding.c
  src/error_util.c
  src/response_handler.c
  src/http_client.c
  src/client.c
  src/public_client.c
)

target_include_directories(lmfwc
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(lmfwc
  PUBLIC
    CURL::libcurl
    cjson
)

option(LMW_BUILD_INTEGRATION_RUNNER "Build bin/integration_runner for endpoint testing" ON)
if(LMW_BUILD_INTEGRATION_RUNNER)
  add_executable(lmw_integration_runner bin/integration_runner.c)
  target_link_libraries(lmw_integration_runner PRIVATE lmfwc)
endif()

install(TARGETS lmfwc EXPORT lmfwcTargets
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(DIRECTORY include/lmfwc DESTINATION include)

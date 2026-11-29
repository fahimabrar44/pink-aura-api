cmake_minimum_required(VERSION 3.24)

project(
  crosscart_backend
  VERSION 0.1.0
  DESCRIPTION "Pink Aura Wellness REST API"
  LANGUAGES C
)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CC_ENABLE_ASAN "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(CC_BUILD_TESTS "Build the Unity unit tests" ON)

if(CC_ENABLE_ASAN)
  add_compile_options(
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all
  )
  add_link_options(-fsanitize=address,undefined)
endif()

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(PostgreSQL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(CURL REQUIRED)

pkg_check_modules(JSONC REQUIRED IMPORTED_TARGET json-c)
pkg_check_modules(ARGON2 REQUIRED IMPORTED_TARGET libargon2)

# CivetWeb: embedded HTTP server. TLS is terminated by Nginx, so SSL support is off.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/civetweb/src/civetweb.c")
  # Vendored copy keeps Docker builds reproducible and avoids a network fetch.
  add_library(
    civetweb-c-library
    STATIC
    third_party/civetweb/src/civetweb.c
  )
  target_include_directories(
    civetweb-c-library
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/civetweb/include"
  )
  target_compile_definitions(
    civetweb-c-library
    PUBLIC NO_SSL USE_IPV6 USE_STACK_SIZE=102400
  )
  target_link_libraries(civetweb-c-library PUBLIC Threads::Threads)
  if(WIN32)
    target_link_libraries(civetweb-c-library PUBLIC ws2_32)
  endif()
else()
  include(FetchContent)

  set(CIVETWEB_ENABLE_CXX OFF CACHE BOOL "" FORCE)
  set(CIVETWEB_ENABLE_SSL OFF CACHE BOOL "" FORCE)
  set(CIVETWEB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
  set(CIVETWEB_ENABLE_SERVER_EXECUTABLE OFF CACHE BOOL "" FORCE)
  set(CIVETWEB_ENABLE_WEBSOCKETS OFF CACHE BOOL "" FORCE)

  FetchContent_Declare(
    civetweb
    GIT_REPOSITORY https://github.com/civetweb/civetweb.git
    GIT_TAG v1.16
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(civetweb)
endif()

add_library(
  crosscart_core
  STATIC
  src/account.c
  src/admin.c
  src/admin_catalog_extra.c
  src/admin_category_extra.c
  src/admin_content_extra.c
  src/admin_customer_extra.c
  src/admin_extra.c
  src/admin_order_extra.c
  src/admin_review_extra.c
  src/admin_util.c
  src/api_util.c
  src/app.c
  src/auth.c
  src/auth_recovery.c
  src/cart.c
  src/catalog.c
  src/commerce.c
  src/config.c
  src/content.c
  src/db.c
  src/engagement.c
  src/http.c
  src/jwt.c
  src/mail.c
  src/public_api.c
  src/util/ids.c
  src/util/log.c
  src/util/strings.c
  src/validate.c
)

target_include_directories(crosscart_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(
  crosscart_core
  PUBLIC
    civetweb-c-library
    PostgreSQL::PostgreSQL
    OpenSSL::Crypto
    CURL::libcurl
    PkgConfig::JSONC
    PkgConfig::ARGON2
    Threads::Threads
)

target_compile_definitions(crosscart_core PUBLIC _POSIX_C_SOURCE=200809L)

target_compile_options(
  crosscart_core
  PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    -Wshadow
    -Wformat=2
    -Wundef
    $<$<CONFIG:Release>:-fstack-protector-strong>
    $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=3>
)

add_executable(crosscart-api src/main.c)
target_link_libraries(crosscart-api PRIVATE crosscart_core)

target_compile_options(
  crosscart-api
  PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    -Wshadow
    -Wformat=2
    -Wundef
    $<$<CONFIG:Release>:-fstack-protector-strong>
)

if(UNIX AND NOT APPLE)
  target_link_options(crosscart-api PRIVATE -Wl,-z,relro,-z,now)
endif()

install(TARGETS crosscart-api RUNTIME DESTINATION bin)

if(CC_BUILD_TESTS)
  enable_testing()

  set(UNITY_EXTENSION_FIXTURE_ENABLED OFF CACHE BOOL "" FORCE)
  set(UNITY_EXTENSION_MEMORY_ENABLED OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.0
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(unity)

  add_executable(
    crosscart_tests
    tests/test_main.c
    src/jwt.c
    src/util/strings.c
    src/validate.c
  )
  target_include_directories(crosscart_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(
    crosscart_tests
    PRIVATE
      unity
      OpenSSL::Crypto
      PkgConfig::JSONC
  )
  target_compile_definitions(crosscart_tests PRIVATE _POSIX_C_SOURCE=200809L)
  target_compile_options(crosscart_tests PRIVATE -Wall -Wextra -Wpedantic)

  add_test(NAME crosscart_unit COMMAND crosscart_tests)
endif()

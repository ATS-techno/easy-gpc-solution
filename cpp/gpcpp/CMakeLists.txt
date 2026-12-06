cmake_minimum_required(VERSION 3.19)  # 3.19+ for string(JSON) in the tests
project(gpcpp LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(gpcpp STATIC src/gpcpp.cpp src/gpcpp_api.cpp src/gpcpp_db.cpp)
target_include_directories(gpcpp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Vendored SQLite amalgamation (public domain) -> real embedded database.
add_library(gpcpp_sqlite STATIC third_party/sqlite/sqlite3.c)
target_include_directories(gpcpp_sqlite PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite)
if(MSVC)
  target_compile_options(gpcpp_sqlite PRIVATE /W0)
else()
  target_compile_options(gpcpp_sqlite PRIVATE -w)
endif()
target_link_libraries(gpcpp PUBLIC gpcpp_sqlite)
if(MSVC)
  target_compile_options(gpcpp PRIVATE /EHsc /W3)
endif()

add_executable(gpcpp_cli cli/gpcpp_cli.cpp)
target_link_libraries(gpcpp_cli PRIVATE gpcpp)

add_executable(gpcpp_json_cli cli/gpcpp_json_cli.cpp)
target_link_libraries(gpcpp_json_cli PRIVATE gpcpp)

# Shared library with a C ABI -> loaded by the desktop application (EXE).
add_library(gpcpp_dll SHARED src/gpcpp_dll.cpp)
target_link_libraries(gpcpp_dll PRIVATE gpcpp)
set_target_properties(gpcpp_dll PROPERTIES OUTPUT_NAME gpcpp PREFIX "")
if(NOT MSVC)
  # fully static link -> the DLL has no extra runtime dependencies, so the
  # desktop application can ship as a single EXE
  target_link_options(gpcpp_dll PRIVATE -static)
endif()

enable_testing()
add_executable(gpcpp_tests tests/gpcpp_tests.cpp)
target_link_libraries(gpcpp_tests PRIVATE gpcpp)
add_test(NAME unit COMMAND gpcpp_tests ${CMAKE_CURRENT_SOURCE_DIR}/demo)
add_test(NAME json_cli WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
         COMMAND ${CMAKE_COMMAND}
           -DCLI=$<TARGET_FILE:gpcpp_json_cli>
           -DREQ=tests/api_smoke.json
           -DEXPECT="Mn"
           -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_json_cli.cmake)
add_test(NAME database WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
         COMMAND ${CMAKE_COMMAND}
           -DCLI=$<TARGET_FILE:gpcpp_json_cli>
           -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_db_test.cmake)

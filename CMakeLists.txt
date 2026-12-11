cmake_minimum_required(VERSION 3.16)
project(dreamco_c_embedded C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
find_package(OpenSSL REQUIRED)
add_library(dreamco_safety src/safety.c)
target_include_directories(dreamco_safety PUBLIC include)
target_link_libraries(dreamco_safety PUBLIC OpenSSL::Crypto)
enable_testing()
add_executable(test_safety tests/test_safety.c)
target_link_libraries(test_safety PRIVATE dreamco_safety)
add_test(NAME safety_contract COMMAND test_safety)

find_package(PkgConfig REQUIRED)
pkg_check_modules(JSONC REQUIRED IMPORTED_TARGET json-c)
add_executable(arena_vc_log_001 arena/submissions/vc-log-001/main.c)
target_link_libraries(arena_vc_log_001 PRIVATE PkgConfig::JSONC m)
target_compile_options(arena_vc_log_001 PRIVATE -Wall -Wextra -Werror)
add_test(
    NAME vc_log_001_submission_contract
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/test_vc_log_submission.py $<TARGET_FILE:arena_vc_log_001>
)

# Юнит-тесты без БД и сети; всё, чему нужен Postgres, — в tests_integration/.
add_executable(wallet_report_tests
    test_main.cpp
    test_route_coverage.cpp
    test_body_log.cpp

    ${CMAKE_SOURCE_DIR}/src/access.cpp
    ${CMAKE_SOURCE_DIR}/src/session.cpp
    ${WALLET_COMMON_DIR}/util/base64.cpp
    ${WALLET_COMMON_DIR}/util/crypto.cpp
    ${WALLET_COMMON_DIR}/util/jwt.cpp
    ${WALLET_COMMON_DIR}/util/jwt_claims.cpp
    ${WALLET_COMMON_DIR}/util/jwks.cpp
    ${WALLET_COMMON_DIR}/util/log.cpp
    ${WALLET_COMMON_DIR}/util/metrics.cpp
)
target_include_directories(wallet_report_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party
    ${WALLET_COMMON_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(wallet_report_tests PRIVATE SERVICE_SRC_DIR="${CMAKE_SOURCE_DIR}/src")
target_link_libraries(wallet_report_tests PRIVATE OpenSSL::Crypto Threads::Threads)

add_test(NAME wallet_report_unit_tests COMMAND wallet_report_tests)

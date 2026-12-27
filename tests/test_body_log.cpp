// Что попадает в журнал из тел запросов и какой уровень логов по умолчанию
// (wallet-api#79).
#include "body_log.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>

#include "test_framework.hpp"
#include "util/log.hpp"

namespace {

nlohmann::json logged(const std::string& path, const std::string& in, const std::string& out, bool log_bodies) {
    httplib::Request req;
    req.method = "POST";
    req.path = path;
    req.body = in;
    httplib::Response res;
    res.body = out;
    return bodylog::details(req, res, log_bodies);
}

} // namespace

TEST(body_log_writes_only_sizes_by_default) {
    auto j = logged("/api/reports/balance", "amount=1500", "secret-comment", false);
    CHECK_EQ(j.at("request_bytes").get<std::size_t>(), std::size_t{11});
    CHECK_EQ(j.at("response_bytes").get<std::size_t>(), std::size_t{14});
    CHECK(j.dump().find("1500") == std::string::npos);
    CHECK(j.dump().find("secret-comment") == std::string::npos);
}

TEST(body_log_writes_truncated_bodies_with_flag) {
    auto j = logged("/api/reports/balance", "amount=1500", std::string(5000, 'x'), true);
    CHECK_EQ(j.at("request_body").get<std::string>(), std::string("amount=1500"));
    CHECK(j.at("response_body").get<std::string>().find("всего 5000 байт") != std::string::npos);
    CHECK(j.at("response_body").get<std::string>().size() < std::size_t{1100});
}

TEST(log_level_defaults_to_info) {
    if (std::getenv("LOG_LEVEL") != nullptr) return; // уровень задан снаружи и читается один раз
    std::ostringstream out;
    auto* old = std::cout.rdbuf(out.rdbuf());
    applog::debug("debug-line");
    applog::info("info-line");
    std::cout.rdbuf(old);
    CHECK(out.str().find("debug-line") == std::string::npos);
    CHECK(out.str().find("info-line") != std::string::npos);
}

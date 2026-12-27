// Debug-строка request_body: что из тел запроса и ответа попадает в журнал
// (wallet-api#79). По умолчанию — только размеры: в телах суммы, комментарии.
// Сами тела — при LOG_BODIES=1, для локальной отладки; тот же флаг, что в
// wallet-gateway.
#pragma once

#include <cstddef>
#include <string>

#include "httplib.h"
#include "nlohmann/json.hpp"

namespace bodylog {

// Лимит — в СЫРЫХ байтах тела, а не в байтах строки лога: непечатные байты при
// JSON-экранировании раздуваются до 6 символов (`\u00XX`). При 4096 байт строка
// не влезала в лимит journald, conmon резал её на куски, и fluent-bit терял
// level/service/trace_id/msg. 1024 — с запасом даже при 6-кратном раздутии.
inline constexpr std::size_t kMaxLoggedBodyBytes = 1024;

inline std::string truncate_body(const std::string& body) {
    if (body.size() <= kMaxLoggedBodyBytes) return body;
    return body.substr(0, kMaxLoggedBodyBytes) + "...(обрезано, всего " + std::to_string(body.size()) + " байт)";
}

// httplib сжимает res.body ДО вызова логгера (CPPHTTPLIB_ZLIB_SUPPORT +
// Accept-Encoding клиента) — сжатое тело не пишем, только кодировку и размер.
inline std::string loggable_response_body(const httplib::Response& res) {
    std::string encoding = res.get_header_value("Content-Encoding");
    if (!encoding.empty()) return "(сжато " + encoding + ", " + std::to_string(res.body.size()) + " байт)";
    return truncate_body(res.body);
}

inline nlohmann::json details(const httplib::Request& req, const httplib::Response& res, bool log_bodies) {
    if (!log_bodies) {
        return {{"event", "request_body"}, {"request_bytes", req.body.size()}, {"response_bytes", res.body.size()}};
    }
    return {{"event", "request_body"},
            {"request_body", truncate_body(req.body)},
            {"response_body", loggable_response_body(res)}};
}

} // namespace bodylog

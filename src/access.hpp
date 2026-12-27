// Проверка iss/aud/scope access-токена до хендлеров
// (org/docs/TODO_telegram_tokens.md, шаг 2). Вызывается из pre-routing
// (main.cpp) и отвечает сама, только если токен С ВЕРНОЙ ПОДПИСЬЮ адресован
// не этому сервису (401) или не даёт нужного scope (403). Во всех остальных
// случаях (токена нет, подпись битая, всё в порядке) — пропускает дальше:
// 401 за отсутствующий/битый токен по-прежнему отвечает сам хендлер через
// session::current_user, как и раньше.
#pragma once

#include <string>

#include "httplib.h"
#include "util/jwks.hpp"

// authz, а не access: access() — POSIX-функция из <unistd.h>, имя занято.
namespace authz {

inline constexpr const char* kAudience = "wallet-report";

// Служебные пути без токена (/healthz, /docs, ...) — полный список открытого.
bool is_service_path(const std::string& path);

// Какой scope нужен запросу. Пусто — путь служебный (is_service_path) либо
// неизвестный: на неизвестный gate отвечает 404, поэтому новый маршрут надо
// внести сюда (следит tests/test_route_coverage.cpp).
std::string required_scope(const std::string& method, const std::string& path);

httplib::Server::HandlerResponse gate(const httplib::Request& req, httplib::Response& res, jwks::Cache& jwks_cache);

} // namespace authz

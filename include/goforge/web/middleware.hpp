#pragma once

/**
 * @file middleware.hpp
 * @brief Built-in HTTP middleware components for `goforge::web::Router`:
 *        `recovery`, `request_logger`, `timeout`, `rate_limit` (concurrency),
 *        `rate_limit_rps` (per-key token bucket), `bearer_auth`, `cors`,
 *        `security_headers`, and `request_id`.
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"
#include "goforge/web/context.hpp"

namespace goforge::web::middleware {

/**
 * @struct RequestLogEntry
 * @brief Structured access-log record emitted by `request_logger(...)`.
 */
struct RequestLogEntry {
    std::string method;
    std::string path;
    std::string remote_addr;
    int status{200};
    std::int64_t latency_us{0};
};

/**
 * @brief Catches uncaught C++ exceptions in downstream middleware/handlers and returns
 *        a `500 Internal Server Error` JSON response without crashing the server.
 */
inline HandlerFunc recovery(std::function<void(const HttpContext&, const std::string&)> on_error = nullptr) {
    return [cb = std::move(on_error)](HttpContext& c) {
        try {
            c.next();
        } catch (const std::exception& ex) {
            if (cb) cb(c, ex.what());
            c.abort_with_error(500, "internal_server_error", ex.what());
        } catch (...) {
            if (cb) cb(c, "unknown exception");
            c.abort_with_error(500, "internal_server_error");
        }
    };
}

/**
 * @brief Measures request latency and emits a structured `RequestLogEntry` after `c.next()`.
 */
inline HandlerFunc request_logger(std::function<void(const RequestLogEntry&)> sink) {
    return [sink = std::move(sink)](HttpContext& c) {
        auto t0 = std::chrono::steady_clock::now();
        c.next();
        auto dt = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - t0
        ).count();
        if (sink) {
            sink(RequestLogEntry{
                .method = c.method(),
                .path = c.path(),
                .remote_addr = c.remote_addr(),
                .status = c.response().status,
                .latency_us = dt
            });
        }
    };
}

/**
 * @brief Attaches a `gorun::with_timeout(c.go_ctx(), limit)` deadline to `HttpContext`.
 */
inline HandlerFunc timeout(std::chrono::milliseconds limit) {
    return [limit](HttpContext& c) {
        auto [tctx, cancel] = gorun::with_timeout(c.go_ctx(), limit);
        GORUN_DEFER { cancel(); };

        gorun::Context prev = c.go_ctx();
        c.set_go_ctx(tctx);
        GORUN_DEFER { c.set_go_ctx(prev); };

        c.next();

        if (tctx.err() == gorun::ContextError::DeadlineExceeded && !c.is_written()) {
            c.abort_with_error(504, "gateway_timeout", "request deadline exceeded");
        }
    };
}

/**
 * @brief Concurrency limiter backed by `gorun::Semaphore` (zero OS-thread blocking).
 */
inline HandlerFunc rate_limit(std::size_t max_concurrent, bool reject_immediately = false) {
    auto sem = std::make_shared<gorun::Semaphore>(
        static_cast<std::ptrdiff_t>(max_concurrent > 0 ? max_concurrent : 1)
    );
    return [sem, reject_immediately](HttpContext& c) {
        if (reject_immediately) {
            if (!sem->try_acquire()) {
                c.abort_with_error(429, "too_many_requests");
                return;
            }
        } else {
            sem->acquire();
        }
        GORUN_DEFER { sem->release(); };
        c.next();
    };
}

/**
 * @struct RateLimitRpsConfig
 * @brief Token-bucket per-key / per-IP request rate limiter configuration.
 */
struct RateLimitRpsConfig {
    double requests_per_sec{100.0};
    std::size_t burst{100};
    std::size_t max_keys{16384};
    std::function<std::string(const HttpContext&)> key_fn{};
};

/**
 * @brief Per-key / per-IP token-bucket rate limiter returning `429 Too Many Requests`
 *        with `Retry-After` and `X-RateLimit-Remaining` headers when exhausted.
 */
inline HandlerFunc rate_limit_rps(RateLimitRpsConfig cfg = {}) {
    if (cfg.requests_per_sec <= 0.0) cfg.requests_per_sec = 1.0;
    if (cfg.burst == 0) cfg.burst = 1;
    if (cfg.max_keys == 0) cfg.max_keys = 1024;

    struct Bucket {
        double tokens{0.0};
        std::chrono::steady_clock::time_point last_refill;
    };
    struct State {
        gorun::Mutex mtx;
        std::unordered_map<std::string, Bucket> buckets;
    };
    auto st = std::make_shared<State>();

    return [cfg = std::move(cfg), st](HttpContext& c) {
        std::string key;
        if (cfg.key_fn) {
            key = cfg.key_fn(c);
        } else if (auto xff = c.header("X-Forwarded-For"); xff && !xff->empty()) {
            auto comma = xff->find(',');
            key = std::string(comma == std::string_view::npos ? *xff : xff->substr(0, comma));
        } else if (!c.remote_addr().empty()) {
            key = c.remote_addr();
            if (auto colon = key.rfind(':'); colon != std::string::npos) {
                key.resize(colon);
            }
        } else {
            key = "local";
        }

        const auto now = std::chrono::steady_clock::now();
        bool allowed = false;
        std::size_t remaining = 0;
        std::int64_t retry_after_sec = 1;

        {
            std::lock_guard lk(st->mtx);
            auto it = st->buckets.find(key);
            if (it == st->buckets.end()) {
                if (st->buckets.size() >= cfg.max_keys) {
                    // Evict stalest bucket to keep memory strictly bounded
                    auto oldest = st->buckets.begin();
                    for (auto cur = st->buckets.begin(); cur != st->buckets.end(); ++cur) {
                        if (cur->second.last_refill < oldest->second.last_refill) oldest = cur;
                    }
                    st->buckets.erase(oldest);
                }
                auto [ins_it, _] = st->buckets.emplace(
                    key, Bucket{static_cast<double>(cfg.burst), now}
                );
                it = ins_it;
            } else {
                const double elapsed = std::chrono::duration<double>(now - it->second.last_refill).count();
                if (elapsed > 0.0) {
                    it->second.tokens = std::min(
                        static_cast<double>(cfg.burst),
                        it->second.tokens + elapsed * cfg.requests_per_sec
                    );
                    it->second.last_refill = now;
                }
            }

            if (it->second.tokens >= 1.0) {
                it->second.tokens -= 1.0;
                allowed = true;
                remaining = static_cast<std::size_t>(std::floor(it->second.tokens));
            } else {
                const double deficit = 1.0 - it->second.tokens;
                retry_after_sec = std::max<std::int64_t>(
                    1, static_cast<std::int64_t>(std::ceil(deficit / cfg.requests_per_sec))
                );
            }
        }

        c.set_header("X-RateLimit-Limit", std::to_string(cfg.burst));
        c.set_header("X-RateLimit-Remaining", std::to_string(remaining));

        if (!allowed) {
            c.set_header("Retry-After", std::to_string(retry_after_sec));
            c.abort_with_error(429, "too_many_requests", "rate limit exceeded");
            return;
        }
        c.next();
    };
}

/**
 * @brief Bearer token authentication middleware (`Authorization: Bearer <token>`).
 */
inline HandlerFunc bearer_auth(std::function<std::optional<std::string>(std::string_view)> validator) {
    return [validator = std::move(validator)](HttpContext& c) {
        auto auth = c.header("Authorization");
        constexpr std::string_view kPrefix = "Bearer ";
        if (!auth || auth->size() <= kPrefix.size() || auth->substr(0, kPrefix.size()) != kPrefix) {
            c.abort_with_error(401, "unauthorized", "missing bearer token");
            return;
        }
        std::string_view token = auth->substr(kPrefix.size());
        auto subject = validator ? validator(token) : std::nullopt;
        if (!subject) {
            c.abort_with_error(401, "unauthorized", "invalid token");
            return;
        }
        c.set("auth_subject", std::move(*subject));
        c.next();
    };
}

/**
 * @struct CorsConfig
 * @brief Cross-Origin Resource Sharing (CORS) middleware configuration.
 */
struct CorsConfig {
    std::vector<std::string> allowed_origins{"*"};
    std::string allowed_methods{"GET, POST, PUT, PATCH, DELETE, OPTIONS"};
    std::string allowed_headers{"Authorization, Content-Type, X-Request-Id, Idempotency-Key"};
    std::string exposed_headers{"X-Request-Id, X-RateLimit-Remaining"};
    bool allow_credentials{false};
    std::int64_t max_age_seconds{600};
};

/**
 * @brief Applies CORS headers and short-circuits preflight `OPTIONS` requests with `204 No Content`.
 */
inline HandlerFunc cors(CorsConfig cfg = {}) {
    return [cfg = std::move(cfg)](HttpContext& c) {
        auto origin = c.header("Origin");
        std::string matched_origin;
        if (origin && !origin->empty()) {
            for (const auto& allowed : cfg.allowed_origins) {
                if (allowed == "*") {
                    matched_origin = cfg.allow_credentials ? std::string(*origin) : "*";
                    break;
                }
                if (allowed == *origin) {
                    matched_origin = allowed;
                    break;
                }
            }
        } else if (!cfg.allowed_origins.empty() && cfg.allowed_origins.front() == "*" && !cfg.allow_credentials) {
            matched_origin = "*";
        }

        if (!matched_origin.empty()) {
            c.set_header("Access-Control-Allow-Origin", matched_origin);
            if (matched_origin != "*") {
                c.set_header("Vary", "Origin");
            }
            if (cfg.allow_credentials) {
                c.set_header("Access-Control-Allow-Credentials", "true");
            }
            if (!cfg.exposed_headers.empty()) {
                c.set_header("Access-Control-Expose-Headers", cfg.exposed_headers);
            }
        }

        if (c.method() == "OPTIONS") {
            if (!cfg.allowed_methods.empty()) c.set_header("Access-Control-Allow-Methods", cfg.allowed_methods);
            if (!cfg.allowed_headers.empty()) c.set_header("Access-Control-Allow-Headers", cfg.allowed_headers);
            if (cfg.max_age_seconds > 0) c.set_header("Access-Control-Max-Age", std::to_string(cfg.max_age_seconds));
            c.no_content();
            c.abort();
            return;
        }
        c.next();
    };
}

/**
 * @struct SecurityHeadersConfig
 * @brief Standard browser security headers applied on every response.
 */
struct SecurityHeadersConfig {
    std::string content_type_options{"nosniff"};
    std::string frame_options{"DENY"};
    std::string referrer_policy{"strict-origin-when-cross-origin"};
    std::string content_security_policy{};
    std::string strict_transport_security{};
};

/**
 * @brief Injects defensive HTTP security headers (`X-Content-Type-Options`, `X-Frame-Options`, etc.).
 */
inline HandlerFunc security_headers(SecurityHeadersConfig cfg = {}) {
    return [cfg = std::move(cfg)](HttpContext& c) {
        if (!cfg.content_type_options.empty()) c.set_header("X-Content-Type-Options", cfg.content_type_options);
        if (!cfg.frame_options.empty())        c.set_header("X-Frame-Options", cfg.frame_options);
        if (!cfg.referrer_policy.empty())      c.set_header("Referrer-Policy", cfg.referrer_policy);
        if (!cfg.content_security_policy.empty()) c.set_header("Content-Security-Policy", cfg.content_security_policy);
        if (!cfg.strict_transport_security.empty()) c.set_header("Strict-Transport-Security", cfg.strict_transport_security);
        c.next();
    };
}

/**
 * @brief Propagates an existing safe `X-Request-Id` header or generates a unique monotonic ID,
 *        storing it in `c.set("request_id", id)` and echoing it on the HTTP response.
 */
inline HandlerFunc request_id(std::string header_name = "X-Request-Id") {
    auto seq = std::make_shared<std::atomic<std::uint64_t>>(1);
    return [header_name = std::move(header_name), seq](HttpContext& c) {
        std::string id;
        if (auto incoming = c.header(header_name); incoming && !incoming->empty() && incoming->size() <= 128) {
            bool safe = true;
            for (unsigned char ch : *incoming) {
                if (ch < 0x21 || ch > 0x7e) { safe = false; break; }
            }
            if (safe) id = std::string(*incoming);
        }
        if (id.empty()) {
            id = "gf_" + std::to_string(seq->fetch_add(1, std::memory_order_relaxed));
        }
        c.set("request_id", id);
        c.set_header(header_name, id);
        c.next();
    };
}

} // namespace goforge::web::middleware

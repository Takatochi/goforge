#pragma once

/**
 * @file crypto.hpp
 * @brief Forge Security Kit — zero-dependency pure C++20 SHA-256 (FIPS 180-4),
 *        HMAC-SHA256 (RFC 2104), constant-time comparison, Base64URL (RFC 4648),
 *        purpose-isolated HS256 JWT engine, webhook signature verifier, and CSRF guard.
 */

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "goforge/config.hpp"
#include "goforge/json.hpp"
#include "goforge/web/context.hpp"

namespace goforge::security {

namespace detail {

constexpr std::uint32_t rotr32(std::uint32_t x, unsigned int n) noexcept {
    return (x >> n) | (x << (32u - n));
}

inline std::string bytes_to_hex(const std::uint8_t* data, std::size_t len) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.resize(len * 2);
    for (std::size_t i = 0; i < len; ++i) {
        out[i * 2]     = kHex[(data[i] >> 4) & 0x0F];
        out[i * 2 + 1] = kHex[data[i] & 0x0F];
    }
    return out;
}

inline std::int64_t unix_now_seconds() noexcept {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

} // namespace detail

/**
 * @brief Constant-time byte comparison resisting timing side-channel attacks.
 */
[[nodiscard]] inline bool constant_time_equal(std::string_view a, std::string_view b) noexcept {
    const std::size_t max_len = a.size() > b.size() ? a.size() : b.size();
    volatile std::uint8_t diff = static_cast<std::uint8_t>(a.size() != b.size());
    for (std::size_t i = 0; i < max_len; ++i) {
        const std::uint8_t ca = i < a.size() ? static_cast<std::uint8_t>(a[i]) : 0u;
        const std::uint8_t cb = i < b.size() ? static_cast<std::uint8_t>(b[i]) : 0u;
        diff = static_cast<std::uint8_t>(diff | static_cast<std::uint8_t>(ca ^ cb));
    }
    return diff == 0u;
}

/**
 * @brief Computes FIPS 180-4 SHA-256 digest (32 raw bytes).
 */
[[nodiscard]] inline std::array<std::uint8_t, 32> sha256_bytes(std::string_view input) {
    static constexpr std::array<std::uint32_t, 64> kK = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };

    std::array<std::uint32_t, 8> h = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };

    const std::uint64_t bit_len = static_cast<std::uint64_t>(input.size()) * 8ull;
    std::vector<std::uint8_t> msg(input.begin(), input.end());
    msg.push_back(0x80u);
    while ((msg.size() % 64u) != 56u) msg.push_back(0x00u);
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<std::uint8_t>((bit_len >> (i * 8)) & 0xFFu));
    }

    for (std::size_t chunk = 0; chunk < msg.size(); chunk += 64u) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const std::size_t j = chunk + static_cast<std::size_t>(i) * 4u;
            w[i] = (static_cast<std::uint32_t>(msg[j]) << 24)
                 | (static_cast<std::uint32_t>(msg[j + 1]) << 16)
                 | (static_cast<std::uint32_t>(msg[j + 2]) << 8)
                 | (static_cast<std::uint32_t>(msg[j + 3]));
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = detail::rotr32(w[i - 15], 7) ^ detail::rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = detail::rotr32(w[i - 2], 17) ^ detail::rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];

        for (int i = 0; i < 64; ++i) {
            const std::uint32_t S1 = detail::rotr32(e, 6) ^ detail::rotr32(e, 11) ^ detail::rotr32(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = hh + S1 + ch + kK[static_cast<std::size_t>(i)] + w[i];
            const std::uint32_t S0 = detail::rotr32(a, 2) ^ detail::rotr32(a, 13) ^ detail::rotr32(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = S0 + maj;

            hh = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    std::array<std::uint8_t, 32> out{};
    for (int i = 0; i < 8; ++i) {
        out[static_cast<std::size_t>(i) * 4 + 0] = static_cast<std::uint8_t>((h[static_cast<std::size_t>(i)] >> 24) & 0xFFu);
        out[static_cast<std::size_t>(i) * 4 + 1] = static_cast<std::uint8_t>((h[static_cast<std::size_t>(i)] >> 16) & 0xFFu);
        out[static_cast<std::size_t>(i) * 4 + 2] = static_cast<std::uint8_t>((h[static_cast<std::size_t>(i)] >> 8) & 0xFFu);
        out[static_cast<std::size_t>(i) * 4 + 3] = static_cast<std::uint8_t>(h[static_cast<std::size_t>(i)] & 0xFFu);
    }
    return out;
}

[[nodiscard]] inline std::string sha256_hex(std::string_view input) {
    auto d = sha256_bytes(input);
    return detail::bytes_to_hex(d.data(), d.size());
}

/**
 * @brief Computes RFC 2104 HMAC-SHA256 digest (32 raw bytes).
 */
[[nodiscard]] inline std::array<std::uint8_t, 32> hmac_sha256_bytes(std::string_view key, std::string_view data) {
    std::array<std::uint8_t, 64> kblock{};
    if (key.size() > 64u) {
        auto kh = sha256_bytes(key);
        std::memcpy(kblock.data(), kh.data(), kh.size());
    } else {
        std::memcpy(kblock.data(), key.data(), key.size());
    }

    std::string inner;
    inner.resize(64u + data.size());
    for (std::size_t i = 0; i < 64u; ++i) inner[i] = static_cast<char>(kblock[i] ^ 0x36u);
    if (!data.empty()) std::memcpy(inner.data() + 64u, data.data(), data.size());
    auto ih = sha256_bytes(inner);

    std::string outer;
    outer.resize(64u + 32u);
    for (std::size_t i = 0; i < 64u; ++i) outer[i] = static_cast<char>(kblock[i] ^ 0x5cu);
    std::memcpy(outer.data() + 64u, ih.data(), 32u);
    return sha256_bytes(outer);
}

[[nodiscard]] inline std::string hmac_sha256_hex(std::string_view key, std::string_view data) {
    auto d = hmac_sha256_bytes(key, data);
    return detail::bytes_to_hex(d.data(), d.size());
}

/**
 * @brief Verifies an HMAC-SHA256 hex signature (optionally prefixed with e.g. `"sha256="`) in constant time.
 */
[[nodiscard]] inline bool verify_hmac_signature(std::string_view secret,
                                                std::string_view payload,
                                                std::string_view provided,
                                                std::string_view prefix = "sha256=") {
    if (!prefix.empty() && provided.starts_with(prefix)) {
        provided.remove_prefix(prefix.size());
    }
    const std::string expected = hmac_sha256_hex(secret, payload);
    return constant_time_equal(expected, provided);
}

/**
 * @brief RFC 4648 URL-safe Base64 encoding (without `=` padding).
 */
[[nodiscard]] inline std::string base64url_encode(std::string_view input) {
    static constexpr char kTbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve(((input.size() + 2u) / 3u) * 4u);
    std::size_t i = 0;
    while (i + 3u <= input.size()) {
        const std::uint32_t v = (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16)
                              | (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 1])) << 8)
                              | (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 2])));
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back(kTbl[(v >> 6) & 0x3Fu]);
        out.push_back(kTbl[v & 0x3Fu]);
        i += 3u;
    }
    if (i < input.size()) {
        const std::size_t rem = input.size() - i;
        std::uint32_t v = static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16;
        if (rem == 2u) v |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 1])) << 8;
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        if (rem == 2u) out.push_back(kTbl[(v >> 6) & 0x3Fu]);
    }
    return out;
}

/**
 * @brief RFC 4648 URL-safe Base64 decoding (returns `std::nullopt` on invalid characters/length).
 */
[[nodiscard]] inline std::optional<std::string> base64url_decode(std::string_view encoded) {
    auto decode_char = [](unsigned char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '-' || c == '+') return 62;
        if (c == '_' || c == '/') return 63;
        return -1;
    };
    while (!encoded.empty() && encoded.back() == '=') encoded.remove_suffix(1);
    if ((encoded.size() % 4u) == 1u) return std::nullopt;

    std::string out;
    out.reserve((encoded.size() * 3u) / 4u);
    std::uint32_t buf = 0;
    int bits = 0;
    for (unsigned char c : encoded) {
        int v = decode_char(c);
        if (v < 0) return std::nullopt;
        buf = (buf << 6) | static_cast<std::uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((buf >> bits) & 0xFFu));
        }
    }
    return out;
}

/**
 * @struct JwtClaims
 * @brief Claims carried by a stateless HS256 JWT (including mandatory purpose-claim isolation).
 */
struct JwtClaims {
    std::string sub{};
    std::string purpose{};
    std::string role{};
    std::int64_t iat{0};
    std::int64_t exp{0};
    Json extra{Json::object()};
};

/**
 * @class JwtEngine
 * @brief Pure C++20 HS256 JWT issuer and verifier with purpose-claim isolation and
 *        ready-to-mount Bearer authentication middleware.
 */
class JwtEngine {
    Secret secret_;

public:
    explicit JwtEngine(Secret secret) noexcept : secret_(std::move(secret)) {}
    explicit JwtEngine(std::string secret) noexcept : secret_(std::move(secret)) {}

    [[nodiscard]] std::string issue(JwtClaims claims,
                                    std::chrono::seconds ttl = std::chrono::hours(1)) const {
        const std::int64_t now = detail::unix_now_seconds();
        if (claims.iat == 0) claims.iat = now;
        if (claims.exp == 0) claims.exp = now + ttl.count();

        static const std::string kHeaderB64 = base64url_encode(R"({"alg":"HS256","typ":"JWT"})");
        Json payload = claims.extra.is_object() ? claims.extra : Json::object();
        payload["sub"] = claims.sub;
        if (!claims.purpose.empty()) payload["purpose"] = claims.purpose;
        if (!claims.role.empty())    payload["role"] = claims.role;
        payload["iat"] = claims.iat;
        payload["exp"] = claims.exp;

        const std::string signing_input = kHeaderB64 + "." + base64url_encode(payload.dump());
        auto sig_bytes = hmac_sha256_bytes(secret_.expose(), signing_input);
        std::string sig_b64 = base64url_encode(
            std::string_view(reinterpret_cast<const char*>(sig_bytes.data()), sig_bytes.size())
        );
        return signing_input + "." + sig_b64;
    }

    [[nodiscard]] std::optional<JwtClaims> verify(std::string_view token,
                                                  std::string_view expected_purpose = "") const {
        const auto d1 = token.find('.');
        if (d1 == std::string_view::npos) return std::nullopt;
        const auto d2 = token.find('.', d1 + 1);
        if (d2 == std::string_view::npos || token.find('.', d2 + 1) != std::string_view::npos) return std::nullopt;

        const std::string_view header_b64  = token.substr(0, d1);
        const std::string_view payload_b64 = token.substr(d1 + 1, d2 - d1 - 1);
        const std::string_view sig_b64     = token.substr(d2 + 1);
        const std::string_view signing_in  = token.substr(0, d2);

        // Verify signature in constant time before trusting JSON payload
        auto expected_sig = hmac_sha256_bytes(secret_.expose(), signing_in);
        const std::string expected_b64 = base64url_encode(
            std::string_view(reinterpret_cast<const char*>(expected_sig.data()), expected_sig.size())
        );
        if (!constant_time_equal(expected_b64, sig_b64)) return std::nullopt;

        auto hdr_raw = base64url_decode(header_b64);
        auto pay_raw = base64url_decode(payload_b64);
        if (!hdr_raw || !pay_raw) return std::nullopt;

        try {
            auto hdr = Json::parse(*hdr_raw);
            if (!hdr.is_object() || hdr.value("alg", "") != "HS256") return std::nullopt;

            auto pay = Json::parse(*pay_raw);
            if (!pay.is_object()) return std::nullopt;

            const std::int64_t exp = pay.value("exp", std::int64_t{0});
            if (exp <= detail::unix_now_seconds()) return std::nullopt;

            JwtClaims c;
            c.sub     = pay.value("sub", std::string{});
            c.purpose = pay.value("purpose", std::string{});
            c.role    = pay.value("role", std::string{});
            c.iat     = pay.value("iat", std::int64_t{0});
            c.exp     = exp;
            if (!expected_purpose.empty() && c.purpose != expected_purpose) {
                return std::nullopt;
            }
            c.extra = std::move(pay);
            return c;
        } catch (...) {
            return std::nullopt;
        }
    }

    /**
     * @brief Returns Bearer JWT middleware enforcing optional `expected_purpose` and `required_role`.
     *        Populates `auth_subject`, `auth_role`, and `auth_claims` on `HttpContext`.
     */
    [[nodiscard]] web::HandlerFunc bearer_middleware(std::string expected_purpose = "",
                                                     std::string required_role = "") const {
        Secret sec = secret_;
        return [sec = std::move(sec), purpose = std::move(expected_purpose), role = std::move(required_role)](web::HttpContext& c) {
            auto auth = c.header("Authorization");
            constexpr std::string_view kPrefix = "Bearer ";
            if (!auth || auth->size() <= kPrefix.size() || auth->substr(0, kPrefix.size()) != kPrefix) {
                c.abort_with_error(401, "unauthorized", "missing bearer token");
                return;
            }
            JwtEngine engine(sec);
            auto claims = engine.verify(auth->substr(kPrefix.size()), purpose);
            if (!claims) {
                c.abort_with_error(401, "unauthorized", "invalid or expired token");
                return;
            }
            if (!role.empty() && claims->role != role) {
                c.abort_with_error(403, "forbidden", "insufficient role");
                return;
            }
            c.set("auth_subject", claims->sub);
            c.set("auth_role", claims->role);
            c.set("auth_claims", std::move(*claims));
            c.next();
        };
    }
};

/**
 * @class CsrfGuard
 * @brief Stateless HMAC-signed CSRF token generator and verifier bound to a session ID.
 */
class CsrfGuard {
    Secret secret_;

public:
    explicit CsrfGuard(Secret secret) noexcept : secret_(std::move(secret)) {}
    explicit CsrfGuard(std::string secret) noexcept : secret_(std::move(secret)) {}

    [[nodiscard]] std::string generate(std::string_view session_id) const {
        return hmac_sha256_hex(secret_.expose(), std::string("csrf:") + std::string(session_id));
    }

    [[nodiscard]] bool verify(std::string_view session_id, std::string_view token) const {
        if (session_id.empty() || token.empty()) return false;
        return constant_time_equal(generate(session_id), token);
    }

    /// Middleware checking `X-CSRF-Token` against cookie `session_cookie` on mutating HTTP verbs.
    [[nodiscard]] web::HandlerFunc middleware(std::string session_cookie = "sid",
                                              std::string header_name = "X-CSRF-Token") const {
        Secret sec = secret_;
        return [sec = std::move(sec), cookie = std::move(session_cookie), hdr = std::move(header_name)](web::HttpContext& c) {
            const auto& m = c.method();
            if (m == "GET" || m == "HEAD" || m == "OPTIONS") {
                c.next();
                return;
            }
            auto sid = c.cookie(cookie);
            auto tok = c.header(hdr);
            CsrfGuard guard(sec);
            if (!sid || !tok || !guard.verify(*sid, *tok)) {
                c.abort_with_error(403, "invalid_csrf_token", "missing or invalid CSRF token");
                return;
            }
            c.next();
        };
    }
};

} // namespace goforge::security

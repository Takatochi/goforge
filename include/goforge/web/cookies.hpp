#pragma once

/**
 * @file cookies.hpp
 * @brief RFC 6265 HTTP Cookie parsing and `Set-Cookie` serialization helpers for `goforge::web`.
 */

#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace goforge::web {

enum class SameSite : std::uint8_t {
    Lax,
    Strict,
    None
};

/**
 * @struct Cookie
 * @brief Structured HTTP response cookie serialized into a `Set-Cookie` header.
 */
struct Cookie {
    std::string name{};
    std::string value{};
    std::string path{"/"};
    std::string domain{};
    std::optional<std::int64_t> max_age_seconds{std::nullopt};
    bool http_only{true};
    bool secure{false};
    SameSite same_site{SameSite::Lax};

    [[nodiscard]] std::string serialize() const {
        std::string out;
        out.reserve(name.size() + value.size() + 64);
        out += name;
        out += '=';
        out += value;
        if (!path.empty()) {
            out += "; Path=";
            out += path;
        }
        if (!domain.empty()) {
            out += "; Domain=";
            out += domain;
        }
        if (max_age_seconds.has_value()) {
            out += "; Max-Age=";
            out += std::to_string(*max_age_seconds);
        }
        if (http_only) {
            out += "; HttpOnly";
        }
        if (secure || same_site == SameSite::None) {
            out += "; Secure";
        }
        switch (same_site) {
            case SameSite::Lax:    out += "; SameSite=Lax"; break;
            case SameSite::Strict: out += "; SameSite=Strict"; break;
            case SameSite::None:   out += "; SameSite=None"; break;
        }
        return out;
    }
};

/**
 * @brief Parses an inbound RFC 6265 `Cookie` request header (`a=1; b=2`) into a key/value map.
 */
[[nodiscard]] inline std::unordered_map<std::string, std::string> parse_cookie_header(std::string_view raw) {
    std::unordered_map<std::string, std::string> out;
    std::size_t pos = 0;
    while (pos < raw.size()) {
        auto semi = raw.find(';', pos);
        std::string_view pair = (semi == std::string_view::npos)
            ? raw.substr(pos)
            : raw.substr(pos, semi - pos);
        pos = (semi == std::string_view::npos) ? raw.size() : semi + 1;

        auto eq = pair.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view k = pair.substr(0, eq);
        std::string_view v = pair.substr(eq + 1);
        while (!k.empty() && std::isspace(static_cast<unsigned char>(k.front()))) k.remove_prefix(1);
        while (!k.empty() && std::isspace(static_cast<unsigned char>(k.back()))) k.remove_suffix(1);
        while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.remove_prefix(1);
        while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.remove_suffix(1);
        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') {
            v = v.substr(1, v.size() - 2);
        }
        if (!k.empty()) {
            out.insert_or_assign(std::string(k), std::string(v));
        }
    }
    return out;
}

} // namespace goforge::web

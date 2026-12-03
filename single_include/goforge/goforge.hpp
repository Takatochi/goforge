#pragma once
// =====================================================================================
//  goforge — single-header distribution (GENERATED FILE, DO NOT EDIT)
//  Single-Binary, Fiber-Native C++20/23 Full-Stack Web Framework on gorun:
//  Forge Wire (DI), Forge Config, Forge Router, Forge Query & Data (SQL AST ORM),
//  Forge Templates (.forge.html), Forge Pulse (Reactive UI) & Observability.
//
//  Source:  https://github.com/Takatochi/goforge
//  Author:  Artur Havor
//  License: Apache License 2.0
//
//  Regenerate with: python scripts/amalgamate.py
// =====================================================================================
// ---- begin goforge/goforge.hpp ----

/**
 * @file goforge.hpp
 * @brief Umbrella header for the goforge C++20/23 web & application framework built on gorun.
 */

// ---- begin goforge/json.hpp ----

/**
 * @file json.hpp
 * @brief Ergonomic JSON serialization, DTO binding, `std::optional<T>` support, and
 *        validation primitives powered by `nlohmann/json`.
 *
 * Provides:
 * - `goforge::Json` (alias for `nlohmann::json`) and `goforge::H` (Forge Router object map builder)
 * - Automatic `std::optional<T>` serialization/deserialization (`null` <-> `std::nullopt`)
 * - `GOFORGE_JSON_DTO(Type, fields...)` for strict DTOs (missing field -> 400 Bad Request)
 * - `GOFORGE_JSON_DTO_DEFAULT(Type, fields...)` for partial/PATCH DTOs using struct defaults
 * - Automatic `.validate()` hook detection (`ValidatableDto` concept -> 422 Unprocessable Entity)
 */

#include <concepts>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include <nlohmann/json.hpp>

// Native `std::optional<T>` support across all goforge DTOs!
namespace nlohmann {

template <typename T>
struct adl_serializer<std::optional<T>> {
    static void to_json(json& j, const std::optional<T>& opt) {
        if (opt.has_value()) {
            j = *opt;
        } else {
            j = nullptr;
        }
    }

    static void from_json(const json& j, std::optional<T>& opt) {
        if (j.is_null()) {
            opt = std::nullopt;
        } else {
            opt = j.get<T>();
        }
    }
};

} // namespace nlohmann

/**
 * @brief Declares strict JSON serialization & deserialization for a DTO struct.
 *        Missing fields or type mismatches produce a clear `400 Bad Request` bind error.
 */
#define GOFORGE_JSON_DTO(Type, ...) NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Type, __VA_ARGS__)

/**
 * @brief Declares JSON serialization & deserialization using C++ member default values
 *        for omitted JSON fields (ideal for PATCH requests, optional fields, and configs).
 */
#define GOFORGE_JSON_DTO_DEFAULT(Type, ...) NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Type, __VA_ARGS__)

namespace goforge {

/// Primary JSON value type (`nlohmann::json`).
using Json = nlohmann::json;

/// Forge Router shorthand for building inline JSON objects: `goforge::H{{"status", "ok"}, {"count", 42}}`.
using H = nlohmann::json;

/**
 * @brief Concept satisfied by DTO structs defining `std::optional<std::string> validate() const`.
 *        When satisfied, `HttpContext::bind_json<T>()` automatically runs `validate()` and responds
 *        with `422 Unprocessable Entity` if validation fails.
 */
template <typename T>
concept ValidatableDto = requires(const T& dto) {
    { dto.validate() } -> std::convertible_to<std::optional<std::string>>;
};

/**
 * @struct BindResult
 * @brief Result of parsing and validating a JSON request body into a typed DTO `T`.
 */
template <typename T>
struct BindResult {
    std::optional<T> value;
    int http_status{200};
    std::string error_code;
    std::string message;

    [[nodiscard]] bool ok() const noexcept { return value.has_value(); }
    explicit operator bool() const noexcept { return ok(); }
};

/// Builds a standardized JSON error payload: `{"error": code, "message": msg}`.
inline Json make_error_json(std::string_view error_code, std::string_view message = "") {
    Json obj = Json::object();
    obj["error"] = std::string(error_code);
    if (!message.empty()) {
        obj["message"] = std::string(message);
    }
    return obj;
}

/// Parses a raw JSON payload into a generic `goforge::Json` document with clean error reporting.
inline BindResult<Json> parse_json_body(std::string_view body) {
    BindResult<Json> res;
    if (body.empty()) {
        res.http_status = 400;
        res.error_code = "invalid_json";
        res.message = "request body is empty";
        return res;
    }
    try {
        res.value = Json::parse(body.begin(), body.end());
        res.http_status = 200;
    } catch (const Json::parse_error& ex) {
        res.http_status = 400;
        res.error_code = "invalid_json";
        res.message = ex.what();
    } catch (const std::exception& ex) {
        res.http_status = 400;
        res.error_code = "invalid_json";
        res.message = ex.what();
    }
    return res;
}

/**
 * @brief Parses JSON body into typed DTO `T`, checking schema/types (`400 Bad Request`) and
 *        invoking `dto.validate()` (`422 Unprocessable Entity`) if `T` satisfies `ValidatableDto`.
 */
template <typename T>
BindResult<T> parse_and_validate_json(std::string_view body) {
    BindResult<T> res;
    auto parsed = parse_json_body(body);
    if (!parsed.ok()) {
        res.http_status = parsed.http_status;
        res.error_code = std::move(parsed.error_code);
        res.message = std::move(parsed.message);
        return res;
    }

    try {
        T dto = parsed.value->template get<T>();
        if constexpr (ValidatableDto<T>) {
            if (auto validation_err = dto.validate(); validation_err.has_value()) {
                res.http_status = 422;
                res.error_code = "validation_failed";
                res.message = std::move(*validation_err);
                return res;
            }
        }
        res.value = std::move(dto);
        res.http_status = 200;
    } catch (const Json::type_error& ex) {
        res.http_status = 400;
        res.error_code = "invalid_payload";
        res.message = ex.what();
    } catch (const Json::out_of_range& ex) {
        res.http_status = 400;
        res.error_code = "missing_field";
        res.message = ex.what();
    } catch (const std::exception& ex) {
        res.http_status = 400;
        res.error_code = "invalid_payload";
        res.message = ex.what();
    }
    return res;
}

} // namespace goforge
// ---- end goforge/json.hpp ----
// ---- begin goforge/config.hpp ----

/**
 * @file config.hpp
 * @brief Forge Config — layered, typed configuration loader with Secret redaction,
 *        JSON files, profile overrides, `.env` parsing, environment variable nesting,
 *        CLI flag overrides, typed section binding, and fail-fast `.validate()` checks.
 */

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>



#if !defined(_WIN32)
extern char** environ;
#endif

namespace goforge {

/**
 * @class ConfigError
 * @brief Thrown when configuration loading, parsing, binding, or validation fails.
 */
class ConfigError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * @class Secret
 * @brief Redacted secret string that never leaks into logs, `std::ostream`, or JSON serialization.
 */
class Secret {
    std::string value_;

public:
    Secret() = default;
    explicit Secret(std::string val) noexcept : value_(std::move(val)) {}

    [[nodiscard]] const std::string& expose() const noexcept { return value_; }
    [[nodiscard]] bool empty() const noexcept { return value_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return value_.size(); }
    [[nodiscard]] std::string_view log_string() const noexcept { return "[REDACTED]"; }

    bool operator==(const Secret& other) const noexcept { return value_ == other.value_; }
    bool operator!=(const Secret& other) const noexcept { return value_ != other.value_; }
};

inline std::ostream& operator<<(std::ostream& os, const Secret&) {
    return os << "[REDACTED]";
}

inline void to_json(Json& j, const Secret&) {
    j = "[REDACTED]";
}

inline void from_json(const Json& j, Secret& s) {
    if (j.is_null()) {
        s = Secret{};
    } else if (j.is_string()) {
        s = Secret(j.get<std::string>());
    } else {
        s = Secret(j.dump());
    }
}

namespace config_detail {

inline std::string to_lower_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char c : sv) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

inline std::string_view trim_sv(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

inline std::vector<std::string> split_dot_path(std::string_view path) {
    std::vector<std::string> parts;
    std::size_t pos = 0;
    while (pos < path.size()) {
        auto dot = path.find('.', pos);
        if (dot == std::string_view::npos) {
            auto seg = trim_sv(path.substr(pos));
            if (!seg.empty()) parts.emplace_back(seg);
            break;
        }
        auto seg = trim_sv(path.substr(pos, dot - pos));
        if (!seg.empty()) parts.emplace_back(seg);
        pos = dot + 1;
    }
    return parts;
}

inline bool is_sensitive_key(std::string_view key) {
    std::string low = to_lower_ascii(key);
    static constexpr std::string_view kPatterns[] = {
        "secret", "password", "passwd", "token", "api_key", "apikey",
        "private_key", "credential", "auth_key", "dsn"
    };
    for (auto pat : kPatterns) {
        if (low.find(pat) != std::string::npos) return true;
    }
    return false;
}

inline void deep_merge(Json& dst, const Json& src) {
    if (!src.is_object()) {
        dst = src;
        return;
    }
    if (!dst.is_object()) {
        dst = Json::object();
    }
    for (auto it = src.begin(); it != src.end(); ++it) {
        const auto& k = it.key();
        if (it.value().is_object() && dst.contains(k) && dst[k].is_object()) {
            deep_merge(dst[k], it.value());
        } else {
            dst[k] = it.value();
        }
    }
}

inline void set_by_path(Json& root, std::string_view dot_path, Json val) {
    auto parts = split_dot_path(dot_path);
    if (parts.empty()) return;
    if (!root.is_object()) root = Json::object();
    Json* cur = &root;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        auto& next = (*cur)[parts[i]];
        if (!next.is_object()) next = Json::object();
        cur = &next;
    }
    (*cur)[parts.back()] = std::move(val);
}

inline const Json* find_by_path(const Json& root, std::string_view dot_path) noexcept {
    if (dot_path.empty()) return &root;
    const Json* cur = &root;
    std::size_t pos = 0;
    while (pos < dot_path.size()) {
        if (!cur || !cur->is_object()) return nullptr;
        auto dot = dot_path.find('.', pos);
        std::string key = (dot == std::string_view::npos)
            ? std::string(dot_path.substr(pos))
            : std::string(dot_path.substr(pos, dot - pos));
        auto it = cur->find(key);
        if (it == cur->end()) return nullptr;
        cur = &(*it);
        if (dot == std::string_view::npos) break;
        pos = dot + 1;
    }
    return cur;
}

inline Json coerce_scalar(std::string_view raw, bool quoted, std::string_view key_hint) {
    if (quoted || is_sensitive_key(key_hint)) {
        return Json(std::string(raw));
    }
    std::string low = to_lower_ascii(raw);
    if (low == "true") return Json(true);
    if (low == "false") return Json(false);
    if (low == "null") return Json(nullptr);

    if (!raw.empty()) {
        std::int64_t iv = 0;
        auto [iptr, iec] = std::from_chars(raw.data(), raw.data() + raw.size(), iv);
        if (iec == std::errc{} && iptr == raw.data() + raw.size()) {
            return Json(iv);
        }
        // Only try floating-point if it contains '.' or 'e'/'E'
        if (raw.find('.') != std::string_view::npos || raw.find('e') != std::string_view::npos || raw.find('E') != std::string_view::npos) {
            try {
                std::size_t consumed = 0;
                double dv = std::stod(std::string(raw), &consumed);
                if (consumed == raw.size()) return Json(dv);
            } catch (...) {
            }
        }
    }
    return Json(std::string(raw));
}

inline std::string env_key_to_dot_path(std::string_view raw_key) {
    std::string out;
    out.reserve(raw_key.size());
    for (std::size_t i = 0; i < raw_key.size(); ++i) {
        if (raw_key[i] == '_' && i + 1 < raw_key.size() && raw_key[i + 1] == '_') {
            out.push_back('.');
            ++i;
        } else {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(raw_key[i]))));
        }
    }
    return out;
}

inline std::string interpolate_vars(std::string_view input,
                                    const std::unordered_map<std::string, std::string>& local_vars) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '$' && i + 1 < input.size() && input[i + 1] == '{') {
            auto end = input.find('}', i + 2);
            if (end != std::string_view::npos) {
                std::string var_name(input.substr(i + 2, end - (i + 2)));
                if (auto it = local_vars.find(var_name); it != local_vars.end()) {
                    out += it->second;
                } else if (const char* ev = std::getenv(var_name.c_str())) {
                    out += ev;
                }
                i = end;
                continue;
            }
        }
        out.push_back(input[i]);
    }
    return out;
}

inline Json redact_tree(const Json& node) {
    if (node.is_object()) {
        Json out = Json::object();
        for (auto it = node.begin(); it != node.end(); ++it) {
            if (is_sensitive_key(it.key()) && !it.value().is_object()) {
                out[it.key()] = "[REDACTED]";
            } else {
                out[it.key()] = redact_tree(it.value());
            }
        }
        return out;
    }
    if (node.is_array()) {
        Json arr = Json::array();
        for (const auto& item : node) arr.push_back(redact_tree(item));
        return arr;
    }
    return node;
}

inline std::string read_file_text(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw ConfigError("Failed to open config file: " + path.string());
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

} // namespace config_detail

class ConfigBuilder;

/**
 * @class Config
 * @brief Immutable layered configuration snapshot supporting dot-path lookups,
 *        typed section binding with automatic `.validate()`, and secret-safe dumps.
 */
class Config {
    Json root_{Json::object()};
    std::string profile_{"development"};

public:
    Config() = default;
    Config(Json root, std::string profile)
        : root_(root.is_object() ? std::move(root) : Json::object()),
          profile_(std::move(profile)) {}

    [[nodiscard]] static ConfigBuilder builder();
    [[nodiscard]] static Config from_env(std::string prefix = "APP_");

    [[nodiscard]] const Json& raw() const noexcept { return root_; }
    [[nodiscard]] const std::string& profile() const noexcept { return profile_; }
    [[nodiscard]] bool is_production() const noexcept {
        auto low = config_detail::to_lower_ascii(profile_);
        return low == "production" || low == "prod";
    }
    [[nodiscard]] bool is_development() const noexcept {
        auto low = config_detail::to_lower_ascii(profile_);
        return low == "development" || low == "dev";
    }

    [[nodiscard]] bool has(std::string_view dot_path) const noexcept {
        return config_detail::find_by_path(root_, dot_path) != nullptr;
    }

    [[nodiscard]] std::optional<Json> get_json(std::string_view dot_path) const {
        if (const Json* node = config_detail::find_by_path(root_, dot_path)) {
            return std::optional<Json>(std::in_place, *node);
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string get_string(std::string_view dot_path, std::string_view fallback = "") const {
        const Json* node = config_detail::find_by_path(root_, dot_path);
        if (!node || node->is_null()) return std::string(fallback);
        if (node->is_string()) return node->get<std::string>();
        if (node->is_boolean()) return node->get<bool>() ? "true" : "false";
        if (node->is_number_integer()) return std::to_string(node->get<std::int64_t>());
        if (node->is_number_unsigned()) return std::to_string(node->get<std::uint64_t>());
        if (node->is_number_float()) return node->dump();
        return node->dump();
    }

    [[nodiscard]] std::int64_t get_int(std::string_view dot_path, std::int64_t fallback = 0) const {
        const Json* node = config_detail::find_by_path(root_, dot_path);
        if (!node || node->is_null()) return fallback;
        if (node->is_number_integer()) return node->get<std::int64_t>();
        if (node->is_number_unsigned()) return static_cast<std::int64_t>(node->get<std::uint64_t>());
        if (node->is_number_float()) return static_cast<std::int64_t>(node->get<double>());
        if (node->is_string()) {
            const auto s = node->get<std::string>();
            std::int64_t v = fallback;
            auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
            if (ec == std::errc{} && ptr == s.data() + s.size()) return v;
        }
        return fallback;
    }

    [[nodiscard]] double get_double(std::string_view dot_path, double fallback = 0.0) const {
        const Json* node = config_detail::find_by_path(root_, dot_path);
        if (!node || node->is_null()) return fallback;
        if (node->is_number()) return node->get<double>();
        if (node->is_string()) {
            try { return std::stod(node->get<std::string>()); } catch (...) { return fallback; }
        }
        return fallback;
    }

    [[nodiscard]] bool get_bool(std::string_view dot_path, bool fallback = false) const {
        const Json* node = config_detail::find_by_path(root_, dot_path);
        if (!node || node->is_null()) return fallback;
        if (node->is_boolean()) return node->get<bool>();
        if (node->is_number_integer()) return node->get<std::int64_t>() != 0;
        if (node->is_string()) {
            auto low = config_detail::to_lower_ascii(node->get<std::string>());
            if (low == "true" || low == "1" || low == "yes" || low == "on") return true;
            if (low == "false" || low == "0" || low == "no" || low == "off") return false;
        }
        return fallback;
    }

    [[nodiscard]] Secret get_secret(std::string_view dot_path, std::string_view fallback = "") const {
        return Secret(get_string(dot_path, fallback));
    }

    [[nodiscard]] Json section(std::string_view dot_path) const {
        if (const Json* node = config_detail::find_by_path(root_, dot_path); node && node->is_object()) {
            return *node;
        }
        return Json::object();
    }

    /**
     * @brief Binds a typed struct `T` from `dot_path` (or root when empty) using `GOFORGE_JSON_DTO_DEFAULT`.
     *        Automatically invokes `T::validate()` if `T` satisfies `ValidatableDto`.
     */
    template <typename T>
    [[nodiscard]] T bind(std::string_view dot_path = "") const {
        Json src = dot_path.empty() ? root_ : section(dot_path);
        T value{};
        try {
            value = src.get<T>();
        } catch (const std::exception& ex) {
            throw ConfigError("Failed to bind config section '" + std::string(dot_path) + "': " + ex.what());
        }
        if constexpr (ValidatableDto<T>) {
            if (auto err = value.validate(); err && !err->empty()) {
                throw ConfigError("Config validation failed for '" + std::string(dot_path) + "': " + *err);
            }
        }
        return value;
    }

    /// Binds section `T` (validating it immediately) and registers it as a Singleton instance in `AppBuilder` or `WebApp`.
    template <typename T, typename Builder>
    void register_section(Builder& builder, std::string_view dot_path = "") const {
        builder.provide_instance(bind<T>(dot_path));
    }

    /// Returns a human-readable JSON dump with all sensitive keys automatically redacted.
    [[nodiscard]] std::string dump_safe(int indent = 2) const {
        return config_detail::redact_tree(root_).dump(indent);
    }
};

/**
 * @class ConfigBuilder
 * @brief Fluent builder assembling layered configuration sources in strict precedence order.
 */
class ConfigBuilder {
    Json merged_{Json::object()};
    std::string profile_{"development"};
    std::unordered_map<std::string, std::string> dotenv_vars_;

    void apply_dotenv_text(std::string_view content) {
        std::size_t pos = 0;
        while (pos < content.size()) {
            auto nl = content.find('\n', pos);
            std::string_view line = (nl == std::string_view::npos)
                ? content.substr(pos)
                : content.substr(pos, nl - pos);
            pos = (nl == std::string_view::npos) ? content.size() : nl + 1;

            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            line = config_detail::trim_sv(line);
            if (line.empty() || line.front() == '#') continue;

            if (line.starts_with("export ") || line.starts_with("export\t")) {
                line = config_detail::trim_sv(line.substr(6));
            }
            auto eq = line.find('=');
            if (eq == std::string_view::npos) continue;

            std::string raw_key(config_detail::trim_sv(line.substr(0, eq)));
            std::string_view raw_val = config_detail::trim_sv(line.substr(eq + 1));
            if (raw_key.empty()) continue;

            bool quoted = false;
            std::string val;
            if (raw_val.size() >= 2 && raw_val.front() == '"' && raw_val.back() == '"') {
                quoted = true;
                std::string_view inner = raw_val.substr(1, raw_val.size() - 2);
                for (std::size_t i = 0; i < inner.size(); ++i) {
                    if (inner[i] == '\\' && i + 1 < inner.size()) {
                        char n = inner[++i];
                        if (n == 'n') val.push_back('\n');
                        else if (n == 'r') val.push_back('\r');
                        else if (n == 't') val.push_back('\t');
                        else val.push_back(n);
                    } else {
                        val.push_back(inner[i]);
                    }
                }
                val = config_detail::interpolate_vars(val, dotenv_vars_);
            } else if (raw_val.size() >= 2 && raw_val.front() == '\'' && raw_val.back() == '\'') {
                quoted = true;
                val.assign(raw_val.substr(1, raw_val.size() - 2));
            } else {
                // Strip inline unquoted comment preceded by whitespace
                for (std::size_t i = 1; i < raw_val.size(); ++i) {
                    if (raw_val[i] == '#' && std::isspace(static_cast<unsigned char>(raw_val[i - 1]))) {
                        raw_val = config_detail::trim_sv(raw_val.substr(0, i));
                        break;
                    }
                }
                val = config_detail::interpolate_vars(raw_val, dotenv_vars_);
            }

            dotenv_vars_[raw_key] = val;
            std::string dot_path = config_detail::env_key_to_dot_path(raw_key);
            config_detail::set_by_path(merged_, dot_path, config_detail::coerce_scalar(val, quoted, dot_path));
        }
    }

public:
    ConfigBuilder() = default;

    ConfigBuilder& with_profile(std::string profile) {
        if (!profile.empty()) profile_ = std::move(profile);
        return *this;
    }

    ConfigBuilder& with_profile_env(std::string_view env_var = "APP_ENV",
                                      std::string_view fallback = "development") {
        std::string key(env_var);
        if (const char* v = std::getenv(key.c_str()); v && *v) {
            profile_ = v;
        } else if (auto it = dotenv_vars_.find(key); it != dotenv_vars_.end() && !it->second.empty()) {
            profile_ = it->second;
        } else {
            profile_ = std::string(fallback);
        }
        return *this;
    }

    ConfigBuilder& add_defaults(const Json& defaults) {
        if (!defaults.is_object()) {
            throw ConfigError("Config defaults must be a JSON object");
        }
        config_detail::deep_merge(merged_, defaults);
        return *this;
    }

    ConfigBuilder& add_json_string(std::string_view json_text, std::string_view source_name = "json") {
        try {
            Json parsed = Json::parse(json_text.begin(), json_text.end());
            if (!parsed.is_object()) {
                throw ConfigError("Config source '" + std::string(source_name) + "' root must be a JSON object");
            }
            config_detail::deep_merge(merged_, parsed);
        } catch (const ConfigError&) {
            throw;
        } catch (const std::exception& ex) {
            throw ConfigError("Invalid JSON in '" + std::string(source_name) + "': " + ex.what());
        }
        return *this;
    }

    ConfigBuilder& add_json_file(const std::filesystem::path& path, bool optional = false) {
        if (!std::filesystem::exists(path)) {
            if (optional) return *this;
            throw ConfigError("Required config file not found: " + path.string());
        }
        return add_json_string(config_detail::read_file_text(path), path.string());
    }

    /// Loads `<dir>/<base_name>.<profile>.json` if present (always optional).
    ConfigBuilder& add_profile_json(const std::filesystem::path& dir, std::string_view base_name = "config") {
        if (profile_.empty()) return *this;
        auto p = dir / (std::string(base_name) + "." + profile_ + ".json");
        return add_json_file(p, /*optional=*/true);
    }

    ConfigBuilder& add_dotenv_string(std::string_view content) {
        apply_dotenv_text(content);
        return *this;
    }

    ConfigBuilder& add_dotenv_file(const std::filesystem::path& path = ".env", bool optional = true) {
        if (!std::filesystem::exists(path)) {
            if (optional) return *this;
            throw ConfigError("Required .env file not found: " + path.string());
        }
        apply_dotenv_text(config_detail::read_file_text(path));
        return *this;
    }

    /**
     * @brief Loads environment variables matching `prefix` (e.g. `APP_HTTP__PORT=9090` -> `http.port`).
     *        Double underscores (`__`) create nested JSON objects.
     */
    ConfigBuilder& add_env(std::string prefix = "APP_") {
#if defined(_WIN32)
        char** envp = _environ;
#else
        char** envp = environ;
#endif
        if (!envp) return *this;
        for (char** cur = envp; *cur != nullptr; ++cur) {
            std::string_view entry(*cur);
            auto eq = entry.find('=');
            if (eq == std::string_view::npos) continue;
            std::string_view key = entry.substr(0, eq);
            std::string_view val = entry.substr(eq + 1);
            if (!prefix.empty()) {
                if (!key.starts_with(prefix)) continue;
                key.remove_prefix(prefix.size());
            }
            if (key.empty()) continue;
            std::string dot_path = config_detail::env_key_to_dot_path(key);
            if (dot_path == "env" || dot_path == "profile") {
                profile_ = std::string(val);
            }
            config_detail::set_by_path(merged_, dot_path, config_detail::coerce_scalar(val, false, dot_path));
        }
        return *this;
    }

    /**
     * @brief Parses CLI flags: `--http.port=9090`, `--http.port 9090`, `--debug` (`true`), `--no-debug` (`false`).
     */
    ConfigBuilder& add_cli(int argc, const char* const* argv) {
        for (int i = 1; i < argc; ++i) {
            if (!argv[i]) continue;
            std::string_view arg(argv[i]);
            if (!arg.starts_with("--") || arg.size() <= 2) continue;
            arg.remove_prefix(2);

            auto eq = arg.find('=');
            if (eq != std::string_view::npos) {
                std::string key = config_detail::to_lower_ascii(arg.substr(0, eq));
                std::string_view val = arg.substr(eq + 1);
                if (key == "env" || key == "profile") profile_ = std::string(val);
                config_detail::set_by_path(merged_, key, config_detail::coerce_scalar(val, false, key));
            } else if (arg.starts_with("no-") && arg.size() > 3) {
                std::string key = config_detail::to_lower_ascii(arg.substr(3));
                config_detail::set_by_path(merged_, key, Json(false));
            } else {
                std::string key = config_detail::to_lower_ascii(arg);
                if (i + 1 < argc && argv[i + 1] && !std::string_view(argv[i + 1]).starts_with("--")) {
                    std::string_view val(argv[++i]);
                    if (key == "env" || key == "profile") profile_ = std::string(val);
                    config_detail::set_by_path(merged_, key, config_detail::coerce_scalar(val, false, key));
                } else {
                    config_detail::set_by_path(merged_, key, Json(true));
                }
            }
        }
        return *this;
    }

    ConfigBuilder& add_cli(int argc, char** argv) {
        return add_cli(argc, const_cast<const char* const*>(argv));
    }

    ConfigBuilder& set(std::string_view dot_path, Json value) {
        config_detail::set_by_path(merged_, dot_path, std::move(value));
        return *this;
    }

    [[nodiscard]] Config build() const {
        return Config(merged_, profile_);
    }
};

inline ConfigBuilder Config::builder() {
    return ConfigBuilder{};
}

inline Config Config::from_env(std::string prefix) {
    return ConfigBuilder{}.with_profile_env().add_env(std::move(prefix)).build();
}

} // namespace goforge
// ---- end goforge/config.hpp ----
// ---- begin goforge/query.hpp ----

/**
 * @file query.hpp
 * @brief Fluent C# / Forge Data Query Engine (`goforge::query`) with Compile-Time Expression Trees (AST),
 *        member-pointer selectors, `it` placeholder expressions, opt-in short lambda macros (`GF_FN`),
 *        entity column reflection (`GOFORGE_MODEL`), and JSON-ready pagination (`Page<T>`).
 *
 * Designed as a unified query foundation:
 * - Today: zero-overhead fluent in-memory querying (`from(users).where(col(&User::age) >= 18).order_by(&User::name).to_vec()`).
 * - Future (`goforge::data`): the exact same compile-time AST (`ColExpr`, `CmpExpr`, `LogicExpr`, `StrExpr`,
 *   `InExpr`, `BetweenExpr`, `NullCheckExpr`, `EntityMeta<T>`) compiles directly to parameterized SQL for an
 *   Entity Framework-style `DbContext` / `DbSet<T>`.
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <numeric>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>



// ============================================================================
// Opt-in Concise Lambda Shorthand Macros (zero runtime overhead)
// ============================================================================

/// Concise single-parameter expression lambda: `GF_FN(u, u.age >= 18 && u.active)`
#ifndef GF_FN
#define GF_FN(param, expr) [&](const auto& param) { return (expr); }
#endif

/// Concise two-parameter expression lambda: `GF_FN2(acc, u, acc + u.score)`
#ifndef GF_FN2
#define GF_FN2(p1, p2, expr) [&](const auto& p1, const auto& p2) { return (expr); }
#endif

/// Concise mutable action lambda: `GF_ACT(u, u.score += 10)`
#ifndef GF_ACT
#define GF_ACT(param, ...) [&](auto& param) { __VA_ARGS__; }
#endif

// ============================================================================
// Preprocessor Foreach Helpers for GOFORGE_MODEL (pure standard C++20, up to 24 fields)
// ============================================================================
#define GOFORGE_PP_EXPAND(x) x
#define GOFORGE_PP_NARG(...) GOFORGE_PP_EXPAND(GOFORGE_PP_NARG_IMPL(__VA_ARGS__, \
    24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0))
#define GOFORGE_PP_NARG_IMPL( \
    _1,_2,_3,_4,_5,_6,_7,_8,_9,_10,_11,_12,_13,_14,_15,_16,_17,_18,_19,_20,_21,_22,_23,_24,N,...) N

#define GOFORGE_PP_CAT(a, b) GOFORGE_PP_CAT_IMPL(a, b)
#define GOFORGE_PP_CAT_IMPL(a, b) a##b

#define GOFORGE_PP_FE_1(m, t, x) m(t, x)
#define GOFORGE_PP_FE_2(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_1(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_3(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_2(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_4(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_3(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_5(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_4(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_6(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_5(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_7(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_6(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_8(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_7(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_9(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_8(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_10(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_9(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_11(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_10(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_12(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_11(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_13(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_12(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_14(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_13(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_15(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_14(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_16(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_15(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_17(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_16(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_18(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_17(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_19(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_18(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_20(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_19(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_21(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_20(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_22(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_21(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_23(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_22(m, t, __VA_ARGS__))
#define GOFORGE_PP_FE_24(m, t, x, ...) m(t, x), GOFORGE_PP_EXPAND(GOFORGE_PP_FE_23(m, t, __VA_ARGS__))

#define GOFORGE_PP_FOR_EACH(m, t, ...) \
    GOFORGE_PP_EXPAND(GOFORGE_PP_CAT(GOFORGE_PP_FE_, GOFORGE_PP_NARG(__VA_ARGS__))(m, t, __VA_ARGS__))

#define GOFORGE_MODEL_FIELD_PAIR(Type, field) \
    ::goforge::query::TypedField<Type, decltype(Type::field)>{#field, &Type::field}

namespace goforge::query {

// ============================================================================
// Entity Metadata (Compile-Time Reflection for Query AST & Future SQL ORM)
// ============================================================================

template <typename Obj, typename MemberT>
struct TypedField {
    std::string_view name;
    MemberT Obj::* ptr;
};

template <typename Obj>
struct EntityMeta {
    static constexpr bool registered = false;
    static constexpr std::string_view table_name = "";
    static constexpr std::tuple<> fields() noexcept { return {}; }
};

/// Resolves the compile-time column name of a member pointer if `Obj` was declared with `GOFORGE_MODEL`.
template <typename Obj, typename MemberT>
constexpr std::string_view column_name_of(MemberT Obj::* ptr) noexcept {
    if constexpr (EntityMeta<Obj>::registered) {
        std::string_view found{};
        std::apply([&](const auto&... f) {
            (([&] {
                if constexpr (std::is_same_v<decltype(f.ptr), MemberT Obj::*>) {
                    if (f.ptr == ptr) {
                        found = f.name;
                    }
                }
            }()), ...);
        }, EntityMeta<Obj>::fields());
        return found;
    }
    return {};
}

/// Returns the table name of `Obj` if declared with `GOFORGE_MODEL` / `GOFORGE_MODEL_TABLE`.
template <typename Obj>
constexpr std::string_view table_name_of() noexcept {
    return EntityMeta<Obj>::table_name;
}

// ============================================================================
// Compile-Time Expression Tree (AST) — Unified In-Memory & Future SQL Contract
// ============================================================================

struct ExprBase {};

template <typename T>
concept IsExpr = std::derived_from<std::remove_cvref_t<T>, ExprBase>;

enum class CmpOp : std::uint8_t { Eq, Ne, Lt, Le, Gt, Ge };
enum class LogicOp : std::uint8_t { And, Or };
enum class StrOp : std::uint8_t { Contains, IContains, StartsWith, EndsWith };
enum class ArithOp : std::uint8_t { Add, Sub, Mul, Div };

namespace detail {

template <typename T>
struct IsOptional : std::false_type {};

template <typename T>
struct IsOptional<std::optional<T>> : std::true_type {};

inline std::string_view to_sv(const std::string& s) noexcept { return s; }
inline std::string_view to_sv(std::string_view sv) noexcept { return sv; }
inline std::string_view to_sv(const char* s) noexcept { return s ? std::string_view(s) : std::string_view{}; }

template <typename T>
inline std::optional<std::string_view> to_opt_sv(const std::optional<T>& opt) noexcept {
    if (!opt.has_value()) return std::nullopt;
    return to_sv(*opt);
}

template <typename T>
inline std::optional<std::string_view> to_opt_sv(const T& v) noexcept {
    return to_sv(v);
}

inline bool icontains_sv(std::string_view hay, std::string_view needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > hay.size()) return false;
    auto it = std::search(
        hay.begin(), hay.end(),
        needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        }
    );
    return it != hay.end();
}

template <typename A, typename B>
constexpr bool compare_values(CmpOp op, const A& a, const B& b) {
    if constexpr (IsOptional<std::remove_cvref_t<A>>::value && !IsOptional<std::remove_cvref_t<B>>::value) {
        if (!a.has_value()) return op == CmpOp::Ne;
        return compare_values(op, *a, b);
    } else if constexpr (!IsOptional<std::remove_cvref_t<A>>::value && IsOptional<std::remove_cvref_t<B>>::value) {
        if (!b.has_value()) return op == CmpOp::Ne;
        return compare_values(op, a, *b);
    } else {
        switch (op) {
            case CmpOp::Eq: return a == b;
            case CmpOp::Ne: return a != b;
            case CmpOp::Lt: return a < b;
            case CmpOp::Le: return a <= b;
            case CmpOp::Gt: return a > b;
            case CmpOp::Ge: return a >= b;
        }
        return false;
    }
}

template <typename T>
auto normalize_literal(T&& v) {
    using NoRef = std::remove_reference_t<T>;
    using Clean = std::decay_t<T>;
    if constexpr (std::is_array_v<NoRef> && std::is_same_v<std::remove_cv_t<std::remove_extent_t<NoRef>>, char>) {
        return std::string(v);
    } else if constexpr (std::is_same_v<Clean, const char*> || std::is_same_v<Clean, char*>) {
        return v ? std::string(v) : std::string{};
    } else if constexpr (std::is_same_v<Clean, std::string_view>) {
        return std::string(v);
    } else {
        return std::forward<T>(v);
    }
}

} // namespace detail

/// AST literal value leaf node (exposes `.value` for future SQL bind parameter extraction).
template <typename T>
struct LiteralExpr : ExprBase {
    T value;

    constexpr explicit LiteralExpr(T v) : value(std::move(v)) {}

    template <typename Elem>
    constexpr const T& eval(const Elem&) const noexcept {
        return value;
    }
};

template <typename T>
auto wrap_expr(T&& x) {
    if constexpr (IsExpr<T>) {
        return std::forward<T>(x);
    } else {
        auto lit = detail::normalize_literal(std::forward<T>(x));
        return LiteralExpr<std::decay_t<decltype(lit)>>(std::move(lit));
    }
}

/// AST comparison node (`lhs <op> rhs`).
template <CmpOp Op, typename Lhs, typename Rhs>
struct CmpExpr : ExprBase {
    static constexpr CmpOp op = Op;
    Lhs lhs;
    Rhs rhs;

    template <typename Elem>
    constexpr bool eval(const Elem& elem) const {
        return detail::compare_values(Op, lhs.eval(elem), rhs.eval(elem));
    }

    template <typename Elem>
    constexpr bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST logical node (`lhs && rhs` or `lhs || rhs`).
template <LogicOp Op, typename Lhs, typename Rhs>
struct LogicExpr : ExprBase {
    static constexpr LogicOp op = Op;
    Lhs lhs;
    Rhs rhs;

    template <typename Elem>
    constexpr bool eval(const Elem& elem) const {
        if constexpr (Op == LogicOp::And) {
            return static_cast<bool>(lhs.eval(elem)) && static_cast<bool>(rhs.eval(elem));
        } else {
            return static_cast<bool>(lhs.eval(elem)) || static_cast<bool>(rhs.eval(elem));
        }
    }

    template <typename Elem>
    constexpr bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST logical negation node (`!inner`).
template <typename Inner>
struct NotExpr : ExprBase {
    Inner inner;

    template <typename Elem>
    constexpr bool eval(const Elem& elem) const {
        return !static_cast<bool>(inner.eval(elem));
    }

    template <typename Elem>
    constexpr bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST arithmetic node (`lhs + rhs`, `-`, `*`, `/`).
template <ArithOp Op, typename Lhs, typename Rhs>
struct ArithExpr : ExprBase {
    static constexpr ArithOp op = Op;
    Lhs lhs;
    Rhs rhs;

    template <typename Elem>
    constexpr auto eval(const Elem& elem) const {
        if constexpr (Op == ArithOp::Add) return lhs.eval(elem) + rhs.eval(elem);
        else if constexpr (Op == ArithOp::Sub) return lhs.eval(elem) - rhs.eval(elem);
        else if constexpr (Op == ArithOp::Mul) return lhs.eval(elem) * rhs.eval(elem);
        else return lhs.eval(elem) / rhs.eval(elem);
    }

    template <typename Elem>
    constexpr auto operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST string predicate node (`LIKE '%...%'`, `LIKE '...%'`, `LIKE '%...'`, case-insensitive contains).
template <StrOp Op, typename Target>
struct StrExpr : ExprBase {
    static constexpr StrOp op = Op;
    Target target;
    std::string pattern;

    template <typename Elem>
    bool eval(const Elem& elem) const {
        auto opt_sv = detail::to_opt_sv(target.eval(elem));
        if (!opt_sv.has_value()) return false;
        std::string_view s = *opt_sv;
        if constexpr (Op == StrOp::Contains) {
            return s.find(pattern) != std::string_view::npos;
        } else if constexpr (Op == StrOp::IContains) {
            return detail::icontains_sv(s, pattern);
        } else if constexpr (Op == StrOp::StartsWith) {
            return s.starts_with(pattern);
        } else {
            return s.ends_with(pattern);
        }
    }

    template <typename Elem>
    bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST set-membership node (`IN (...)` / `NOT IN (...)`).
template <typename Target, typename ValT, bool Negated = false>
struct InExpr : ExprBase {
    static constexpr bool negated = Negated;
    Target target;
    std::vector<ValT> values;

    template <typename Elem>
    bool eval(const Elem& elem) const {
        const auto& v = target.eval(elem);
        bool found = false;
        for (const auto& candidate : values) {
            if (detail::compare_values(CmpOp::Eq, v, candidate)) {
                found = true;
                break;
            }
        }
        return Negated ? !found : found;
    }

    template <typename Elem>
    bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST inclusive range node (`BETWEEN lo AND hi`).
template <typename Target, typename LoT, typename HiT>
struct BetweenExpr : ExprBase {
    Target target;
    LoT lo;
    HiT hi;

    template <typename Elem>
    constexpr bool eval(const Elem& elem) const {
        const auto& v = target.eval(elem);
        return detail::compare_values(CmpOp::Ge, v, lo) &&
               detail::compare_values(CmpOp::Le, v, hi);
    }

    template <typename Elem>
    constexpr bool operator()(const Elem& elem) const {
        return eval(elem);
    }
};

/// AST nullability node (`IS NULL` / `IS NOT NULL` for `std::optional<T>` fields).
template <typename Target, bool ExpectNull>
struct NullCheckExpr : ExprBase {
    static constexpr bool expect_null = ExpectNull;
    Target target;

    template <typename Elem>
    constexpr bool eval(const Elem& elem) const noexcept {
        const auto& v = target.eval(elem);
        if constexpr (detail::IsOptional<std::remove_cvref_t<decltype(v)>>::value) {
            return ExpectNull ? !v.has_value() : v.has_value();
        } else {
            return !ExpectNull;
        }
    }

    template <typename Elem>
    constexpr bool operator()(const Elem& elem) const noexcept {
        return eval(elem);
    }
};

/// Mixin giving `ColExpr` and `IdentityExpr` fluent predicate methods (`.contains()`, `.in()`, `.between()`, `.is_null()`).
template <typename Derived>
struct ExprMethods : ExprBase {
    const Derived& self() const noexcept { return static_cast<const Derived&>(*this); }

    StrExpr<StrOp::Contains, Derived> contains(std::string_view s) const {
        return StrExpr<StrOp::Contains, Derived>{{}, self(), std::string(s)};
    }

    StrExpr<StrOp::IContains, Derived> icontains(std::string_view s) const {
        return StrExpr<StrOp::IContains, Derived>{{}, self(), std::string(s)};
    }

    StrExpr<StrOp::StartsWith, Derived> starts_with(std::string_view s) const {
        return StrExpr<StrOp::StartsWith, Derived>{{}, self(), std::string(s)};
    }

    StrExpr<StrOp::EndsWith, Derived> ends_with(std::string_view s) const {
        return StrExpr<StrOp::EndsWith, Derived>{{}, self(), std::string(s)};
    }

    template <typename V>
    auto in(std::initializer_list<V> list) const {
        using StoredT = std::decay_t<decltype(detail::normalize_literal(std::declval<V>()))>;
        std::vector<StoredT> vals;
        vals.reserve(list.size());
        for (const auto& item : list) vals.push_back(detail::normalize_literal(item));
        return InExpr<Derived, StoredT, false>{{}, self(), std::move(vals)};
    }

    template <typename V>
    auto in(std::vector<V> vals) const {
        return InExpr<Derived, V, false>{{}, self(), std::move(vals)};
    }

    template <typename V>
    auto not_in(std::initializer_list<V> list) const {
        using StoredT = std::decay_t<decltype(detail::normalize_literal(std::declval<V>()))>;
        std::vector<StoredT> vals;
        vals.reserve(list.size());
        for (const auto& item : list) vals.push_back(detail::normalize_literal(item));
        return InExpr<Derived, StoredT, true>{{}, self(), std::move(vals)};
    }

    template <typename Lo, typename Hi>
    auto between(Lo&& lo, Hi&& hi) const {
        auto lo_n = detail::normalize_literal(std::forward<Lo>(lo));
        auto hi_n = detail::normalize_literal(std::forward<Hi>(hi));
        return BetweenExpr<Derived, std::decay_t<decltype(lo_n)>, std::decay_t<decltype(hi_n)>>{
            {}, self(), std::move(lo_n), std::move(hi_n)
        };
    }

    NullCheckExpr<Derived, true> is_null() const noexcept {
        return NullCheckExpr<Derived, true>{{}, self()};
    }

    NullCheckExpr<Derived, false> is_not_null() const noexcept {
        return NullCheckExpr<Derived, false>{{}, self()};
    }
};

/// AST column/field descriptor node (`col(&User::age)`). Carries both member pointer & column name for SQL.
template <typename Obj, typename MemberT>
struct ColExpr : ExprMethods<ColExpr<Obj, MemberT>> {
    using object_type = Obj;
    using member_type = MemberT;

    MemberT Obj::* ptr;
    std::string_view name{};

    constexpr ColExpr(MemberT Obj::* p, std::string_view col_name = {}) noexcept
        : ptr(p), name(col_name) {}

    constexpr const MemberT& eval(const Obj& obj) const noexcept {
        return obj.*ptr;
    }

    constexpr const MemberT& operator()(const Obj& obj) const noexcept {
        return obj.*ptr;
    }
};

/// AST identity node (`it`) for querying primitive/value collections (`from(nums).where(it > 10)`).
struct IdentityExpr : ExprMethods<IdentityExpr> {
    template <typename T>
    constexpr const T& eval(const T& x) const noexcept {
        return x;
    }

    template <typename T>
    constexpr const T& operator()(const T& x) const noexcept {
        return x;
    }
};

/// Global identity placeholder for primitive/value expressions: `from(nums).where(it > 5 && it < 20)`.
inline constexpr IdentityExpr it{};

/// Creates a compile-time `ColExpr` AST node for a struct field (auto-attaches column name if `GOFORGE_MODEL` was used).
template <typename Obj, typename MemberT>
constexpr ColExpr<Obj, MemberT> col(MemberT Obj::* ptr, std::string_view custom_name = {}) noexcept {
    return ColExpr<Obj, MemberT>(ptr, custom_name.empty() ? column_name_of(ptr) : custom_name);
}

/// Alias for `col(&Type::member)`.
template <typename Obj, typename MemberT>
constexpr ColExpr<Obj, MemberT> field(MemberT Obj::* ptr, std::string_view custom_name = {}) noexcept {
    return col(ptr, custom_name);
}

// ---- Comparison Operators on AST Expressions ----
template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator==(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Eq, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator!=(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Ne, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator<(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Lt, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator<=(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Le, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator>(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Gt, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator>=(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return CmpExpr<CmpOp::Ge, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

// ---- Logical Operators on AST Expressions ----
template <IsExpr L, IsExpr R>
auto operator&&(L&& l, R&& r) {
    return LogicExpr<LogicOp::And, std::decay_t<L>, std::decay_t<R>>{{}, std::forward<L>(l), std::forward<R>(r)};
}

template <IsExpr L, IsExpr R>
auto operator||(L&& l, R&& r) {
    return LogicExpr<LogicOp::Or, std::decay_t<L>, std::decay_t<R>>{{}, std::forward<L>(l), std::forward<R>(r)};
}

template <IsExpr E>
auto operator!(E&& e) {
    return NotExpr<std::decay_t<E>>{{}, std::forward<E>(e)};
}

// ---- Arithmetic Operators on AST Expressions ----
template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator+(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return ArithExpr<ArithOp::Add, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator-(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return ArithExpr<ArithOp::Sub, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator*(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return ArithExpr<ArithOp::Mul, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

template <typename L, typename R> requires (IsExpr<L> || IsExpr<R>)
auto operator/(L&& l, R&& r) {
    auto wl = wrap_expr(std::forward<L>(l));
    auto wr = wrap_expr(std::forward<R>(r));
    return ArithExpr<ArithOp::Div, decltype(wl), decltype(wr)>{{}, std::move(wl), std::move(wr)};
}

// ---- Uniform Evaluator for AST Expressions, Member Pointers, and Callables / GF_FN ----
namespace detail {

template <typename Fn, typename Elem>
constexpr decltype(auto) eval_fn(const Fn& fn, const Elem& elem) {
    if constexpr (IsExpr<Fn>) {
        return fn.eval(elem);
    } else {
        return std::invoke(fn, elem);
    }
}

} // namespace detail

// ============================================================================
// Pagination Result (`Page<T>`) & Grouping Result (`Group<K, V>`)
// ============================================================================

/**
 * @struct Page
 * @brief REST-ready paginated query slice with automatic `nlohmann::json` serialization.
 */
template <typename T>
struct Page {
    std::vector<T> items;
    std::size_t total{0};
    std::size_t page{1};
    std::size_t page_size{20};
    std::size_t total_pages{0};
    bool has_next{false};
    bool has_prev{false};
};

/**
 * @struct Group
 * @brief Grouped bucket returned by `QuerySeq<T>::group_by(key)`.
 */
template <typename K, typename V>
struct Group {
    K key;
    std::vector<V> items;

    [[nodiscard]] std::size_t count() const noexcept { return items.size(); }

    template <typename Selector>
    [[nodiscard]] auto sum(Selector&& sel) const {
        using ValT = std::remove_cvref_t<decltype(detail::eval_fn(sel, items.front()))>;
        ValT total{};
        for (const auto& item : items) {
            total += detail::eval_fn(sel, item);
        }
        return total;
    }

    template <typename Selector>
    [[nodiscard]] std::optional<double> avg(Selector&& sel) const {
        if (items.empty()) return std::nullopt;
        double total = 0.0;
        for (const auto& item : items) {
            total += static_cast<double>(detail::eval_fn(sel, item));
        }
        return total / static_cast<double>(items.size());
    }
};

// ============================================================================
// Fluent Query Sequence (`QuerySeq<T>` & `OrderedQuerySeq<T, Cmp>`)
// ============================================================================

template <typename T, typename Cmp>
class OrderedQuerySeq;

/**
 * @class QuerySeq
 * @brief Fluent C# / Forge Data in-memory query builder accepting compile-time AST expressions
 *        (`col(&User::age) >= 18`, `it > 10`), member pointers (`&User::name`), or callables (`GF_FN`).
 */
template <typename T>
class QuerySeq {
protected:
    std::vector<T> data_;

public:
    using value_type = T;

    QuerySeq() = default;
    explicit QuerySeq(std::vector<T> data) : data_(std::move(data)) {}

    // ---- Iterators (allows range-based for loops directly on QuerySeq) ----
    [[nodiscard]] auto begin() noexcept { return data_.begin(); }
    [[nodiscard]] auto end() noexcept { return data_.end(); }
    [[nodiscard]] auto begin() const noexcept { return data_.begin(); }
    [[nodiscard]] auto end() const noexcept { return data_.end(); }

    // ---- Filtering ----
    template <typename Pred>
    [[nodiscard]] QuerySeq<T> where(Pred&& pred) const {
        std::vector<T> out;
        out.reserve(data_.size());
        for (const auto& item : data_) {
            if (static_cast<bool>(detail::eval_fn(pred, item))) {
                out.push_back(item);
            }
        }
        return QuerySeq<T>(std::move(out));
    }

    // ---- Projection ----
    template <typename Selector>
    [[nodiscard]] auto select(Selector&& sel) const {
        using OutT = std::remove_cvref_t<decltype(detail::eval_fn(sel, std::declval<const T&>()))>;
        std::vector<OutT> out;
        out.reserve(data_.size());
        for (const auto& item : data_) {
            out.push_back(detail::eval_fn(sel, item));
        }
        return QuerySeq<OutT>(std::move(out));
    }

    template <typename Selector>
    [[nodiscard]] auto select_many(Selector&& sel) const {
        using RangeT = std::remove_cvref_t<decltype(detail::eval_fn(sel, std::declval<const T&>()))>;
        using ElemT = std::ranges::range_value_t<RangeT>;
        std::vector<ElemT> out;
        for (const auto& item : data_) {
            const auto& sub = detail::eval_fn(sel, item);
            for (const auto& sub_elem : sub) {
                out.push_back(sub_elem);
            }
        }
        return QuerySeq<ElemT>(std::move(out));
    }

    // ---- Ordering (supports chained .then_by() / .then_by_desc()) ----
    template <typename KeySelector>
    [[nodiscard]] auto order_by(KeySelector&& key) const;

    template <typename KeySelector>
    [[nodiscard]] auto order_by_desc(KeySelector&& key) const;

    // ---- Slicing & Reordering ----
    [[nodiscard]] QuerySeq<T> skip(std::size_t n) const {
        if (n >= data_.size()) return QuerySeq<T>{};
        return QuerySeq<T>(std::vector<T>(data_.begin() + static_cast<std::ptrdiff_t>(n), data_.end()));
    }

    [[nodiscard]] QuerySeq<T> take(std::size_t n) const {
        std::size_t count = std::min(n, data_.size());
        return QuerySeq<T>(std::vector<T>(data_.begin(), data_.begin() + static_cast<std::ptrdiff_t>(count)));
    }

    [[nodiscard]] QuerySeq<T> slice(std::size_t offset, std::size_t count) const {
        return skip(offset).take(count);
    }

    [[nodiscard]] QuerySeq<T> reverse() const {
        std::vector<T> out = data_;
        std::reverse(out.begin(), out.end());
        return QuerySeq<T>(std::move(out));
    }

    // ---- Deduplication ----
    [[nodiscard]] QuerySeq<T> distinct() const {
        std::vector<T> out;
        out.reserve(data_.size());
        for (const auto& item : data_) {
            if (std::find(out.begin(), out.end(), item) == out.end()) {
                out.push_back(item);
            }
        }
        return QuerySeq<T>(std::move(out));
    }

    template <typename KeySelector>
    [[nodiscard]] QuerySeq<T> distinct_by(KeySelector&& key) const {
        using KeyT = std::remove_cvref_t<decltype(detail::eval_fn(key, std::declval<const T&>()))>;
        std::vector<T> out;
        out.reserve(data_.size());
        std::vector<KeyT> seen;
        seen.reserve(data_.size());
        for (const auto& item : data_) {
            KeyT k = detail::eval_fn(key, item);
            if (std::find(seen.begin(), seen.end(), k) == seen.end()) {
                seen.push_back(std::move(k));
                out.push_back(item);
            }
        }
        return QuerySeq<T>(std::move(out));
    }

    // ---- Grouping (preserves insertion order of groups) ----
    template <typename KeySelector>
    [[nodiscard]] auto group_by(KeySelector&& key) const {
        using KeyT = std::remove_cvref_t<decltype(detail::eval_fn(key, std::declval<const T&>()))>;
        std::vector<Group<KeyT, T>> groups;
        for (const auto& item : data_) {
            KeyT k = detail::eval_fn(key, item);
            auto it_g = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.key == k; });
            if (it_g == groups.end()) {
                groups.push_back(Group<KeyT, T>{std::move(k), {item}});
            } else {
                it_g->items.push_back(item);
            }
        }
        return QuerySeq<Group<KeyT, T>>(std::move(groups));
    }

    // ---- Inner Join ----
    template <std::ranges::input_range InnerRange, typename OuterKey, typename InnerKey, typename Combiner>
    [[nodiscard]] auto join(const InnerRange& inner,
                            OuterKey&& outer_key,
                            InnerKey&& inner_key,
                            Combiner&& combiner) const {
        using InnerT = std::ranges::range_value_t<InnerRange>;
        using OutT = std::remove_cvref_t<std::invoke_result_t<Combiner, const T&, const InnerT&>>;
        std::vector<OutT> out;
        for (const auto& o : data_) {
            auto ok = detail::eval_fn(outer_key, o);
            for (const auto& in : inner) {
                if (ok == detail::eval_fn(inner_key, in)) {
                    out.push_back(std::invoke(combiner, o, in));
                }
            }
        }
        return QuerySeq<OutT>(std::move(out));
    }

    // ---- Concatenation ----
    template <std::ranges::input_range OtherRange>
    [[nodiscard]] QuerySeq<T> concat(const OtherRange& other) const {
        std::vector<T> out = data_;
        for (const auto& item : other) {
            out.push_back(item);
        }
        return QuerySeq<T>(std::move(out));
    }

    // ---- Terminal / Materialization Operations ----
    [[nodiscard]] std::vector<T> to_vec() const & { return data_; }
    [[nodiscard]] std::vector<T> to_vec() && noexcept { return std::move(data_); }

    template <typename KeySelector>
    [[nodiscard]] auto to_map(KeySelector&& key) const {
        using KeyT = std::remove_cvref_t<decltype(detail::eval_fn(key, std::declval<const T&>()))>;
        std::unordered_map<KeyT, T> map;
        map.reserve(data_.size());
        for (const auto& item : data_) {
            map.insert_or_assign(detail::eval_fn(key, item), item);
        }
        return map;
    }

    /// Returns a 1-based paginated slice (`Page<T>`), directly serializable to JSON by `goforge`.
    [[nodiscard]] Page<T> paginate(std::size_t page, std::size_t page_size) const {
        if (page == 0) page = 1;
        if (page_size == 0) page_size = 20;

        Page<T> p;
        p.total = data_.size();
        p.page = page;
        p.page_size = page_size;
        p.total_pages = (p.total == 0) ? 0 : (1 + (p.total - 1) / page_size);
        p.has_prev = page > 1 && p.total > 0;
        p.has_next = page < p.total_pages;

        if (p.total > 0 && (page - 1) <= (p.total - 1) / page_size) {
            const std::size_t offset = (page - 1) * page_size;
            const std::size_t cnt = std::min(page_size, data_.size() - offset);
            p.items.assign(
                data_.begin() + static_cast<std::ptrdiff_t>(offset),
                data_.begin() + static_cast<std::ptrdiff_t>(offset + cnt)
            );
        }
        return p;
    }

    [[nodiscard]] std::optional<T> first() const {
        if (data_.empty()) return std::nullopt;
        return data_.front();
    }

    template <typename Pred>
    [[nodiscard]] std::optional<T> first(Pred&& pred) const {
        for (const auto& item : data_) {
            if (static_cast<bool>(detail::eval_fn(pred, item))) {
                return item;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] T first_or(T fallback) const {
        return data_.empty() ? std::move(fallback) : data_.front();
    }

    [[nodiscard]] std::optional<T> last() const {
        if (data_.empty()) return std::nullopt;
        return data_.back();
    }

    [[nodiscard]] std::optional<T> single() const {
        if (data_.empty()) return std::nullopt;
        if (data_.size() > 1) {
            throw std::runtime_error("QuerySeq::single() found more than one element.");
        }
        return data_.front();
    }

    [[nodiscard]] std::size_t count() const noexcept { return data_.size(); }

    template <typename Pred>
    [[nodiscard]] std::size_t count(Pred&& pred) const {
        std::size_t c = 0;
        for (const auto& item : data_) {
            if (static_cast<bool>(detail::eval_fn(pred, item))) ++c;
        }
        return c;
    }

    [[nodiscard]] bool empty() const noexcept { return data_.empty(); }
    [[nodiscard]] bool any() const noexcept { return !data_.empty(); }

    template <typename Pred>
    [[nodiscard]] bool any(Pred&& pred) const {
        for (const auto& item : data_) {
            if (static_cast<bool>(detail::eval_fn(pred, item))) return true;
        }
        return false;
    }

    template <typename Pred>
    [[nodiscard]] bool all(Pred&& pred) const {
        for (const auto& item : data_) {
            if (!static_cast<bool>(detail::eval_fn(pred, item))) return false;
        }
        return true;
    }

    template <typename Pred>
    [[nodiscard]] bool none(Pred&& pred) const {
        return !any(std::forward<Pred>(pred));
    }

    // ---- Aggregations ----
    [[nodiscard]] T sum() const requires std::is_arithmetic_v<T> {
        T total{};
        for (const auto& item : data_) total += item;
        return total;
    }

    template <typename Selector>
    [[nodiscard]] auto sum(Selector&& sel) const {
        using ValT = std::remove_cvref_t<decltype(detail::eval_fn(sel, std::declval<const T&>()))>;
        ValT total{};
        for (const auto& item : data_) total += detail::eval_fn(sel, item);
        return total;
    }

    [[nodiscard]] std::optional<double> avg() const requires std::is_arithmetic_v<T> {
        if (data_.empty()) return std::nullopt;
        double total = 0.0;
        for (const auto& item : data_) total += static_cast<double>(item);
        return total / static_cast<double>(data_.size());
    }

    template <typename Selector>
    [[nodiscard]] std::optional<double> avg(Selector&& sel) const {
        if (data_.empty()) return std::nullopt;
        double total = 0.0;
        for (const auto& item : data_) total += static_cast<double>(detail::eval_fn(sel, item));
        return total / static_cast<double>(data_.size());
    }

    [[nodiscard]] std::optional<T> min() const {
        if (data_.empty()) return std::nullopt;
        return *std::min_element(data_.begin(), data_.end());
    }

    [[nodiscard]] std::optional<T> max() const {
        if (data_.empty()) return std::nullopt;
        return *std::max_element(data_.begin(), data_.end());
    }

    template <typename Selector>
    [[nodiscard]] std::optional<T> min_by(Selector&& sel) const {
        if (data_.empty()) return std::nullopt;
        return *std::min_element(data_.begin(), data_.end(), [&](const T& a, const T& b) {
            return detail::eval_fn(sel, a) < detail::eval_fn(sel, b);
        });
    }

    template <typename Selector>
    [[nodiscard]] std::optional<T> max_by(Selector&& sel) const {
        if (data_.empty()) return std::nullopt;
        return *std::max_element(data_.begin(), data_.end(), [&](const T& a, const T& b) {
            return detail::eval_fn(sel, a) < detail::eval_fn(sel, b);
        });
    }

    template <typename Acc, typename Reducer>
    [[nodiscard]] Acc aggregate(Acc init, Reducer&& fn) const {
        for (const auto& item : data_) {
            init = std::invoke(fn, std::move(init), item);
        }
        return init;
    }

    template <typename Action>
    void for_each(Action&& fn) const {
        for (const auto& item : data_) {
            std::invoke(fn, item);
        }
    }
};

/**
 * @class OrderedQuerySeq
 * @brief Ordered fluent sequence returned by `order_by` / `order_by_desc` supporting `.then_by()` and `.then_by_desc()`.
 */
template <typename T, typename Cmp>
class OrderedQuerySeq : public QuerySeq<T> {
    Cmp cmp_;

public:
    OrderedQuerySeq(std::vector<T> data, Cmp cmp)
        : QuerySeq<T>(std::move(data)), cmp_(std::move(cmp)) {
        std::stable_sort(this->data_.begin(), this->data_.end(), cmp_);
    }

    template <typename KeySelector>
    [[nodiscard]] auto then_by(KeySelector&& key) const {
        auto next_cmp = [prev = cmp_, k = std::forward<KeySelector>(key)](const T& a, const T& b) {
            if (prev(a, b)) return true;
            if (prev(b, a)) return false;
            return detail::eval_fn(k, a) < detail::eval_fn(k, b);
        };
        return OrderedQuerySeq<T, decltype(next_cmp)>(this->data_, std::move(next_cmp));
    }

    template <typename KeySelector>
    [[nodiscard]] auto then_by_desc(KeySelector&& key) const {
        auto next_cmp = [prev = cmp_, k = std::forward<KeySelector>(key)](const T& a, const T& b) {
            if (prev(a, b)) return true;
            if (prev(b, a)) return false;
            return detail::eval_fn(k, b) < detail::eval_fn(k, a);
        };
        return OrderedQuerySeq<T, decltype(next_cmp)>(this->data_, std::move(next_cmp));
    }
};

template <typename T>
template <typename KeySelector>
auto QuerySeq<T>::order_by(KeySelector&& key) const {
    auto cmp = [k = std::forward<KeySelector>(key)](const T& a, const T& b) {
        return detail::eval_fn(k, a) < detail::eval_fn(k, b);
    };
    return OrderedQuerySeq<T, decltype(cmp)>(data_, std::move(cmp));
}

template <typename T>
template <typename KeySelector>
auto QuerySeq<T>::order_by_desc(KeySelector&& key) const {
    auto cmp = [k = std::forward<KeySelector>(key)](const T& a, const T& b) {
        return detail::eval_fn(k, b) < detail::eval_fn(k, a);
    };
    return OrderedQuerySeq<T, decltype(cmp)>(data_, std::move(cmp));
}

// ============================================================================
// Entry Points (`from(range)`, `from({...})`, `from_values(map)`)
// ============================================================================

/// Creates a fluent `QuerySeq<T>` from any C++20 range (`std::vector`, `std::array`, `std::list`, `std::span`, ...).
template <std::ranges::input_range Range>
[[nodiscard]] auto from(const Range& range) {
    using ElemT = std::ranges::range_value_t<Range>;
    std::vector<ElemT> items;
    if constexpr (std::ranges::sized_range<Range>) {
        items.reserve(std::ranges::size(range));
    }
    for (const auto& elem : range) {
        items.push_back(elem);
    }
    return QuerySeq<ElemT>(std::move(items));
}

/// Creates a fluent `QuerySeq<T>` from an initializer list (`from({1, 2, 3, 4})`).
template <typename T>
[[nodiscard]] QuerySeq<T> from(std::initializer_list<T> init) {
    return QuerySeq<T>(std::vector<T>(init));
}

/// Creates a fluent `QuerySeq<ValueT>` from the values of an associative map (`std::unordered_map`, `std::map`).
template <typename Map>
[[nodiscard]] auto from_values(const Map& map) {
    using ValueT = typename Map::mapped_type;
    std::vector<ValueT> items;
    items.reserve(map.size());
    for (const auto& [k, v] : map) {
        items.push_back(v);
    }
    return QuerySeq<ValueT>(std::move(items));
}

} // namespace goforge::query

// Automatic JSON serialization for `goforge::query::Page<T>`!
namespace nlohmann {

template <typename T>
struct adl_serializer<goforge::query::Page<T>> {
    static void to_json(json& j, const goforge::query::Page<T>& p) {
        j = json{
            {"items", p.items},
            {"total", p.total},
            {"page", p.page},
            {"page_size", p.page_size},
            {"total_pages", p.total_pages},
            {"has_next", p.has_next},
            {"has_prev", p.has_prev}
        };
    }

    static void from_json(const json& j, goforge::query::Page<T>& p) {
        j.at("items").get_to(p.items);
        j.at("total").get_to(p.total);
        j.at("page").get_to(p.page);
        j.at("page_size").get_to(p.page_size);
        j.at("total_pages").get_to(p.total_pages);
        j.at("has_next").get_to(p.has_next);
        j.at("has_prev").get_to(p.has_prev);
    }
};

} // namespace nlohmann

/**
 * @brief Declares a unified `goforge` Model/DTO with:
 *        1. JSON serialization & default-value deserialization (`GOFORGE_JSON_DTO_DEFAULT`), and
 *        2. Compile-time `goforge::query::EntityMeta<Type>` reflection (table name + column names)
 *           so `col(&Type::field)` automatically carries SQL column metadata for future ORM support.
 */
#define GOFORGE_MODEL_TABLE(Type, TableNameLiteral, ...)                                         \
    GOFORGE_JSON_DTO_DEFAULT(Type, __VA_ARGS__)                                                  \
    namespace goforge::query {                                                                   \
    template <>                                                                                  \
    struct EntityMeta<Type> {                                                                    \
        static constexpr bool registered = true;                                                 \
        static constexpr std::string_view table_name = TableNameLiteral;                         \
        static constexpr auto fields() noexcept {                                                \
            return std::make_tuple(GOFORGE_PP_FOR_EACH(GOFORGE_MODEL_FIELD_PAIR, Type, __VA_ARGS__)); \
        }                                                                                        \
    };                                                                                           \
    }

/// Declares a unified `goforge` Model/DTO using `#Type` as the default table name.
#define GOFORGE_MODEL(Type, ...) GOFORGE_MODEL_TABLE(Type, #Type, __VA_ARGS__)
// ---- end goforge/query.hpp ----
// ---- begin goforge/di.hpp ----

/**
 * @file di.hpp
 * @brief Compile-time typed Dependency Injection container for C++20/23 (`ServiceCollection`,
 *        `ServiceProvider`, `ServiceScope`) with Singleton, Transient, and Scoped lifetimes,
 *        automatic argument resolution, cycle detection, and captive-dependency validation.
 */

#include <atomic>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"

namespace goforge {

class ServiceProvider;
class ServiceScope;

/**
 * @enum Lifetime
 * @brief Controls the lifetime and sharing semantics of a registered service.
 */
enum class Lifetime : std::uint8_t {
    Singleton, ///< One shared instance per `ServiceProvider` (application lifetime)
    Transient, ///< A fresh instance created on every resolution
    Scoped     ///< One shared instance per `ServiceScope` (e.g., per HTTP request)
};

/// Base exception type for all Dependency Injection container errors.
class DiError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// Thrown when a requested or declared service dependency is not registered.
class ServiceNotFoundError : public DiError {
public:
    using DiError::DiError;
};

/// Thrown during `ServiceCollection::build()` when a circular dependency graph is detected.
class CircularDependencyError : public DiError {
public:
    using DiError::DiError;
};

/// Thrown during `ServiceCollection::build()` when a `Singleton` depends on a `Scoped` service.
class CaptiveDependencyError : public DiError {
public:
    using DiError::DiError;
};

/// Thrown when resolving a `Scoped` service directly from the root `ServiceProvider` without a `ServiceScope`.
class ScopeRequiredError : public DiError {
public:
    using DiError::DiError;
};

namespace detail {

/**
 * @brief Extracts a readable compile-time type name without requiring ABI demangling.
 */
template <typename T>
inline std::string type_name() {
#if defined(__clang__) || defined(__GNUC__)
    std::string_view p = __PRETTY_FUNCTION__;
    auto start = p.find("T = ");
    if (start != std::string_view::npos) {
        start += 4;
        auto end = p.find_first_of(";]", start);
        if (end != std::string_view::npos) {
            return std::string(p.substr(start, end - start));
        }
    }
    return std::string(p);
#elif defined(_MSC_VER)
    std::string_view p = __FUNCSIG__;
    auto start = p.find("type_name<");
    if (start != std::string_view::npos) {
        start += 10;
        auto end = p.rfind(">(void)");
        if (end != std::string_view::npos && end > start) {
            return std::string(p.substr(start, end - start));
        }
    }
    return std::string(p);
#else
    return typeid(T).name();
#endif
}

template <typename T>
struct IsSharedPtr : std::false_type {};

template <typename T>
struct IsSharedPtr<std::shared_ptr<T>> : std::true_type {
    using element_type = T;
};

template <typename T>
struct IsUniquePtr : std::false_type {};

template <typename T>
struct IsUniquePtr<std::unique_ptr<T>> : std::true_type {
    using element_type = T;
};

/// Extracts function signature traits for free functions, function pointers, and lambdas (const or mutable).
template <typename T>
struct FunctionTraits : FunctionTraits<decltype(&std::decay_t<T>::operator())> {};

template <typename R, typename... Args>
struct FunctionTraits<R (*)(Args...)> {
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template <typename R, typename... Args>
struct FunctionTraits<R(Args...)> {
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template <typename C, typename R, typename... Args>
struct FunctionTraits<R (C::*)(Args...) const> {
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template <typename C, typename R, typename... Args>
struct FunctionTraits<R (C::*)(Args...)> {
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template <typename C, typename R, typename... Args>
struct FunctionTraits<R (C::*)(Args...) const noexcept> {
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template <typename C, typename R, typename... Args>
struct FunctionTraits<R (C::*)(Args...) noexcept> {
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

/// Deduces the registered service type from a factory return type (`T`, `std::shared_ptr<T>`, or `std::unique_ptr<T>`).
template <typename R>
struct UnwrapReturnType {
    using type = std::remove_cvref_t<R>;
};

template <typename T>
struct UnwrapReturnType<std::shared_ptr<T>> {
    using type = std::remove_cv_t<T>;
};

template <typename T>
struct UnwrapReturnType<std::unique_ptr<T>> {
    using type = std::remove_cv_t<T>;
};

/// Normalizes a factory return value into `std::shared_ptr<ServiceType>`.
template <typename ServiceType, typename R>
std::shared_ptr<ServiceType> normalize_service_ptr(R&& value) {
    using DecayedR = std::decay_t<R>;
    if constexpr (IsSharedPtr<DecayedR>::value) {
        if (!value) {
            throw DiError("Factory returned nullptr for service: " + type_name<ServiceType>());
        }
        return std::static_pointer_cast<ServiceType>(std::forward<R>(value));
    } else if constexpr (IsUniquePtr<DecayedR>::value) {
        if (!value) {
            throw DiError("Factory returned nullptr for service: " + type_name<ServiceType>());
        }
        std::shared_ptr<typename DecayedR::element_type> sp(std::move(value));
        return std::static_pointer_cast<ServiceType>(std::move(sp));
    } else {
        return std::static_pointer_cast<ServiceType>(
            std::make_shared<DecayedR>(std::forward<R>(value))
        );
    }
}

/// Identifies built-in container self-parameters (`ServiceProvider&`, `ServiceScope&`) excluded from graph deps.
template <typename Param>
constexpr bool is_container_param_v =
    std::is_same_v<std::remove_cvref_t<Param>, ServiceProvider> ||
    std::is_same_v<std::remove_cvref_t<Param>, ServiceScope>;

/// Extracts the underlying service type required for a dependency parameter (`T&`, `const T&`, `std::shared_ptr<T>`).
template <typename CleanParam>
struct UnwrapSharedOrDirect {
    using type = CleanParam;
};

template <typename T>
struct UnwrapSharedOrDirect<std::shared_ptr<T>> {
    using type = std::remove_cv_t<T>;
};

template <typename Param>
struct DependencyServiceType {
    using type = typename UnwrapSharedOrDirect<std::remove_cvref_t<Param>>::type;
};

struct DependencyInfo {
    std::type_index key;
    std::string name;
};

template <typename Param>
void append_dependency_if_service(std::vector<DependencyInfo>& out) {
    if constexpr (!is_container_param_v<Param>) {
        using ServiceT = typename DependencyServiceType<Param>::type;
        out.push_back(DependencyInfo{std::type_index(typeid(ServiceT)), type_name<ServiceT>()});
    }
}

template <typename Tuple, std::size_t... Is>
std::vector<DependencyInfo> collect_dependencies_impl(std::index_sequence<Is...>) {
    std::vector<DependencyInfo> deps;
    deps.reserve(sizeof...(Is));
    (append_dependency_if_service<std::tuple_element_t<Is, Tuple>>(deps), ...);
    return deps;
}

template <typename Tuple>
std::vector<DependencyInfo> collect_dependencies() {
    return collect_dependencies_impl<Tuple>(std::make_index_sequence<std::tuple_size_v<Tuple>>{});
}

/// Per-service lazy initialization slot using `gorun::Mutex` (never blocks OS worker threads!).
struct InstanceSlot {
    gorun::Mutex init_mtx;
    std::atomic<bool> ready{false};
    std::shared_ptr<void> instance{};
};

struct ServiceDescriptor {
    std::type_index key{typeid(void)};
    std::string name;
    Lifetime lifetime{Lifetime::Singleton};
    std::vector<DependencyInfo> dependencies;
    std::function<std::shared_ptr<void>(ServiceProvider&, ServiceScope*)> factory;
    std::shared_ptr<InstanceSlot> singleton_slot; ///< Pre-allocated for Singletons so resolution is lock-free on lookup
};

struct ProviderState {
    std::unordered_map<std::type_index, ServiceDescriptor> descriptors;
};

} // namespace detail

/**
 * @class ServiceScope
 * @brief Represents an isolated DI scope (e.g., a single HTTP request or background job).
 *
 * - `Scoped` services are constructed once per `ServiceScope` and destroyed when the scope is destroyed.
 * - `Singleton` services are delegated to the root `ServiceProvider`.
 * - `Transient` services are created fresh on every resolution.
 */
class ServiceScope {
    friend class ServiceProvider;

    ServiceProvider* root_;
    gorun::Mutex slots_mtx_;
    std::unordered_map<std::type_index, std::shared_ptr<detail::InstanceSlot>> scoped_slots_;

    std::shared_ptr<detail::InstanceSlot> get_or_create_slot(std::type_index key) {
        std::lock_guard<gorun::Mutex> lk(slots_mtx_);
        auto& slot = scoped_slots_[key];
        if (!slot) {
            slot = std::make_shared<detail::InstanceSlot>();
        }
        return slot;
    }

public:
    explicit ServiceScope(ServiceProvider& root) noexcept : root_(&root) {}

    ServiceScope(const ServiceScope&) = delete;
    ServiceScope& operator=(const ServiceScope&) = delete;
    ServiceScope(ServiceScope&&) = delete;
    ServiceScope& operator=(ServiceScope&&) = delete;

    /// Returns the root `ServiceProvider` owning this scope.
    ServiceProvider& root() noexcept { return *root_; }

    /// Resolves service `T` as a `std::shared_ptr<T>` within this scope.
    template <typename T>
    std::shared_ptr<std::remove_cv_t<T>> resolve_ptr();

    /// Resolves service `T` as a reference `T&` within this scope.
    template <typename T>
    T& resolve();

    /// Invokes a callable `fn(Deps...)`, automatically resolving all arguments within this scope.
    template <typename Fn>
    decltype(auto) invoke(Fn&& fn);
};

/**
 * @class ServiceProvider
 * @brief Immutable, concurrency-safe Dependency Injection resolver built from `ServiceCollection::build()`.
 *
 * Uses `gorun::Mutex` for lazy Singleton initialization so green routines contending on first-time
 * service construction park cleanly without blocking OS worker threads. After initialization,
 * Singleton resolution is lock-free (single atomic acquire load).
 */
class ServiceProvider {
    friend class ServiceCollection;
    friend class ServiceScope;

    std::shared_ptr<const detail::ProviderState> state_;

    explicit ServiceProvider(std::shared_ptr<const detail::ProviderState> state) noexcept
        : state_(std::move(state)) {}

    std::shared_ptr<void> resolve_erased(std::type_index key, std::string_view requested_name, ServiceScope* scope) {
        if (!state_) {
            throw ServiceNotFoundError("Service not registered: " + std::string(requested_name));
        }
        auto it = state_->descriptors.find(key);
        if (it == state_->descriptors.end()) {
            throw ServiceNotFoundError("Service not registered: " + std::string(requested_name));
        }

        const detail::ServiceDescriptor& desc = it->second;

        if (desc.lifetime == Lifetime::Transient) {
            return desc.factory(*this, scope);
        }

        if (desc.lifetime == Lifetime::Singleton) {
            auto& slot = *desc.singleton_slot;
            if (slot.ready.load(std::memory_order_acquire)) {
                return slot.instance;
            }
            std::lock_guard<gorun::Mutex> lk(slot.init_mtx);
            if (!slot.ready.load(std::memory_order_relaxed)) {
                slot.instance = desc.factory(*this, nullptr);
                slot.ready.store(true, std::memory_order_release);
            }
            return slot.instance;
        }

        // Lifetime::Scoped
        if (!scope) {
            throw ScopeRequiredError(
                "Cannot resolve Scoped service '" + desc.name +
                "' from root ServiceProvider without an active ServiceScope (call create_scope())."
            );
        }

        auto slot = scope->get_or_create_slot(key);
        if (slot->ready.load(std::memory_order_acquire)) {
            return slot->instance;
        }
        std::lock_guard<gorun::Mutex> lk(slot->init_mtx);
        if (!slot->ready.load(std::memory_order_relaxed)) {
            slot->instance = desc.factory(*this, scope);
            slot->ready.store(true, std::memory_order_release);
        }
        return slot->instance;
    }

    std::shared_ptr<void> resolve_ref_erased(std::type_index key, std::string_view requested_name, ServiceScope* scope) {
        if (!state_) {
            throw ServiceNotFoundError("Service not registered: " + std::string(requested_name));
        }
        auto it = state_->descriptors.find(key);
        if (it == state_->descriptors.end()) {
            throw ServiceNotFoundError("Service not registered: " + std::string(requested_name));
        }
        if (it->second.lifetime == Lifetime::Transient) {
            throw DiError(
                "Cannot resolve Transient service '" + it->second.name +
                "' by reference (would create a dangling reference). Use resolve_ptr<T>() instead."
            );
        }
        return resolve_erased(key, requested_name, scope);
    }

    template <typename Param>
    decltype(auto) resolve_param(ServiceScope* scope, std::vector<std::shared_ptr<void>>& pins) {
        using Clean = std::remove_cvref_t<Param>;
        if constexpr (std::is_same_v<Clean, ServiceProvider>) {
            return static_cast<ServiceProvider&>(*this);
        } else if constexpr (std::is_same_v<Clean, ServiceScope>) {
            if (!scope) {
                throw ScopeRequiredError("Cannot inject ServiceScope& outside of an active ServiceScope.");
            }
            return static_cast<ServiceScope&>(*scope);
        } else if constexpr (detail::IsSharedPtr<Clean>::value) {
            using Elem = typename detail::IsSharedPtr<Clean>::element_type;
            using RawT = std::remove_cv_t<Elem>;
            auto ptr = std::static_pointer_cast<RawT>(
                resolve_erased(std::type_index(typeid(RawT)), detail::type_name<RawT>(), scope)
            );
            return std::static_pointer_cast<Elem>(std::move(ptr));
        } else {
            static_assert(
                std::is_reference_v<Param> || std::is_copy_constructible_v<Clean>,
                "Injected non-reference parameter must be copy-constructible, or take T& / const T& / std::shared_ptr<T>."
            );
            auto raw = resolve_erased(std::type_index(typeid(Clean)), detail::type_name<Clean>(), scope);
            auto ptr = std::static_pointer_cast<Clean>(raw);
            if constexpr (std::is_reference_v<Param>) {
                // Keep Transient instances alive for the full duration of the invoke() call
                pins.push_back(std::move(raw));
                return static_cast<Param>(*ptr);
            } else {
                return *ptr;
            }
        }
    }

    template <typename Fn, typename ArgsTuple, std::size_t... Is>
    decltype(auto) invoke_impl(Fn&& fn, ServiceScope* scope, std::index_sequence<Is...>) {
        (void)scope;
        std::vector<std::shared_ptr<void>> pins;
        return std::invoke(
            std::forward<Fn>(fn),
            resolve_param<std::tuple_element_t<Is, ArgsTuple>>(scope, pins)...
        );
    }

public:
    ServiceProvider() = default;

    /// Returns true if a service of type `T` is registered in this container.
    template <typename T>
    [[nodiscard]] bool contains() const noexcept {
        using CleanT = std::remove_cvref_t<T>;
        return state_ && state_->descriptors.contains(std::type_index(typeid(CleanT)));
    }

    /// Resolves service `T` as a `std::shared_ptr<T>`.
    template <typename T>
    std::shared_ptr<std::remove_cv_t<T>> resolve_ptr() {
        using RawT = std::remove_cv_t<T>;
        return std::static_pointer_cast<RawT>(
            resolve_erased(std::type_index(typeid(RawT)), detail::type_name<RawT>(), nullptr)
        );
    }

    /// Resolves service `T` as a reference `T&` (Singletons and Scoped only; throws `DiError` for Transient).
    template <typename T>
    T& resolve() {
        using RawT = std::remove_cvref_t<T>;
        return *std::static_pointer_cast<RawT>(
            resolve_ref_erased(std::type_index(typeid(RawT)), detail::type_name<RawT>(), nullptr)
        );
    }

    /// Creates a new `ServiceScope` for per-request / per-job Scoped services.
    [[nodiscard]] ServiceScope create_scope() noexcept {
        return ServiceScope(*this);
    }

    /// Invokes `fn(Deps...)` by automatically resolving all its parameters from the root provider.
    template <typename Fn>
    decltype(auto) invoke(Fn&& fn) {
        using Traits = detail::FunctionTraits<std::decay_t<Fn>>;
        using ArgsTuple = typename Traits::args_tuple;
        return invoke_impl<Fn, ArgsTuple>(
            std::forward<Fn>(fn),
            nullptr,
            std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{}
        );
    }

    /// Returns total number of registered service types.
    [[nodiscard]] std::size_t service_count() const noexcept {
        return state_ ? state_->descriptors.size() : 0;
    }
};

template <typename T>
inline std::shared_ptr<std::remove_cv_t<T>> ServiceScope::resolve_ptr() {
    using RawT = std::remove_cv_t<T>;
    return std::static_pointer_cast<RawT>(
        root_->resolve_erased(std::type_index(typeid(RawT)), detail::type_name<RawT>(), this)
    );
}

template <typename T>
inline T& ServiceScope::resolve() {
    using RawT = std::remove_cvref_t<T>;
    return *std::static_pointer_cast<RawT>(
        root_->resolve_ref_erased(std::type_index(typeid(RawT)), detail::type_name<RawT>(), this)
    );
}

template <typename Fn>
inline decltype(auto) ServiceScope::invoke(Fn&& fn) {
    using Traits = detail::FunctionTraits<std::decay_t<Fn>>;
    using ArgsTuple = typename Traits::args_tuple;
    return root_->template invoke_impl<Fn, ArgsTuple>(
        std::forward<Fn>(fn),
        this,
        std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{}
    );
}

/**
 * @class ServiceCollection
 * @brief Builder for registering services, factories, instances, and interface bindings before `build()`.
 *
 * `build()` validates the complete dependency graph up-front:
 * - Missing dependencies (`ServiceNotFoundError`)
 * - Circular dependencies (`CircularDependencyError`, reporting the full cycle chain)
 * - Captive dependencies where a `Singleton` depends on a `Scoped` service (`CaptiveDependencyError`)
 */
class ServiceCollection {
    std::unordered_map<std::type_index, detail::ServiceDescriptor> descriptors_;

    template <typename ServiceType, typename Factory>
    ServiceCollection& register_factory(Lifetime lifetime, Factory&& factory) {
        using CleanService = std::remove_cv_t<ServiceType>;
        using DecayedFactory = std::decay_t<Factory>;
        using Traits = detail::FunctionTraits<DecayedFactory>;
        using ArgsTuple = typename Traits::args_tuple;

        detail::ServiceDescriptor desc;
        desc.key = std::type_index(typeid(CleanService));
        desc.name = detail::type_name<CleanService>();
        desc.lifetime = lifetime;
        desc.dependencies = detail::collect_dependencies<ArgsTuple>();
        if (lifetime == Lifetime::Singleton) {
            desc.singleton_slot = std::make_shared<detail::InstanceSlot>();
        }

        auto fn_holder = std::make_shared<DecayedFactory>(std::forward<Factory>(factory));
        desc.factory = [fn_holder](ServiceProvider& provider, ServiceScope* scope) -> std::shared_ptr<void> {
            auto result = provider.template invoke_impl<DecayedFactory&, ArgsTuple>(
                *fn_holder,
                scope,
                std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{}
            );
            std::shared_ptr<CleanService> typed =
                detail::normalize_service_ptr<CleanService>(std::move(result));
            return std::static_pointer_cast<void>(std::move(typed));
        };

        descriptors_.insert_or_assign(desc.key, std::move(desc));
        return *this;
    }

    template <typename D>
    using CtorDepParam = std::conditional_t<
        std::is_reference_v<D> || detail::IsSharedPtr<std::remove_cvref_t<D>>::value,
        D,
        D&
    >;

    template <typename ServiceType, typename ImplType, typename... Deps>
    ServiceCollection& register_ctor(Lifetime lifetime) {
        static_assert(
            std::is_same_v<ServiceType, ImplType> || std::is_base_of_v<ServiceType, ImplType>,
            "ImplType must derive from ServiceType."
        );
        return register_factory<ServiceType>(
            lifetime,
            [](CtorDepParam<Deps>... deps) -> std::shared_ptr<ServiceType> {
                return std::static_pointer_cast<ServiceType>(
                    std::make_shared<ImplType>(std::forward<CtorDepParam<Deps>>(deps)...)
                );
            }
        );
    }

    static void validate_graph(const std::unordered_map<std::type_index, detail::ServiceDescriptor>& descs) {
        // 1. Verify all declared dependencies exist
        for (const auto& [key, desc] : descs) {
            for (const auto& dep : desc.dependencies) {
                if (!descs.contains(dep.key)) {
                    throw ServiceNotFoundError(
                        "Missing dependency: service '" + desc.name +
                        "' requires unregistered service '" + dep.name + "'."
                    );
                }
            }
        }

        // 2. 3-color DFS cycle detection (0 = unvisited, 1 = visiting, 2 = visited)
        std::unordered_map<std::type_index, int> color;
        std::vector<std::type_index> path;

        auto dfs_cycle = [&](auto&& self, std::type_index node) -> void {
            color[node] = 1;
            path.push_back(node);

            const auto& desc = descs.at(node);
            for (const auto& dep : desc.dependencies) {
                int c = color[dep.key];
                if (c == 1) {
                    std::ostringstream oss;
                    oss << "Circular dependency detected: ";
                    bool in_cycle = false;
                    for (const auto& p : path) {
                        if (p == dep.key) in_cycle = true;
                        if (in_cycle) oss << descs.at(p).name << " -> ";
                    }
                    oss << descs.at(dep.key).name;
                    throw CircularDependencyError(oss.str());
                }
                if (c == 0) {
                    self(self, dep.key);
                }
            }

            path.pop_back();
            color[node] = 2;
        };

        for (const auto& [key, _] : descs) {
            if (color[key] == 0) {
                dfs_cycle(dfs_cycle, key);
            }
        }

        // 3. Captive dependency validation: no Singleton may depend (directly or transitively) on a Scoped service
        for (const auto& [root_key, root_desc] : descs) {
            if (root_desc.lifetime != Lifetime::Singleton) continue;

            std::unordered_set<std::type_index> visited;
            std::vector<std::type_index> stack;
            stack.push_back(root_key);

            while (!stack.empty()) {
                std::type_index cur = stack.back();
                stack.pop_back();
                if (!visited.insert(cur).second) continue;

                for (const auto& dep : descs.at(cur).dependencies) {
                    const auto& dep_desc = descs.at(dep.key);
                    if (dep_desc.lifetime == Lifetime::Scoped) {
                        throw CaptiveDependencyError(
                            "Captive dependency detected: Singleton '" + root_desc.name +
                            "' cannot depend on Scoped service '" + dep_desc.name + "'."
                        );
                    }
                    stack.push_back(dep.key);
                }
            }
        }
    }

public:
    ServiceCollection() = default;

    /// Returns true if a descriptor for `T` has already been registered.
    template <typename T>
    [[nodiscard]] bool has() const noexcept {
        using CleanT = std::remove_cv_t<T>;
        return descriptors_.contains(std::type_index(typeid(CleanT)));
    }

    /// Registers a pre-built instance `std::shared_ptr<T>` as a `Singleton`.
    template <typename T>
    ServiceCollection& add_instance(std::shared_ptr<T> instance) {
        using CleanT = std::remove_cv_t<T>;
        if (!instance) {
            throw DiError("Cannot register nullptr instance for service: " + detail::type_name<CleanT>());
        }
        detail::ServiceDescriptor desc;
        desc.key = std::type_index(typeid(CleanT));
        desc.name = detail::type_name<CleanT>();
        desc.lifetime = Lifetime::Singleton;
        desc.singleton_slot = std::make_shared<detail::InstanceSlot>();
        desc.singleton_slot->instance = std::static_pointer_cast<void>(std::move(instance));
        desc.singleton_slot->ready.store(true, std::memory_order_release);
        desc.factory = [slot = desc.singleton_slot](ServiceProvider&, ServiceScope*) {
            return slot->instance;
        };
        descriptors_.insert_or_assign(desc.key, std::move(desc));
        return *this;
    }

    /// Registers a value by copying/moving it into a `std::shared_ptr<T>` `Singleton`.
    template <typename T>
        requires (!detail::IsSharedPtr<std::decay_t<T>>::value)
    ServiceCollection& add_instance(T&& value) {
        using CleanT = std::decay_t<T>;
        return add_instance<CleanT>(std::make_shared<CleanT>(std::forward<T>(value)));
    }

    /// Registers a factory `R(Deps...)` with automatic service type deduction and dependency injection.
    template <typename Factory>
    ServiceCollection& provide(Lifetime lifetime, Factory&& factory) {
        using Traits = detail::FunctionTraits<std::decay_t<Factory>>;
        using ServiceT = typename detail::UnwrapReturnType<typename Traits::return_type>::type;
        return register_factory<ServiceT>(lifetime, std::forward<Factory>(factory));
    }

    /// Registers a `Singleton` factory with automatic service type deduction.
    template <typename Factory>
    ServiceCollection& add_singleton_factory(Factory&& factory) {
        return provide(Lifetime::Singleton, std::forward<Factory>(factory));
    }

    /// Registers a `Transient` factory with automatic service type deduction.
    template <typename Factory>
    ServiceCollection& add_transient_factory(Factory&& factory) {
        return provide(Lifetime::Transient, std::forward<Factory>(factory));
    }

    /// Registers a `Scoped` factory with automatic service type deduction.
    template <typename Factory>
    ServiceCollection& add_scoped_factory(Factory&& factory) {
        return provide(Lifetime::Scoped, std::forward<Factory>(factory));
    }

    /// Registers a factory explicitly bound to `ServiceType` (e.g., an interface).
    template <typename ServiceType, typename Factory>
    ServiceCollection& add_factory(Lifetime lifetime, Factory&& factory) {
        return register_factory<ServiceType>(lifetime, std::forward<Factory>(factory));
    }

    /// Registers a `Singleton` constructed directly with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    ServiceCollection& add_singleton() {
        return register_ctor<Impl, Impl, Deps...>(Lifetime::Singleton);
    }

    /// Registers a `Singleton` implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
        requires (!std::is_same_v<Interface, Impl> && std::is_base_of_v<Interface, Impl>)
    ServiceCollection& add_singleton_as() {
        return register_ctor<Interface, Impl, Deps...>(Lifetime::Singleton);
    }

    /// Registers a `Transient` constructed directly with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    ServiceCollection& add_transient() {
        return register_ctor<Impl, Impl, Deps...>(Lifetime::Transient);
    }

    /// Registers a `Transient` implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
        requires (!std::is_same_v<Interface, Impl> && std::is_base_of_v<Interface, Impl>)
    ServiceCollection& add_transient_as() {
        return register_ctor<Interface, Impl, Deps...>(Lifetime::Transient);
    }

    /// Registers a `Scoped` service constructed directly with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    ServiceCollection& add_scoped() {
        return register_ctor<Impl, Impl, Deps...>(Lifetime::Scoped);
    }

    /// Registers a `Scoped` service implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
        requires (!std::is_same_v<Interface, Impl> && std::is_base_of_v<Interface, Impl>)
    ServiceCollection& add_scoped_as() {
        return register_ctor<Interface, Impl, Deps...>(Lifetime::Scoped);
    }

    /**
     * @brief Validates the dependency graph (missing deps, cycles, captive scopes) and builds an immutable `ServiceProvider`.
     */
    [[nodiscard]] ServiceProvider build() const {
        validate_graph(descriptors_);
        auto state = std::make_shared<detail::ProviderState>();
        state->descriptors = descriptors_;
        return ServiceProvider(std::move(state));
    }
};

} // namespace goforge
// ---- end goforge/di.hpp ----
// ---- begin goforge/lifecycle.hpp ----

/**
 * @file lifecycle.hpp
 * @brief Modular ordered application lifecycle (`Lifecycle`, `LifecycleHook`) with
 *        automatic rollback on startup failure and reverse-order graceful shutdown.
 */

#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"

namespace goforge {

/**
 * @struct LifecycleHook
 * @brief A pair of `on_start` / `on_stop` callbacks registered with `Lifecycle::append(...)`.
 */
struct LifecycleHook {
    std::string name;                                 ///< Human-readable hook identifier for diagnostics
    std::function<void(gorun::Context)> on_start{};   ///< Invoked in registration order during `App::start()`
    std::function<void(gorun::Context)> on_stop{};    ///< Invoked in reverse order during `App::stop()`
};

/**
 * @class Lifecycle
 * @brief Manages ordered startup and reverse-order shutdown of application components.
 *
 * Ordered application lifecycle:
 * - Services can inject `goforge::Lifecycle&` in their constructors/factories and call `append(...)`.
 * - `start(ctx)` runs hooks `[0 .. N-1]`. If hook `k` throws, `on_stop` is automatically invoked in
 *   reverse order for hooks `[k-1 .. 0]` before rethrowing the original startup error.
 * - `stop(ctx)` runs `on_stop` in reverse order `[N-1 .. 0]`, ensuring every component gets a chance
 *   to clean up even if an earlier `on_stop` throws.
 */
class Lifecycle {
    gorun::Mutex mtx_;
    std::vector<LifecycleHook> hooks_;
    std::size_t started_count_{0};

public:
    Lifecycle() = default;
    Lifecycle(const Lifecycle&) = delete;
    Lifecycle& operator=(const Lifecycle&) = delete;

    /// Appends a lifecycle hook. Safe to call from constructors, factories, or invoke callbacks.
    void append(LifecycleHook hook) {
        std::lock_guard<gorun::Mutex> lk(mtx_);
        hooks_.push_back(std::move(hook));
    }

    /// Returns the total number of registered hooks.
    [[nodiscard]] std::size_t hook_count() {
        std::lock_guard<gorun::Mutex> lk(mtx_);
        return hooks_.size();
    }

    /// Starts all registered hooks in FIFO order. Automatically rolls back already-started hooks on failure.
    void start(gorun::Context ctx) {
        std::vector<LifecycleHook> snapshot;
        {
            std::lock_guard<gorun::Mutex> lk(mtx_);
            snapshot = hooks_;
            started_count_ = 0;
        }

        std::size_t started = 0;
        try {
            for (std::size_t i = 0; i < snapshot.size(); ++i) {
                if (ctx.is_canceled()) {
                    throw std::runtime_error(
                        "Lifecycle start aborted before hook '" + snapshot[i].name + "': " +
                        std::string(gorun::to_string(*ctx.err()))
                    );
                }
                if (snapshot[i].on_start) {
                    snapshot[i].on_start(ctx);
                }
                started = i + 1;
            }
            std::lock_guard<gorun::Mutex> lk(mtx_);
            started_count_ = started;
        } catch (...) {
            // Rollback hooks [started-1 .. 0] in reverse order
            auto [rb_ctx, rb_cancel] = gorun::with_cancel(gorun::background());
            GORUN_DEFER { rb_cancel(); };
            for (std::size_t i = started; i > 0; --i) {
                const auto& hook = snapshot[i - 1];
                if (hook.on_stop) {
                    try {
                        hook.on_stop(rb_ctx);
                    } catch (...) {
                    }
                }
            }
            {
                std::lock_guard<gorun::Mutex> lk(mtx_);
                started_count_ = 0;
            }
            throw;
        }
    }

    /**
     * @brief Stops all started hooks in reverse (LIFO) order.
     * @return List of error messages from hooks whose `on_stop` threw (empty if clean shutdown).
     */
    std::vector<std::string> stop(gorun::Context ctx) {
        std::vector<LifecycleHook> snapshot;
        std::size_t count = 0;
        {
            std::lock_guard<gorun::Mutex> lk(mtx_);
            snapshot = hooks_;
            count = started_count_;
            started_count_ = 0;
        }

        std::vector<std::string> errors;
        for (std::size_t i = count; i > 0; --i) {
            const auto& hook = snapshot[i - 1];
            if (!hook.on_stop) continue;
            try {
                hook.on_stop(ctx);
            } catch (const std::exception& ex) {
                errors.push_back("Hook '" + hook.name + "' on_stop failed: " + ex.what());
            } catch (...) {
                errors.push_back("Hook '" + hook.name + "' on_stop failed with unknown exception");
            }
        }
        return errors;
    }
};

} // namespace goforge
// ---- end goforge/lifecycle.hpp ----
// ---- begin goforge/blocking_pool.hpp ----

/**
 * @file blocking_pool.hpp
 * @brief Dedicated OS-thread pool for offloading synchronous/blocking I/O (e.g., libpq, sqlite3,
 *        disk I/O) without blocking `gorun` M:N green-thread worker threads.
 */

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"

namespace goforge {

/**
 * @class BlockingPool
 * @brief Offloads blocking syscalls / legacy synchronous drivers onto dedicated OS threads while
 *        parking the calling `gorun` green routine on a `gorun::Channel` (zero worker starvation).
 */
class BlockingPool {
    std::mutex mtx_;
    std::condition_variable cv_;
    std::deque<std::function<void()>> tasks_;
    std::vector<std::jthread> threads_;
    bool stopping_{false};

    void worker_loop() {
        for (;;) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cv_.wait(lk, [this]() { return stopping_ || !tasks_.empty(); });
                if (stopping_ && tasks_.empty()) {
                    return;
                }
                task = std::move(tasks_.front());
                tasks_.pop_front();
            }
            if (task) {
                task();
            }
        }
    }

public:
    explicit BlockingPool(std::size_t thread_count = 4) {
        if (thread_count == 0) {
            thread_count = 1;
        }
        threads_.reserve(thread_count);
        for (std::size_t i = 0; i < thread_count; ++i) {
            threads_.emplace_back([this]() { worker_loop(); });
        }
    }

    ~BlockingPool() {
        shutdown();
    }

    BlockingPool(const BlockingPool&) = delete;
    BlockingPool& operator=(const BlockingPool&) = delete;

    /// Returns the number of dedicated blocking OS threads.
    [[nodiscard]] std::size_t thread_count() const noexcept {
        return threads_.size();
    }

    /// Gracefully drains pending tasks and joins all blocking OS worker threads.
    void shutdown() {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (stopping_) return;
            stopping_ = true;
        }
        cv_.notify_all();
        for (auto& t : threads_) {
            if (t.joinable()) {
                t.join();
            }
        }
    }

    /**
     * @brief Executes a blocking callable `fn()` on the dedicated OS pool and parks the calling
     *        `gorun` green routine until completion (rethrows any exception thrown by `fn`).
     */
    template <typename Fn>
    auto run(Fn&& fn) -> std::invoke_result_t<std::decay_t<Fn>&> {
        using R = std::invoke_result_t<std::decay_t<Fn>&>;

        if constexpr (std::is_void_v<R>) {
            auto done_ch = std::make_shared<gorun::Channel<std::exception_ptr>>(1);
            auto fn_ptr = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
            {
                std::lock_guard<std::mutex> lk(mtx_);
                if (stopping_) {
                    throw std::runtime_error("BlockingPool is shutting down");
                }
                tasks_.emplace_back([done_ch, fn_ptr]() {
                    std::exception_ptr ep;
                    try {
                        (*fn_ptr)();
                    } catch (...) {
                        ep = std::current_exception();
                    }
                    done_ch->send(std::move(ep));
                });
            }
            cv_.notify_one();

            auto res = done_ch->recv();
            if (res && *res) {
                std::rethrow_exception(*res);
            }
        } else {
            struct Box {
                std::optional<R> value;
                std::exception_ptr error;
            };
            auto done_ch = std::make_shared<gorun::Channel<Box>>(1);
            auto fn_ptr = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
            {
                std::lock_guard<std::mutex> lk(mtx_);
                if (stopping_) {
                    throw std::runtime_error("BlockingPool is shutting down");
                }
                tasks_.emplace_back([done_ch, fn_ptr]() {
                    Box box;
                    try {
                        box.value.emplace((*fn_ptr)());
                    } catch (...) {
                        box.error = std::current_exception();
                    }
                    done_ch->send(std::move(box));
                });
            }
            cv_.notify_one();

            auto res = done_ch->recv();
            if (!res) {
                throw std::runtime_error("BlockingPool channel closed unexpectedly");
            }
            if (res->error) {
                std::rethrow_exception(res->error);
            }
            return std::move(*res->value);
        }
    }
};

} // namespace goforge
// ---- end goforge/blocking_pool.hpp ----
// ---- begin goforge/app.hpp ----

/**
 * @file app.hpp
 * @brief Modular `AppBuilder` and `App` orchestrating DI resolution, `Lifecycle` startup/shutdown,
 *        tracked background `gorun` green routines, and `BlockingPool` integration.
 */

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"




namespace goforge {

/**
 * @struct AppConfig
 * @brief Configuration for `goforge::App` startup/shutdown timeouts and blocking offload pool.
 */
struct AppConfig {
    std::chrono::milliseconds start_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds stop_timeout{std::chrono::seconds(15)};
    std::size_t blocking_pool_threads{4};
};

/**
 * @class App
 * @brief Top-level application runtime owning the `ServiceProvider`, `Lifecycle`, and background routines.
 */
class App {
    friend class AppBuilder;

    AppConfig config_;
    ServiceProvider provider_;
    std::shared_ptr<Lifecycle> lifecycle_;
    std::shared_ptr<BlockingPool> blocking_pool_;
    std::vector<std::function<void(ServiceProvider&)>> invokers_;

    gorun::Context app_ctx_;
    gorun::CancelFunc app_cancel_;
    gorun::WaitGroup bg_wg_;
    std::atomic<bool> started_{false};
    std::atomic<bool> stopped_{false};
    gorun::Channel<int> shutdown_signal_ch_{1};

    App(AppConfig cfg,
        ServiceProvider provider,
        std::shared_ptr<Lifecycle> lifecycle,
        std::shared_ptr<BlockingPool> blocking_pool,
        std::vector<std::function<void(ServiceProvider&)>> invokers)
        : config_(cfg)
        , provider_(std::move(provider))
        , lifecycle_(std::move(lifecycle))
        , blocking_pool_(std::move(blocking_pool))
        , invokers_(std::move(invokers)) {
        auto [ctx, cancel] = gorun::with_cancel(gorun::background());
        app_ctx_ = std::move(ctx);
        app_cancel_ = std::move(cancel);
    }

public:
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    ~App() {
        if (started_.load(std::memory_order_acquire) && !stopped_.load(std::memory_order_acquire)) {
            try {
                stop();
            } catch (...) {
            }
        }
    }

    /// Accesses the root `ServiceProvider`.
    [[nodiscard]] ServiceProvider& services() noexcept { return provider_; }

    /// Accesses the `Lifecycle` coordinator.
    [[nodiscard]] Lifecycle& lifecycle() noexcept { return *lifecycle_; }

    /// Accesses the dedicated `BlockingPool` for offloading blocking I/O.
    [[nodiscard]] BlockingPool& blocking_pool() noexcept { return *blocking_pool_; }

    /// Returns the root application `gorun::Context` (canceled when `stop()` begins).
    [[nodiscard]] gorun::Context context() const noexcept { return app_ctx_; }

    /// Creates a new `ServiceScope` (e.g., per HTTP request).
    [[nodiscard]] ServiceScope create_scope() noexcept { return provider_.create_scope(); }

    /**
     * @brief Spawns a managed background green routine on `gorun` that receives the application
     *        `gorun::Context` and is automatically awaited during `App::stop()`.
     */
    template <typename Fn>
    void spawn_background(Fn&& fn) {
        bg_wg_.add(1);
        gorun::Context ctx = app_ctx_;
        gorun::go([this, ctx, func = std::forward<Fn>(fn)]() mutable {
            GORUN_DEFER { bg_wg_.done(); };
            func(ctx);
        });
    }

    /**
     * @brief Executes all registered `invoke(...)` functions (instantiating services & hooks),
     *        then starts all `Lifecycle` hooks in FIFO order with `config_.start_timeout`.
     */
    void start() {
        bool expected = false;
        if (!started_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }

        try {
            for (auto& inv : invokers_) {
                inv(provider_);
            }
            auto [start_ctx, cancel] = gorun::with_timeout(app_ctx_, config_.start_timeout);
            GORUN_DEFER { cancel(); };
            lifecycle_->start(start_ctx);
        } catch (...) {
            started_.store(false, std::memory_order_release);
            throw;
        }
    }

    /**
     * @brief Performs graceful shutdown:
     * 1. Cancels the root `app_ctx_` so background routines exit cooperatively.
     * 2. Waits for all `spawn_background(...)` green routines via `gorun::WaitGroup`.
     * 3. Runs `Lifecycle::stop()` hooks in reverse (LIFO) order.
     * 4. Shuts down the `BlockingPool`.
     */
    std::vector<std::string> stop() {
        bool expected = false;
        if (!stopped_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return {};
        }

        if (app_cancel_) {
            app_cancel_();
        }
        shutdown_signal_ch_.close();

        bg_wg_.wait();

        auto [stop_ctx, cancel] = gorun::with_timeout(gorun::background(), config_.stop_timeout);
        GORUN_DEFER { cancel(); };
        auto errors = lifecycle_->stop(stop_ctx);

        if (blocking_pool_) {
            blocking_pool_->shutdown();
        }
        return errors;
    }

    /// Triggers shutdown for an application blocked inside `run()`.
    void request_shutdown() {
        shutdown_signal_ch_.close();
    }

    /// Starts the application, parks until `request_shutdown()` is called, then executes graceful `stop()`.
    void run() {
        start();
        (void)shutdown_signal_ch_.recv();
        stop();
    }

    /**
     * @brief Starts the application, installs `SIGINT` / `SIGTERM` signal handlers, parks until either
     *        an OS termination signal arrives or `request_shutdown()` is called, then runs graceful `stop()`.
     */
    void run_until_signal() {
        signal_flag().store(false, std::memory_order_release);
        auto prev_sigint = std::signal(SIGINT, &App::on_os_signal);
        auto prev_sigterm = std::signal(SIGTERM, &App::on_os_signal);
        GORUN_DEFER {
            std::signal(SIGINT, prev_sigint);
            std::signal(SIGTERM, prev_sigterm);
        };

        start();

        // Tracked signal-polling green routine (awaited cleanly by bg_wg_.wait() in stop())
        spawn_background([this](gorun::Context ctx) {
            while (!ctx.is_canceled() && !stopped_.load(std::memory_order_acquire)) {
                if (signal_flag().load(std::memory_order_acquire)) {
                    request_shutdown();
                    return;
                }
                gorun::select(
                    gorun::on_timeout(std::chrono::milliseconds(25), []() {}),
                    ctx.on_done([]() {})
                );
            }
        });

        (void)shutdown_signal_ch_.recv();
        stop();
    }

private:
    static std::atomic<bool>& signal_flag() noexcept {
        static_assert(std::atomic<bool>::is_always_lock_free,
                      "std::atomic<bool> must be lock-free for signal safety.");
        static std::atomic<bool> flag{false};
        return flag;
    }

    static void on_os_signal(int) noexcept {
        signal_flag().store(true, std::memory_order_release);
    }
};

/**
 * @class AppBuilder
 * @brief Fluent Modular builder for wiring DI providers, invoke callbacks, and lifecycle hooks.
 */
class AppBuilder {
    AppConfig config_{};
    ServiceCollection services_{};
    std::vector<std::function<void(ServiceProvider&)>> invokers_;

public:
    AppBuilder() = default;

    /// Sets application startup/shutdown timeouts and blocking pool sizing.
    AppBuilder& with_config(AppConfig cfg) {
        config_ = cfg;
        return *this;
    }

    /// Direct access to the underlying `ServiceCollection`.
    ServiceCollection& services() noexcept { return services_; }

    /// Registers a pre-built instance as a `Singleton`.
    template <typename T>
    AppBuilder& provide_instance(T&& value) {
        services_.add_instance(std::forward<T>(value));
        return *this;
    }

    /// Registers a `Singleton` constructed with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    AppBuilder& provide_singleton() {
        services_.add_singleton<Impl, Deps...>();
        return *this;
    }

    /// Registers a `Singleton` implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
    AppBuilder& provide_singleton_as() {
        services_.add_singleton_as<Interface, Impl, Deps...>();
        return *this;
    }

    /// Registers a `Transient` constructed with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    AppBuilder& provide_transient() {
        services_.add_transient<Impl, Deps...>();
        return *this;
    }

    /// Registers a `Transient` implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
    AppBuilder& provide_transient_as() {
        services_.add_transient_as<Interface, Impl, Deps...>();
        return *this;
    }

    /// Registers a `Scoped` service constructed with `Impl(Deps...)`.
    template <typename Impl, typename... Deps>
    AppBuilder& provide_scoped() {
        services_.add_scoped<Impl, Deps...>();
        return *this;
    }

    /// Registers a `Scoped` service implementing `Interface` via `Impl(Deps...)`.
    template <typename Interface, typename Impl, typename... Deps>
    AppBuilder& provide_scoped_as() {
        services_.add_scoped_as<Interface, Impl, Deps...>();
        return *this;
    }

    /// Registers a factory `R(Deps...)` with the given `Lifetime` (default: `Singleton`).
    template <typename Factory>
    AppBuilder& provide(Factory&& factory, Lifetime lifetime = Lifetime::Singleton) {
        services_.provide(lifetime, std::forward<Factory>(factory));
        return *this;
    }

    /// Registers a factory explicitly bound to `ServiceType` (e.g., an interface).
    template <typename ServiceType, typename Factory>
    AppBuilder& provide_as(Factory&& factory, Lifetime lifetime = Lifetime::Singleton) {
        services_.add_factory<ServiceType>(lifetime, std::forward<Factory>(factory));
        return *this;
    }

    /**
     * @brief Registers an `invoke(Deps...)` function executed during `App::start()` to trigger eager
     *        service instantiation and register `Lifecycle` hooks (mirrors `fx.Invoke`).
     */
    template <typename Fn>
    AppBuilder& invoke(Fn&& fn) {
        auto holder = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
        invokers_.push_back([holder](ServiceProvider& sp) {
            sp.invoke(*holder);
        });
        return *this;
    }

    /**
     * @brief Validates the full dependency graph (missing deps, cycles, captive scopes) and builds `App`.
     */
    [[nodiscard]] std::unique_ptr<App> build() {
        auto lifecycle = std::make_shared<Lifecycle>();
        auto blocking_pool = std::make_shared<BlockingPool>(config_.blocking_pool_threads);

        services_.add_instance<Lifecycle>(lifecycle);
        services_.add_instance<BlockingPool>(blocking_pool);

        ServiceProvider provider = services_.build();
        return std::unique_ptr<App>(new App(
            config_,
            std::move(provider),
            std::move(lifecycle),
            std::move(blocking_pool),
            std::move(invokers_)
        ));
    }
};

} // namespace goforge
// ---- end goforge/app.hpp ----
// ---- begin goforge/http/http_types.hpp ----

/**
 * @file http_types.hpp
 * @brief HTTP/1.1 request/response models, case-insensitive headers, status reason phrases,
 *        and incremental parsing/serialization helpers.
 */

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>


#include "gorun/gorun.hpp"

namespace goforge::http {

namespace detail {

inline std::string to_lower_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char c : sv) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

inline std::string_view trim_ows(std::string_view sv) noexcept {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t')) sv.remove_suffix(1);
    return sv;
}

inline std::string_view default_reason_phrase(int status) noexcept {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 422: return "Unprocessable Entity";
        case 429: return "Too Many Requests";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        default:  return "Unknown";
    }
}

} // namespace detail

/**
 * @class HeaderMap
 * @brief Case-insensitive HTTP header container preserving canonical wire names for responses.
 */
class HeaderMap {
    struct Entry {
        std::string canonical_name;
        std::string value;
    };
    std::unordered_map<std::string, Entry> entries_;

public:
    void set(std::string_view name, std::string value) {
        std::string lower = detail::to_lower_ascii(name);
        entries_.insert_or_assign(std::move(lower), Entry{std::string(name), std::move(value)});
    }

    [[nodiscard]] bool contains(std::string_view name) const {
        return entries_.contains(detail::to_lower_ascii(name));
    }

    [[nodiscard]] std::optional<std::string_view> get(std::string_view name) const {
        auto it = entries_.find(detail::to_lower_ascii(name));
        if (it == entries_.end()) return std::nullopt;
        return std::string_view(it->second.value);
    }

    [[nodiscard]] std::string get_or(std::string_view name, std::string_view fallback = "") const {
        auto v = get(name);
        return v ? std::string(*v) : std::string(fallback);
    }

    void erase(std::string_view name) {
        entries_.erase(detail::to_lower_ascii(name));
    }

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }

    template <typename Fn>
    void for_each(Fn&& fn) const {
        for (const auto& [_, entry] : entries_) {
            fn(entry.canonical_name, entry.value);
        }
    }
};

/**
 * @struct HttpRequest
 * @brief Parsed HTTP/1.1 request message.
 */
struct HttpRequest {
    std::string method;
    std::string target;
    std::string path;
    std::string raw_query;
    std::string version{"HTTP/1.1"};
    HeaderMap headers;
    std::string body;
    std::string remote_addr;

    /// Returns whether this connection should remain open for HTTP/1.1 Keep-Alive.
    [[nodiscard]] bool keep_alive() const {
        auto conn = headers.get("Connection");
        if (conn) {
            std::string lower = detail::to_lower_ascii(*conn);
            if (lower.find("close") != std::string::npos) return false;
            if (lower.find("keep-alive") != std::string::npos) return true;
        }
        return version == "HTTP/1.1";
    }
};

/**
 * @class StreamWriter
 * @brief Sink passed to streaming / Server-Sent Events (SSE) response callbacks.
 */
class StreamWriter {
    std::function<bool(std::string_view)> sink_;

public:
    explicit StreamWriter(std::function<bool(std::string_view)> sink)
        : sink_(std::move(sink)) {}

    /// Writes raw bytes to the live HTTP stream. Returns `false` if client disconnected.
    bool write(std::string_view bytes) {
        return sink_ ? sink_(bytes) : false;
    }

    /// Formats and flushes an RFC 8895 Server-Sent Event frame (`id:`, `event:`, multi-line `data:`).
    bool write_sse(std::string_view data,
                   std::string_view event_name = "",
                   std::string_view event_id = "") {
        std::string frame;
        frame.reserve(data.size() + event_name.size() + event_id.size() + 32);
        if (!event_id.empty()) {
            frame += "id: ";
            frame += event_id;
            frame += '\n';
        }
        if (!event_name.empty()) {
            frame += "event: ";
            frame += event_name;
            frame += '\n';
        }
        std::size_t pos = 0;
        do {
            auto nl = data.find('\n', pos);
            std::string_view line = (nl == std::string_view::npos) ? data.substr(pos) : data.substr(pos, nl - pos);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            frame += "data: ";
            frame += line;
            frame += '\n';
            if (nl == std::string_view::npos) break;
            pos = nl + 1;
        } while (pos <= data.size());
        frame += '\n';
        return write(frame);
    }

    /// Sends an SSE comment heartbeat (`: ping\n\n`) to keep proxies alive.
    bool write_sse_comment(std::string_view comment = "ping") {
        std::string frame = ": ";
        frame += comment;
        frame += "\n\n";
        return write(frame);
    }
};

using StreamCallback = std::function<void(StreamWriter&, gorun::Context)>;

/**
 * @struct HttpResponse
 * @brief HTTP/1.1 response message with wire serializer, streaming/SSE callback, and convenience factories.
 */
struct HttpResponse {
    int status{200};
    std::string status_text;
    HeaderMap headers;
    std::vector<std::string> set_cookies;
    std::string body;
    StreamCallback stream_fn{};

    static HttpResponse text(int code, std::string content) {
        HttpResponse r;
        r.status = code;
        r.body = std::move(content);
        r.headers.set("Content-Type", "text/plain; charset=utf-8");
        return r;
    }

    static HttpResponse json(int code, std::string raw_json_body) {
        HttpResponse r;
        r.status = code;
        r.body = std::move(raw_json_body);
        r.headers.set("Content-Type", "application/json; charset=utf-8");
        return r;
    }

    static HttpResponse json(int code, const char* raw_json_body) {
        return json(code, std::string(raw_json_body ? raw_json_body : ""));
    }

    static HttpResponse json(int code, const Json& obj) {
        return json(code, obj.dump());
    }

    template <typename T>
        requires (!std::convertible_to<T, std::string_view> && !std::same_as<std::decay_t<T>, Json>)
    static HttpResponse json(int code, const T& dto) {
        return json(code, Json(dto).dump());
    }

    static HttpResponse error(int code, std::string_view error_code, std::string_view message = "") {
        return json(code, make_error_json(error_code, message));
    }

    static HttpResponse empty(int code = 204) {
        HttpResponse r;
        r.status = code;
        return r;
    }

    /// Serializes this response into an HTTP/1.1 wire buffer.
    [[nodiscard]] std::string serialize(bool keep_alive) const {
        std::string_view reason = status_text.empty()
            ? detail::default_reason_phrase(status)
            : std::string_view(status_text);

        std::string out;
        out.reserve(128 + body.size());
        out += "HTTP/1.1 ";
        out += std::to_string(status);
        out += ' ';
        out += reason;
        out += "\r\n";

        bool has_content_length = false;
        bool has_connection = false;
        bool has_server = false;

        headers.for_each([&](const std::string& k, const std::string& v) {
            std::string lower = detail::to_lower_ascii(k);
            if (lower == "content-length") has_content_length = true;
            if (lower == "connection") has_connection = true;
            if (lower == "server") has_server = true;
            out += k;
            out += ": ";
            out += v;
            out += "\r\n";
        });

        for (const auto& cookie_val : set_cookies) {
            out += "Set-Cookie: ";
            out += cookie_val;
            out += "\r\n";
        }

        if (!has_server) {
            out += "Server: goforge\r\n";
        }
        if (!has_content_length) {
            out += "Content-Length: ";
            out += std::to_string(body.size());
            out += "\r\n";
        }
        if (!has_connection) {
            out += keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
        }
        out += "\r\n";
        out += body;
        return out;
    }

    /// Serializes only the HTTP/1.1 status line and headers for streaming / SSE responses (no Content-Length).
    [[nodiscard]] std::string serialize_headers_only() const {
        std::string_view reason = status_text.empty()
            ? detail::default_reason_phrase(status)
            : std::string_view(status_text);

        std::string out;
        out.reserve(256);
        out += "HTTP/1.1 ";
        out += std::to_string(status);
        out += ' ';
        out += reason;
        out += "\r\n";

        bool has_connection = false;
        bool has_server = false;
        headers.for_each([&](const std::string& k, const std::string& v) {
            std::string lower = detail::to_lower_ascii(k);
            if (lower == "content-length") return;
            if (lower == "connection") has_connection = true;
            if (lower == "server") has_server = true;
            out += k;
            out += ": ";
            out += v;
            out += "\r\n";
        });
        for (const auto& cookie_val : set_cookies) {
            out += "Set-Cookie: ";
            out += cookie_val;
            out += "\r\n";
        }
        if (!has_server) out += "Server: goforge\r\n";
        if (!has_connection) out += "Connection: close\r\n";
        out += "\r\n";
        return out;
    }

    /// Executes `stream_fn` into an in-memory buffer (useful for zero-socket unit tests of SSE/streaming routes).
    [[nodiscard]] std::string capture_stream(gorun::Context ctx = gorun::background()) const {
        if (!stream_fn) return body;
        std::string out;
        StreamWriter writer([&out](std::string_view chunk) {
            out.append(chunk);
            return true;
        });
        stream_fn(writer, std::move(ctx));
        return out;
    }
};

enum class ParseStatus : std::uint8_t {
    Ok,
    Incomplete,
    BadRequest,
    HeadersTooLarge,
    PayloadTooLarge
};

struct ParseHeaderResult {
    ParseStatus status{ParseStatus::Incomplete};
    HttpRequest request;
    std::size_t header_end_pos{0}; ///< Offset immediately after "\r\n\r\n"
    std::size_t content_length{0};
};

/**
 * @brief Parses HTTP/1.1 request line and headers from `raw_buf` (non-destructive).
 */
inline ParseHeaderResult parse_http_headers(
    std::string_view raw_buf,
    std::size_t max_header_bytes,
    std::size_t max_body_bytes
) {
    ParseHeaderResult res;
    auto sep = raw_buf.find("\r\n\r\n");
    if (sep == std::string_view::npos) {
        if (raw_buf.size() > max_header_bytes) {
            res.status = ParseStatus::HeadersTooLarge;
        } else {
            res.status = ParseStatus::Incomplete;
        }
        return res;
    }

    if (sep + 4 > max_header_bytes) {
        res.status = ParseStatus::HeadersTooLarge;
        return res;
    }

    res.header_end_pos = sep + 4;
    std::string_view head = raw_buf.substr(0, sep);

    // 1. Parse request line: METHOD SP REQUEST-TARGET SP HTTP-VERSION
    auto first_crlf = head.find("\r\n");
    std::string_view req_line = (first_crlf == std::string_view::npos) ? head : head.substr(0, first_crlf);

    auto sp1 = req_line.find(' ');
    if (sp1 == std::string_view::npos || sp1 == 0) {
        res.status = ParseStatus::BadRequest;
        return res;
    }
    auto sp2 = req_line.find(' ', sp1 + 1);
    if (sp2 == std::string_view::npos || sp2 == sp1 + 1 || sp2 + 1 >= req_line.size()) {
        res.status = ParseStatus::BadRequest;
        return res;
    }

    std::string_view method = req_line.substr(0, sp1);
    std::string_view target = req_line.substr(sp1 + 1, sp2 - (sp1 + 1));
    std::string_view version = req_line.substr(sp2 + 1);

    if (version != "HTTP/1.1" && version != "HTTP/1.0") {
        res.status = ParseStatus::BadRequest;
        return res;
    }

    res.request.method = std::string(method);
    res.request.target = std::string(target);
    res.request.version = std::string(version);

    auto qpos = target.find('?');
    if (qpos == std::string_view::npos) {
        res.request.path = std::string(target);
    } else {
        res.request.path = std::string(target.substr(0, qpos));
        res.request.raw_query = std::string(target.substr(qpos + 1));
    }

    // 2. Parse header lines
    bool seen_content_length = false;
    if (first_crlf != std::string_view::npos) {
        std::size_t pos = first_crlf + 2;
        while (pos < head.size()) {
            auto next = head.find("\r\n", pos);
            std::string_view line = (next == std::string_view::npos)
                ? head.substr(pos)
                : head.substr(pos, next - pos);
            pos = (next == std::string_view::npos) ? head.size() : next + 2;

            if (line.empty()) continue;
            auto colon = line.find(':');
            if (colon == std::string_view::npos || colon == 0) {
                res.status = ParseStatus::BadRequest;
                return res;
            }
            std::string_view name = line.substr(0, colon);
            // RFC 9112 §5.1: no whitespace is allowed in header field-name (including before ':')
            if (name.find_first_of(" \t\r\n") != std::string_view::npos) {
                res.status = ParseStatus::BadRequest;
                return res;
            }
            std::string_view val = detail::trim_ows(line.substr(colon + 1));

            std::string lower_name = detail::to_lower_ascii(name);
            if (lower_name == "content-length") {
                if (seen_content_length) {
                    // RFC 9112 §6.3: reject duplicate Content-Length to prevent request smuggling
                    res.status = ParseStatus::BadRequest;
                    return res;
                }
                seen_content_length = true;
            } else if (lower_name == "transfer-encoding") {
                // Chunked / non-identity Transfer-Encoding is not supported; reject cleanly
                // so the keep-alive stream cannot be desynchronized.
                res.status = ParseStatus::BadRequest;
                return res;
            }

            res.request.headers.set(name, std::string(val));
        }
    }

    // 3. Parse optional Content-Length
    if (auto cl = res.request.headers.get("Content-Length")) {
        std::size_t len = 0;
        const char* first = cl->data();
        const char* last = first + cl->size();
        auto [ptr, ec] = std::from_chars(first, last, len);
        if (ec != std::errc{} || ptr != last) {
            res.status = ParseStatus::BadRequest;
            return res;
        }
        if (len > max_body_bytes) {
            res.status = ParseStatus::PayloadTooLarge;
            return res;
        }
        res.content_length = len;
    }

    res.status = ParseStatus::Ok;
    return res;
}

} // namespace goforge::http
// ---- end goforge/http/http_types.hpp ----
// ---- begin goforge/web/cookies.hpp ----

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
// ---- end goforge/web/cookies.hpp ----
// ---- begin goforge/web/forms.hpp ----

/**
 * @file forms.hpp
 * @brief RFC 7578 `multipart/form-data` (file uploads) and `application/x-www-form-urlencoded`
 *        request body parsers for `goforge::web`.
 */

#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace goforge::web {

/**
 * @struct UploadedFile
 * @brief Single uploaded file extracted from a `multipart/form-data` request.
 */
struct UploadedFile {
    std::string field_name{};
    std::string filename{};
    std::string content_type{"application/octet-stream"};
    std::string data{};
};

/**
 * @struct MultipartForm
 * @brief Parsed fields and uploaded files from a `multipart/form-data` request body.
 */
struct MultipartForm {
    std::unordered_map<std::string, std::string> fields;
    std::vector<UploadedFile> files;

    [[nodiscard]] std::optional<std::string_view> field(std::string_view name) const {
        auto it = fields.find(std::string(name));
        if (it == fields.end()) return std::nullopt;
        return std::string_view(it->second);
    }

    [[nodiscard]] std::string field_or(std::string_view name, std::string_view fallback = "") const {
        auto v = field(name);
        return v ? std::string(*v) : std::string(fallback);
    }

    [[nodiscard]] const UploadedFile* file(std::string_view field_name) const noexcept {
        for (const auto& f : files) {
            if (f.field_name == field_name) return &f;
        }
        return nullptr;
    }
};

namespace form_detail {

inline std::string_view trim_sv(std::string_view sv) noexcept {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n')) sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n')) sv.remove_suffix(1);
    return sv;
}

inline std::string to_lower_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char c : sv) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

inline std::string url_decode_form(std::string_view sv) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(sv.size());
    for (std::size_t i = 0; i < sv.size(); ++i) {
        if (sv[i] == '+') {
            out.push_back(' ');
        } else if (sv[i] == '%' && i + 2 < sv.size()) {
            int hi = hex(sv[i + 1]), lo = hex(sv[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
            out.push_back(sv[i]);
        } else {
            out.push_back(sv[i]);
        }
    }
    return out;
}

inline std::optional<std::string> extract_disposition_param(std::string_view disp, std::string_view param_name) {
    std::string needle = std::string(param_name) + "=";
    std::size_t pos = 0;
    while (pos < disp.size()) {
        auto idx = disp.find(needle, pos);
        if (idx == std::string_view::npos) return std::nullopt;
        if (idx > 0 && std::isalnum(static_cast<unsigned char>(disp[idx - 1]))) {
            pos = idx + needle.size();
            continue;
        }
        std::size_t vstart = idx + needle.size();
        if (vstart >= disp.size()) return std::string{};
        if (disp[vstart] == '"') {
            auto end = disp.find('"', vstart + 1);
            if (end == std::string_view::npos) return std::string(disp.substr(vstart + 1));
            return std::string(disp.substr(vstart + 1, end - vstart - 1));
        }
        auto end = disp.find(';', vstart);
        return std::string(trim_sv(end == std::string_view::npos ? disp.substr(vstart) : disp.substr(vstart, end - vstart)));
    }
    return std::nullopt;
}

} // namespace form_detail

/**
 * @brief Parses an `application/x-www-form-urlencoded` body (`a=1&b=hello+world`).
 */
[[nodiscard]] inline std::unordered_map<std::string, std::string> parse_urlencoded_form(std::string_view body) {
    std::unordered_map<std::string, std::string> out;
    std::size_t pos = 0;
    while (pos < body.size()) {
        auto amp = body.find('&', pos);
        std::string_view pair = (amp == std::string_view::npos) ? body.substr(pos) : body.substr(pos, amp - pos);
        pos = (amp == std::string_view::npos) ? body.size() : amp + 1;
        if (pair.empty()) continue;
        auto eq = pair.find('=');
        if (eq == std::string_view::npos) {
            out.insert_or_assign(form_detail::url_decode_form(pair), "");
        } else {
            out.insert_or_assign(
                form_detail::url_decode_form(pair.substr(0, eq)),
                form_detail::url_decode_form(pair.substr(eq + 1))
            );
        }
    }
    return out;
}

/**
 * @brief Extracts the boundary token from `Content-Type: multipart/form-data; boundary=...`.
 */
[[nodiscard]] inline std::optional<std::string> extract_multipart_boundary(std::string_view content_type) {
    auto low = form_detail::to_lower_ascii(content_type);
    if (low.find("multipart/form-data") == std::string::npos) return std::nullopt;
    auto bpos = low.find("boundary=");
    if (bpos == std::string::npos) return std::nullopt;
    std::string_view raw = form_detail::trim_sv(content_type.substr(bpos + 9));
    if (!raw.empty() && raw.front() == '"') {
        auto end = raw.find('"', 1);
        if (end == std::string_view::npos) return std::nullopt;
        raw = raw.substr(1, end - 1);
    } else {
        auto semi = raw.find(';');
        if (semi != std::string_view::npos) raw = form_detail::trim_sv(raw.substr(0, semi));
    }
    if (raw.empty()) return std::nullopt;
    return std::string(raw);
}

/**
 * @brief Parses an RFC 7578 `multipart/form-data` payload into text fields and `UploadedFile`s.
 */
[[nodiscard]] inline std::optional<MultipartForm> parse_multipart_form(std::string_view content_type,
                                                                       std::string_view body) {
    auto boundary = extract_multipart_boundary(content_type);
    if (!boundary) return std::nullopt;

    const std::string delim = "--" + *boundary;
    MultipartForm form;

    std::size_t pos = body.find(delim);
    if (pos == std::string_view::npos) return std::nullopt;

    while (pos != std::string_view::npos) {
        pos += delim.size();
        if (pos + 2 <= body.size() && body.substr(pos, 2) == "--") {
            break; // Closing boundary reached
        }
        if (pos + 2 <= body.size() && body.substr(pos, 2) == "\r\n") pos += 2;
        else if (pos < body.size() && body[pos] == '\n') pos += 1;

        const std::size_t next = body.find(delim, pos);
        if (next == std::string_view::npos) break;

        std::string_view part = body.substr(pos, next - pos);
        if (part.ends_with("\r\n")) part.remove_suffix(2);
        else if (part.ends_with("\n")) part.remove_suffix(1);

        std::size_t hdr_end = part.find("\r\n\r\n");
        std::size_t sep_len = 4;
        if (hdr_end == std::string_view::npos) {
            hdr_end = part.find("\n\n");
            sep_len = 2;
        }
        if (hdr_end == std::string_view::npos) {
            pos = next;
            continue;
        }

        std::string_view hdr_block = part.substr(0, hdr_end);
        std::string_view part_body = part.substr(hdr_end + sep_len);

        std::string disp;
        std::string part_ct{"application/octet-stream"};
        std::size_t hpos = 0;
        while (hpos < hdr_block.size()) {
            auto nl = hdr_block.find('\n', hpos);
            std::string_view hline = (nl == std::string_view::npos) ? hdr_block.substr(hpos) : hdr_block.substr(hpos, nl - hpos);
            hpos = (nl == std::string_view::npos) ? hdr_block.size() : nl + 1;
            if (!hline.empty() && hline.back() == '\r') hline.remove_suffix(1);
            auto colon = hline.find(':');
            if (colon == std::string_view::npos) continue;
            auto hname = form_detail::to_lower_ascii(form_detail::trim_sv(hline.substr(0, colon)));
            auto hval  = form_detail::trim_sv(hline.substr(colon + 1));
            if (hname == "content-disposition") disp = std::string(hval);
            else if (hname == "content-type")   part_ct = std::string(hval);
        }

        auto name = form_detail::extract_disposition_param(disp, "name");
        auto filename = form_detail::extract_disposition_param(disp, "filename");
        if (name) {
            if (filename) {
                form.files.push_back(UploadedFile{
                    .field_name = *name,
                    .filename = *filename,
                    .content_type = part_ct,
                    .data = std::string(part_body)
                });
            } else {
                form.fields.insert_or_assign(*name, std::string(part_body));
            }
        }
        pos = next;
    }

    return form;
}

} // namespace goforge::web
// ---- end goforge/web/forms.hpp ----
// ---- begin goforge/web/context.hpp ----

/**
 * @file context.hpp
 * @brief Per-request `HttpContext` with path/query parameters, cookies, URL
 * decoding, typed key-value store, `gorun::Context` cancellation,
 * `ServiceScope` DI access, response builders, and onion middleware chain
 * control (`next()`, `abort()`).
 */

#include <any>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>






#include "gorun/gorun.hpp"

namespace goforge::web {

class HttpContext;

/// Middleware and route handler signature.
using HandlerFunc = std::function<void(HttpContext &)>;

namespace detail {

inline int hex_digit_value(char c) noexcept {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return 10 + (c - 'a');
  if (c >= 'A' && c <= 'F')
    return 10 + (c - 'A');
  return -1;
}

inline std::string url_decode(std::string_view input,
                              bool plus_as_space = true) {
  std::string out;
  out.reserve(input.size());
  for (std::size_t i = 0; i < input.size(); ++i) {
    char c = input[i];
    if (plus_as_space && c == '+') {
      out.push_back(' ');
    } else if (c == '%' && i + 2 < input.size()) {
      int hi = hex_digit_value(input[i + 1]);
      int lo = hex_digit_value(input[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out.push_back(static_cast<char>((hi << 4) | lo));
        i += 2;
      } else {
        out.push_back(c);
      }
    } else {
      out.push_back(c);
    }
  }
  return out;
}

inline std::unordered_map<std::string, std::string>
parse_query_string(std::string_view raw) {
  std::unordered_map<std::string, std::string> result;
  std::size_t pos = 0;
  while (pos < raw.size()) {
    auto amp = raw.find('&', pos);
    std::string_view pair = (amp == std::string_view::npos)
                                ? raw.substr(pos)
                                : raw.substr(pos, amp - pos);
    pos = (amp == std::string_view::npos) ? raw.size() : amp + 1;

    if (pair.empty())
      continue;
    auto eq = pair.find('=');
    if (eq == std::string_view::npos) {
      result.insert_or_assign(url_decode(pair), std::string{});
    } else {
      result.insert_or_assign(url_decode(pair.substr(0, eq)),
                              url_decode(pair.substr(eq + 1)));
    }
  }
  return result;
}

template <typename T>
std::optional<T> parse_number(std::string_view sv) noexcept {
  if (sv.empty())
    return std::nullopt;
  if constexpr (std::is_same_v<T, bool>) {
    if (sv == "true" || sv == "1" || sv == "yes")
      return true;
    if (sv == "false" || sv == "0" || sv == "no")
      return false;
    return std::nullopt;
  } else {
    T value{};
    const char *first = sv.data();
    const char *last = first + sv.size();
    auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) {
      return std::nullopt;
    }
    return value;
  }
}

} // namespace detail

/**
 * @brief Sleeps cooperatively inside a green routine until `duration` elapses
 * or `ctx` is canceled.
 * @return `true` if the full duration elapsed, `false` if canceled by `ctx`
 * (e.g., Timeout middleware).
 */
inline bool sleep_with_context(gorun::Context ctx,
                               std::chrono::milliseconds duration) {
  if (ctx.is_canceled())
    return false;
  bool completed = false;
  gorun::select(gorun::on_timeout(duration, [&]() { completed = true; }),
                ctx.on_done([&]() { completed = false; }));
  return completed;
}

/**
 * @class HttpContext
 * @brief Per-request execution context passed through the middleware chain and
 * route handler.
 */
class HttpContext {
  const http::HttpRequest *req_;
  http::HttpResponse resp_;
  gorun::Context go_ctx_;
  ServiceScope *scope_{nullptr};

  std::unordered_map<std::string, std::string> params_;
  mutable bool query_parsed_{false};
  mutable std::unordered_map<std::string, std::string> query_params_;
  mutable bool cookies_parsed_{false};
  mutable std::unordered_map<std::string, std::string> cookies_;
  std::unordered_map<std::string, std::any> values_;

  const std::vector<HandlerFunc> *global_handlers_{nullptr};
  const std::vector<HandlerFunc> *route_handlers_{nullptr};
  std::vector<HandlerFunc> owned_route_handlers_;
  std::size_t handler_index_{0};
  bool aborted_{false};
  bool written_{false};

  void ensure_query_parsed() const {
    if (!query_parsed_) {
      query_params_ = detail::parse_query_string(req_->raw_query);
      query_parsed_ = true;
    }
  }

  void ensure_cookies_parsed() const {
    if (!cookies_parsed_) {
      if (auto raw = req_->headers.get("Cookie")) {
        cookies_ = parse_cookie_header(*raw);
      }
      cookies_parsed_ = true;
    }
  }

public:
  HttpContext(const http::HttpRequest &req, gorun::Context go_ctx,
              ServiceScope *scope = nullptr)
      : req_(&req), go_ctx_(std::move(go_ctx)), scope_(scope) {}

  HttpContext(const HttpContext &) = delete;
  HttpContext &operator=(const HttpContext &) = delete;

  // ---- Request inspection ----
  [[nodiscard]] const http::HttpRequest &request() const noexcept {
    return *req_;
  }
  [[nodiscard]] const std::string &method() const noexcept {
    return req_->method;
  }
  [[nodiscard]] const std::string &path() const noexcept { return req_->path; }
  [[nodiscard]] const std::string &raw_query() const noexcept {
    return req_->raw_query;
  }
  [[nodiscard]] const std::string &body() const noexcept { return req_->body; }
  [[nodiscard]] const std::string &remote_addr() const noexcept {
    return req_->remote_addr;
  }

  [[nodiscard]] std::optional<std::string_view>
  header(std::string_view name) const {
    return req_->headers.get(name);
  }

  [[nodiscard]] std::string header_or(std::string_view name,
                                      std::string_view fallback = "") const {
    return req_->headers.get_or(name, fallback);
  }

  // ---- Path parameters (:id, *filepath) ----
  void set_params(std::unordered_map<std::string, std::string> params) {
    params_ = std::move(params);
  }

  [[nodiscard]] std::optional<std::string_view>
  param(std::string_view key) const {
    auto it = params_.find(std::string(key));
    if (it == params_.end())
      return std::nullopt;
    return std::string_view(it->second);
  }

  [[nodiscard]] std::string param_or(std::string_view key,
                                     std::string_view fallback = "") const {
    auto v = param(key);
    return v ? std::string(*v) : std::string(fallback);
  }

  template <typename T>
    requires std::is_arithmetic_v<T>
  [[nodiscard]] std::optional<T> param_as(std::string_view key) const noexcept {
    auto v = param(key);
    if (!v)
      return std::nullopt;
    return detail::parse_number<T>(*v);
  }

  // ---- Query parameters (?key=val&...) ----
  [[nodiscard]] std::optional<std::string_view>
  query(std::string_view key) const {
    ensure_query_parsed();
    auto it = query_params_.find(std::string(key));
    if (it == query_params_.end())
      return std::nullopt;
    return std::string_view(it->second);
  }

  [[nodiscard]] std::string query_or(std::string_view key,
                                     std::string_view fallback = "") const {
    auto v = query(key);
    return v ? std::string(*v) : std::string(fallback);
  }

  template <typename T>
    requires std::is_arithmetic_v<T>
  [[nodiscard]] std::optional<T> query_as(std::string_view key) const noexcept {
    auto v = query(key);
    if (!v)
      return std::nullopt;
    return detail::parse_number<T>(*v);
  }

  // ---- Cookies (RFC 6265) ----
  [[nodiscard]] std::optional<std::string_view>
  cookie(std::string_view name) const {
    ensure_cookies_parsed();
    auto it = cookies_.find(std::string(name));
    if (it == cookies_.end())
      return std::nullopt;
    return std::string_view(it->second);
  }

  [[nodiscard]] std::string cookie_or(std::string_view name,
                                      std::string_view fallback = "") const {
    auto v = cookie(name);
    return v ? std::string(*v) : std::string(fallback);
  }

  HttpContext &set_cookie(const Cookie &c) {
    resp_.set_cookies.push_back(c.serialize());
    return *this;
  }

  HttpContext &clear_cookie(std::string name, std::string path = "/") {
    Cookie c;
    c.name = std::move(name);
    c.value.clear();
    c.path = std::move(path);
    c.max_age_seconds = 0;
    return set_cookie(c);
  }

  // ---- Forms (`application/x-www-form-urlencoded` & `multipart/form-data`) ----
  [[nodiscard]] std::unordered_map<std::string, std::string> form_fields() const {
    return parse_urlencoded_form(req_->body);
  }

  [[nodiscard]] std::optional<MultipartForm> multipart() const {
    auto ct = req_->headers.get("Content-Type");
    if (!ct) return std::nullopt;
    return parse_multipart_form(*ct, req_->body);
  }

  // ---- Per-request typed key-value bag ----
  template <typename T> void set(std::string key, T &&value) {
    values_.insert_or_assign(std::move(key), std::forward<T>(value));
  }

  template <typename T>
  [[nodiscard]] std::optional<T> get(const std::string &key) const {
    auto it = values_.find(key);
    if (it == values_.end())
      return std::nullopt;
    if (const T *ptr = std::any_cast<T>(&it->second)) {
      return *ptr;
    }
    return std::nullopt;
  }

  [[nodiscard]] bool has_value(const std::string &key) const {
    return values_.contains(key);
  }

  // ---- gorun::Context cancellation & timeouts ----
  [[nodiscard]] gorun::Context go_ctx() const noexcept { return go_ctx_; }

  void set_go_ctx(gorun::Context ctx) noexcept { go_ctx_ = std::move(ctx); }

  [[nodiscard]] bool is_canceled() const noexcept {
    return go_ctx_.is_canceled();
  }

  // ---- DI ServiceScope integration ----
  [[nodiscard]] bool has_scope() const noexcept { return scope_ != nullptr; }

  [[nodiscard]] ServiceScope &scope() {
    if (!scope_) {
      throw ScopeRequiredError(
          "HttpContext has no active DI ServiceScope attached.");
    }
    return *scope_;
  }

  template <typename T> [[nodiscard]] T &resolve() {
    return scope().resolve<T>();
  }

  template <typename T>
  [[nodiscard]] std::shared_ptr<std::remove_cv_t<T>> resolve_ptr() {
    return scope().resolve_ptr<T>();
  }

  template <typename Fn> decltype(auto) invoke(Fn &&fn) {
    return scope().invoke(std::forward<Fn>(fn));
  }

  // ---- Typed JSON Request Binding & Validation (Gin ShouldBindJSON style)
  // ----

  /// Parses the raw HTTP body into a generic `goforge::Json` value without
  /// writing an error response.
  [[nodiscard]] BindResult<Json> try_bind_json_value() const {
    return parse_json_body(req_->body);
  }

  /// Parses the raw HTTP body into a `goforge::Json` value; automatically
  /// aborts with `400` on parse error.
  [[nodiscard]] std::optional<Json> bind_json_value() {
    auto res = try_bind_json_value();
    if (!res.ok()) {
      abort_with_error(res.http_status, res.error_code, res.message);
      return std::nullopt;
    }
    return std::move(res.value);
  }

  /**
   * @brief Parses and validates the JSON body into DTO `T` without writing an
   * error response. Checks JSON syntax/schema (`400`) and calls
   * `dto.validate()` (`422`) if defined.
   */
  template <typename T> [[nodiscard]] BindResult<T> try_bind_json() const {
    return parse_and_validate_json<T>(req_->body);
  }

  /**
   * @brief Parses and validates the JSON body into DTO `T` (mirrors Gin's
   * `ShouldBindJSON`). On failure, automatically writes a structured JSON error
   * (`400` or `422`), aborts the middleware chain, and returns `std::nullopt`.
   */
  template <typename T> [[nodiscard]] std::optional<T> bind_json() {
    auto res = try_bind_json<T>();
    if (!res.ok()) {
      abort_with_error(res.http_status, res.error_code, res.message);
      return std::nullopt;
    }
    return std::move(res.value);
  }

  // ---- Response builders ----
  HttpContext &status(int code) {
    resp_.status = code;
    written_ = true;
    return *this;
  }

  HttpContext &set_header(std::string_view name, std::string value) {
    resp_.headers.set(name, std::move(value));
    return *this;
  }

  void data(int code, std::string_view content_type, std::string body) {
    resp_.status = code;
    resp_.body = std::move(body);
    resp_.headers.set("Content-Type", std::string(content_type));
    written_ = true;
  }

  void text(int code, std::string body) {
    data(code, "text/plain; charset=utf-8", std::move(body));
  }

  void html(int code, std::string body) {
    data(code, "text/html; charset=utf-8", std::move(body));
  }

  /// Writes a pre-serialized raw JSON string response.
  void json_raw(int code, std::string raw_json_body) {
    resp_.status = code;
    resp_.body = std::move(raw_json_body);
    resp_.headers.set("Content-Type", "application/json; charset=utf-8");
    written_ = true;
  }

  /// Writes a pre-serialized JSON string (backwards-compatible overload).
  void json(int code, std::string raw_json_body) {
    json_raw(code, std::move(raw_json_body));
  }

  /// Exact-match overload for raw JSON string literals (prevents ambiguity with
  /// `nlohmann::json(const char*)`).
  void json(int code, const char *raw_json_body) {
    json_raw(code, std::string(raw_json_body ? raw_json_body : ""));
  }

  /// Serializes a `goforge::Json` / `goforge::H` value to JSON and sets
  /// `Content-Type: application/json`.
  void json(int code, const Json &value) { json_raw(code, value.dump()); }

  /// Serializes any DTO (`GOFORGE_JSON_DTO`), `std::vector<Dto>`, `std::map`,
  /// etc. directly to JSON!
  template <typename T>
    requires(!std::convertible_to<T, std::string_view> &&
             !std::same_as<std::decay_t<T>, Json>)
  void json(int code, const T &dto) {
    json_raw(code, Json(dto).dump());
  }

  /// Writes a standardized structured JSON error: `{"error": error_code,
  /// "message": message}`.
  void error(int code, std::string_view error_code,
             std::string_view message = "") {
    json(code, make_error_json(error_code, message));
  }

  void no_content() {
    resp_.status = 204;
    resp_.body.clear();
    written_ = true;
  }

  /// Initiates a streaming HTTP response driven cooperatively on this green routine.
  void stream(int code, std::string_view content_type, http::StreamCallback fn) {
    resp_.status = code;
    resp_.body.clear();
    resp_.headers.set("Content-Type", std::string(content_type));
    resp_.stream_fn = std::move(fn);
    written_ = true;
  }

  /// Initiates a Server-Sent Events (`text/event-stream`) live push response.
  void sse(http::StreamCallback fn) {
    resp_.status = 200;
    resp_.body.clear();
    resp_.headers.set("Content-Type", "text/event-stream; charset=utf-8");
    resp_.headers.set("Cache-Control", "no-cache");
    resp_.headers.set("X-Accel-Buffering", "no");
    resp_.stream_fn = std::move(fn);
    written_ = true;
  }

  [[nodiscard]] bool is_written() const noexcept { return written_; }
  [[nodiscard]] http::HttpResponse &response() noexcept { return resp_; }
  [[nodiscard]] const http::HttpResponse &response() const noexcept {
    return resp_;
  }

  // ---- Middleware chain execution (zero-copy view over global + route handler
  // chains!) ----
  void set_handler_views(const std::vector<HandlerFunc> *global_mws,
                         const std::vector<HandlerFunc> *route_mws) noexcept {
    global_handlers_ = global_mws;
    route_handlers_ = route_mws;
    owned_route_handlers_.clear();
    handler_index_ = 0;
    aborted_ = false;
  }

  void set_handler_with_fallback(const std::vector<HandlerFunc> *global_mws,
                                 HandlerFunc fallback_endpoint) {
    global_handlers_ = global_mws;
    owned_route_handlers_.clear();
    owned_route_handlers_.push_back(std::move(fallback_endpoint));
    route_handlers_ = &owned_route_handlers_;
    handler_index_ = 0;
    aborted_ = false;
  }

  void set_handlers(std::vector<HandlerFunc> chain) {
    global_handlers_ = nullptr;
    owned_route_handlers_ = std::move(chain);
    route_handlers_ = &owned_route_handlers_;
    handler_index_ = 0;
    aborted_ = false;
  }

  void next() {
    const std::size_t g_sz = global_handlers_ ? global_handlers_->size() : 0;
    const std::size_t r_sz = route_handlers_ ? route_handlers_->size() : 0;
    const std::size_t total = g_sz + r_sz;
    while (handler_index_ < total && !aborted_) {
      const std::size_t idx = handler_index_++;
      const HandlerFunc &fn = (idx < g_sz) ? (*global_handlers_)[idx]
                                           : (*route_handlers_)[idx - g_sz];
      if (fn) {
        fn(*this);
      }
    }
  }

  void abort() noexcept {
    aborted_ = true;
    const std::size_t g_sz = global_handlers_ ? global_handlers_->size() : 0;
    const std::size_t r_sz = route_handlers_ ? route_handlers_->size() : 0;
    handler_index_ = g_sz + r_sz;
  }

  void abort_with_text(int code, std::string msg) {
    text(code, std::move(msg));
    abort();
  }

  void abort_with_json(int code, std::string raw_json_body) {
    json_raw(code, std::move(raw_json_body));
    abort();
  }

  void abort_with_json(int code, const char *raw_json_body) {
    json_raw(code, std::string(raw_json_body ? raw_json_body : ""));
    abort();
  }

  void abort_with_json(int code, const Json &value) {
    json(code, value);
    abort();
  }

  template <typename T>
    requires(!std::convertible_to<T, std::string_view> &&
             !std::same_as<std::decay_t<T>, Json>)
  void abort_with_json(int code, const T &dto) {
    json(code, dto);
    abort();
  }

  void abort_with_error(int code, std::string_view error_code,
                        std::string_view message = "") {
    error(code, error_code, message);
    abort();
  }

  [[nodiscard]] bool is_aborted() const noexcept { return aborted_; }
};

} // namespace goforge::web
// ---- end goforge/web/context.hpp ----
// ---- begin goforge/web/extractors.hpp ----

/**
 * @file extractors.hpp
 * @brief Ergonomic typed HTTP extractors (`Body<T>`, `Path<"id", int>`, `Query<"page", int>`,
 *        `Header<"Authorization">`) and smart return types (`ApiResponse`, `Result<T>`, `ok()`,
 *        `created()`, `not_found()`, `err()`) for zero-boilerplate route handlers & controllers.
 */

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>




namespace goforge::web {

/**
 * @struct FixedString
 * @brief C++20 structural string wrapper enabling compile-time named extractors like `Path<"id", int>`.
 */
template <std::size_t N>
struct FixedString {
    char data[N]{};

    constexpr FixedString(const char (&str)[N]) noexcept {
        for (std::size_t i = 0; i < N; ++i) {
            data[i] = str[i];
        }
    }

    [[nodiscard]] constexpr std::string_view view() const noexcept {
        return std::string_view(data, N > 0 ? N - 1 : 0);
    }
};

// ============================================================================
// Typed Request Extractors
// ============================================================================

/// Extracts and validates a JSON request body into DTO `T` (`400` on syntax/type error, `422` on `.validate()` fail).
template <typename T>
struct Body {
    using value_type = T;
    T value;

    [[nodiscard]] T& operator*() noexcept { return value; }
    [[nodiscard]] const T& operator*() const noexcept { return value; }
    [[nodiscard]] T* operator->() noexcept { return &value; }
    [[nodiscard]] const T* operator->() const noexcept { return &value; }
    operator const T&() const noexcept { return value; }
    operator T&() noexcept { return value; }
};

/// Shorthand extractor for untyped JSON request bodies (`Body<goforge::Json>`).
using JsonBody = Body<Json>;

/// Extracts a required path parameter (`:name`) converted to `T` (`400` if missing or invalid number).
template <FixedString Name, typename T = std::string>
struct Path {
    using value_type = T;
    static constexpr auto param_name = Name;

    T value{};

    [[nodiscard]] const T& operator*() const noexcept { return value; }
    [[nodiscard]] T& operator*() noexcept { return value; }
    [[nodiscard]] const T* operator->() const noexcept { return &value; }
    operator const T&() const noexcept { return value; }
};

/// Extracts an optional query parameter (`?name=val`) converted to `T` (`400` if present but invalid number).
template <FixedString Name, typename T = std::string>
struct Query {
    using value_type = T;
    static constexpr auto param_name = Name;

    std::optional<T> value{};

    [[nodiscard]] bool has_value() const noexcept { return value.has_value(); }
    explicit operator bool() const noexcept { return value.has_value(); }
    [[nodiscard]] const T& operator*() const { return *value; }
    [[nodiscard]] const T* operator->() const { return &(*value); }
    [[nodiscard]] T value_or(T fallback) const { return value.value_or(std::move(fallback)); }
};

/// Extracts an optional HTTP request header (`Header<"Authorization">`).
template <FixedString Name>
struct Header {
    static constexpr auto header_name = Name;

    std::optional<std::string> value{};

    [[nodiscard]] bool has_value() const noexcept { return value.has_value(); }
    explicit operator bool() const noexcept { return value.has_value(); }
    [[nodiscard]] const std::string& operator*() const { return *value; }
    [[nodiscard]] const std::string* operator->() const { return &(*value); }
    [[nodiscard]] std::string value_or(std::string fallback) const { return value.value_or(std::move(fallback)); }
};

// ============================================================================
// Smart Handler Return Types (`ApiResponse`, `Result<T>`, Helper Factories)
// ============================================================================

/**
 * @struct ApiResponse
 * @brief Lightweight value-type HTTP response returned directly from typed handlers or controllers.
 */
struct ApiResponse {
    int status{200};
    std::string content_type{"application/json"};
    std::string body;
    std::vector<std::pair<std::string, std::string>> headers;

    ApiResponse& header(std::string key, std::string val) {
        headers.emplace_back(std::move(key), std::move(val));
        return *this;
    }

    void apply(HttpContext& ctx) const {
        for (const auto& [k, v] : headers) {
            ctx.set_header(k, v);
        }
        if (status == 204 && body.empty()) {
            ctx.status(204);
            return;
        }
        ctx.data(status, content_type, body);
    }
};

/// Returns `200 OK` with empty JSON `{}`.
inline ApiResponse ok() {
    return ApiResponse{200, "application/json", "{}", {}};
}

/// Returns `200 OK` with any JSON-serializable DTO, `Json`/`H`, `std::vector`, or `Page<T>`.
template <typename T>
inline ApiResponse ok(const T& payload) {
    Json j = payload;
    return ApiResponse{200, "application/json", j.dump(), {}};
}

/// Returns `201 Created` with any JSON-serializable payload.
template <typename T>
inline ApiResponse created(const T& payload) {
    Json j = payload;
    return ApiResponse{201, "application/json", j.dump(), {}};
}

/// Returns `202 Accepted` with any JSON-serializable payload.
template <typename T>
inline ApiResponse accepted(const T& payload) {
    Json j = payload;
    return ApiResponse{202, "application/json", j.dump(), {}};
}

/// Returns `204 No Content`.
inline ApiResponse no_content() {
    return ApiResponse{204, "text/plain; charset=utf-8", "", {}};
}

/// Returns plain text with the given HTTP status (default `200`).
inline ApiResponse text(std::string content, int status_code = 200) {
    return ApiResponse{status_code, "text/plain; charset=utf-8", std::move(content), {}};
}

/// Returns HTML with the given HTTP status (default `200`).
inline ApiResponse html(std::string content, int status_code = 200) {
    return ApiResponse{status_code, "text/html; charset=utf-8", std::move(content), {}};
}

/// Returns a structured JSON error response: `{"error": code, "message": msg}`.
inline ApiResponse err(int status_code, std::string_view code, std::string_view message = "") {
    return ApiResponse{status_code, "application/json", make_error_json(code, message).dump(), {}};
}

inline ApiResponse bad_request(std::string_view message = "") {
    return err(400, "bad_request", message);
}

inline ApiResponse unauthorized(std::string_view message = "") {
    return err(401, "unauthorized", message);
}

inline ApiResponse forbidden(std::string_view message = "") {
    return err(403, "forbidden", message);
}

inline ApiResponse not_found(std::string_view message = "") {
    return err(404, "not_found", message);
}

inline ApiResponse conflict(std::string_view message = "") {
    return err(409, "conflict", message);
}

/**
 * @class Result
 * @brief Either a typed success payload `T` (serialized as `200 OK` JSON) or an explicit `ApiResponse`
 *        (e.g. `created(dto)`, `not_found("...")`, `err(409, ...)`).
 */
template <typename T>
class Result {
    std::variant<T, ApiResponse> storage_;

public:
    Result(T val) : storage_(std::move(val)) {}
    Result(ApiResponse resp) : storage_(std::move(resp)) {}

    [[nodiscard]] bool is_ok() const noexcept { return std::holds_alternative<T>(storage_); }

    void apply(HttpContext& ctx) const {
        if (const auto* val = std::get_if<T>(&storage_)) {
            ctx.json(200, *val);
        } else {
            std::get<ApiResponse>(storage_).apply(ctx);
        }
    }
};

// ============================================================================
// Extraction & Result Serialization Traits (used by `Router` / `adapt_handler`)
// ============================================================================
namespace detail {

template <typename T> struct IsBodyExtractor : std::false_type {};
template <typename T> struct IsBodyExtractor<Body<T>> : std::true_type {};

template <typename T> struct IsPathExtractor : std::false_type {};
template <FixedString Name, typename T> struct IsPathExtractor<Path<Name, T>> : std::true_type {};

template <typename T> struct IsQueryExtractor : std::false_type {};
template <FixedString Name, typename T> struct IsQueryExtractor<Query<Name, T>> : std::true_type {};

template <typename T> struct IsHeaderExtractor : std::false_type {};
template <FixedString Name> struct IsHeaderExtractor<Header<Name>> : std::true_type {};

template <typename T> struct IsOptionalType : std::false_type {};
template <typename T> struct IsOptionalType<std::optional<T>> : std::true_type {};

template <typename T> struct IsResultType : std::false_type {};
template <typename T> struct IsResultType<Result<T>> : std::true_type {};

template <typename T>
constexpr bool is_http_extractor_v =
    IsBodyExtractor<std::remove_cvref_t<T>>::value ||
    IsPathExtractor<std::remove_cvref_t<T>>::value ||
    IsQueryExtractor<std::remove_cvref_t<T>>::value ||
    IsHeaderExtractor<std::remove_cvref_t<T>>::value;

template <typename TargetT>
std::optional<TargetT> convert_param_value(std::string_view sv) {
    if constexpr (std::is_same_v<TargetT, std::string>) {
        return std::string(sv);
    } else if constexpr (std::is_same_v<TargetT, bool>) {
        if (sv == "true" || sv == "1" || sv == "yes") return true;
        if (sv == "false" || sv == "0" || sv == "no") return false;
        return std::nullopt;
    } else if constexpr (std::is_arithmetic_v<TargetT>) {
        return parse_number<TargetT>(sv);
    } else {
        static_assert(std::is_same_v<TargetT, std::string>,
                      "Path/Query extractor supports std::string, bool, and arithmetic types.");
        return std::nullopt;
    }
}

/// Extracts a single HTTP extractor (`Body`, `Path`, `Query`, `Header`) into `std::optional<Clean>`,
/// automatically writing a 400/422 JSON error and aborting `ctx` on failure.
template <typename Clean>
std::optional<Clean> extract_http_arg(HttpContext& ctx) {
    if constexpr (IsBodyExtractor<Clean>::value) {
        using DtoT = typename Clean::value_type;
        if constexpr (std::is_same_v<DtoT, Json>) {
            auto parsed = ctx.bind_json_value();
            if (!parsed) return std::nullopt;
            return Clean{std::move(*parsed)};
        } else {
            auto parsed = ctx.bind_json<DtoT>();
            if (!parsed) return std::nullopt;
            return Clean{std::move(*parsed)};
        }
    } else if constexpr (IsPathExtractor<Clean>::value) {
        using ValT = typename Clean::value_type;
        constexpr std::string_view key = Clean::param_name.view();
        auto raw = ctx.param(key);
        if (!raw) {
            ctx.abort_with_json(400, make_error_json("missing_path_param", "missing path parameter: " + std::string(key)));
            return std::nullopt;
        }
        auto parsed = convert_param_value<ValT>(*raw);
        if (!parsed) {
            ctx.abort_with_json(400, make_error_json("invalid_path_param", "invalid path parameter: " + std::string(key)));
            return std::nullopt;
        }
        return Clean{std::move(*parsed)};
    } else if constexpr (IsQueryExtractor<Clean>::value) {
        using ValT = typename Clean::value_type;
        constexpr std::string_view key = Clean::param_name.view();
        auto raw = ctx.query(key);
        if (!raw) {
            return Clean{std::nullopt};
        }
        auto parsed = convert_param_value<ValT>(*raw);
        if (!parsed) {
            ctx.abort_with_json(400, make_error_json("invalid_query_param", "invalid query parameter: " + std::string(key)));
            return std::nullopt;
        }
        return Clean{std::move(*parsed)};
    } else if constexpr (IsHeaderExtractor<Clean>::value) {
        constexpr std::string_view key = Clean::header_name.view();
        auto raw = ctx.header(key);
        if (!raw) return Clean{std::nullopt};
        return Clean{std::string(*raw)};
    }
}

/// Automatically writes a typed handler's return value to `HttpContext`.
template <typename R>
void write_handler_result(HttpContext& ctx, R&& res) {
    using CleanR = std::remove_cvref_t<R>;
    if constexpr (std::is_same_v<CleanR, ApiResponse>) {
        res.apply(ctx);
    } else if constexpr (std::is_same_v<CleanR, http::HttpResponse>) {
        ctx.response() = std::forward<R>(res);
    } else if constexpr (IsResultType<CleanR>::value) {
        res.apply(ctx);
    } else if constexpr (IsOptionalType<CleanR>::value) {
        if (res.has_value()) {
            write_handler_result(ctx, *res);
        } else {
            ctx.error(404, "not_found");
        }
    } else if constexpr (std::is_same_v<CleanR, Json>) {
        ctx.json(200, res);
    } else if constexpr (std::is_same_v<CleanR, const char*>) {
        ctx.text(200, res ? std::string(res) : std::string{});
    } else if constexpr (std::is_same_v<CleanR, std::string> ||
                         std::is_same_v<CleanR, std::string_view>) {
        ctx.text(200, std::string(res));
    } else {
        ctx.json(200, res);
    }
}

} // namespace detail
} // namespace goforge::web

// Re-export ergonomic HTTP extractors & response helpers into `namespace goforge`
namespace goforge {

using web::FixedString;
using web::Body;
using web::JsonBody;
using web::Path;
using web::Query;
using web::Header;
using web::ApiResponse;
using web::Result;
using web::ok;
using web::created;
using web::accepted;
using web::no_content;
using web::text;
using web::html;
using web::err;
using web::bad_request;
using web::unauthorized;
using web::forbidden;
using web::not_found;
using web::conflict;

} // namespace goforge
// ---- end goforge/web/extractors.hpp ----
// ---- begin goforge/web/router.hpp ----

/**
 * @file router.hpp
 * @brief Forge Router segment radix/trie `Router` and `RouteGroup` supporting static paths,
 *        named parameters (`:id`), catch-all wildcards (`*filepath`), nested middleware chains,
 *        `405 Method Not Allowed` with `Allow` header, and compile-time DI-injected handlers.
 */

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"





namespace goforge::web {

namespace detail {

inline std::vector<std::string_view> split_path_segments(std::string_view path) {
    std::vector<std::string_view> segs;
    std::size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && path[i] == '/') ++i;
        if (i >= path.size()) break;
        std::size_t start = i;
        while (i < path.size() && path[i] != '/') ++i;
        segs.push_back(path.substr(start, i - start));
    }
    return segs;
}

inline std::string join_paths(std::string_view prefix, std::string_view suffix) {
    if (prefix.empty() || prefix == "/") {
        if (suffix.empty()) return "/";
        if (suffix.front() == '/') return std::string(suffix);
        return "/" + std::string(suffix);
    }
    std::string out(prefix);
    while (out.size() > 1 && out.back() == '/') out.pop_back();
    if (suffix.empty() || suffix == "/") return out;
    if (suffix.front() != '/') out.push_back('/');
    out.append(suffix);
    return out;
}

/// Helper invoking any callable or controller member function with mixed HTTP extractors,
/// `HttpContext&`, and DI services, plus automatic serialization of non-`void` return types.
template <typename ArgsTuple, typename Invoker, std::size_t... Is>
void invoke_adapted_handler(HttpContext& ctx, Invoker&& invoker, std::index_sequence<Is...>) {
    if constexpr (sizeof...(Is) == 0) {
        using ReturnT = decltype(invoker());
        if constexpr (std::is_void_v<ReturnT>) {
            invoker();
        } else {
            auto result = invoker();
            if (!ctx.is_aborted()) {
                write_handler_result(ctx, std::move(result));
            }
        }
        return;
    } else {
        // 1. Pre-extract all HTTP extractors (Body/Path/Query/Header) first so parse/validation failures
        //    short-circuit cleanly before invoking the handler.
        auto extract_slot = [&]<typename Param>() {
            using Clean = std::remove_cvref_t<Param>;
            if constexpr (is_http_extractor_v<Param>) {
                return extract_http_arg<Clean>(ctx);
            } else {
                return std::true_type{};
            }
        };

        auto slots = std::make_tuple(extract_slot.template operator()<std::tuple_element_t<Is, ArgsTuple>>()...);

        bool all_ok = true;
        auto check_slot = [&]<std::size_t I>() {
            using Param = std::tuple_element_t<I, ArgsTuple>;
            if constexpr (is_http_extractor_v<Param>) {
                if (!std::get<I>(slots).has_value()) {
                    all_ok = false;
                }
            }
        };
        (check_slot.template operator()<Is>(), ...);
        if (!all_ok) {
            return;
        }

        // 2. Materialize each argument (extracted HTTP value, HttpContext&, or DI service).
        //    Pin Transient DI instances for the entire duration of the handler call.
        std::vector<std::shared_ptr<void>> di_pins;
        auto get_arg = [&]<std::size_t I>() -> decltype(auto) {
            using Param = std::tuple_element_t<I, ArgsTuple>;
            using Clean = std::remove_cvref_t<Param>;
            if constexpr (is_http_extractor_v<Param>) {
                return static_cast<Param>(*std::get<I>(slots));
            } else if constexpr (std::is_same_v<Clean, HttpContext>) {
                return static_cast<HttpContext&>(ctx);
            } else if constexpr (std::is_same_v<Clean, ServiceScope>) {
                return ctx.scope();
            } else if constexpr (std::is_same_v<Clean, ServiceProvider>) {
                return ctx.scope().root();
            } else if constexpr (goforge::detail::IsSharedPtr<Clean>::value) {
                using Elem = typename goforge::detail::IsSharedPtr<Clean>::element_type;
                using RawT = std::remove_cv_t<Elem>;
                return std::static_pointer_cast<Elem>(ctx.resolve_ptr<RawT>());
            } else if constexpr (std::is_reference_v<Param>) {
                auto ptr = ctx.resolve_ptr<Clean>();
                di_pins.push_back(ptr);
                return static_cast<Param>(*ptr);
            } else {
                auto ptr = ctx.resolve_ptr<Clean>();
                return *ptr;
            }
        };

        using ReturnT = decltype(invoker(get_arg.template operator()<Is>()...));
        if constexpr (std::is_void_v<ReturnT>) {
            invoker(get_arg.template operator()<Is>()...);
        } else {
            auto result = invoker(get_arg.template operator()<Is>()...);
            if (!ctx.is_aborted()) {
                write_handler_result(ctx, std::move(result));
            }
        }
    }
}

template <typename Fn>
constexpr bool is_direct_void_handler() noexcept {
    if constexpr (std::is_invocable_v<Fn&, HttpContext&>) {
        return std::is_void_v<std::invoke_result_t<Fn&, HttpContext&>>;
    }
    return false;
}

/// Adapts:
/// 1. Classic `void(HttpContext&)` (zero-overhead fast path),
/// 2. Classic DI `void(HttpContext&, Deps...)`,
/// 3. Ergonomic Minimal API `R(Body<Dto>, Path<"id", int>, Query<"q">, MyService&, ...)`,
/// 4. Zero-lambda Controller member pointers `&UserController::get_by_id` (resolved via DI!).
template <typename Fn>
HandlerFunc adapt_handler(Fn&& fn) {
    using DecayedFn = std::decay_t<Fn>;
    if constexpr (std::is_member_function_pointer_v<DecayedFn>) {
        using Traits = goforge::detail::FunctionTraits<DecayedFn>;
        using ControllerT = typename Traits::class_type;
        using ArgsTuple = typename Traits::args_tuple;
        return [method = fn](HttpContext& ctx) {
            auto controller_ptr = ctx.resolve_ptr<ControllerT>();
            auto& controller = *controller_ptr;
            auto caller = [&](auto&&... args) -> decltype(auto) {
                return (controller.*method)(std::forward<decltype(args)>(args)...);
            };
            invoke_adapted_handler<ArgsTuple>(
                ctx,
                caller,
                std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{}
            );
        };
    } else if constexpr (is_direct_void_handler<DecayedFn>()) {
        return HandlerFunc(std::forward<Fn>(fn));
    } else {
        using Traits = goforge::detail::FunctionTraits<DecayedFn>;
        using ArgsTuple = typename Traits::args_tuple;
        auto holder = std::make_shared<DecayedFn>(std::forward<Fn>(fn));
        return [holder](HttpContext& ctx) {
            invoke_adapted_handler<ArgsTuple>(
                ctx,
                *holder,
                std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{}
            );
        };
    }
}

struct StringViewHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }
    std::size_t operator()(const std::string& s) const noexcept {
        return std::hash<std::string_view>{}(s);
    }
};

struct TrieNode {
    std::unordered_map<std::string, std::unique_ptr<TrieNode>, StringViewHash, std::equal_to<>> static_children;

    std::string param_name;
    std::unique_ptr<TrieNode> param_child;

    std::string wildcard_name;
    std::unique_ptr<TrieNode> wildcard_child;

    bool has_handler{false};
    std::vector<HandlerFunc> chain;
};

struct RouteMatch {
    bool matched{false};
    const std::vector<HandlerFunc>* chain{nullptr};
    std::unordered_map<std::string, std::string> params;
};

inline bool match_trie(const TrieNode* node,
                       const std::vector<std::string_view>& segs,
                       std::size_t depth,
                       RouteMatch& out) {
    if (!node) return false;

    if (depth == segs.size()) {
        if (node->has_handler) {
            out.matched = true;
            out.chain = &node->chain;
            return true;
        }
        // Allow trailing empty wildcard match (e.g. "/static/*filepath" matching "/static/")
        if (node->wildcard_child && node->wildcard_child->has_handler) {
            out.params.insert_or_assign(node->wildcard_name, std::string{});
            out.matched = true;
            out.chain = &node->wildcard_child->chain;
            return true;
        }
        return false;
    }

    // 1. Static segment priority (zero-allocation transparent string_view lookup!)
    auto it = node->static_children.find(segs[depth]);
    if (it != node->static_children.end()) {
        if (match_trie(it->second.get(), segs, depth + 1, out)) {
            return true;
        }
    }

    // 2. Named parameter (:id) priority
    if (node->param_child) {
        std::string decoded = url_decode(segs[depth], false);
        auto prev_it = out.params.find(node->param_name);
        std::optional<std::string> prev_val;
        if (prev_it != out.params.end()) prev_val = prev_it->second;

        out.params.insert_or_assign(node->param_name, std::move(decoded));
        if (match_trie(node->param_child.get(), segs, depth + 1, out)) {
            return true;
        }
        if (prev_val) {
            out.params.insert_or_assign(node->param_name, std::move(*prev_val));
        } else {
            out.params.erase(node->param_name);
        }
    }

    // 3. Catch-all wildcard (*filepath) priority
    if (node->wildcard_child && node->wildcard_child->has_handler) {
        std::string rest;
        for (std::size_t i = depth; i < segs.size(); ++i) {
            if (i > depth) rest.push_back('/');
            rest.append(url_decode(segs[i], false));
        }
        out.params.insert_or_assign(node->wildcard_name, std::move(rest));
        out.matched = true;
        out.chain = &node->wildcard_child->chain;
        return true;
    }

    return false;
}

} // namespace detail

class Router;

/**
 * @class RouteGroup
 * @brief Scoped route prefix + inherited middleware list (mirrors `gin.RouterGroup`).
 */
class RouteGroup {
    friend class Router;

    Router* router_;
    std::string prefix_;
    std::vector<HandlerFunc> middlewares_;

    RouteGroup(Router& router, std::string prefix, std::vector<HandlerFunc> middlewares)
        : router_(&router)
        , prefix_(std::move(prefix))
        , middlewares_(std::move(middlewares)) {}

public:
    /// Appends one or more middleware functions to this group (inherited by child groups & routes).
    RouteGroup& use(HandlerFunc mw) {
        middlewares_.push_back(std::move(mw));
        return *this;
    }

    /// Creates a nested child `RouteGroup` inheriting this group's prefix and middleware chain.
    [[nodiscard]] RouteGroup group(std::string_view sub_prefix) const {
        return RouteGroup(*router_, detail::join_paths(prefix_, sub_prefix), middlewares_);
    }

    /// Registers a route for an arbitrary HTTP method (supports both `HttpContext&` and DI-injected handlers).
    template <typename Fn>
    RouteGroup& handle(std::string_view method, std::string_view path, Fn&& fn);

    template <typename Fn>
    RouteGroup& get(std::string_view path, Fn&& fn) { return handle("GET", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& post(std::string_view path, Fn&& fn) { return handle("POST", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& put(std::string_view path, Fn&& fn) { return handle("PUT", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& del(std::string_view path, Fn&& fn) { return handle("DELETE", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& patch(std::string_view path, Fn&& fn) { return handle("PATCH", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& head(std::string_view path, Fn&& fn) { return handle("HEAD", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    RouteGroup& options(std::string_view path, Fn&& fn) { return handle("OPTIONS", path, std::forward<Fn>(fn)); }
};

/**
 * @struct RouteInfo
 * @brief Registered route metadata exposed by `Router::routes()` for OpenAPI 3.1 generation & CLI inspection.
 */
struct RouteInfo {
    std::string method;
    std::string path;
    std::vector<std::string> path_params;
};

/**
 * @class Router
 * @brief Forge Router HTTP router with segment trie matching, route groups, global/group middleware,
 *        automatic `404`/`405` handling, and per-request `ServiceScope` DI execution.
 */
class Router {
    friend class RouteGroup;

    std::unordered_map<std::string, std::unique_ptr<detail::TrieNode>> trees_;
    std::vector<HandlerFunc> global_middlewares_;
    HandlerFunc no_route_handler_;
    std::vector<RouteInfo> routes_;

    void add_route(std::string_view method,
                   std::string_view full_path,
                   const std::vector<HandlerFunc>& group_mws,
                   HandlerFunc endpoint) {
        auto& root = trees_[std::string(method)];
        if (!root) {
            root = std::make_unique<detail::TrieNode>();
        }

        auto segs = detail::split_path_segments(full_path);
        detail::TrieNode* cur = root.get();
        std::vector<std::string> captured_params;

        for (std::size_t i = 0; i < segs.size(); ++i) {
            std::string_view seg = segs[i];
            if (!seg.empty() && seg.front() == '*') {
                if (i + 1 != segs.size()) {
                    throw std::invalid_argument(
                        "Catch-all wildcard '" + std::string(seg) +
                        "' must be the final segment in route: " + std::string(full_path)
                    );
                }
                std::string name(seg.substr(1));
                if (name.empty()) {
                    throw std::invalid_argument("Wildcard segment requires a name in route: " + std::string(full_path));
                }
                captured_params.push_back(name);
                if (!cur->wildcard_child) {
                    cur->wildcard_name = std::move(name);
                    cur->wildcard_child = std::make_unique<detail::TrieNode>();
                } else if (cur->wildcard_name != name) {
                    throw std::invalid_argument("Conflicting wildcard parameter name in route: " + std::string(full_path));
                }
                cur = cur->wildcard_child.get();
            } else if (!seg.empty() && seg.front() == ':') {
                std::string name(seg.substr(1));
                if (name.empty()) {
                    throw std::invalid_argument("Parameter segment requires a name in route: " + std::string(full_path));
                }
                captured_params.push_back(name);
                if (!cur->param_child) {
                    cur->param_name = std::move(name);
                    cur->param_child = std::make_unique<detail::TrieNode>();
                } else if (cur->param_name != name) {
                    throw std::invalid_argument(
                        "Conflicting param name ':" + name + "' vs ':" + cur->param_name +
                        "' in route: " + std::string(full_path)
                    );
                }
                cur = cur->param_child.get();
            } else {
                auto& next = cur->static_children[std::string(seg)];
                if (!next) {
                    next = std::make_unique<detail::TrieNode>();
                }
                cur = next.get();
            }
        }

        std::vector<HandlerFunc> chain;
        chain.reserve(group_mws.size() + 1);
        for (const auto& mw : group_mws) {
            chain.push_back(mw);
        }
        chain.push_back(std::move(endpoint));

        cur->has_handler = true;
        cur->chain = std::move(chain);

        std::string norm_path = detail::join_paths("", full_path);
        bool updated = false;
        for (auto& ri : routes_) {
            if (ri.method == method && ri.path == norm_path) {
                ri.path_params = captured_params;
                updated = true;
                break;
            }
        }
        if (!updated) {
            routes_.push_back(RouteInfo{
                std::string(method),
                std::move(norm_path),
                std::move(captured_params)
            });
        }
    }

public:
    Router() = default;

    /// Returns all registered routes in registration order (used by OpenAPI 3.1 & diagnostics).
    [[nodiscard]] const std::vector<RouteInfo>& routes() const noexcept {
        return routes_;
    }

    /// Appends a global middleware executed for every route (including 404/405).
    Router& use(HandlerFunc mw) {
        global_middlewares_.push_back(std::move(mw));
        return *this;
    }

    /// Sets a custom 404 Not Found handler.
    Router& no_route(HandlerFunc handler) {
        no_route_handler_ = std::move(handler);
        return *this;
    }

    /// Creates a top-level `RouteGroup` (e.g. `router.group("/api/v1")`).
    [[nodiscard]] RouteGroup group(std::string_view prefix) {
        return RouteGroup(*this, detail::join_paths("", prefix), {});
    }

    template <typename Fn>
    Router& handle(std::string_view method, std::string_view path, Fn&& fn) {
        add_route(method, path, {}, detail::adapt_handler(std::forward<Fn>(fn)));
        return *this;
    }

    template <typename Fn>
    Router& get(std::string_view path, Fn&& fn) { return handle("GET", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& post(std::string_view path, Fn&& fn) { return handle("POST", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& put(std::string_view path, Fn&& fn) { return handle("PUT", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& del(std::string_view path, Fn&& fn) { return handle("DELETE", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& patch(std::string_view path, Fn&& fn) { return handle("PATCH", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& head(std::string_view path, Fn&& fn) { return handle("HEAD", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    Router& options(std::string_view path, Fn&& fn) { return handle("OPTIONS", path, std::forward<Fn>(fn)); }

    /**
     * @brief Dispatches a single `HttpRequest` through global middleware, route middleware, and handler,
     *        creating an automatic per-request DI `ServiceScope` if `provider` is provided.
     */
    [[nodiscard]] http::HttpResponse dispatch(const http::HttpRequest& req,
                                              gorun::Context go_ctx = gorun::background(),
                                              ServiceProvider* provider = nullptr) const {
        std::optional<ServiceScope> scope_storage;
        ServiceScope* scope_ptr = nullptr;
        if (provider) {
            scope_storage.emplace(*provider);
            scope_ptr = &(*scope_storage);
        }

        HttpContext ctx(req, std::move(go_ctx), scope_ptr);
        auto segs = detail::split_path_segments(req.path);

        detail::RouteMatch match;
        if (auto it = trees_.find(req.method); it != trees_.end()) {
            detail::match_trie(it->second.get(), segs, 0, match);
        }

        if (match.matched && match.chain) {
            ctx.set_params(std::move(match.params));
            ctx.set_handler_views(&global_middlewares_, match.chain);
        } else {
            // Check whether another HTTP method matches this path -> 405 Method Not Allowed
            std::vector<std::string> allowed_methods;
            for (const auto& [m, root] : trees_) {
                if (m == req.method) continue;
                detail::RouteMatch probe;
                if (detail::match_trie(root.get(), segs, 0, probe)) {
                    allowed_methods.push_back(m);
                }
            }

            if (!allowed_methods.empty()) {
                std::sort(allowed_methods.begin(), allowed_methods.end());
                std::string allow_hdr;
                for (std::size_t i = 0; i < allowed_methods.size(); ++i) {
                    if (i > 0) allow_hdr += ", ";
                    allow_hdr += allowed_methods[i];
                }
                ctx.set_handler_with_fallback(&global_middlewares_, [allow = std::move(allow_hdr)](HttpContext& c) {
                    c.set_header("Allow", allow);
                    c.error(405, "method_not_allowed");
                });
            } else if (no_route_handler_) {
                ctx.set_handler_with_fallback(&global_middlewares_, no_route_handler_);
            } else {
                ctx.set_handler_with_fallback(&global_middlewares_, [](HttpContext& c) {
                    c.error(404, "not_found");
                });
            }
        }

        ctx.next();

        return std::move(ctx.response());
    }

    /// Adapts this router into a `goforge::http::HttpHandler` suitable for `HttpServer`.
    [[nodiscard]] std::function<http::HttpResponse(const http::HttpRequest&, gorun::Context)>
    to_http_handler(ServiceProvider* provider = nullptr) const {
        return [this, provider](const http::HttpRequest& req, gorun::Context ctx) {
            return dispatch(req, std::move(ctx), provider);
        };
    }
};

template <typename Fn>
inline RouteGroup& RouteGroup::handle(std::string_view method, std::string_view path, Fn&& fn) {
    router_->add_route(
        method,
        detail::join_paths(prefix_, path),
        middlewares_,
        detail::adapt_handler(std::forward<Fn>(fn))
    );
    return *this;
}

} // namespace goforge::web
// ---- end goforge/web/router.hpp ----
// ---- begin goforge/web/openapi.hpp ----

/**
 * @file openapi.hpp
 * @brief Zero-tool Auto OpenAPI 3.1.0 specification generator & built-in offline Forge API Explorer.
 *
 * Introspects registered `Router::routes()` and compile-time `GOFORGE_MODEL` / `GOFORGE_MODEL_TABLE`
 * reflection metadata (`query::EntityMeta<T>`) to emit a standards-compliant OpenAPI 3.1 JSON document
 * at `/openapi.json` and a zero-CDN interactive API Explorer at `/docs`.
 */

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>





namespace goforge::openapi {

struct OpenApiInfo {
    std::string title{"goforge API"};
    std::string version{"1.0.0"};
    std::string description{"Auto-generated OpenAPI 3.1.0 specification powered by goforge."};
    std::string server_url{};
};

struct RouteDoc {
    std::string summary{};
    std::string description{};
    std::string tag{};
    std::string request_schema{};
    std::string response_schema{};
    int success_status{200};
    bool bearer_auth{false};
};

namespace detail {

template <typename T>
struct IsOptional : std::false_type {};

template <typename T>
struct IsOptional<std::optional<T>> : std::true_type {
    using inner = T;
};

template <typename T>
struct IsVector : std::false_type {};

template <typename T>
struct IsVector<std::vector<T>> : std::true_type {
    using inner = T;
};

template <typename T>
inline Json json_schema_for_type();

template <typename T>
inline Json json_schema_for_entity() {
    Json props = Json::object();
    Json req = Json::array();

    std::apply([&](const auto&... field) {
        (([&] {
            using FieldPtr = decltype(field.ptr);
            using MemberT = std::remove_cvref_t<decltype(std::declval<T>().*std::declval<FieldPtr>())>;
            const std::string fname(field.name);
            if constexpr (IsOptional<MemberT>::value) {
                Json inner = json_schema_for_type<typename IsOptional<MemberT>::inner>();
                if (inner.contains("type") && inner["type"].is_string()) {
                    inner["type"] = Json::array({inner["type"].get<std::string>(), "null"});
                }
                props[fname] = std::move(inner);
            } else {
                props[fname] = json_schema_for_type<MemberT>();
                req.push_back(fname);
            }
        }()), ...);
    }, query::EntityMeta<T>::fields());

    Json schema = Json::object();
    schema["type"] = "object";
    schema["properties"] = std::move(props);
    if (!req.empty()) {
        schema["required"] = std::move(req);
    }
    return schema;
}

template <typename T>
inline Json json_schema_for_type() {
    using U = std::remove_cvref_t<T>;
    Json s = Json::object();
    if constexpr (std::is_same_v<U, bool>) {
        s["type"] = "boolean";
        return s;
    } else if constexpr (std::is_integral_v<U>) {
        s["type"] = "integer";
        s["format"] = "int64";
        return s;
    } else if constexpr (std::is_floating_point_v<U>) {
        s["type"] = "number";
        s["format"] = "double";
        return s;
    } else if constexpr (std::is_same_v<U, std::string> || std::is_same_v<U, std::string_view>) {
        s["type"] = "string";
        return s;
    } else if constexpr (IsVector<U>::value) {
        s["type"] = "array";
        s["items"] = json_schema_for_type<typename IsVector<U>::inner>();
        return s;
    } else if constexpr (query::EntityMeta<U>::registered) {
        return json_schema_for_entity<U>();
    } else {
        s["type"] = "object";
        return s;
    }
}

inline std::string to_lower_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char ch : sv) out.push_back(static_cast<char>(std::tolower(ch)));
    return out;
}

inline std::string to_upper_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char ch : sv) out.push_back(static_cast<char>(std::toupper(ch)));
    return out;
}

/// Converts Forge Router `:id` / `*filepath` patterns into OpenAPI `{id}` / `{filepath}`.
inline std::string to_openapi_path(std::string_view router_path) {
    std::string out;
    out.reserve(router_path.size() + 4);
    std::size_t i = 0;
    while (i < router_path.size()) {
        if ((router_path[i] == ':' || router_path[i] == '*') && (i == 0 || router_path[i - 1] == '/')) {
            ++i;
            std::size_t start = i;
            while (i < router_path.size() && router_path[i] != '/') ++i;
            out.push_back('{');
            out.append(router_path.substr(start, i - start));
            out.push_back('}');
        } else {
            out.push_back(router_path[i]);
            ++i;
        }
    }
    return out.empty() ? "/" : out;
}

inline std::string infer_default_tag(std::string_view path) {
    // Pick first meaningful non-version segment (e.g. "/api/v1/users/:id" -> "users")
    std::size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && path[i] == '/') ++i;
        if (i >= path.size()) break;
        std::size_t end = path.find('/', i);
        std::string_view seg = (end == std::string_view::npos) ? path.substr(i) : path.substr(i, end - i);
        i = (end == std::string_view::npos) ? path.size() : end + 1;
        if (seg == "api" || (seg.size() >= 2 && seg[0] == 'v' && std::isdigit(static_cast<unsigned char>(seg[1])))) {
            continue;
        }
        if (!seg.empty() && seg[0] != ':' && seg[0] != '*') {
            return std::string(seg);
        }
    }
    return "default";
}

inline std::string build_explorer_html(std::string_view title, std::string_view spec_url) {
    std::string html;
    html.reserve(4800);
    html += R"(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>)";
    html.append(title);
    html += R"( — Forge API Explorer</title>
<style>
:root{--bg:#0f141e;--card:#161d2b;--border:#263246;--txt:#e6edf7;--muted:#93a4bd;--acc:#38bdf8;--green:#34d399;--amber:#fbbf24;--red:#f87171;--purple:#c084fc;}
*{box-sizing:border-box;margin:0;padding:0;}
body{background:var(--bg);color:var(--txt);font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;line-height:1.5;padding:24px;}
.wrap{max-width:1080px;margin:0 auto;}
header{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:12px;border-bottom:1px solid var(--border);padding-bottom:16px;margin-bottom:20px;}
h1{font-size:1.5rem;font-weight:800;}
.badge{display:inline-block;padding:2px 10px;border-radius:999px;font-size:.75rem;font-weight:700;background:#1e293b;color:var(--acc);border:1px solid var(--border);}
.auth-bar{display:flex;gap:8px;align-items:center;margin-bottom:18px;background:var(--card);padding:12px;border-radius:10px;border:1px solid var(--border);}
input,textarea{background:#0b0f17;color:var(--txt);border:1px solid var(--border);border-radius:6px;padding:7px 10px;font-family:ui-monospace,Consolas,monospace;font-size:.85rem;width:100%;}
button{background:var(--acc);color:#09101a;border:none;border-radius:6px;padding:7px 14px;font-weight:700;cursor:pointer;}
button:hover{opacity:.9;}
.op{background:var(--card);border:1px solid var(--border);border-radius:10px;margin-bottom:12px;overflow:hidden;}
.op-head{display:flex;align-items:center;gap:12px;padding:12px 14px;cursor:pointer;}
.m{font-family:ui-monospace,Consolas,monospace;font-weight:800;font-size:.78rem;padding:3px 9px;border-radius:5px;min-width:68px;text-align:center;}
.GET{background:#0c4a6e;color:#7dd3fc;}.POST{background:#064e3b;color:#6ee7b7;}.PUT,.PATCH{background:#78350f;color:#fde68a;}.DELETE{background:#7f1d1d;color:#fca5a5;}
.path{font-family:ui-monospace,Consolas,monospace;font-weight:700;}
.sum{color:var(--muted);font-size:.88rem;margin-left:auto;}
.op-body{display:none;border-top:1px solid var(--border);padding:14px;background:#111827;}
.op.open .op-body{display:block;}
.row{display:grid;grid-template-columns:160px 1fr;gap:8px;align-items:center;margin-bottom:8px;}
pre{background:#090d14;border:1px solid var(--border);border-radius:8px;padding:12px;overflow:auto;font-size:.82rem;margin-top:10px;color:#cbd5e1;max-height:320px;}
.schemas{margin-top:26px;}
.schemas h2{font-size:1.15rem;margin-bottom:10px;}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1 id="api-title">Forge API Explorer</h1>
      <div id="api-desc" style="color:var(--muted);font-size:.9rem;margin-top:4px;"></div>
    </div>
    <div><span class="badge" id="api-ver">OpenAPI 3.1.0</span> <a href=")";
    html.append(spec_url);
    html += R"(" style="color:var(--acc);margin-left:10px;font-size:.85rem;">openapi.json</a></div>
  </header>
  <div class="auth-bar">
    <strong style="white-space:nowrap;font-size:.85rem;">Bearer Token:</strong>
    <input id="gf-token" type="text" placeholder="Optional JWT / API token for Authorization header" />
  </div>
  <div id="ops">Loading OpenAPI 3.1 specification...</div>
  <div class="schemas" id="schemas"></div>
</div>
<script>
const SPEC_URL = )";
    html += Json(std::string(spec_url)).dump();
    html += R"(;
async function init(){
  const res = await fetch(SPEC_URL);
  const spec = await res.json();
  document.getElementById('api-title').textContent = (spec.info && spec.info.title) || 'goforge API';
  document.getElementById('api-desc').textContent = (spec.info && spec.info.description) || '';
  document.getElementById('api-ver').textContent = 'v' + ((spec.info && spec.info.version) || '1.0.0') + ' · OpenAPI ' + (spec.openapi || '3.1.0');
  const opsEl = document.getElementById('ops');
  opsEl.innerHTML = '';
  let idx = 0;
  for (const [path, methods] of Object.entries(spec.paths || {})) {
    for (const [m, op] of Object.entries(methods)) {
      const M = m.toUpperCase();
      const id = 'op_' + (++idx);
      const card = document.createElement('div');
      card.className = 'op';
      const params = op.parameters || [];
      let paramsHtml = params.map(p => `<div class="row"><label>${p.name} (${p.in})</label><input data-param="${p.name}" placeholder="${p.name}" /></div>`).join('');
      let bodyHtml = (M === 'POST' || M === 'PUT' || M === 'PATCH') ? `<div style="margin:8px 0;"><label style="display:block;font-size:.82rem;color:var(--muted);margin-bottom:4px;">JSON Body</label><textarea rows="4" data-body="1">{}</textarea></div>` : '';
      card.innerHTML = `<div class="op-head"><span class="m ${M}">${M}</span><span class="path">${path}</span><span class="sum">${op.summary || ''}</span></div>
        <div class="op-body">${op.description ? `<p style="color:var(--muted);margin-bottom:10px;font-size:.88rem;">${op.description}</p>` : ''}${paramsHtml}${bodyHtml}<button type="button">Send ${M}</button><pre id="${id}_out">Click Send to execute live request.</pre></div>`;
      card.querySelector('.op-head').onclick = () => card.classList.toggle('open');
      card.querySelector('button').onclick = async () => {
        let url = path;
        card.querySelectorAll('input[data-param]').forEach(inp => {
          url = url.replace('{' + inp.dataset.param + '}', encodeURIComponent(inp.value || '1'));
        });
        const headers = {};
        const tok = document.getElementById('gf-token').value.trim();
        if (tok) headers['Authorization'] = 'Bearer ' + tok;
        const initObj = { method: M, headers };
        const tb = card.querySelector('textarea[data-body]');
        if (tb) { headers['Content-Type'] = 'application/json'; initObj.body = tb.value; }
        const out = document.getElementById(id + '_out');
        out.textContent = 'Sending ' + M + ' ' + url + '...';
        try {
          const r = await fetch(url, initObj);
          const txt = await r.text();
          let pretty = txt;
          try { pretty = JSON.stringify(JSON.parse(txt), null, 2); } catch {}
          out.textContent = 'HTTP ' + r.status + '\n\n' + pretty;
        } catch (e) { out.textContent = 'Error: ' + e; }
      };
      opsEl.appendChild(card);
    }
  }
  const sc = (spec.components && spec.components.schemas) || {};
  if (Object.keys(sc).length) {
    document.getElementById('schemas').innerHTML = '<h2>Component Schemas</h2><pre>' + JSON.stringify(sc, null, 2) + '</pre>';
  }
}
init();
</script>
</body>
</html>)";
    return html;
}

} // namespace detail

/// Generates an OpenAPI 3.1 / JSON Schema 2020-12 object directly from a `GOFORGE_MODEL` type at compile time.
template <typename Model>
[[nodiscard]] inline Json schema_for() {
    static_assert(query::EntityMeta<Model>::registered,
                  "goforge::openapi::schema_for<Model>() requires GOFORGE_MODEL or GOFORGE_MODEL_TABLE.");
    return detail::json_schema_for_entity<Model>();
}

/**
 * @class OpenApiBuilder
 * @brief Collects API metadata, compile-time model schemas, and route annotations, then builds
 *        an OpenAPI 3.1.0 JSON specification from a live `goforge::web::Router`.
 */
class OpenApiBuilder {
    OpenApiInfo info_{};
    Json schemas_ = Json::object();
    Json security_schemes_ = Json::object();
    std::unordered_map<std::string, RouteDoc> route_docs_;
    bool hide_internal_routes_{true};

    static std::string route_key(std::string_view method, std::string_view path) {
        return detail::to_upper_ascii(method) + " " + std::string(path);
    }

public:
    OpenApiBuilder() = default;

    OpenApiBuilder& info(OpenApiInfo inf) {
        info_ = std::move(inf);
        return *this;
    }

    OpenApiBuilder& hide_internal_routes(bool hide) noexcept {
        hide_internal_routes_ = hide;
        return *this;
    }

    /// Registers a `GOFORGE_MODEL` / `GOFORGE_MODEL_TABLE` struct into `#/components/schemas/<name>`.
    template <typename Model>
    OpenApiBuilder& register_model(std::string name = "") {
        static_assert(query::EntityMeta<Model>::registered,
                      "register_model<Model>() requires GOFORGE_MODEL or GOFORGE_MODEL_TABLE.");
        if (name.empty()) {
            name = std::string(query::EntityMeta<Model>::table_name);
        }
        schemas_[name] = schema_for<Model>();
        return *this;
    }

    OpenApiBuilder& register_schema(std::string name, Json schema) {
        schemas_[std::move(name)] = std::move(schema);
        return *this;
    }

    OpenApiBuilder& add_bearer_security(std::string scheme_name = "BearerAuth") {
        security_schemes_[std::move(scheme_name)] = Json{
            {"type", "http"},
            {"scheme", "bearer"},
            {"bearerFormat", "JWT"}
        };
        return *this;
    }

    OpenApiBuilder& annotate(std::string method, std::string path, RouteDoc doc) {
        route_docs_[route_key(method, path)] = std::move(doc);
        return *this;
    }

    /// Generates the complete OpenAPI 3.1.0 JSON specification from `router.routes()`.
    [[nodiscard]] Json build(const web::Router& router,
                             std::string_view exclude_json_path = "",
                             std::string_view exclude_docs_path = "") const {
        Json doc{
            {"openapi", "3.1.0"},
            {"info", Json{
                {"title", info_.title},
                {"version", info_.version},
                {"description", info_.description}
            }},
            {"paths", Json::object()}
        };

        if (!info_.server_url.empty()) {
            doc["servers"] = Json::array({Json{{"url", info_.server_url}}});
        }

        Json components = Json::object();
        if (!schemas_.empty()) components["schemas"] = schemas_;
        if (!security_schemes_.empty()) components["securitySchemes"] = security_schemes_;
        if (!components.empty()) doc["components"] = std::move(components);

        for (const auto& ri : router.routes()) {
            if (hide_internal_routes_ && ri.path.rfind("/__goforge/", 0) == 0) continue;
            if (!exclude_json_path.empty() && ri.path == exclude_json_path) continue;
            if (!exclude_docs_path.empty() && ri.path == exclude_docs_path) continue;

            const std::string oa_path = detail::to_openapi_path(ri.path);
            const std::string oa_method = detail::to_lower_ascii(ri.method);

            Json op = Json::object();
            const auto it = route_docs_.find(route_key(ri.method, ri.path));
            const RouteDoc* rdoc = (it != route_docs_.end()) ? &it->second : nullptr;

            op["summary"] = (rdoc && !rdoc->summary.empty()) ? rdoc->summary : (ri.method + " " + oa_path);
            if (rdoc && !rdoc->description.empty()) {
                op["description"] = rdoc->description;
            }
            std::string tag = (rdoc && !rdoc->tag.empty()) ? rdoc->tag : detail::infer_default_tag(ri.path);
            op["tags"] = Json::array({std::move(tag)});

            if (!ri.path_params.empty()) {
                Json params = Json::array();
                for (const auto& pname : ri.path_params) {
                    params.push_back(Json{
                        {"name", pname},
                        {"in", "path"},
                        {"required", true},
                        {"schema", Json{{"type", "string"}}}
                    });
                }
                op["parameters"] = std::move(params);
            }

            if (rdoc && !rdoc->request_schema.empty()) {
                Json ref_obj = Json::object();
                ref_obj["$ref"] = "#/components/schemas/" + rdoc->request_schema;
                Json media_obj = Json::object();
                media_obj["schema"] = std::move(ref_obj);
                Json content_obj = Json::object();
                content_obj["application/json"] = std::move(media_obj);
                Json req_body = Json::object();
                req_body["required"] = true;
                req_body["content"] = std::move(content_obj);
                op["requestBody"] = std::move(req_body);
            }

            if (rdoc && rdoc->bearer_auth) {
                std::string scheme = security_schemes_.empty() ? "BearerAuth" : security_schemes_.begin().key();
                Json sec_item = Json::object();
                sec_item[scheme] = Json::array();
                op["security"] = Json::array({std::move(sec_item)});
            }

            const std::string code = std::to_string(rdoc ? rdoc->success_status : 200);
            Json resp_obj = Json::object();
            resp_obj["description"] = "Successful response";
            if (rdoc && !rdoc->response_schema.empty()) {
                Json ref_obj = Json::object();
                ref_obj["$ref"] = "#/components/schemas/" + rdoc->response_schema;
                Json media_obj = Json::object();
                media_obj["schema"] = std::move(ref_obj);
                Json content_obj = Json::object();
                content_obj["application/json"] = std::move(media_obj);
                resp_obj["content"] = std::move(content_obj);
            }
            Json responses_obj = Json::object();
            responses_obj[code] = std::move(resp_obj);
            op["responses"] = std::move(responses_obj);

            doc["paths"][oa_path][oa_method] = std::move(op);
        }

        return doc;
    }

    /// Mounts `GET <json_path>` (OpenAPI 3.1 JSON) and `GET <docs_path>` (offline interactive Forge API Explorer).
    /// Safe even when called on a temporary `OpenApiBuilder` (captures a snapshot copy).
    void mount(web::Router& router,
               std::string json_path = "/openapi.json",
               std::string docs_path = "/docs") const {
        auto snapshot = std::make_shared<OpenApiBuilder>(*this);
        mount_shared(std::move(snapshot), router, std::move(json_path), std::move(docs_path));
    }

    /// Mounts using a shared `OpenApiBuilder` so subsequent `.register_model()` / `.annotate()` calls appear live.
    static void mount_shared(std::shared_ptr<OpenApiBuilder> self,
                             web::Router& router,
                             std::string json_path = "/openapi.json",
                             std::string docs_path = "/docs") {
        const std::string jp = json_path;
        const std::string dp = docs_path;
        router.get(jp, [self, &router, jp, dp](web::HttpContext& c) {
            c.json(200, self->build(router, jp, dp));
        });
        if (!dp.empty()) {
            router.get(dp, [self, jp](web::HttpContext& c) {
                c.html(200, detail::build_explorer_html(self->info_.title, jp));
            });
        }
    }
};

} // namespace goforge::openapi
// ---- end goforge/web/openapi.hpp ----
// ---- begin goforge/web/middleware.hpp ----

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
// ---- end goforge/web/middleware.hpp ----
// ---- begin goforge/web/static_files.hpp ----

/**
 * @file static_files.hpp
 * @brief Safe static asset serving for `goforge::web` with MIME detection,
 *        path-traversal protection, Cache-Control, and weak ETag (`304 Not Modified`).
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>



namespace goforge::web {

struct StaticFilesConfig {
    std::filesystem::path root_dir;
    std::string index_file{"index.html"};
    std::string cache_control{"public, max-age=3600"};
    bool enable_etag{true};
};

[[nodiscard]] inline std::string_view mime_type_for_extension(std::string_view ext) noexcept {
    std::string low;
    low.reserve(ext.size());
    for (unsigned char c : ext) low.push_back(static_cast<char>(std::tolower(c)));

    if (low == ".html" || low == ".htm") return "text/html; charset=utf-8";
    if (low == ".css")   return "text/css; charset=utf-8";
    if (low == ".js" || low == ".mjs") return "application/javascript; charset=utf-8";
    if (low == ".json")  return "application/json; charset=utf-8";
    if (low == ".svg")   return "image/svg+xml";
    if (low == ".png")   return "image/png";
    if (low == ".jpg" || low == ".jpeg") return "image/jpeg";
    if (low == ".gif")   return "image/gif";
    if (low == ".webp")  return "image/webp";
    if (low == ".ico")   return "image/x-icon";
    if (low == ".woff2") return "font/woff2";
    if (low == ".woff")  return "font/woff";
    if (low == ".txt")   return "text/plain; charset=utf-8";
    if (low == ".xml")   return "application/xml; charset=utf-8";
    if (low == ".pdf")   return "application/pdf";
    if (low == ".wasm")  return "application/wasm";
    return "application/octet-stream";
}

/// Creates a `Router` handler designed for `GET /prefix/*filepath` static asset routes.
[[nodiscard]] inline HandlerFunc make_static_handler(StaticFilesConfig cfg) {
    std::error_code ec;
    std::filesystem::path canonical_root = std::filesystem::weakly_canonical(cfg.root_dir, ec);
    if (ec) canonical_root = cfg.root_dir.lexically_normal();

    return [cfg = std::move(cfg), canonical_root = std::move(canonical_root)](HttpContext& c) {
        std::string rel = c.param_or("filepath");
        if (rel.find('\0') != std::string::npos || rel.find("..") != std::string::npos || rel.find('\\') != std::string::npos) {
            c.error(403, "forbidden", "invalid asset path");
            return;
        }
        while (!rel.empty() && rel.front() == '/') rel.erase(rel.begin());

        std::filesystem::path candidate = rel.empty()
            ? (canonical_root / cfg.index_file)
            : (canonical_root / std::filesystem::path(rel));

        std::error_code rec;
        std::filesystem::path resolved = std::filesystem::weakly_canonical(candidate, rec);
        if (rec) {
            c.error(404, "not_found");
            return;
        }

        // Strict root containment check
        auto root_str = canonical_root.generic_string();
        auto res_str = resolved.generic_string();
        if (!root_str.empty() && root_str.back() != '/') root_str.push_back('/');
        if (res_str != canonical_root.generic_string() && !res_str.starts_with(root_str)) {
            c.error(403, "forbidden", "path escapes static root");
            return;
        }

        if (std::filesystem::is_directory(resolved, rec)) {
            resolved /= cfg.index_file;
        }
        if (!std::filesystem::is_regular_file(resolved, rec)) {
            c.error(404, "not_found");
            return;
        }

        const auto fsize = std::filesystem::file_size(resolved, rec);
        const auto mtime = std::filesystem::last_write_time(resolved, rec);
        const auto mtime_ticks = std::chrono::duration_cast<std::chrono::seconds>(mtime.time_since_epoch()).count();

        if (!cfg.cache_control.empty()) {
            c.set_header("Cache-Control", cfg.cache_control);
        }

        if (cfg.enable_etag) {
            std::string etag = "W/\"" + std::to_string(fsize) + "-" + std::to_string(mtime_ticks) + "\"";
            c.set_header("ETag", etag);
            if (auto inm = c.header("If-None-Match"); inm && *inm == etag) {
                c.status(304);
                return;
            }
        }

        std::ifstream ifs(resolved, std::ios::binary);
        if (!ifs) {
            c.error(404, "not_found");
            return;
        }
        std::string bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        c.data(200, mime_type_for_extension(resolved.extension().string()), std::move(bytes));
    };
}

} // namespace goforge::web
// ---- end goforge/web/static_files.hpp ----
// ---- begin goforge/web/blade.hpp ----

/**
 * @file blade.hpp
 * @brief Forge Templates-style HTML template engine (`goforge::blade`) for C++20/23.
 *
 * Supports:
 * - Escaped echo `{{ expr }}` (auto XSS-escaped) and raw echo `{!! expr !!}`
 * - Comments `{{-- ... --}}` (stripped from rendered HTML)
 * - Expressions: dot-paths (`user.name`, `op.code`, `loop.index`), `$var` optional PHP-style prefix,
 *   literals (`'str'`, `"str"`, numbers, `true`/`false`/`null`), `??` null-coalescing,
 *   `!`, `==`, `!=`, `<`, `<=`, `>`, `>=`, `&&`, `||`, parentheses `(...)`
 * - Directives:
 *   - `@if(expr)` / `@elseif(expr)` / `@else` / `@endif`
 *   - `@unless(expr)` / `@endunless`
 *   - `@isset(expr)` / `@endisset`
 *   - `@empty(expr)` / `@endempty`
 *   - `@foreach(items as item)` / `@foreach(items as key => item)` / `@endforeach`
 *   - `@forelse(items as item) ... @empty ... @endforelse`
 *   - `@selected(expr)`, `@checked(expr)`, `@disabled(expr)`
 *   - `@extends('layouts.app')`, `@section('name') ... @endsection`, `@section('title', 'Text')`,
 *     `@yield('name')` / `@yield('name', 'default')`, `@include('partials.card')`
 * - Filesystem `.blade.html` loading with optional hot-reload (edit HTML without recompiling C++!)
 *   and in-memory template registration + compiled AST caching.
 */

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>


#include "gorun/gorun.hpp"

namespace goforge::blade {

class BladeError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] inline std::string escape_html(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (char c : input) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

namespace detail {

[[nodiscard]] inline std::string_view trim_sv(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

[[nodiscard]] inline std::string json_to_text(const Json& v) {
    if (v.is_null()) return "";
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<std::int64_t>());
    if (v.is_number_unsigned()) return std::to_string(v.get<std::uint64_t>());
    if (v.is_number_float()) {
        std::ostringstream oss;
        oss << v.get<double>();
        return oss.str();
    }
    return v.dump();
}

[[nodiscard]] inline bool json_truthy(const Json& v) noexcept {
    if (v.is_null()) return false;
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number_integer()) return v.get<std::int64_t>() != 0;
    if (v.is_number_unsigned()) return v.get<std::uint64_t>() != 0;
    if (v.is_number_float()) return v.get<double>() != 0.0;
    if (v.is_string()) return !v.get_ref<const std::string&>().empty();
    if (v.is_array() || v.is_object()) return !v.empty();
    return false;
}

struct Scope {
    const Json* root{nullptr};
    std::vector<std::unordered_map<std::string, Json>> locals;

    [[nodiscard]] Json resolve_path(std::string_view raw_path) const {
        raw_path = trim_sv(raw_path);
        if (!raw_path.empty() && raw_path.front() == '$') {
            raw_path.remove_prefix(1);
        }
        if (raw_path.empty()) return nullptr;

        auto dot = raw_path.find('.');
        std::string_view head = (dot == std::string_view::npos) ? raw_path : raw_path.substr(0, dot);
        std::string_view tail = (dot == std::string_view::npos) ? std::string_view{} : raw_path.substr(dot + 1);

        const Json* cur = nullptr;
        for (auto it = locals.rbegin(); it != locals.rend(); ++it) {
            auto found = it->find(std::string(head));
            if (found != it->end()) {
                cur = &found->second;
                break;
            }
        }
        if (!cur && root && root->is_object()) {
            auto found = root->find(std::string(head));
            if (found != root->end()) {
                cur = &(*found);
            }
        }
        if (!cur) return nullptr;

        while (!tail.empty()) {
            auto next_dot = tail.find('.');
            std::string_view seg = (next_dot == std::string_view::npos) ? tail : tail.substr(0, next_dot);
            tail = (next_dot == std::string_view::npos) ? std::string_view{} : tail.substr(next_dot + 1);

            if (cur->is_object()) {
                auto f = cur->find(std::string(seg));
                if (f == cur->end()) return nullptr;
                cur = &(*f);
            } else if (cur->is_array()) {
                try {
                    const std::size_t idx = static_cast<std::size_t>(std::stoull(std::string(seg)));
                    if (idx >= cur->size()) return nullptr;
                    cur = &((*cur)[idx]);
                } catch (...) {
                    return nullptr;
                }
            } else {
                return nullptr;
            }
        }
        return *cur;
    }
};

// Recursive-descent expression evaluator for Blade expressions
class ExprEval {
    std::string_view s_;
    std::size_t pos_{0};
    const Scope& scope_;

    void skip_ws() noexcept {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) ++pos_;
    }

    bool match(std::string_view tok) noexcept {
        skip_ws();
        if (s_.substr(pos_).starts_with(tok)) {
            pos_ += tok.size();
            return true;
        }
        return false;
    }

    static bool is_ident_char(char c) noexcept {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '$';
    }

    Json parse_coalesce() {
        Json lhs = parse_or();
        while (match("??")) {
            Json rhs = parse_or();
            if (lhs.is_null() || (lhs.is_string() && lhs.get_ref<const std::string&>().empty())) {
                lhs = std::move(rhs);
            }
        }
        return lhs;
    }

    Json parse_or() {
        Json lhs = parse_and();
        while (match("||")) {
            Json rhs = parse_and();
            lhs = json_truthy(lhs) || json_truthy(rhs);
        }
        return lhs;
    }

    Json parse_and() {
        Json lhs = parse_equality();
        while (match("&&")) {
            Json rhs = parse_equality();
            lhs = json_truthy(lhs) && json_truthy(rhs);
        }
        return lhs;
    }

    static double to_num(const Json& v) noexcept {
        if (v.is_number()) return v.get<double>();
        if (v.is_boolean()) return v.get<bool>() ? 1.0 : 0.0;
        if (v.is_string()) {
            try { return std::stod(v.get_ref<const std::string&>()); } catch (...) { return 0.0; }
        }
        return 0.0;
    }

    Json parse_equality() {
        Json lhs = parse_compare();
        for (;;) {
            if (match("==")) {
                Json rhs = parse_compare();
                if (lhs.is_number() && rhs.is_number()) lhs = (to_num(lhs) == to_num(rhs));
                else lhs = (lhs == rhs);
            } else if (match("!=")) {
                Json rhs = parse_compare();
                if (lhs.is_number() && rhs.is_number()) lhs = (to_num(lhs) != to_num(rhs));
                else lhs = (lhs != rhs);
            } else {
                break;
            }
        }
        return lhs;
    }

    Json parse_compare() {
        Json lhs = parse_unary();
        for (;;) {
            if (match("<="))      { Json rhs = parse_unary(); lhs = (to_num(lhs) <= to_num(rhs)); }
            else if (match(">=")) { Json rhs = parse_unary(); lhs = (to_num(lhs) >= to_num(rhs)); }
            else if (match("<"))  { Json rhs = parse_unary(); lhs = (to_num(lhs) <  to_num(rhs)); }
            else if (match(">"))  { Json rhs = parse_unary(); lhs = (to_num(lhs) >  to_num(rhs)); }
            else break;
        }
        return lhs;
    }

    Json parse_unary() {
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == '!' && !(pos_ + 1 < s_.size() && s_[pos_ + 1] == '=')) {
            ++pos_;
            return !json_truthy(parse_unary());
        }
        return parse_primary();
    }

    Json parse_primary() {
        skip_ws();
        if (pos_ >= s_.size()) return nullptr;

        if (s_[pos_] == '(') {
            ++pos_;
            Json v = parse_coalesce();
            (void)match(")");
            return v;
        }

        if (s_[pos_] == '\'' || s_[pos_] == '"') {
            const char q = s_[pos_++];
            std::string out;
            while (pos_ < s_.size() && s_[pos_] != q) {
                if (s_[pos_] == '\\' && pos_ + 1 < s_.size()) {
                    ++pos_;
                    out.push_back(s_[pos_++]);
                } else {
                    out.push_back(s_[pos_++]);
                }
            }
            if (pos_ < s_.size() && s_[pos_] == q) ++pos_;
            return out;
        }

        if (std::isdigit(static_cast<unsigned char>(s_[pos_])) ||
            (s_[pos_] == '-' && pos_ + 1 < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_ + 1])))) {
            std::size_t start = pos_;
            if (s_[pos_] == '-') ++pos_;
            bool is_float = false;
            while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) || s_[pos_] == '.')) {
                if (s_[pos_] == '.') is_float = true;
                ++pos_;
            }
            std::string tok(s_.substr(start, pos_ - start));
            try {
                if (is_float) return std::stod(tok);
                return static_cast<std::int64_t>(std::stoll(tok));
            } catch (...) {
                return 0;
            }
        }

        std::size_t start = pos_;
        while (pos_ < s_.size() && is_ident_char(s_[pos_])) ++pos_;
        std::string_view ident = s_.substr(start, pos_ - start);
        if (ident == "true") return true;
        if (ident == "false") return false;
        if (ident == "null") return nullptr;
        return scope_.resolve_path(ident);
    }

public:
    ExprEval(std::string_view expr, const Scope& scope) : s_(expr), scope_(scope) {}

    [[nodiscard]] Json eval() {
        return parse_coalesce();
    }
};

[[nodiscard]] inline Json eval_expr(std::string_view expr, const Scope& scope) {
    return ExprEval(expr, scope).eval();
}

// ============================================================================
// Blade AST Nodes & Parser
// ============================================================================

struct Node;
using NodeList = std::vector<std::shared_ptr<Node>>;

enum class NodeKind : std::uint8_t {
    Text,
    EchoEscaped,
    EchoRaw,
    If,
    Unless,
    Isset,
    EmptyCheck,
    Foreach,
    AttrBool,
    Extends,
    SectionInline,
    SectionBlock,
    Yield,
    Include
};

struct IfBranch {
    std::string cond;
    NodeList body;
};

struct Node {
    NodeKind kind{NodeKind::Text};
    std::string text;
    std::string expr;
    std::string arg2;
    std::string key_var;
    std::string val_var;
    std::vector<IfBranch> branches;
    NodeList body;
    NodeList else_body;
};

struct Token {
    enum class Kind : std::uint8_t { Text, EchoEscaped, EchoRaw, Directive };
    Kind kind{Kind::Text};
    std::string name;
    std::string arg;
};

[[nodiscard]] inline std::pair<std::string, std::size_t> read_balanced_parens(std::string_view src, std::size_t open_pos) {
    std::size_t i = open_pos + 1;
    int depth = 1;
    char quote = 0;
    while (i < src.size() && depth > 0) {
        char c = src[i];
        if (quote) {
            if (c == '\\' && i + 1 < src.size()) {
                i += 2;
                continue;
            }
            if (c == quote) quote = 0;
        } else {
            if (c == '\'' || c == '"') quote = c;
            else if (c == '(') ++depth;
            else if (c == ')') --depth;
        }
        ++i;
    }
    if (depth != 0) {
        throw BladeError("Unclosed '(' in Blade directive");
    }
    return {std::string(src.substr(open_pos + 1, i - open_pos - 2)), i};
}

[[nodiscard]] inline bool is_known_directive(std::string_view name) noexcept {
    static constexpr std::string_view kDirs[] = {
        "if", "elseif", "else", "endif",
        "unless", "endunless",
        "isset", "endisset",
        "empty", "endempty",
        "foreach", "endforeach",
        "forelse", "endforelse",
        "selected", "checked", "disabled",
        "extends", "section", "endsection", "yield", "include"
    };
    for (auto d : kDirs) {
        if (d == name) return true;
    }
    return false;
}

[[nodiscard]] inline std::vector<Token> tokenize(std::string_view src) {
    std::vector<Token> out;
    std::string text_acc;

    auto flush_text = [&]() {
        if (!text_acc.empty()) {
            out.push_back(Token{Token::Kind::Text, {}, std::move(text_acc)});
            text_acc.clear();
        }
    };

    std::size_t i = 0;
    while (i < src.size()) {
        // Escaped Blade markers: @@if or @{{
        if (src[i] == '@' && i + 1 < src.size() && (src[i + 1] == '@' || src[i + 1] == '{')) {
            text_acc.push_back(src[i + 1]);
            i += 2;
            continue;
        }

        // Blade Comment: {{-- ... --}}
        if (src.substr(i).starts_with("{{--")) {
            auto end = src.find("--}}", i + 4);
            if (end == std::string_view::npos) throw BladeError("Unclosed Blade comment {{--");
            i = end + 4;
            continue;
        }

        // Raw Echo: {!! expr !!}
        if (src.substr(i).starts_with("{!!")) {
            auto end = src.find("!!}", i + 3);
            if (end == std::string_view::npos) throw BladeError("Unclosed raw echo {!!");
            flush_text();
            out.push_back(Token{Token::Kind::EchoRaw, {}, std::string(trim_sv(src.substr(i + 3, end - (i + 3))))});
            i = end + 3;
            continue;
        }

        // Escaped Echo: {{ expr }}
        if (src.substr(i).starts_with("{{")) {
            auto end = src.find("}}", i + 2);
            if (end == std::string_view::npos) throw BladeError("Unclosed echo {{");
            flush_text();
            out.push_back(Token{Token::Kind::EchoEscaped, {}, std::string(trim_sv(src.substr(i + 2, end - (i + 2))))});
            i = end + 2;
            continue;
        }

        // Directive: @name or @name(...)
        if (src[i] == '@' && i + 1 < src.size() && std::isalpha(static_cast<unsigned char>(src[i + 1]))) {
            const bool prev_is_ident = (i > 0) && (std::isalnum(static_cast<unsigned char>(src[i - 1])) || src[i - 1] == '_' || src[i - 1] == '.');
            std::size_t name_end = i + 1;
            while (name_end < src.size() && (std::isalnum(static_cast<unsigned char>(src[name_end])) || src[name_end] == '_')) ++name_end;
            std::string_view dname = src.substr(i + 1, name_end - (i + 1));
            // Avoid matching email addresses like buyer@company.com or support@empty.com,
            // while still allowing inline Blade like class="btn @if(ok)active@endif"
            const bool looks_like_email = prev_is_ident && name_end < src.size() && (src[name_end] == '.' || src[name_end] == '-');
            if (!looks_like_email && is_known_directive(dname)) {
                flush_text();
                std::size_t after = name_end;
                std::size_t ws = after;
                while (ws < src.size() && (src[ws] == ' ' || src[ws] == '\t')) ++ws;
                std::string arg;
                if (ws < src.size() && src[ws] == '(') {
                    auto [parsed_arg, next_pos] = read_balanced_parens(src, ws);
                    arg = std::move(parsed_arg);
                    after = next_pos;
                }
                // Strip trailing single newline after standalone block directives for clean HTML
                if (dname != "selected" && dname != "checked" && dname != "disabled" && dname != "yield" && dname != "include") {
                    if (after < src.size() && src[after] == '\r') ++after;
                    if (after < src.size() && src[after] == '\n') ++after;
                }
                out.push_back(Token{Token::Kind::Directive, std::string(dname), std::move(arg)});
                i = after;
                continue;
            }
        }

        text_acc.push_back(src[i++]);
    }
    flush_text();
    return out;
}

[[nodiscard]] inline std::pair<std::string, std::optional<std::string>> split_two_args(std::string_view raw) {
    int depth = 0;
    char quote = 0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        char c = raw[i];
        if (quote) {
            if (c == '\\' && i + 1 < raw.size()) { ++i; continue; }
            if (c == quote) quote = 0;
        } else {
            if (c == '\'' || c == '"') quote = c;
            else if (c == '(') ++depth;
            else if (c == ')') --depth;
            else if (c == ',' && depth == 0) {
                return {std::string(trim_sv(raw.substr(0, i))), std::string(trim_sv(raw.substr(i + 1)))};
            }
        }
    }
    return {std::string(trim_sv(raw)), std::nullopt};
}

[[nodiscard]] inline std::string unquote_literal(std::string_view sv) {
    sv = trim_sv(sv);
    if (sv.size() >= 2 && ((sv.front() == '\'' && sv.back() == '\'') || (sv.front() == '"' && sv.back() == '"'))) {
        return std::string(sv.substr(1, sv.size() - 2));
    }
    return std::string(sv);
}

class Parser {
    const std::vector<Token>& toks_;
    std::size_t pos_{0};

    [[nodiscard]] bool at_end() const noexcept { return pos_ >= toks_.size(); }
    [[nodiscard]] const Token& peek() const { return toks_[pos_]; }
    const Token& advance() { return toks_[pos_++]; }

    [[nodiscard]] bool is_stop(const std::vector<std::string_view>& stops) const {
        if (at_end() || peek().kind != Token::Kind::Directive) return false;
        for (auto s : stops) {
            if (peek().name == s) return true;
        }
        return false;
    }

    static void parse_foreach_header(std::string_view raw, std::string& coll, std::string& key_var, std::string& val_var) {
        auto as_pos = raw.find(" as ");
        if (as_pos == std::string_view::npos) {
            throw BladeError("Invalid @foreach/@forelse syntax (expected 'items as item'): " + std::string(raw));
        }
        coll = std::string(trim_sv(raw.substr(0, as_pos)));
        std::string_view rhs = trim_sv(raw.substr(as_pos + 4));
        auto arrow = rhs.find("=>");
        if (arrow != std::string_view::npos) {
            key_var = std::string(trim_sv(rhs.substr(0, arrow)));
            val_var = std::string(trim_sv(rhs.substr(arrow + 2)));
        } else {
            key_var.clear();
            val_var = std::string(rhs);
        }
        if (!key_var.empty() && key_var.front() == '$') key_var.erase(0, 1);
        if (!val_var.empty() && val_var.front() == '$') val_var.erase(0, 1);
    }

public:
    explicit Parser(const std::vector<Token>& toks) : toks_(toks) {}

    NodeList parse_until(const std::vector<std::string_view>& stops) {
        NodeList nodes;
        while (!at_end() && !is_stop(stops)) {
            const Token t = advance();
            if (t.kind == Token::Kind::Text) {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Text;
                n->text = t.arg;
                nodes.push_back(std::move(n));
                continue;
            }
            if (t.kind == Token::Kind::EchoEscaped || t.kind == Token::Kind::EchoRaw) {
                auto n = std::make_shared<Node>();
                n->kind = (t.kind == Token::Kind::EchoEscaped) ? NodeKind::EchoEscaped : NodeKind::EchoRaw;
                n->expr = t.arg;
                nodes.push_back(std::move(n));
                continue;
            }

            // Directive handling
            if (t.name == "if") {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::If;
                n->branches.push_back(IfBranch{t.arg, parse_until({"elseif", "else", "endif"})});
                while (!at_end() && peek().kind == Token::Kind::Directive && peek().name == "elseif") {
                    Token ei = advance();
                    n->branches.push_back(IfBranch{ei.arg, parse_until({"elseif", "else", "endif"})});
                }
                if (!at_end() && peek().kind == Token::Kind::Directive && peek().name == "else") {
                    advance();
                    n->else_body = parse_until({"endif"});
                }
                if (at_end() || peek().name != "endif") throw BladeError("Missing @endif");
                advance();
                nodes.push_back(std::move(n));
            } else if (t.name == "unless") {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Unless;
                n->expr = t.arg;
                n->body = parse_until({"endunless"});
                if (at_end() || peek().name != "endunless") throw BladeError("Missing @endunless");
                advance();
                nodes.push_back(std::move(n));
            } else if (t.name == "isset") {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Isset;
                n->expr = t.arg;
                n->body = parse_until({"endisset"});
                if (at_end() || peek().name != "endisset") throw BladeError("Missing @endisset");
                advance();
                nodes.push_back(std::move(n));
            } else if (t.name == "empty" && !t.arg.empty()) {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::EmptyCheck;
                n->expr = t.arg;
                n->body = parse_until({"endempty"});
                if (at_end() || peek().name != "endempty") throw BladeError("Missing @endempty");
                advance();
                nodes.push_back(std::move(n));
            } else if (t.name == "foreach" || t.name == "forelse") {
                const bool is_forelse = (t.name == "forelse");
                const std::string_view end_tok = is_forelse ? "endforelse" : "endforeach";
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Foreach;
                parse_foreach_header(t.arg, n->expr, n->key_var, n->val_var);
                n->body = parse_until({"empty", end_tok});
                if (!at_end() && peek().kind == Token::Kind::Directive && peek().name == "empty" && peek().arg.empty()) {
                    advance();
                    n->else_body = parse_until({end_tok});
                }
                if (at_end() || peek().name != end_tok) throw BladeError("Missing @" + std::string(end_tok));
                advance();
                nodes.push_back(std::move(n));
            } else if (t.name == "selected" || t.name == "checked" || t.name == "disabled") {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::AttrBool;
                n->text = t.name;
                n->expr = t.arg;
                nodes.push_back(std::move(n));
            } else if (t.name == "extends") {
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Extends;
                n->text = unquote_literal(t.arg);
                nodes.push_back(std::move(n));
            } else if (t.name == "section") {
                auto [sec_name, inline_val] = split_two_args(t.arg);
                auto n = std::make_shared<Node>();
                n->text = unquote_literal(sec_name);
                if (inline_val.has_value()) {
                    n->kind = NodeKind::SectionInline;
                    n->expr = *inline_val;
                } else {
                    n->kind = NodeKind::SectionBlock;
                    n->body = parse_until({"endsection"});
                    if (at_end() || peek().name != "endsection") throw BladeError("Missing @endsection");
                    advance();
                }
                nodes.push_back(std::move(n));
            } else if (t.name == "yield") {
                auto [sec_name, def_val] = split_two_args(t.arg);
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Yield;
                n->text = unquote_literal(sec_name);
                if (def_val.has_value()) n->arg2 = unquote_literal(*def_val);
                nodes.push_back(std::move(n));
            } else if (t.name == "include") {
                auto [tpl_name, _] = split_two_args(t.arg);
                auto n = std::make_shared<Node>();
                n->kind = NodeKind::Include;
                n->text = unquote_literal(tpl_name);
                nodes.push_back(std::move(n));
            } else {
                throw BladeError("Unexpected Blade directive: @" + t.name);
            }
        }
        return nodes;
    }
};

} // namespace detail

struct BladeTemplate {
    detail::NodeList ast;
    std::string extends_name;
};

/**
 * @class BladeEngine
 * @brief Compiled Forge Templates-style template engine with layout inheritance (`@extends`/`@section`/`@yield`),
 *        partials (`@include`), in-memory registration, and optional filesystem `.blade.html` hot-reload.
 */
class BladeEngine {
    struct CachedEntry {
        BladeTemplate compiled;
        std::filesystem::file_time_type mtime{};
        bool from_file{false};
    };

    std::filesystem::path views_dir_;
    bool hot_reload_{false};
    mutable gorun::Mutex mtx_;
    mutable std::unordered_map<std::string, CachedEntry> cache_;

    [[nodiscard]] static BladeTemplate compile_source(std::string_view src) {
        auto toks = detail::tokenize(src);
        detail::Parser parser(toks);
        BladeTemplate tpl;
        tpl.ast = parser.parse_until({});
        for (const auto& n : tpl.ast) {
            if (n->kind == detail::NodeKind::Extends) {
                tpl.extends_name = n->text;
                break;
            }
        }
        return tpl;
    }

    [[nodiscard]] std::filesystem::path resolve_template_path(std::string_view name) const {
        std::string rel(name);
        std::replace(rel.begin(), rel.end(), '.', '/');
        if (rel.ends_with(".forge.html") || rel.ends_with(".blade.html") || rel.ends_with(".html")) {
            return views_dir_ / rel;
        }
        std::error_code ec;
        auto forge_path = views_dir_ / (rel + ".forge.html");
        if (std::filesystem::exists(forge_path, ec)) return forge_path;
        auto blade_path = views_dir_ / (rel + ".blade.html");
        if (std::filesystem::exists(blade_path, ec)) return blade_path;
        auto html_path = views_dir_ / (rel + ".html");
        if (std::filesystem::exists(html_path, ec)) return html_path;
        return forge_path;
    }

    [[nodiscard]] BladeTemplate load_template(const std::string& name) const {
        std::lock_guard<gorun::Mutex> lk(mtx_);
        auto it = cache_.find(name);
        if (it != cache_.end()) {
            if (!it->second.from_file || !hot_reload_) {
                return it->second.compiled;
            }
            const auto path = resolve_template_path(name);
            std::error_code ec;
            auto cur_mtime = std::filesystem::last_write_time(path, ec);
            if (!ec && cur_mtime == it->second.mtime) {
                return it->second.compiled;
            }
        }

        if (views_dir_.empty()) {
            throw BladeError("Blade template not found: " + name);
        }
        const auto path = resolve_template_path(name);
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs) {
            throw BladeError("Blade template file not found: " + path.string());
        }
        std::ostringstream oss;
        oss << ifs.rdbuf();
        BladeTemplate compiled = compile_source(oss.str());
        std::error_code ec;
        auto mtime = std::filesystem::last_write_time(path, ec);
        cache_[name] = CachedEntry{compiled, mtime, true};
        return compiled;
    }

    void render_nodes(const detail::NodeList& nodes,
                      detail::Scope& scope,
                      std::unordered_map<std::string, std::string>& sections,
                      std::string& out,
                      int include_depth) const {
        if (include_depth > 16) {
            throw BladeError("Blade @include/@extends recursion limit exceeded");
        }
        for (const auto& n : nodes) {
            switch (n->kind) {
                case detail::NodeKind::Text:
                    out.append(n->text);
                    break;
                case detail::NodeKind::EchoEscaped:
                    out.append(escape_html(detail::json_to_text(detail::eval_expr(n->expr, scope))));
                    break;
                case detail::NodeKind::EchoRaw:
                    out.append(detail::json_to_text(detail::eval_expr(n->expr, scope)));
                    break;
                case detail::NodeKind::If: {
                    bool matched = false;
                    for (const auto& br : n->branches) {
                        if (detail::json_truthy(detail::eval_expr(br.cond, scope))) {
                            render_nodes(br.body, scope, sections, out, include_depth);
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) {
                        render_nodes(n->else_body, scope, sections, out, include_depth);
                    }
                    break;
                }
                case detail::NodeKind::Unless:
                    if (!detail::json_truthy(detail::eval_expr(n->expr, scope))) {
                        render_nodes(n->body, scope, sections, out, include_depth);
                    }
                    break;
                case detail::NodeKind::Isset: {
                    Json v = detail::eval_expr(n->expr, scope);
                    if (!v.is_null()) {
                        render_nodes(n->body, scope, sections, out, include_depth);
                    }
                    break;
                }
                case detail::NodeKind::EmptyCheck: {
                    Json v = detail::eval_expr(n->expr, scope);
                    if (!detail::json_truthy(v)) {
                        render_nodes(n->body, scope, sections, out, include_depth);
                    }
                    break;
                }
                case detail::NodeKind::Foreach: {
                    Json coll = detail::eval_expr(n->expr, scope);
                    if (coll.is_array() && !coll.empty()) {
                        const std::size_t total = coll.size();
                        for (std::size_t idx = 0; idx < total; ++idx) {
                            std::unordered_map<std::string, Json> frame;
                            frame[n->val_var] = coll[idx];
                            if (!n->key_var.empty()) frame[n->key_var] = static_cast<std::int64_t>(idx);
                            frame["loop"] = Json{
                                {"index", static_cast<std::int64_t>(idx)},
                                {"iteration", static_cast<std::int64_t>(idx + 1)},
                                {"first", idx == 0},
                                {"last", idx + 1 == total},
                                {"count", static_cast<std::int64_t>(total)}
                            };
                            scope.locals.push_back(std::move(frame));
                            render_nodes(n->body, scope, sections, out, include_depth);
                            scope.locals.pop_back();
                        }
                    } else if (coll.is_object() && !coll.empty()) {
                        const std::size_t total = coll.size();
                        std::size_t idx = 0;
                        for (auto it = coll.begin(); it != coll.end(); ++it, ++idx) {
                            std::unordered_map<std::string, Json> frame;
                            frame[n->val_var] = it.value();
                            if (!n->key_var.empty()) frame[n->key_var] = it.key();
                            frame["loop"] = Json{
                                {"index", static_cast<std::int64_t>(idx)},
                                {"iteration", static_cast<std::int64_t>(idx + 1)},
                                {"first", idx == 0},
                                {"last", idx + 1 == total},
                                {"count", static_cast<std::int64_t>(total)}
                            };
                            scope.locals.push_back(std::move(frame));
                            render_nodes(n->body, scope, sections, out, include_depth);
                            scope.locals.pop_back();
                        }
                    } else {
                        render_nodes(n->else_body, scope, sections, out, include_depth);
                    }
                    break;
                }
                case detail::NodeKind::AttrBool:
                    if (detail::json_truthy(detail::eval_expr(n->expr, scope))) {
                        out.append(n->text);
                    }
                    break;
                case detail::NodeKind::Extends:
                    break;
                case detail::NodeKind::SectionInline:
                    sections[n->text] = detail::json_to_text(detail::eval_expr(n->expr, scope));
                    break;
                case detail::NodeKind::SectionBlock: {
                    std::string sec_buf;
                    render_nodes(n->body, scope, sections, sec_buf, include_depth);
                    sections[n->text] = std::move(sec_buf);
                    break;
                }
                case detail::NodeKind::Yield: {
                    auto it = sections.find(n->text);
                    if (it != sections.end()) out.append(it->second);
                    else out.append(n->arg2);
                    break;
                }
                case detail::NodeKind::Include: {
                    auto sub = load_template(n->text);
                    render_nodes(sub.ast, scope, sections, out, include_depth + 1);
                    break;
                }
            }
        }
    }

    [[nodiscard]] std::string render_template_obj(const BladeTemplate& tpl, const Json& data) const {
        detail::Scope scope{&data, {}};
        std::unordered_map<std::string, std::string> sections;
        std::string out;
        out.reserve(2048);

        if (!tpl.extends_name.empty()) {
            // Evaluate child sections first, then render parent layout
            std::string discard;
            render_nodes(tpl.ast, scope, sections, discard, 0);
            auto parent = load_template(tpl.extends_name);
            render_nodes(parent.ast, scope, sections, out, 1);
            return out;
        }
        render_nodes(tpl.ast, scope, sections, out, 0);
        return out;
    }

public:
    explicit BladeEngine(std::filesystem::path views_dir = {}, bool hot_reload = false)
        : views_dir_(std::move(views_dir)), hot_reload_(hot_reload) {}

    void set_views_dir(std::filesystem::path dir, bool hot_reload = false) {
        std::lock_guard<gorun::Mutex> lk(mtx_);
        views_dir_ = std::move(dir);
        hot_reload_ = hot_reload;
    }

    /// Registers and pre-compiles an in-memory Blade template by name (e.g. `"dashboard"` or `"layouts.app"`).
    void add_template(std::string name, std::string_view source) {
        BladeTemplate compiled = compile_source(source);
        std::lock_guard<gorun::Mutex> lk(mtx_);
        cache_[std::move(name)] = CachedEntry{std::move(compiled), {}, false};
    }

    /// Renders a registered or filesystem `.blade.html` template with `data`.
    [[nodiscard]] std::string render(const std::string& name, const Json& data = Json::object()) const {
        return render_template_obj(load_template(name), data);
    }

    /// Compiles and renders an inline Forge template string directly.
    [[nodiscard]] std::string render_string(std::string_view template_source, const Json& data = Json::object()) const {
        return render_template_obj(compile_source(template_source), data);
    }
};

} // namespace goforge::blade

/// Primary Forge Templates namespace (`goforge::tpl`) with full compatibility for `goforge::blade`.
namespace goforge::tpl {
using TemplateEngine = blade::BladeEngine;
using TemplateError  = blade::BladeError;
using CompiledTemplate = blade::BladeTemplate;
using blade::escape_html;
} // namespace goforge::tpl
// ---- end goforge/web/blade.hpp ----
// ---- begin goforge/web/live.hpp ----

/**
 * @file live.hpp
 * @brief Forge Pulse-style Server-Driven Reactive HTML Component Engine (`goforge::live`)
 *        for C++20/23.
 *
 * Features:
 * - Zero Node.js / Zero npm / Zero manual `fetch()` boilerplate — write stateful UI in C++20.
 * - XSS-safe `HtmlBuilder` with automatic HTML & attribute escaping (`text()`, `attr()`, `raw()`).
 * - Declarative reactive attributes (`gf-click`, `gf-change`, `gf-submit`, `gf-model`, `gf-poll`,
 *   `gf-arg-*`) handled by a built-in ~3 KB DOM-morphing runtime served at `/__goforge/live.js`.
 * - In-place DOM morphing preserves input focus, cursor position, and scroll state.
 * - Per-tab server component sessions synchronized via `gorun::Mutex` with automatic TTL eviction.
 */

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>





#include "gorun/gorun.hpp"

namespace goforge::live {

// ============================================================================
// XSS-Safe HTML Escaping & Fluent Server-Side HTML Builder (`HtmlBuilder`)
// ============================================================================

[[nodiscard]] inline std::string escape_html(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (char c : input) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

class HtmlBuilder;

/**
 * @class TagBuilder
 * @brief Fluent RAII HTML element builder supporting `gf-*` reactive directives and auto-escaping.
 */
class TagBuilder {
    std::string& out_;
    std::string tag_;
    bool void_elem_{false};
    bool opened_{false};
    bool closed_{false};

    void ensure_open() {
        if (!opened_) {
            out_.push_back('>');
            opened_ = true;
        }
    }

public:
    TagBuilder(std::string& out, std::string_view tag, bool void_elem = false)
        : out_(out), tag_(tag), void_elem_(void_elem) {
        out_.push_back('<');
        out_.append(tag_);
    }

    TagBuilder(const TagBuilder&) = delete;
    TagBuilder& operator=(const TagBuilder&) = delete;

    ~TagBuilder() {
        finish();
    }

    TagBuilder& attr(std::string_view name, std::string_view value) {
        out_.push_back(' ');
        out_.append(name);
        out_ += "=\"";
        out_.append(escape_html(value));
        out_.push_back('"');
        return *this;
    }

    TagBuilder& bool_attr(std::string_view name, bool enabled) {
        if (enabled) {
            out_.push_back(' ');
            out_.append(name);
        }
        return *this;
    }

    TagBuilder& id(std::string_view v) { return attr("id", v); }
    TagBuilder& cls(std::string_view v) { return attr("class", v); }
    TagBuilder& style(std::string_view v) { return attr("style", v); }
    TagBuilder& type(std::string_view v) { return attr("type", v); }
    TagBuilder& name(std::string_view v) { return attr("name", v); }
    TagBuilder& value(std::string_view v) { return attr("value", v); }
    TagBuilder& placeholder(std::string_view v) { return attr("placeholder", v); }
    TagBuilder& href(std::string_view v) { return attr("href", v); }
    TagBuilder& target(std::string_view v) { return attr("target", v); }

    /// Binds a click event to a server-side `Component::on_event(action)` handler (`gf-click`).
    TagBuilder& on_click(std::string_view action,
                         std::initializer_list<std::pair<std::string_view, std::string_view>> args = {}) {
        attr("gf-click", action);
        for (const auto& [k, v] : args) {
            attr("gf-arg-" + std::string(k), v);
        }
        return *this;
    }

    /// Binds a single argument onto an action element (`gf-arg-<key>`).
    TagBuilder& arg(std::string_view key, std::string_view val) {
        return attr("gf-arg-" + std::string(key), val);
    }

    /// Binds a `<form>` submit event to a server-side action (`gf-submit`), auto-serializing inputs.
    TagBuilder& on_submit(std::string_view action) {
        return attr("gf-submit", action);
    }

    /// Binds an `<input>` / `<select>` change event to a server-side action (`gf-change`).
    TagBuilder& on_change(std::string_view action) {
        return attr("gf-change", action);
    }

    /// Two-way live state binding for form controls (`gf-model`).
    TagBuilder& model(std::string_view field_name) {
        attr("name", field_name);
        return attr("gf-model", field_name);
    }

    /// Enables automatic reactive polling of the component every `interval_ms` milliseconds (`gf-poll`).
    TagBuilder& poll(std::uint32_t interval_ms) {
        return attr("gf-poll", std::to_string(interval_ms));
    }

    TagBuilder& text(std::string_view content) {
        ensure_open();
        out_.append(escape_html(content));
        return *this;
    }

    TagBuilder& raw(std::string_view trusted_html) {
        ensure_open();
        out_.append(trusted_html);
        return *this;
    }

    template <typename Fn>
    TagBuilder& body(Fn&& fn);

    void finish() {
        if (closed_) return;
        closed_ = true;
        if (void_elem_) {
            out_ += "/>";
        } else {
            ensure_open();
            out_ += "</";
            out_.append(tag_);
            out_.push_back('>');
        }
    }
};

/**
 * @class HtmlBuilder
 * @brief Lightweight zero-dependency HTML composer with XSS-safe text/attribute escaping.
 */
class HtmlBuilder {
    std::string buf_;

public:
    HtmlBuilder() { buf_.reserve(4096); }

    [[nodiscard]] std::string& buffer() noexcept { return buf_; }
    [[nodiscard]] const std::string& str() const noexcept { return buf_; }
    [[nodiscard]] std::string take() noexcept { return std::move(buf_); }

    TagBuilder el(std::string_view tag, bool void_elem = false) {
        return TagBuilder(buf_, tag, void_elem);
    }

    void raw(std::string_view trusted_html) { buf_.append(trusted_html); }
    void text(std::string_view content) { buf_.append(escape_html(content)); }

    template <typename Fn>
    void div(std::string_view class_name, Fn&& fn) {
        auto t = el("div");
        if (!class_name.empty()) t.cls(class_name);
        t.body(std::forward<Fn>(fn));
    }

    void badge(std::string_view class_name, std::string_view label) {
        el("span").cls("badge " + std::string(class_name)).text(label);
    }

    void input_field(std::string_view field_name,
                     std::string_view current_val,
                     std::string_view input_type = "text",
                     std::string_view placeholder_text = "") {
        auto t = el("input", true);
        t.type(input_type).model(field_name).value(current_val);
        if (!placeholder_text.empty()) t.placeholder(placeholder_text);
    }

    void select_field(std::string_view field_name,
                      std::string_view current_val,
                      const std::vector<std::string>& options,
                      std::string_view change_action = "") {
        auto s = el("select");
        s.model(field_name);
        if (!change_action.empty()) s.on_change(change_action);
        s.body([&](HtmlBuilder& h) {
            for (const auto& opt : options) {
                auto o = h.el("option");
                o.value(opt).bool_attr("selected", opt == current_val).text(opt);
            }
        });
    }
};

template <typename Fn>
inline TagBuilder& TagBuilder::body(Fn&& fn) {
    ensure_open();
    if constexpr (std::is_invocable_v<Fn, HtmlBuilder&>) {
        HtmlBuilder sub;
        fn(sub);
        out_.append(sub.str());
    } else {
        fn();
    }
    return *this;
}

// ============================================================================
// Server-Driven Reactive Component Contract (`Component`, `ActionEvent`)
// ============================================================================

struct MountContext {
    std::string path;
    std::unordered_map<std::string, std::string> params;
    std::unordered_map<std::string, std::string> query;
    gorun::Context go_ctx{gorun::background()};
};

struct ActionEvent {
    std::string name;
    std::unordered_map<std::string, std::string> args;
    std::unordered_map<std::string, std::string> inputs;
    gorun::Context go_ctx{gorun::background()};

    [[nodiscard]] std::string arg_or(const std::string& key, std::string_view fallback = "") const {
        if (auto it = args.find(key); it != args.end()) return it->second;
        return std::string(fallback);
    }

    [[nodiscard]] std::string input_or(const std::string& key, std::string_view fallback = "") const {
        if (auto it = inputs.find(key); it != inputs.end()) return it->second;
        return std::string(fallback);
    }
};

struct ActionResponseEffects {
    std::string redirect_url;
    std::string toast_message;
};

/**
 * @class Component
 * @brief Base class for Forge Pulse server-driven C++20 UI components.
 */
class Component {
    ActionResponseEffects effects_{};

protected:
    /// Triggers a client-side navigation after the current action finishes.
    void redirect(std::string url) { effects_.redirect_url = std::move(url); }

    /// Shows a transient toast notification on the client after morphing the DOM.
    void notify(std::string message) { effects_.toast_message = std::move(message); }

public:
    virtual ~Component() = default;

    /// Called once when the page is first rendered for a new browser session.
    virtual void mount(const MountContext&) {}

    /// Called when the user triggers `gf-click`, `gf-submit`, `gf-change`, or `gf-poll` (`action == "$poll"`).
    virtual void on_event(const ActionEvent&) {}

    /// Renders the component's inner HTML fragment (auto-morphed into the live DOM on every event).
    virtual void render(HtmlBuilder& h) const = 0;

    /// Optional HTML `<title>` for full-page SSR.
    [[nodiscard]] virtual std::string page_title() const { return "goforge live"; }

    /// Optional `<style>` CSS injected into the SSR page shell.
    [[nodiscard]] virtual std::string page_styles() const { return ""; }

    /// Optional auto-poll interval in milliseconds (`0` = disabled).
    [[nodiscard]] virtual std::uint32_t poll_interval_ms() const noexcept { return 0; }

    /// Enables real-time Server-Sent Events push (`GET /__goforge/live/stream?sid=...`) for sub-ms server updates.
    [[nodiscard]] virtual bool enable_sse_push() const noexcept { return false; }

    ActionResponseEffects consume_effects() {
        auto out = std::move(effects_);
        effects_ = {};
        return out;
    }
};

/**
 * @class BladeComponent
 * @brief Laravel Livewire + Blade-style reactive component: override `view_name()` (or inline
 *        `view_source()`) and `view_data()` returning `goforge::Json` (`goforge::H`) — zero manual HTML builder code!
 */
class BladeComponent : public Component {
    const blade::BladeEngine* blade_{nullptr};

public:
    explicit BladeComponent(const blade::BladeEngine* engine = nullptr) noexcept : blade_(engine) {}

    [[nodiscard]] virtual std::string view_name() const { return ""; }
    [[nodiscard]] virtual std::string_view view_source() const { return ""; }
    [[nodiscard]] virtual Json view_data() const { return Json::object(); }

    void render(HtmlBuilder& h) const override {
        const Json data = view_data();
        const std::string name = view_name();
        if (!name.empty() && blade_) {
            h.raw(blade_->render(name, data));
            return;
        }
        const std::string_view inline_src = view_source();
        if (!inline_src.empty()) {
            blade::BladeEngine local;
            h.raw(local.render_string(inline_src, data));
        }
    }
};

// ============================================================================
// Embedded ~3 KB Reactive Client Runtime (`/__goforge/live.js`)
// ============================================================================

inline constexpr std::string_view kLiveClientJs = R"JS((function(){
  function morphAttrs(target, source) {
    for (const a of Array.from(target.attributes)) {
      if (!source.hasAttribute(a.name)) target.removeAttribute(a.name);
    }
    for (const a of Array.from(source.attributes)) {
      if (target.getAttribute(a.name) !== a.value) target.setAttribute(a.name, a.value);
    }
    if (target.tagName === "INPUT" || target.tagName === "TEXTAREA" || target.tagName === "SELECT") {
      if (document.activeElement !== target) {
        if (target.type === "checkbox" || target.type === "radio") {
          target.checked = source.hasAttribute("checked");
        } else if (source.value !== undefined && target.value !== source.value) {
          target.value = source.value;
        }
      }
    }
  }

  function morphChildren(target, source) {
    const tNodes = Array.from(target.childNodes);
    const sNodes = Array.from(source.childNodes);
    const maxLen = Math.max(tNodes.length, sNodes.length);
    for (let i = 0; i < maxLen; i++) {
      const t = tNodes[i];
      const s = sNodes[i];
      if (!s) {
        if (t) target.removeChild(t);
      } else if (!t) {
        target.appendChild(s.cloneNode(true));
      } else if (t.nodeType !== s.nodeType || t.nodeName !== s.nodeName) {
        target.replaceChild(s.cloneNode(true), t);
      } else if (t.nodeType === Node.TEXT_NODE) {
        if (t.textContent !== s.textContent) t.textContent = s.textContent;
      } else if (t.nodeType === Node.ELEMENT_NODE) {
        morphAttrs(t, s);
        morphChildren(t, s);
      }
    }
  }

  function collectInputs(root, formEl) {
    const scope = formEl || root;
    const out = {};
    scope.querySelectorAll("[gf-model],[name]").forEach(el => {
      const key = el.getAttribute("gf-model") || el.getAttribute("name");
      if (!key) return;
      if (el.type === "checkbox") out[key] = el.checked ? "true" : "false";
      else if (el.type === "radio") { if (el.checked) out[key] = el.value; }
      else out[key] = el.value;
    });
    return out;
  }

  function collectArgs(el) {
    const args = {};
    for (const a of Array.from(el.attributes)) {
      if (a.name.startsWith("gf-arg-")) args[a.name.slice(7)] = a.value;
    }
    return args;
  }

  function showToast(msg) {
    if (!msg) return;
    let t = document.getElementById("__gf_live_toast");
    if (!t) {
      t = document.createElement("div");
      t.id = "__gf_live_toast";
      t.style.cssText = "position:fixed;bottom:22px;right:22px;background:#1f2937;border:1px solid #374151;color:#fff;padding:12px 16px;border-radius:10px;font-size:13px;z-index:9999;box-shadow:0 12px 30px rgba(0,0,0,.5);transition:opacity .2s;";
      document.body.appendChild(t);
    }
    t.textContent = msg;
    t.style.display = "block";
    t.style.opacity = "1";
    clearTimeout(window.__gfToastTimer);
    window.__gfToastTimer = setTimeout(() => { t.style.opacity = "0"; setTimeout(() => t.style.display = "none", 220); }, 3200);
  }

  let busy = false;
  async function dispatch(root, action, args, formEl, silent) {
    if (busy && silent) return;
    busy = true;
    if (!silent) root.setAttribute("data-gf-loading", "true");
    try {
      const res = await fetch("/__goforge/live/action", {
        method: "POST",
        headers: {"Content-Type": "application/json"},
        body: JSON.stringify({
          session_id: root.getAttribute("data-gf-session"),
          action: action,
          args: args || {},
          inputs: collectInputs(root, formEl)
        })
      });
      if (!res.ok) {
        if (!silent) showToast("Live action error (" + res.status + ")");
        return;
      }
      const data = await res.json();
      if (data.redirect) { window.location.href = data.redirect; return; }
      if (typeof data.html === "string") {
        const tpl = document.createElement("template");
        tpl.innerHTML = data.html;
        morphChildren(root, tpl.content);
      }
      if (data.toast) showToast(data.toast);
    } catch (e) {
      if (!silent) showToast("Network error: " + e.message);
    } finally {
      busy = false;
      root.removeAttribute("data-gf-loading");
    }
  }

  document.addEventListener("click", (e) => {
    const el = e.target.closest("[gf-click]");
    if (!el) return;
    const root = el.closest("[data-gf-session]");
    if (!root) return;
    e.preventDefault();
    dispatch(root, el.getAttribute("gf-click"), collectArgs(el), el.closest("form"), false);
  });

  document.addEventListener("change", (e) => {
    const el = e.target.closest("[gf-change]");
    if (!el) return;
    const root = el.closest("[data-gf-session]");
    if (!root) return;
    dispatch(root, el.getAttribute("gf-change"), collectArgs(el), el.closest("form"), false);
  });

  document.addEventListener("submit", (e) => {
    const form = e.target.closest("form[gf-submit]");
    if (!form) return;
    const root = form.closest("[data-gf-session]");
    if (!root) return;
    e.preventDefault();
    dispatch(root, form.getAttribute("gf-submit"), collectArgs(form), form, false);
  });

  document.querySelectorAll("[data-gf-session][gf-poll]").forEach(root => {
    const ms = Math.max(500, parseInt(root.getAttribute("gf-poll"), 10) || 3000);
    setInterval(() => {
      if (!document.hidden) dispatch(root, "$poll", {}, null, true);
    }, ms);
  });

  document.querySelectorAll("[data-gf-session][gf-stream='true']").forEach(root => {
    const sid = root.getAttribute("data-gf-session");
    if (!sid || typeof EventSource === "undefined") return;
    const es = new EventSource("/__goforge/live/stream?sid=" + encodeURIComponent(sid));
    es.addEventListener("update", (ev) => {
      try {
        const data = JSON.parse(ev.data);
        if (data.redirect) { window.location.href = data.redirect; return; }
        if (typeof data.html === "string") {
          const tpl = document.createElement("template");
          tpl.innerHTML = data.html;
          morphChildren(root, tpl.content);
        }
        if (data.toast) showToast(data.toast);
      } catch (_) {}
    });
  });
})();)JS";

// ============================================================================
// LiveEngine — Session Manager, SSR Renderer & Reactive Action Endpoint
// ============================================================================

struct LiveConfig {
    std::chrono::seconds session_ttl{std::chrono::minutes(30)};
    std::size_t max_sessions{4096};
};

class LiveEngine {
    struct SessionEntry {
        std::shared_ptr<Component> component;
        gorun::Mutex mtx;
        std::chrono::steady_clock::time_point last_used;
        std::vector<std::shared_ptr<gorun::Channel<std::string>>> sse_subs;
    };

    LiveConfig cfg_;
    gorun::Mutex store_mtx_;
    std::unordered_map<std::string, std::shared_ptr<SessionEntry>> sessions_;
    std::atomic<std::uint64_t> seq_{1};

    [[nodiscard]] std::string next_session_id() {
        static thread_local std::mt19937_64 rng{std::random_device{}()};
        const std::uint64_t a = rng();
        const std::uint64_t b = seq_.fetch_add(1, std::memory_order_relaxed);
        std::ostringstream oss;
        oss << "gfl_" << std::hex << a << "_" << b;
        return oss.str();
    }

    void evict_expired_locked(std::chrono::steady_clock::time_point now) {
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (now - it->second->last_used > cfg_.session_ttl) {
                it = sessions_.erase(it);
            } else {
                ++it;
            }
        }
        while (sessions_.size() >= cfg_.max_sessions && !sessions_.empty()) {
            auto oldest = sessions_.begin();
            for (auto it = sessions_.begin(); it != sessions_.end(); ++it) {
                if (it->second->last_used < oldest->second->last_used) {
                    oldest = it;
                }
            }
            sessions_.erase(oldest);
        }
    }

    [[nodiscard]] static std::string render_document(const std::string& session_id,
                                                     const Component& comp,
                                                     const std::string& inner_html) {
        std::string doc;
        doc.reserve(inner_html.size() + comp.page_styles().size() + 512);
        doc += "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"UTF-8\"/>";
        doc += "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>";
        doc += "<title>" + escape_html(comp.page_title()) + "</title>";
        if (const std::string css = comp.page_styles(); !css.empty()) {
            doc += "<style>" + css + "</style>";
        }
        doc += "</head><body><div data-gf-session=\"" + escape_html(session_id) + "\"";
        if (const auto poll_ms = comp.poll_interval_ms(); poll_ms > 0) {
            doc += " gf-poll=\"" + std::to_string(poll_ms) + "\"";
        }
        if (comp.enable_sse_push()) {
            doc += " gf-stream=\"true\"";
        }
        doc += ">";
        doc += inner_html;
        doc += "</div><script src=\"/__goforge/live.js\"></script></body></html>";
        return doc;
    }

public:
    explicit LiveEngine(LiveConfig cfg = {}) : cfg_(cfg) {}

    [[nodiscard]] std::size_t active_sessions() {
        std::lock_guard<gorun::Mutex> lk(store_mtx_);
        return sessions_.size();
    }

    /// Re-renders session `sid` and pushes an instant SSE `update` frame to all connected streams for that session.
    bool push_update(const std::string& sid, std::string toast = "") {
        std::shared_ptr<SessionEntry> entry;
        {
            std::lock_guard<gorun::Mutex> lk(store_mtx_);
            auto it = sessions_.find(sid);
            if (it == sessions_.end()) return false;
            entry = it->second;
            entry->last_used = std::chrono::steady_clock::now();
        }
        std::string payload;
        std::vector<std::shared_ptr<gorun::Channel<std::string>>> subs;
        {
            std::lock_guard<gorun::Mutex> lk(entry->mtx);
            HtmlBuilder hb;
            entry->component->render(hb);
            Json frame{{"html", hb.take()}};
            if (!toast.empty()) frame["toast"] = std::move(toast);
            payload = frame.dump();
            subs = entry->sse_subs;
        }
        std::size_t delivered = 0;
        for (const auto& ch : subs) {
            std::string frame_copy = payload;
            bool is_closed = false;
            if (ch->try_send(frame_copy, is_closed)) {
                ++delivered;
            }
        }
        return delivered > 0;
    }

    /// Re-renders and pushes an instant SSE `update` frame to EVERY active Forge Pulse session.
    std::size_t broadcast_update(std::string toast = "") {
        std::vector<std::string> sids;
        {
            std::lock_guard<gorun::Mutex> lk(store_mtx_);
            sids.reserve(sessions_.size());
            for (const auto& [k, _] : sessions_) sids.push_back(k);
        }
        std::size_t pushed = 0;
        for (const auto& sid : sids) {
            if (push_update(sid, toast)) ++pushed;
        }
        return pushed;
    }

    /// Mounts `/__goforge/live.js`, `/__goforge/live/action`, and `/__goforge/live/stream` (SSE push).
    void mount_runtime(web::Router& router) {
        router.get("/__goforge/live.js", [](web::HttpContext& ctx) {
            ctx.data(200, "application/javascript; charset=utf-8", std::string(kLiveClientJs));
        });

        router.get("/__goforge/live/stream", [this](web::HttpContext& ctx) {
            const std::string sid = ctx.query_or("sid");
            if (sid.empty()) {
                ctx.error(400, "missing_session_id", "sid query parameter is required");
                return;
            }
            std::shared_ptr<SessionEntry> entry;
            {
                std::lock_guard<gorun::Mutex> lk(store_mtx_);
                auto it = sessions_.find(sid);
                if (it == sessions_.end()) {
                    ctx.error(404, "session_expired", "pulse session expired");
                    return;
                }
                entry = it->second;
                entry->last_used = std::chrono::steady_clock::now();
            }

            auto sub_ch = std::make_shared<gorun::Channel<std::string>>(32);
            {
                std::lock_guard<gorun::Mutex> lk(entry->mtx);
                entry->sse_subs.push_back(sub_ch);
            }

            ctx.sse([entry, sub_ch](http::StreamWriter& sse, gorun::Context sctx) {
                GORUN_DEFER {
                    std::lock_guard<gorun::Mutex> lk(entry->mtx);
                    std::erase(entry->sse_subs, sub_ch);
                };
                if (!sse.write_sse_comment("connected")) return;
                while (!sctx.is_canceled()) {
                    bool got_msg = false;
                    bool closed = false;
                    std::string msg;
                    gorun::select(
                        sub_ch->on_recv([&](std::optional<std::string> v) {
                            if (v) { msg = std::move(*v); got_msg = true; }
                            else { closed = true; }
                        }),
                        gorun::on_timeout(std::chrono::seconds(15), []() {}),
                        sctx.on_done([&]() { closed = true; })
                    );
                    if (closed || sctx.is_canceled()) break;
                    if (got_msg) {
                        if (!sse.write_sse(msg, "update")) break;
                    } else {
                        if (!sse.write_sse_comment("ping")) break;
                    }
                }
            });
        });

        router.post("/__goforge/live/action", [this](web::HttpContext& ctx) {
            auto body_opt = ctx.bind_json_value();
            if (!body_opt) return;

            const auto& j = *body_opt;
            const std::string sid = j.value("session_id", std::string{});
            const std::string action = j.value("action", std::string{});
            if (sid.empty() || action.empty()) {
                ctx.error(400, "invalid_live_action", "session_id and action are required");
                return;
            }

            std::shared_ptr<SessionEntry> entry;
            {
                std::lock_guard<gorun::Mutex> lk(store_mtx_);
                auto it = sessions_.find(sid);
                if (it == sessions_.end()) {
                    ctx.error(404, "session_expired", "live component session expired; reload page");
                    return;
                }
                entry = it->second;
                entry->last_used = std::chrono::steady_clock::now();
            }

            ActionEvent ev;
            ev.name = action;
            ev.go_ctx = ctx.go_ctx();
            if (j.contains("args") && j["args"].is_object()) {
                for (auto it = j["args"].begin(); it != j["args"].end(); ++it) {
                    ev.args[it.key()] = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
                }
            }
            if (j.contains("inputs") && j["inputs"].is_object()) {
                for (auto it = j["inputs"].begin(); it != j["inputs"].end(); ++it) {
                    ev.inputs[it.key()] = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
                }
            }

            std::string rendered_html;
            ActionResponseEffects effects;
            {
                std::lock_guard<gorun::Mutex> lk(entry->mtx);
                entry->component->on_event(ev);
                effects = entry->component->consume_effects();
                HtmlBuilder hb;
                entry->component->render(hb);
                rendered_html = hb.take();
            }

            Json resp{{"html", std::move(rendered_html)}};
            if (!effects.redirect_url.empty()) resp["redirect"] = effects.redirect_url;
            if (!effects.toast_message.empty()) resp["toast"] = effects.toast_message;
            ctx.json(200, resp);
        });
    }

    /**
     * @brief Registers a reactive server-side component at `path` using a custom factory.
     *        `factory(HttpContext&)` creates a fresh `std::shared_ptr<Component>` per browser session.
     */
    template <typename FactoryFn>
    void route(web::Router& router,
               std::string_view path,
               FactoryFn&& factory,
               std::initializer_list<std::string_view> param_names = {}) {
        std::vector<std::string> pnames;
        pnames.reserve(param_names.size());
        for (auto p : param_names) pnames.emplace_back(p);

        auto fac = std::make_shared<std::decay_t<FactoryFn>>(std::forward<FactoryFn>(factory));
        router.get(path, [this, fac, pnames = std::move(pnames)](web::HttpContext& ctx) {
            std::shared_ptr<Component> comp = (*fac)(ctx);
            if (!comp) {
                ctx.error(500, "live_component_error", "component factory returned null");
                return;
            }

            MountContext mctx;
            mctx.path = ctx.path();
            mctx.go_ctx = ctx.go_ctx();
            for (const auto& pn : pnames) {
                if (auto val = ctx.param(pn)) {
                    mctx.params[pn] = std::string(*val);
                }
            }
            if (!ctx.raw_query().empty()) {
                mctx.query = web::detail::parse_query_string(ctx.raw_query());
            }

            comp->mount(mctx);
            HtmlBuilder hb;
            comp->render(hb);
            std::string inner_html = hb.take();

            const std::string sid = next_session_id();
            auto entry = std::make_shared<SessionEntry>();
            entry->component = comp;
            entry->last_used = std::chrono::steady_clock::now();

            {
                std::lock_guard<gorun::Mutex> lk(store_mtx_);
                evict_expired_locked(entry->last_used);
                sessions_.emplace(sid, std::move(entry));
            }

            ctx.set_header("X-GF-Live-Session", sid);
            ctx.data(200, "text/html; charset=utf-8", render_document(sid, *comp, inner_html));
        });
    }

    /**
     * @brief Convenience overload resolving `Comp` directly via DI (`ctx.resolve_ptr<Comp>()`).
     *        Register `Comp` as `Transient` in DI so each browser tab gets an isolated instance!
     */
    template <typename Comp>
        requires std::derived_from<Comp, Component>
    void route_di(web::Router& router,
                  std::string_view path,
                  std::initializer_list<std::string_view> param_names = {}) {
        route(
            router,
            path,
            [](web::HttpContext& ctx) -> std::shared_ptr<Component> {
                return std::static_pointer_cast<Component>(ctx.resolve_ptr<Comp>());
            },
            param_names
        );
    }
};

} // namespace goforge::live

/// Primary Forge Pulse namespace (`goforge::pulse`) with full compatibility for `goforge::live`.
namespace goforge::pulse {
using PulseEngine           = live::LiveEngine;
using PulseConfig           = live::LiveConfig;
using Component             = live::Component;
using TemplateComponent     = live::BladeComponent;
using MountContext          = live::MountContext;
using ActionEvent           = live::ActionEvent;
using ActionResponseEffects = live::ActionResponseEffects;
using HtmlBuilder           = live::HtmlBuilder;
using TagBuilder            = live::TagBuilder;
using live::escape_html;
} // namespace goforge::pulse
// ---- end goforge/web/live.hpp ----
// ---- begin goforge/security/crypto.hpp ----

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
// ---- end goforge/security/crypto.hpp ----
// ---- begin goforge/event_bus.hpp ----

/**
 * @file event_bus.hpp
 * @brief Forge Bus — typed, fiber-backed in-process Pub/Sub event bus built on `gorun::Channel`
 *        with both synchronous and non-blocking async dispatch plus graceful Lifecycle draining.
 */

#include <any>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>



#include "gorun/gorun.hpp"

namespace goforge::bus {

using SubscriptionId = std::uint64_t;

/**
 * @class EventBus
 * @brief Cooperative fiber-safe event bus supporting both strongly-typed C++ events (`publish<E>`)
 *        and string-topic JSON events (`publish_topic`).
 */
class EventBus {
    struct Envelope {
        std::type_index type{typeid(void)};
        std::string topic;
        std::any payload;
        Json json_payload;
        bool is_topic{false};
    };

    struct TypedSub {
        SubscriptionId id{0};
        std::function<void(const std::any&)> fn;
    };

    struct TopicSub {
        SubscriptionId id{0};
        std::function<void(const Json&)> fn;
    };

    std::size_t queue_capacity_{1024};
    mutable gorun::Mutex sub_mtx_;
    std::unordered_map<std::type_index, std::vector<TypedSub>> typed_subs_;
    std::unordered_map<std::string, std::vector<TopicSub>> topic_subs_;

    std::atomic<SubscriptionId> next_sub_id_{1};
    std::atomic<std::uint64_t> published_{0};
    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::uint64_t> errors_{0};
    std::atomic<bool> running_{false};

    std::shared_ptr<gorun::Channel<Envelope>> ch_;
    gorun::WaitGroup worker_wg_;
    std::function<void(std::string_view, const std::string&)> on_error_;

    void dispatch_envelope(const Envelope& env) {
        if (env.is_topic) {
            std::vector<TopicSub> subs;
            {
                std::lock_guard lk(sub_mtx_);
                if (auto it = topic_subs_.find(env.topic); it != topic_subs_.end()) {
                    subs = it->second;
                }
            }
            for (const auto& s : subs) {
                try {
                    s.fn(env.json_payload);
                    delivered_.fetch_add(1, std::memory_order_relaxed);
                } catch (const std::exception& ex) {
                    errors_.fetch_add(1, std::memory_order_relaxed);
                    if (on_error_) on_error_(env.topic, ex.what());
                } catch (...) {
                    errors_.fetch_add(1, std::memory_order_relaxed);
                    if (on_error_) on_error_(env.topic, "unknown exception");
                }
            }
            return;
        }

        std::vector<TypedSub> subs;
        {
            std::lock_guard lk(sub_mtx_);
            if (auto it = typed_subs_.find(env.type); it != typed_subs_.end()) {
                subs = it->second;
            }
        }
        for (const auto& s : subs) {
            try {
                s.fn(env.payload);
                delivered_.fetch_add(1, std::memory_order_relaxed);
            } catch (const std::exception& ex) {
                errors_.fetch_add(1, std::memory_order_relaxed);
                if (on_error_) on_error_(env.type.name(), ex.what());
            } catch (...) {
                errors_.fetch_add(1, std::memory_order_relaxed);
                if (on_error_) on_error_(env.type.name(), "unknown exception");
            }
        }
    }

public:
    explicit EventBus(std::size_t queue_capacity = 1024)
        : queue_capacity_(queue_capacity > 0 ? queue_capacity : 64) {}

    ~EventBus() {
        stop();
    }

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    void set_error_handler(std::function<void(std::string_view, const std::string&)> cb) {
        on_error_ = std::move(cb);
    }

    /// Starts the background fiber dispatcher (idempotent).
    void start() {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }
        ch_ = std::make_shared<gorun::Channel<Envelope>>(queue_capacity_);
        auto local_ch = ch_;
        worker_wg_.add(1);
        gorun::go([this, local_ch]() {
            GORUN_DEFER { worker_wg_.done(); };
            while (auto env = local_ch->recv()) {
                dispatch_envelope(*env);
            }
        });
    }

    /// Closes the event channel and waits until every queued event has been delivered cleanly.
    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
            return;
        }
        if (ch_) ch_->close();
        worker_wg_.wait();
        ch_.reset();
    }

    void attach_lifecycle(Lifecycle& lc, std::string hook_name = "event-bus") {
        lc.append({
            .name = std::move(hook_name),
            .on_start = [this](gorun::Context) { start(); },
            .on_stop  = [this](gorun::Context) { stop(); }
        });
    }

    template <typename Event>
    SubscriptionId subscribe(std::function<void(const Event&)> handler) {
        const SubscriptionId id = next_sub_id_.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard lk(sub_mtx_);
        typed_subs_[std::type_index(typeid(Event))].push_back(TypedSub{
            id,
            [fn = std::move(handler)](const std::any& a) {
                fn(std::any_cast<const Event&>(a));
            }
        });
        return id;
    }

    SubscriptionId subscribe_topic(std::string topic, std::function<void(const Json&)> handler) {
        const SubscriptionId id = next_sub_id_.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard lk(sub_mtx_);
        topic_subs_[std::move(topic)].push_back(TopicSub{id, std::move(handler)});
        return id;
    }

    bool unsubscribe(SubscriptionId id) {
        std::lock_guard lk(sub_mtx_);
        bool removed = false;
        for (auto& [_, vec] : typed_subs_) {
            auto old_sz = vec.size();
            std::erase_if(vec, [id](const TypedSub& s) { return s.id == id; });
            if (vec.size() != old_sz) removed = true;
        }
        for (auto& [_, vec] : topic_subs_) {
            auto old_sz = vec.size();
            std::erase_if(vec, [id](const TopicSub& s) { return s.id == id; });
            if (vec.size() != old_sz) removed = true;
        }
        return removed;
    }

    /// Publishes a typed event asynchronously (if started) or inline synchronously (if not started).
    template <typename Event>
    void publish(Event ev) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.type = std::type_index(typeid(Event));
        env.payload = std::move(ev);
        env.is_topic = false;
        if (running_.load(std::memory_order_acquire) && ch_) {
            ch_->send(std::move(env));
        } else {
            dispatch_envelope(env);
        }
    }

    /// Publishes a typed event synchronously on the caller's green routine.
    template <typename Event>
    void publish_sync(const Event& ev) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.type = std::type_index(typeid(Event));
        env.payload = ev;
        env.is_topic = false;
        dispatch_envelope(env);
    }

    /// Publishes a JSON payload to a string topic.
    void publish_topic(std::string topic, Json payload) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.topic = std::move(topic);
        env.json_payload = std::move(payload);
        env.is_topic = true;
        if (running_.load(std::memory_order_acquire) && ch_) {
            ch_->send(std::move(env));
        } else {
            dispatch_envelope(env);
        }
    }

    [[nodiscard]] std::uint64_t published_count() const noexcept { return published_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t delivered_count() const noexcept { return delivered_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t error_count() const noexcept { return errors_.load(std::memory_order_relaxed); }
    [[nodiscard]] bool is_running() const noexcept { return running_.load(std::memory_order_acquire); }

    [[nodiscard]] std::size_t subscriber_count() const {
        std::lock_guard lk(sub_mtx_);
        std::size_t total = 0;
        for (const auto& [_, vec] : typed_subs_) total += vec.size();
        for (const auto& [_, vec] : topic_subs_) total += vec.size();
        return total;
    }
};

} // namespace goforge::bus
// ---- end goforge/event_bus.hpp ----
// ---- begin goforge/cache.hpp ----

/**
 * @file cache.hpp
 * @brief Forge Cache — cooperative fiber-safe O(1) LRU + TTL in-memory cache with
 *        cache-aside `get_or_set()`, expiration purging, and hit-rate metrics.
 */

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>


#include "gorun/gorun.hpp"

namespace goforge::cache {

struct CacheConfig {
    std::size_t max_entries{4096};
    std::chrono::milliseconds default_ttl{std::chrono::minutes(5)};
};

/**
 * @class MemoryCache
 * @brief Thread- and fiber-safe O(1) LRU cache with per-entry steady-clock TTL.
 */
template <typename Key, typename Value>
class MemoryCache {
    struct Entry {
        Key key;
        Value value;
        std::chrono::steady_clock::time_point expires_at;
        bool has_ttl{false};
    };

    using ListType = std::list<Entry>;
    using ListIter = typename ListType::iterator;

    CacheConfig cfg_;
    mutable gorun::Mutex mtx_;
    ListType lru_;
    std::unordered_map<Key, ListIter> index_;

    std::atomic<std::uint64_t> hits_{0};
    std::atomic<std::uint64_t> misses_{0};
    std::atomic<std::uint64_t> evictions_{0};

    static bool is_expired(const Entry& e, std::chrono::steady_clock::time_point now) noexcept {
        return e.has_ttl && now >= e.expires_at;
    }

public:
    explicit MemoryCache(CacheConfig cfg = {})
        : cfg_(std::move(cfg)) {
        if (cfg_.max_entries == 0) cfg_.max_entries = 1;
    }

    void put(const Key& key,
             Value value,
             std::optional<std::chrono::milliseconds> ttl = std::nullopt) {
        const auto effective_ttl = ttl.value_or(cfg_.default_ttl);
        const bool has_ttl = effective_ttl.count() > 0;
        const auto exp = has_ttl
            ? (std::chrono::steady_clock::now() + effective_ttl)
            : std::chrono::steady_clock::time_point{};

        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->value = std::move(value);
            it->second->expires_at = exp;
            it->second->has_ttl = has_ttl;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }

        if (index_.size() >= cfg_.max_entries && !lru_.empty()) {
            auto& back = lru_.back();
            index_.erase(back.key);
            lru_.pop_back();
            evictions_.fetch_add(1, std::memory_order_relaxed);
        }

        lru_.push_front(Entry{key, std::move(value), exp, has_ttl});
        index_.emplace(key, lru_.begin());
    }

    [[nodiscard]] std::optional<Value> get(const Key& key) {
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) {
            misses_.fetch_add(1, std::memory_order_relaxed);
            return std::nullopt;
        }
        if (is_expired(*it->second, now)) {
            lru_.erase(it->second);
            index_.erase(it);
            misses_.fetch_add(1, std::memory_order_relaxed);
            return std::nullopt;
        }
        lru_.splice(lru_.begin(), lru_, it->second);
        hits_.fetch_add(1, std::memory_order_relaxed);
        return it->second->value;
    }

    /// Cache-aside helper: returns cached value on hit, otherwise computes via `loader()`, stores, and returns it.
    template <typename LoaderFn>
    Value get_or_set(const Key& key,
                     LoaderFn&& loader,
                     std::optional<std::chrono::milliseconds> ttl = std::nullopt) {
        if (auto found = get(key)) {
            return std::move(*found);
        }
        Value val = loader();
        put(key, val, ttl);
        return val;
    }

    bool erase(const Key& key) {
        std::lock_guard lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard lk(mtx_);
        index_.clear();
        lru_.clear();
    }

    std::size_t purge_expired() {
        const auto now = std::chrono::steady_clock::now();
        std::size_t removed = 0;
        std::lock_guard lk(mtx_);
        for (auto it = lru_.begin(); it != lru_.end(); ) {
            if (is_expired(*it, now)) {
                index_.erase(it->key);
                it = lru_.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
        return removed;
    }

    [[nodiscard]] std::size_t size() const {
        std::lock_guard lk(mtx_);
        return index_.size();
    }

    [[nodiscard]] std::uint64_t hits() const noexcept { return hits_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t misses() const noexcept { return misses_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t evictions() const noexcept { return evictions_.load(std::memory_order_relaxed); }

    [[nodiscard]] double hit_rate() const noexcept {
        const auto h = hits();
        const auto tot = h + misses();
        return tot == 0 ? 0.0 : (static_cast<double>(h) / static_cast<double>(tot));
    }
};

using JsonCache   = MemoryCache<std::string, Json>;
using StringCache = MemoryCache<std::string, std::string>;

} // namespace goforge::cache
// ---- end goforge/cache.hpp ----
// ---- begin goforge/scheduler.hpp ----

/**
 * @file scheduler.hpp
 * @brief Forge Scheduler — cooperative periodic background job runner built on `gorun::select`
 *        with panic isolation, execution metrics, and sub-millisecond graceful Lifecycle cancellation.
 */

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


#include "gorun/gorun.hpp"

namespace goforge::sched {

struct JobStats {
    std::string name;
    std::uint64_t runs{0};
    std::uint64_t failures{0};
    std::int64_t last_duration_us{0};
};

/**
 * @class Scheduler
 * @brief Runs named periodic jobs in lightweight `gorun` green routines with clean teardown.
 */
class Scheduler {
    struct Job {
        std::string name;
        std::chrono::milliseconds interval{std::chrono::seconds(60)};
        bool run_immediately{false};
        std::function<void(gorun::Context)> fn;
        std::atomic<std::uint64_t> runs{0};
        std::atomic<std::uint64_t> failures{0};
        std::atomic<std::int64_t> last_duration_us{0};
    };

    mutable gorun::Mutex mtx_;
    std::vector<std::shared_ptr<Job>> jobs_;
    std::atomic<bool> running_{false};
    gorun::Context ctx_{gorun::background()};
    gorun::CancelFunc cancel_{};
    gorun::WaitGroup wg_;
    std::function<void(std::string_view, const std::string&)> on_error_;

    void execute_once(const std::shared_ptr<Job>& job, gorun::Context ctx) {
        const auto t0 = std::chrono::steady_clock::now();
        try {
            if (job->fn) job->fn(ctx);
        } catch (const std::exception& ex) {
            job->failures.fetch_add(1, std::memory_order_relaxed);
            if (on_error_) on_error_(job->name, ex.what());
        } catch (...) {
            job->failures.fetch_add(1, std::memory_order_relaxed);
            if (on_error_) on_error_(job->name, "unknown exception");
        }
        const auto dt = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - t0
        ).count();
        job->last_duration_us.store(dt, std::memory_order_relaxed);
        job->runs.fetch_add(1, std::memory_order_relaxed);
    }

    void spawn_job(std::shared_ptr<Job> job, gorun::Context ctx) {
        wg_.add(1);
        gorun::go([this, job = std::move(job), ctx]() {
            GORUN_DEFER { wg_.done(); };
            if (job->run_immediately && !ctx.is_canceled()) {
                execute_once(job, ctx);
            }
            while (!ctx.is_canceled()) {
                bool fired = false;
                gorun::select(
                    gorun::on_timeout(job->interval, [&]() { fired = true; }),
                    ctx.on_done([&]() { fired = false; })
                );
                if (!fired || ctx.is_canceled()) break;
                execute_once(job, ctx);
            }
        });
    }

public:
    Scheduler() = default;
    ~Scheduler() { stop(); }

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void set_error_handler(std::function<void(std::string_view, const std::string&)> cb) {
        on_error_ = std::move(cb);
    }

    /// Registers a periodic job. If the scheduler is already running, spawns it immediately.
    void every(std::chrono::milliseconds interval,
               std::string name,
               std::function<void(gorun::Context)> fn,
               bool run_immediately = false) {
        auto job = std::make_shared<Job>();
        job->name = std::move(name);
        job->interval = interval.count() > 0 ? interval : std::chrono::milliseconds(1);
        job->run_immediately = run_immediately;
        job->fn = std::move(fn);

        bool spawn_now = false;
        gorun::Context cur_ctx;
        {
            std::lock_guard lk(mtx_);
            jobs_.push_back(job);
            if (running_.load(std::memory_order_acquire)) {
                spawn_now = true;
                cur_ctx = ctx_;
            }
        }
        if (spawn_now) {
            spawn_job(std::move(job), std::move(cur_ctx));
        }
    }

    void start(gorun::Context parent_ctx = gorun::background()) {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }
        std::vector<std::shared_ptr<Job>> snapshot;
        {
            std::lock_guard lk(mtx_);
            auto [c, cancel] = gorun::with_cancel(std::move(parent_ctx));
            ctx_ = std::move(c);
            cancel_ = std::move(cancel);
            snapshot = jobs_;
        }
        for (auto& job : snapshot) {
            spawn_job(job, ctx_);
        }
    }

    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
            return;
        }
        gorun::CancelFunc cancel_fn;
        {
            std::lock_guard lk(mtx_);
            cancel_fn = cancel_;
        }
        if (cancel_fn) cancel_fn();
        wg_.wait();
    }

    void attach_lifecycle(Lifecycle& lc, std::string hook_name = "scheduler") {
        lc.append({
            .name = std::move(hook_name),
            .on_start = [this](gorun::Context) { start(gorun::background()); },
            .on_stop  = [this](gorun::Context) { stop(); }
        });
    }

    [[nodiscard]] std::vector<JobStats> stats() const {
        std::lock_guard lk(mtx_);
        std::vector<JobStats> out;
        out.reserve(jobs_.size());
        for (const auto& j : jobs_) {
            out.push_back(JobStats{
                .name = j->name,
                .runs = j->runs.load(std::memory_order_relaxed),
                .failures = j->failures.load(std::memory_order_relaxed),
                .last_duration_us = j->last_duration_us.load(std::memory_order_relaxed)
            });
        }
        return out;
    }

    [[nodiscard]] bool is_running() const noexcept { return running_.load(std::memory_order_acquire); }
};

} // namespace goforge::sched
// ---- end goforge/scheduler.hpp ----
// ---- begin goforge/obs/logger.hpp ----

/**
 * @file logger.hpp
 * @brief Non-OS-blocking structured JSON logger (`StructuredLogger`) with RFC-8259 string escaping,
 *        UTC timestamps, log-level filtering, and built-in Forge Router access log middleware.
 */

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <initializer_list>
#include <iostream>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

#include "gorun/gorun.hpp"



namespace goforge::obs {

enum class LogLevel : std::uint8_t {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3
};

namespace detail {

inline std::string_view level_to_string(LogLevel lvl) noexcept {
    switch (lvl) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

inline void append_json_escaped(std::string& out, std::string_view input) {
    out.push_back('"');
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

inline std::string utc_timestamp_iso8601() {
    using namespace std::chrono;
    auto now = system_clock::now();
    auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    std::time_t tt = system_clock::to_time_t(now);
    std::tm utc_tm{};
#if defined(_WIN32)
    gmtime_s(&utc_tm, &tt);
#else
    gmtime_r(&tt, &utc_tm);
#endif
    char buf[32];
    std::snprintf(
        buf,
        sizeof(buf),
        "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
        utc_tm.tm_year + 1900,
        utc_tm.tm_mon + 1,
        utc_tm.tm_mday,
        utc_tm.tm_hour,
        utc_tm.tm_min,
        utc_tm.tm_sec,
        static_cast<int>(ms.count())
    );
    return std::string(buf);
}

} // namespace detail

/**
 * @class StructuredLogger
 * @brief Thread-safe, green-routine-friendly JSON line logger synchronized with `gorun::Mutex`.
 */
class StructuredLogger {
    gorun::Mutex mtx_;
    std::ostream* out_;
    std::atomic<LogLevel> min_level_;

public:
    explicit StructuredLogger(LogLevel min_level = LogLevel::Info, std::ostream& out = std::cout) noexcept
        : out_(&out), min_level_(min_level) {}

    void set_level(LogLevel lvl) noexcept {
        min_level_.store(lvl, std::memory_order_release);
    }

    [[nodiscard]] LogLevel level() const noexcept {
        return min_level_.load(std::memory_order_acquire);
    }

    void log(LogLevel lvl,
             std::string_view msg,
             std::initializer_list<std::pair<std::string_view, std::string_view>> fields = {}) {
        if (static_cast<std::uint8_t>(lvl) < static_cast<std::uint8_t>(min_level_.load(std::memory_order_acquire))) {
            return;
        }

        std::string line;
        line.reserve(128 + msg.size());
        line += "{\"ts\":";
        detail::append_json_escaped(line, detail::utc_timestamp_iso8601());
        line += ",\"level\":";
        detail::append_json_escaped(line, detail::level_to_string(lvl));
        line += ",\"msg\":";
        detail::append_json_escaped(line, msg);

        for (const auto& [k, v] : fields) {
            line.push_back(',');
            detail::append_json_escaped(line, k);
            line.push_back(':');
            detail::append_json_escaped(line, v);
        }
        line += "}\n";

        std::lock_guard<gorun::Mutex> lk(mtx_);
        (*out_) << line;
        out_->flush();
    }

    void debug(std::string_view msg,
               std::initializer_list<std::pair<std::string_view, std::string_view>> fields = {}) {
        log(LogLevel::Debug, msg, fields);
    }

    void info(std::string_view msg,
              std::initializer_list<std::pair<std::string_view, std::string_view>> fields = {}) {
        log(LogLevel::Info, msg, fields);
    }

    void warn(std::string_view msg,
              std::initializer_list<std::pair<std::string_view, std::string_view>> fields = {}) {
        log(LogLevel::Warn, msg, fields);
    }

    void error(std::string_view msg,
               std::initializer_list<std::pair<std::string_view, std::string_view>> fields = {}) {
        log(LogLevel::Error, msg, fields);
    }

    /// Returns a Forge Router access logging middleware writing structured JSON lines for each HTTP request.
    [[nodiscard]] web::HandlerFunc access_log_middleware() {
        return web::middleware::request_logger([this](const web::middleware::RequestLogEntry& e) {
            std::string status_str = std::to_string(e.status);
            std::string latency_str = std::to_string(e.latency_us);
            LogLevel lvl = (e.status >= 500) ? LogLevel::Error
                         : (e.status >= 400) ? LogLevel::Warn
                                             : LogLevel::Info;
            log(lvl, "http_request", {
                {"method", e.method},
                {"path", e.path},
                {"status", status_str},
                {"latency_us", latency_str},
                {"remote", e.remote_addr}
            });
        });
    }
};

} // namespace goforge::obs
// ---- end goforge/obs/logger.hpp ----
// ---- begin goforge/obs/metrics.hpp ----

/**
 * @file metrics.hpp
 * @brief Production observability for `goforge`: `MetricsRegistry` (RPS, status counters,
 *        in-flight gauge, p50/p95/p99 latency percentiles, JSON & Prometheus exposition)
 *        and `HealthRegistry` (`/healthz`, `/readyz`, `/metrics`).
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"




namespace goforge::obs {

struct MetricsSnapshot {
    double uptime_sec{0.0};
    double avg_rps{0.0};
    std::uint64_t total_requests{0};
    std::int64_t in_flight{0};
    std::uint64_t status_2xx{0};
    std::uint64_t status_3xx{0};
    std::uint64_t status_4xx{0};
    std::uint64_t status_5xx{0};
    std::uint64_t latency_p50_us{0};
    std::uint64_t latency_p95_us{0};
    std::uint64_t latency_p99_us{0};
    std::uint64_t latency_max_us{0};
};

/**
 * @class MetricsRegistry
 * @brief Lightweight HTTP metrics collector tracking request counts, status classes, in-flight gauge,
 *        and sliding-window latency percentiles (p50/p95/p99/max) without blocking OS threads.
 */
class MetricsRegistry {
    static constexpr std::size_t kWindowSize = 4096;

    std::chrono::steady_clock::time_point started_at_{std::chrono::steady_clock::now()};
    std::atomic<std::uint64_t> total_requests_{0};
    std::atomic<std::int64_t> in_flight_{0};
    std::atomic<std::uint64_t> status_2xx_{0};
    std::atomic<std::uint64_t> status_3xx_{0};
    std::atomic<std::uint64_t> status_4xx_{0};
    std::atomic<std::uint64_t> status_5xx_{0};

    std::array<std::atomic<std::uint64_t>, kWindowSize> latencies_{};
    std::atomic<std::uint64_t> lat_writes_{0};

    static std::uint64_t percentile_sorted(const std::vector<std::uint64_t>& sorted, double q) noexcept {
        if (sorted.empty()) return 0;
        double idx = std::ceil(q * static_cast<double>(sorted.size())) - 1.0;
        if (idx < 0.0) idx = 0.0;
        std::size_t i = static_cast<std::size_t>(idx);
        if (i >= sorted.size()) i = sorted.size() - 1;
        return sorted[i];
    }

public:
    MetricsRegistry() = default;

    /// 100% lock-free hot-path metric recording (zero mutex contention across all gorun workers!).
    void record(int status_code, std::uint64_t latency_us) noexcept {
        total_requests_.fetch_add(1, std::memory_order_relaxed);
        if (status_code >= 200 && status_code < 300) {
            status_2xx_.fetch_add(1, std::memory_order_relaxed);
        } else if (status_code >= 300 && status_code < 400) {
            status_3xx_.fetch_add(1, std::memory_order_relaxed);
        } else if (status_code >= 400 && status_code < 500) {
            status_4xx_.fetch_add(1, std::memory_order_relaxed);
        } else if (status_code >= 500) {
            status_5xx_.fetch_add(1, std::memory_order_relaxed);
        }

        const std::uint64_t slot = lat_writes_.fetch_add(1, std::memory_order_relaxed) & (kWindowSize - 1);
        latencies_[static_cast<std::size_t>(slot)].store(latency_us, std::memory_order_relaxed);
    }

    [[nodiscard]] MetricsSnapshot snapshot() const {
        MetricsSnapshot s;
        auto now = std::chrono::steady_clock::now();
        s.uptime_sec = std::chrono::duration<double>(now - started_at_).count();
        s.total_requests = total_requests_.load(std::memory_order_relaxed);
        s.in_flight = in_flight_.load(std::memory_order_relaxed);
        s.status_2xx = status_2xx_.load(std::memory_order_relaxed);
        s.status_3xx = status_3xx_.load(std::memory_order_relaxed);
        s.status_4xx = status_4xx_.load(std::memory_order_relaxed);
        s.status_5xx = status_5xx_.load(std::memory_order_relaxed);
        s.avg_rps = (s.uptime_sec > 1e-6) ? (static_cast<double>(s.total_requests) / s.uptime_sec) : 0.0;

        const std::uint64_t writes = lat_writes_.load(std::memory_order_relaxed);
        const std::size_t count = static_cast<std::size_t>(std::min<std::uint64_t>(writes, kWindowSize));
        std::vector<std::uint64_t> copy;
        copy.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            copy.push_back(latencies_[i].load(std::memory_order_relaxed));
        }

        if (!copy.empty()) {
            std::sort(copy.begin(), copy.end());
            s.latency_p50_us = percentile_sorted(copy, 0.50);
            s.latency_p95_us = percentile_sorted(copy, 0.95);
            s.latency_p99_us = percentile_sorted(copy, 0.99);
            s.latency_max_us = copy.back();
        }
        return s;
    }

    [[nodiscard]] std::string to_json() const {
        auto s = snapshot();
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2);
        oss << "{"
            << "\"uptime_sec\":" << s.uptime_sec << ","
            << "\"total_requests\":" << s.total_requests << ","
            << "\"in_flight\":" << s.in_flight << ","
            << "\"avg_rps\":" << s.avg_rps << ","
            << "\"status\":{"
            << "\"2xx\":" << s.status_2xx << ","
            << "\"3xx\":" << s.status_3xx << ","
            << "\"4xx\":" << s.status_4xx << ","
            << "\"5xx\":" << s.status_5xx
            << "},"
            << "\"latency_us\":{"
            << "\"p50\":" << s.latency_p50_us << ","
            << "\"p95\":" << s.latency_p95_us << ","
            << "\"p99\":" << s.latency_p99_us << ","
            << "\"max\":" << s.latency_max_us
            << "}"
            << "}";
        return oss.str();
    }

    [[nodiscard]] std::string to_prometheus() const {
        auto s = snapshot();
        std::ostringstream oss;
        oss << "# TYPE goforge_http_requests_total counter\n"
            << "goforge_http_requests_total " << s.total_requests << "\n"
            << "# TYPE goforge_http_in_flight gauge\n"
            << "goforge_http_in_flight " << s.in_flight << "\n"
            << "# TYPE goforge_http_responses_by_class_total counter\n"
            << "goforge_http_responses_by_class_total{class=\"2xx\"} " << s.status_2xx << "\n"
            << "goforge_http_responses_by_class_total{class=\"3xx\"} " << s.status_3xx << "\n"
            << "goforge_http_responses_by_class_total{class=\"4xx\"} " << s.status_4xx << "\n"
            << "goforge_http_responses_by_class_total{class=\"5xx\"} " << s.status_5xx << "\n"
            << "# TYPE goforge_http_latency_microseconds summary\n"
            << "goforge_http_latency_microseconds{quantile=\"0.50\"} " << s.latency_p50_us << "\n"
            << "goforge_http_latency_microseconds{quantile=\"0.95\"} " << s.latency_p95_us << "\n"
            << "goforge_http_latency_microseconds{quantile=\"0.99\"} " << s.latency_p99_us << "\n";
        return oss.str();
    }

    /// Returns a Onion-model middleware recording every HTTP request's status and latency.
    [[nodiscard]] web::HandlerFunc middleware() {
        return [this](web::HttpContext& c) {
            in_flight_.fetch_add(1, std::memory_order_relaxed);
            auto t0 = std::chrono::steady_clock::now();
            bool recorded = false;
            GORUN_DEFER {
                in_flight_.fetch_sub(1, std::memory_order_relaxed);
                if (!recorded) {
                    auto dt = static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - t0
                        ).count()
                    );
                    record(500, dt);
                }
            };
            c.next();
            auto dt = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - t0
                ).count()
            );
            record(c.response().status, dt);
            recorded = true;
        };
    }
};

struct HealthCheckResult {
    bool healthy{true};
    std::string detail{"ok"};
};

/**
 * @class HealthRegistry
 * @brief Kubernetes-style liveness (`/healthz`), readiness (`/readyz`), and `/metrics` endpoint mount.
 */
class HealthRegistry {
    struct CheckEntry {
        std::string name;
        std::function<HealthCheckResult()> fn;
    };

    gorun::Mutex mtx_;
    std::vector<CheckEntry> checks_;

public:
    HealthRegistry() = default;

    void add_check(std::string name, std::function<HealthCheckResult()> check_fn) {
        std::lock_guard<gorun::Mutex> lk(mtx_);
        checks_.push_back(CheckEntry{std::move(name), std::move(check_fn)});
    }

    /// Evaluates all readiness checks and returns `{all_healthy, json_body}`.
    [[nodiscard]] std::pair<bool, std::string> evaluate_readiness() {
        std::vector<CheckEntry> snapshot;
        {
            std::lock_guard<gorun::Mutex> lk(mtx_);
            snapshot = checks_;
        }

        bool all_ok = true;
        std::string checks_json = "{";
        for (std::size_t i = 0; i < snapshot.size(); ++i) {
            HealthCheckResult r;
            try {
                r = snapshot[i].fn ? snapshot[i].fn() : HealthCheckResult{true, "ok"};
            } catch (const std::exception& ex) {
                r = HealthCheckResult{false, ex.what()};
            } catch (...) {
                r = HealthCheckResult{false, "unknown error"};
            }
            if (!r.healthy) all_ok = false;
            if (i > 0) checks_json.push_back(',');
            detail::append_json_escaped(checks_json, snapshot[i].name);
            checks_json += ":{\"healthy\":";
            checks_json += (r.healthy ? "true" : "false");
            checks_json += ",\"detail\":";
            detail::append_json_escaped(checks_json, r.detail);
            checks_json.push_back('}');
        }
        checks_json.push_back('}');

        std::string body = std::string("{\"status\":\"") + (all_ok ? "ready" : "degraded") +
                           "\",\"checks\":" + checks_json + "}";
        return {all_ok, std::move(body)};
    }

    /// Mounts `/healthz`, `/readyz`, and `/metrics` onto a `goforge::web::Router`.
    void mount(web::Router& router, MetricsRegistry& metrics) {
        router.get("/healthz", [](web::HttpContext& c) {
            c.json(200, H{{"status", "alive"}});
        });

        router.get("/readyz", [this](web::HttpContext& c) {
            auto [ok, body] = evaluate_readiness();
            c.json_raw(ok ? 200 : 503, std::move(body));
        });

        router.get("/metrics", [&metrics](web::HttpContext& c) {
            if (c.query_or("format") == "prometheus") {
                c.text(200, metrics.to_prometheus());
            } else {
                c.json_raw(200, metrics.to_json());
            }
        });
    }
};

} // namespace goforge::obs
// ---- end goforge/obs/metrics.hpp ----

#if !defined(GORUN_DISABLE_NET)
// ---- begin goforge/http/http_server.hpp ----

/**
 * @file http_server.hpp
 * @brief Non-blocking HTTP/1.1 server built 100% natively on `gorun` M:N green threads and
 *        `gorun::net` (Windows IOCP / Linux epoll / macOS kqueue) — zero Asio dependency.
 *
 * Architecture:
 * - Zero external networking dependencies: uses `gorun::net::TcpListener` & `TcpStream` directly.
 * - 1 accepted TCP connection = 1 `gorun` green routine (`gorun::go(config_.connection_stack_size, ...)`).
 * - HTTP/1.1 Keep-Alive reuse with zero-timer synchronous fast-path I/O, `gorun::Semaphore` concurrency cap,
 *   exception isolation (`500`), and graceful shutdown draining via `TcpStream::cancel_handle()` + `goforge::Lifecycle`.
 */

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gorun/gorun.hpp"



namespace goforge::http {

/**
 * @struct HttpServerConfig
 * @brief Configuration for `goforge::http::HttpServer`.
 */
struct HttpServerConfig {
    std::string host{"127.0.0.1"};
    std::uint16_t port{8080}; ///< Use `0` to bind an OS-assigned ephemeral port
    std::size_t io_threads{2}; ///< Informational hint (managed automatically by `gorun::net` poller)
    std::size_t max_connections{10000};
    std::chrono::milliseconds read_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds write_timeout{std::chrono::seconds(15)};
    std::size_t max_header_bytes{16 * 1024};
    std::size_t max_body_bytes{4 * 1024 * 1024};
    gorun::StackSize connection_stack_size{gorun::StackSize::Default};
};

using HttpHandler = std::function<HttpResponse(const HttpRequest&, gorun::Context)>;

/**
 * @class HttpServer
 * @brief High-concurrency non-blocking HTTP/1.1 server powered purely by `gorun` M:N green threads & `gorun::net`.
 */
class HttpServer {
    HttpServerConfig config_;
    HttpHandler handler_;

    std::unique_ptr<gorun::net::TcpListener> listener_;
    gorun::Semaphore conn_sem_;

    gorun::Context server_ctx_;
    gorun::CancelFunc server_cancel_;
    gorun::WaitGroup active_conns_wg_;

    std::mutex active_sockets_mtx_;
    std::unordered_map<std::uint64_t, std::weak_ptr<gorun::net::detail::CancelState>> active_sockets_;
    std::atomic<std::uint64_t> next_conn_id_{1};

    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<std::uint64_t> total_requests_{0};
    std::atomic<std::uint64_t> active_connections_{0};

    void handle_connection(gorun::net::TcpStream sock, std::uint64_t conn_id) {
        GORUN_DEFER {
            sock.close();
            {
                std::lock_guard<std::mutex> lk(active_sockets_mtx_);
                active_sockets_.erase(conn_id);
            }
            active_connections_.fetch_sub(1, std::memory_order_relaxed);
            conn_sem_.release();
            active_conns_wg_.done();
        };

        const std::string peer = sock.peer_address();
        std::string recv_buf;
        recv_buf.reserve(4096);
        char chunk[4096];

        while (!stopping_.load(std::memory_order_acquire)) {
            // 1. Read until complete HTTP headers arrive (zero-timer fast-path via gorun::net!)
            ParseHeaderResult parsed{};
            bool read_failed = false;

            for (;;) {
                parsed = parse_http_headers(recv_buf, config_.max_header_bytes, config_.max_body_bytes);
                if (parsed.status != ParseStatus::Incomplete) {
                    break;
                }

                auto r = sock.read(chunk, sizeof(chunk), config_.read_timeout);
                if (!r.ok() || r.eof()) {
                    read_failed = true;
                    break;
                }
                recv_buf.append(chunk, static_cast<std::size_t>(r.bytes));
            }

            if (read_failed) {
                break;
            }

            if (parsed.status == ParseStatus::BadRequest) {
                auto wire = HttpResponse::text(400, "Bad Request\n").serialize(false);
                (void)sock.write_all(wire, config_.write_timeout);
                break;
            }
            if (parsed.status == ParseStatus::HeadersTooLarge) {
                auto wire = HttpResponse::text(431, "Request Header Fields Too Large\n").serialize(false);
                (void)sock.write_all(wire, config_.write_timeout);
                break;
            }
            if (parsed.status == ParseStatus::PayloadTooLarge) {
                auto wire = HttpResponse::text(413, "Payload Too Large\n").serialize(false);
                (void)sock.write_all(wire, config_.write_timeout);
                break;
            }

            // 2. Read remaining body bytes if Content-Length > 0
            const std::size_t total_msg_size = parsed.header_end_pos + parsed.content_length;
            while (recv_buf.size() < total_msg_size) {
                auto r = sock.read(chunk, sizeof(chunk), config_.read_timeout);
                if (!r.ok() || r.eof()) {
                    read_failed = true;
                    break;
                }
                recv_buf.append(chunk, static_cast<std::size_t>(r.bytes));
            }
            if (read_failed) {
                break;
            }

            HttpRequest req = std::move(parsed.request);
            req.remote_addr = peer;
            if (parsed.content_length > 0) {
                req.body.assign(recv_buf.data() + parsed.header_end_pos, parsed.content_length);
            }
            recv_buf.erase(0, total_msg_size);

            const bool keep_alive = req.keep_alive() && !stopping_.load(std::memory_order_acquire);
            total_requests_.fetch_add(1, std::memory_order_relaxed);

            // 3. Execute request handler inside this green routine with exception isolation
            HttpResponse resp;
            try {
                if (handler_) {
                    resp = handler_(req, server_ctx_);
                } else {
                    resp = HttpResponse::text(404, "Not Found\n");
                }
            } catch (const std::exception& ex) {
                resp = HttpResponse::error(500, "internal_server_error", ex.what());
            } catch (...) {
                resp = HttpResponse::error(500, "internal_server_error");
            }

            // 4. Write serialized HTTP/1.1 response (streaming / SSE or buffered fast path)
            if (resp.stream_fn) {
                std::string head = resp.serialize_headers_only();
                auto wr = sock.write_all(head, config_.write_timeout);
                if (wr.ok() && static_cast<std::size_t>(wr.bytes) == head.size()) {
                    StreamWriter writer([&](std::string_view chunk) -> bool {
                        if (stopping_.load(std::memory_order_acquire) || server_ctx_.is_canceled()) {
                            return false;
                        }
                        auto r = sock.write_all(chunk, config_.write_timeout);
                        return r.ok() && static_cast<std::size_t>(r.bytes) == chunk.size();
                    });
                    try {
                        resp.stream_fn(writer, server_ctx_);
                    } catch (...) {
                    }
                }
                break;
            }

            std::string wire = resp.serialize(keep_alive);
            auto wr = sock.write_all(wire, config_.write_timeout);
            if (!wr.ok() || static_cast<std::size_t>(wr.bytes) != wire.size()) {
                break;
            }

            if (!keep_alive) {
                break;
            }
        }
    }

public:
    explicit HttpServer(HttpServerConfig cfg, HttpHandler handler = nullptr)
        : config_(std::move(cfg))
        , handler_(std::move(handler))
        , conn_sem_(static_cast<std::ptrdiff_t>(config_.max_connections > 0 ? config_.max_connections : 1024)) {}

    ~HttpServer() {
        stop();
    }

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    void set_handler(HttpHandler handler) {
        handler_ = std::move(handler);
    }

    /// Binds the native `gorun::net::TcpListener` and spawns the non-blocking accept green routine.
    void start() {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }
        stopping_.store(false, std::memory_order_release);

        auto [ctx, cancel] = gorun::with_cancel(gorun::background());
        server_ctx_ = std::move(ctx);
        server_cancel_ = std::move(cancel);

        try {
            listener_ = std::make_unique<gorun::net::TcpListener>(
                gorun::net::TcpListener::bind(config_.host, config_.port)
            );
        } catch (...) {
            running_.store(false, std::memory_order_release);
            listener_.reset();
            throw;
        }

        // Spawn lightweight accept loop green routine (parks on IOCP / epoll / kqueue)
        active_conns_wg_.add(1);
        gorun::go(gorun::StackSize::Compact, [this]() {
            GORUN_DEFER { active_conns_wg_.done(); };
            while (!stopping_.load(std::memory_order_acquire)) {
                auto peer_opt = listener_->accept(server_ctx_);
                if (!peer_opt) {
                    if (stopping_.load(std::memory_order_acquire) || server_ctx_.is_canceled()) {
                        break;
                    }
                    continue;
                }

                gorun::net::TcpStream peer_sock = std::move(*peer_opt);
                if (stopping_.load(std::memory_order_acquire)) {
                    peer_sock.close();
                    break;
                }

                if (!conn_sem_.try_acquire()) {
                    peer_sock.close();
                    continue;
                }

                const std::uint64_t conn_id = next_conn_id_.fetch_add(1, std::memory_order_relaxed);
                {
                    std::lock_guard<std::mutex> lk(active_sockets_mtx_);
                    active_sockets_.emplace(conn_id, peer_sock.cancel_handle());
                }

                active_connections_.fetch_add(1, std::memory_order_relaxed);
                active_conns_wg_.add(1);

                gorun::go(config_.connection_stack_size, [this, s = std::move(peer_sock), conn_id]() mutable {
                    handle_connection(std::move(s), conn_id);
                });
            }
        });
    }

    /// Gracefully stops accepting new connections, wakes idle Keep-Alive readers, and awaits in-flight requests.
    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
            return;
        }

        stopping_.store(true, std::memory_order_release);
        if (server_cancel_) {
            server_cancel_();
        }
        if (listener_) {
            listener_->close();
        }

        // Cancel all idle/waiting sockets cleanly via their thread-safe CancelState handles
        {
            std::vector<std::shared_ptr<gorun::net::detail::CancelState>> to_cancel;
            {
                std::lock_guard<std::mutex> lk(active_sockets_mtx_);
                to_cancel.reserve(active_sockets_.size());
                for (auto& [_, weak_st] : active_sockets_) {
                    if (auto st = weak_st.lock()) {
                        to_cancel.push_back(std::move(st));
                    }
                }
            }
            for (auto& st : to_cancel) {
                st->cancel_io();
            }
        }

        active_conns_wg_.wait();
        listener_.reset();
    }

    /// Registers `start()` / `stop()` hooks on a `goforge::Lifecycle` for Modular App integration.
    void attach_lifecycle(Lifecycle& lc, std::string hook_name = "http-server") {
        lc.append({
            .name = std::move(hook_name),
            .on_start = [this](gorun::Context) { start(); },
            .on_stop = [this](gorun::Context) { stop(); }
        });
    }

    [[nodiscard]] std::uint16_t port() const noexcept {
        return listener_ ? listener_->local_port() : config_.port;
    }

    [[nodiscard]] std::uint64_t total_requests() const noexcept {
        return total_requests_.load(std::memory_order_relaxed);
    }

    [[nodiscard]] std::uint64_t active_connections() const noexcept {
        return active_connections_.load(std::memory_order_relaxed);
    }
};

} // namespace goforge::http
// ---- end goforge/http/http_server.hpp ----
// ---- begin goforge/http/http_client.hpp ----

/**
 * @file http_client.hpp
 * @brief Native non-blocking HTTP/1.1 client built directly on `gorun::net::TcpStream`
 *        (Windows IOCP / Linux epoll / macOS kqueue — zero Asio, zero libcurl).
 *        Supports `Content-Length`, `Transfer-Encoding: chunked`, DNS resolution, and
 *        cooperative `gorun::Context` timeouts.
 */

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#endif



#include "gorun/gorun.hpp"

namespace goforge::http {

struct ParsedUrl {
    std::string scheme{"http"};
    std::string host{};
    std::uint16_t port{80};
    std::string target{"/"};
};

/**
 * @brief Parses an `http://host[:port][/path[?query]]` URL.
 */
[[nodiscard]] inline std::optional<ParsedUrl> parse_http_url(std::string_view url) {
    ParsedUrl out;
    if (url.starts_with("http://")) {
        out.scheme = "http";
        out.port = 80;
        url.remove_prefix(7);
    } else if (url.starts_with("https://")) {
        out.scheme = "https";
        out.port = 443;
        url.remove_prefix(8);
    } else {
        return std::nullopt;
    }

    auto slash = url.find('/');
    std::string_view authority = (slash == std::string_view::npos) ? url : url.substr(0, slash);
    out.target = (slash == std::string_view::npos) ? "/" : std::string(url.substr(slash));
    if (authority.empty()) return std::nullopt;

    auto colon = authority.rfind(':');
    if (colon != std::string_view::npos) {
        out.host = std::string(authority.substr(0, colon));
        std::string_view port_sv = authority.substr(colon + 1);
        std::uint16_t p = 0;
        auto [ptr, ec] = std::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), p);
        if (ec != std::errc{} || ptr != port_sv.data() + port_sv.size() || p == 0) return std::nullopt;
        out.port = p;
    } else {
        out.host = std::string(authority);
    }
    if (out.host.empty()) return std::nullopt;
    return out;
}

struct HttpClientConfig {
    std::chrono::milliseconds connect_timeout{std::chrono::seconds(5)};
    std::chrono::milliseconds read_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds write_timeout{std::chrono::seconds(15)};
    std::size_t max_header_bytes{32 * 1024};
    std::size_t max_body_bytes{16 * 1024 * 1024};
    std::string user_agent{"goforge-http-client/0.8"};
};

struct ClientRequest {
    std::string method{"GET"};
    std::string url{};
    HeaderMap headers{};
    std::string body{};
};

struct ClientResponse {
    int status{0};
    std::string status_text{};
    HeaderMap headers{};
    std::string body{};

    [[nodiscard]] bool ok() const noexcept { return status >= 200 && status < 300; }
    [[nodiscard]] Json json() const { return Json::parse(body); }
};

namespace client_detail {

inline std::string resolve_ipv4(std::string_view host) {
    if (host == "localhost") return "127.0.0.1";
    in_addr addr{};
    std::string host_str(host);
    if (::inet_pton(AF_INET, host_str.c_str(), &addr) == 1) {
        return host_str;
    }
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (::getaddrinfo(host_str.c_str(), nullptr, &hints, &res) == 0 && res != nullptr) {
        char ip[INET_ADDRSTRLEN]{};
        auto* sin = reinterpret_cast<sockaddr_in*>(res->ai_addr);
        const char* p = ::inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
        ::freeaddrinfo(res);
        if (p) return std::string(p);
    }
    throw std::runtime_error("HttpClient: failed to resolve IPv4 host '" + host_str + "'");
}

inline std::optional<std::string> decode_chunked_body(std::string_view raw, bool& complete) {
    complete = false;
    std::string decoded;
    std::size_t pos = 0;
    while (pos < raw.size()) {
        auto crlf = raw.find("\r\n", pos);
        if (crlf == std::string_view::npos) return std::nullopt;
        std::string_view size_sv = raw.substr(pos, crlf - pos);
        if (auto semi = size_sv.find(';'); semi != std::string_view::npos) {
            size_sv = size_sv.substr(0, semi);
        }
        size_sv = detail::trim_ows(size_sv);
        std::size_t chunk_len = 0;
        auto [ptr, ec] = std::from_chars(size_sv.data(), size_sv.data() + size_sv.size(), chunk_len, 16);
        if (ec != std::errc{} || ptr != size_sv.data() + size_sv.size()) {
            throw std::runtime_error("HttpClient: malformed chunked encoding size");
        }
        pos = crlf + 2;
        if (chunk_len == 0) {
            if (pos + 2 <= raw.size() && raw.substr(pos, 2) == "\r\n") {
                complete = true;
                return decoded;
            }
            // Wait for trailing CRLF after 0-length chunk
            return std::nullopt;
        }
        if (pos + chunk_len + 2 > raw.size()) return std::nullopt;
        decoded.append(raw.data() + pos, chunk_len);
        pos += chunk_len + 2;
    }
    return std::nullopt;
}

} // namespace client_detail

/**
 * @class HttpClient
 * @brief Native fiber-friendly HTTP/1.1 client running directly on `gorun::net::TcpStream`.
 */
class HttpClient {
    HttpClientConfig cfg_;

public:
    explicit HttpClient(HttpClientConfig cfg = {}) : cfg_(std::move(cfg)) {}

    [[nodiscard]] ClientResponse send(const ClientRequest& req,
                                      gorun::Context ctx = gorun::background()) const {
        auto parsed = parse_http_url(req.url);
        if (!parsed) {
            throw std::invalid_argument("HttpClient: invalid URL: " + req.url);
        }
        if (parsed->scheme != "http") {
            throw std::invalid_argument("HttpClient: only plain http:// is supported natively (use TLS proxy for https://)");
        }

        const std::string ip = client_detail::resolve_ipv4(parsed->host);
        auto [conn_ctx, cancel_conn] = gorun::with_timeout(ctx, cfg_.connect_timeout);
        GORUN_DEFER { cancel_conn(); };

        gorun::net::TcpStream sock = gorun::net::TcpStream::connect(ip, parsed->port, conn_ctx);
        GORUN_DEFER { sock.close(); };

        // 1. Serialize HTTP/1.1 request
        std::string wire;
        wire.reserve(256 + req.body.size());
        wire += req.method;
        wire += ' ';
        wire += parsed->target;
        wire += " HTTP/1.1\r\n";

        bool has_host = false, has_cl = false, has_conn = false, has_ua = false;
        req.headers.for_each([&](const std::string& k, const std::string& v) {
            auto low = detail::to_lower_ascii(k);
            if (low == "host") has_host = true;
            if (low == "content-length") has_cl = true;
            if (low == "connection") has_conn = true;
            if (low == "user-agent") has_ua = true;
            wire += k; wire += ": "; wire += v; wire += "\r\n";
        });
        if (!has_host) {
            wire += "Host: ";
            wire += parsed->host;
            if (parsed->port != 80) { wire += ':'; wire += std::to_string(parsed->port); }
            wire += "\r\n";
        }
        if (!has_ua && !cfg_.user_agent.empty()) {
            wire += "User-Agent: "; wire += cfg_.user_agent; wire += "\r\n";
        }
        if (!has_cl && (!req.body.empty() || req.method == "POST" || req.method == "PUT" || req.method == "PATCH")) {
            wire += "Content-Length: "; wire += std::to_string(req.body.size()); wire += "\r\n";
        }
        if (!has_conn) {
            wire += "Connection: close\r\n";
        }
        wire += "\r\n";
        wire += req.body;

        auto wr = sock.write_all(wire, cfg_.write_timeout);
        if (!wr.ok() || static_cast<std::size_t>(wr.bytes) != wire.size()) {
            throw std::runtime_error("HttpClient: failed to write HTTP request");
        }

        // 2. Read response headers
        std::string buf;
        buf.reserve(4096);
        char chunk[4096];
        std::size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            auto r = sock.read(chunk, sizeof(chunk), cfg_.read_timeout);
            if (!r.ok() || r.bytes <= 0) {
                throw std::runtime_error("HttpClient: connection closed before response headers completed");
            }
            buf.append(chunk, static_cast<std::size_t>(r.bytes));
            header_end = buf.find("\r\n\r\n");
            if (header_end == std::string::npos && buf.size() > cfg_.max_header_bytes) {
                throw std::runtime_error("HttpClient: response headers exceed max_header_bytes");
            }
        }

        // 3. Parse status line & headers
        ClientResponse resp;
        std::string_view hdr_block(buf.data(), header_end);
        auto first_nl = hdr_block.find("\r\n");
        std::string_view status_line = (first_nl == std::string_view::npos) ? hdr_block : hdr_block.substr(0, first_nl);

        auto sp1 = status_line.find(' ');
        if (sp1 == std::string_view::npos) throw std::runtime_error("HttpClient: malformed HTTP status line");
        auto sp2 = status_line.find(' ', sp1 + 1);
        std::string_view code_sv = (sp2 == std::string_view::npos)
            ? status_line.substr(sp1 + 1)
            : status_line.substr(sp1 + 1, sp2 - sp1 - 1);
        auto [cptr, cec] = std::from_chars(code_sv.data(), code_sv.data() + code_sv.size(), resp.status);
        if (cec != std::errc{} || cptr != code_sv.data() + code_sv.size()) {
            throw std::runtime_error("HttpClient: invalid HTTP status code");
        }
        if (sp2 != std::string_view::npos) resp.status_text = std::string(status_line.substr(sp2 + 1));

        std::optional<std::size_t> content_length;
        bool is_chunked = false;

        if (first_nl != std::string_view::npos) {
            std::size_t pos = first_nl + 2;
            while (pos < hdr_block.size()) {
                auto nl = hdr_block.find("\r\n", pos);
                std::string_view line = (nl == std::string_view::npos) ? hdr_block.substr(pos) : hdr_block.substr(pos, nl - pos);
                pos = (nl == std::string_view::npos) ? hdr_block.size() : nl + 2;
                auto colon = line.find(':');
                if (colon == std::string_view::npos) continue;
                auto k = detail::trim_ows(line.substr(0, colon));
                auto v = detail::trim_ows(line.substr(colon + 1));
                resp.headers.set(k, std::string(v));
                auto low = detail::to_lower_ascii(k);
                if (low == "content-length") {
                    std::size_t cl = 0;
                    auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), cl);
                    if (ec == std::errc{} && p == v.data() + v.size()) content_length = cl;
                } else if (low == "transfer-encoding" && detail::to_lower_ascii(v).find("chunked") != std::string::npos) {
                    is_chunked = true;
                }
            }
        }

        // 4. Read body (Content-Length / chunked / read-until-EOF)
        std::string body_raw = buf.substr(header_end + 4);
        if (resp.status == 204 || resp.status == 304 || req.method == "HEAD") {
            resp.body.clear();
            return resp;
        }

        if (is_chunked) {
            bool done = false;
            while (!done) {
                if (auto dec = client_detail::decode_chunked_body(body_raw, done); done && dec) {
                    resp.body = std::move(*dec);
                    return resp;
                }
                if (body_raw.size() > cfg_.max_body_bytes) {
                    throw std::runtime_error("HttpClient: chunked response exceeds max_body_bytes");
                }
                auto r = sock.read(chunk, sizeof(chunk), cfg_.read_timeout);
                if (!r.ok() || r.bytes <= 0) break;
                body_raw.append(chunk, static_cast<std::size_t>(r.bytes));
            }
            throw std::runtime_error("HttpClient: truncated chunked response");
        }

        if (content_length) {
            if (*content_length > cfg_.max_body_bytes) {
                throw std::runtime_error("HttpClient: response exceeds max_body_bytes");
            }
            while (body_raw.size() < *content_length) {
                auto r = sock.read(chunk, sizeof(chunk), cfg_.read_timeout);
                if (!r.ok() || r.bytes <= 0) break;
                body_raw.append(chunk, static_cast<std::size_t>(r.bytes));
            }
            if (body_raw.size() > *content_length) body_raw.resize(*content_length);
            resp.body = std::move(body_raw);
            return resp;
        }

        // Connection: close read-until-EOF (also works cleanly for SSE capture!)
        while (body_raw.size() <= cfg_.max_body_bytes) {
            auto r = sock.read(chunk, sizeof(chunk), cfg_.read_timeout);
            if (!r.ok() || r.bytes <= 0) break;
            body_raw.append(chunk, static_cast<std::size_t>(r.bytes));
        }
        resp.body = std::move(body_raw);
        return resp;
    }

    [[nodiscard]] ClientResponse get(std::string url,
                                     HeaderMap headers = {},
                                     gorun::Context ctx = gorun::background()) const {
        return send(ClientRequest{.method = "GET", .url = std::move(url), .headers = std::move(headers)}, std::move(ctx));
    }

    [[nodiscard]] ClientResponse post(std::string url,
                                      std::string body,
                                      std::string content_type = "application/json; charset=utf-8",
                                      HeaderMap headers = {},
                                      gorun::Context ctx = gorun::background()) const {
        if (!content_type.empty() && !headers.contains("Content-Type")) {
            headers.set("Content-Type", std::move(content_type));
        }
        return send(ClientRequest{.method = "POST", .url = std::move(url), .headers = std::move(headers), .body = std::move(body)}, std::move(ctx));
    }

    [[nodiscard]] ClientResponse post_json(std::string url,
                                           const Json& payload,
                                           HeaderMap headers = {},
                                           gorun::Context ctx = gorun::background()) const {
        return post(std::move(url), payload.dump(), "application/json; charset=utf-8", std::move(headers), std::move(ctx));
    }

    [[nodiscard]] ClientResponse put_json(std::string url,
                                          const Json& payload,
                                          HeaderMap headers = {},
                                          gorun::Context ctx = gorun::background()) const {
        headers.set("Content-Type", "application/json; charset=utf-8");
        return send(ClientRequest{.method = "PUT", .url = std::move(url), .headers = std::move(headers), .body = payload.dump()}, std::move(ctx));
    }

    [[nodiscard]] ClientResponse del(std::string url,
                                     HeaderMap headers = {},
                                     gorun::Context ctx = gorun::background()) const {
        return send(ClientRequest{.method = "DELETE", .url = std::move(url), .headers = std::move(headers)}, std::move(ctx));
    }
};

} // namespace goforge::http
// ---- end goforge/http/http_client.hpp ----
#endif

// ---- begin goforge/web_app.hpp ----

/**
 * @file web_app.hpp
 * @brief Lightweight, zero-boilerplate `WebApp` facade over `AppBuilder`, `Router`, `Lifecycle`,
 *        Observability, and `HttpServer`, with fluent route groups and zero-lambda `ControllerGroup`.
 */

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>















#if !defined(GORUN_DISABLE_NET)

#endif

namespace goforge {

/**
 * @struct WebAppConfig
 * @brief Unified configuration for `goforge::WebApp` (HTTP server + App lifecycle + BlockingPool).
 */
struct WebAppConfig {
    std::string host{"127.0.0.1"};
    std::uint16_t port{8080};
    std::size_t io_threads{2};
    std::size_t max_connections{10000};
    std::size_t blocking_pool_threads{4};
    std::chrono::milliseconds read_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds write_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds start_timeout{std::chrono::seconds(15)};
    std::chrono::milliseconds stop_timeout{std::chrono::seconds(15)};
};

class WebApp;

/**
 * @class ControllerGroup
 * @brief Zero-lambda fluent route binder for a DI-managed controller class `Controller`.
 *
 * Example:
 * ```cpp
 * app.controller<UserController, IUserRepo>("/api/v1/users")
 *    .post("", &UserController::create)
 *    .get("/:id", &UserController::get_by_id);
 * ```
 */
template <typename Controller>
class ControllerGroup {
    web::RouteGroup group_;

public:
    explicit ControllerGroup(web::RouteGroup group) : group_(std::move(group)) {}

    ControllerGroup& use(web::HandlerFunc mw) {
        group_.use(std::move(mw));
        return *this;
    }

    ControllerGroup& timeout(std::chrono::milliseconds dur) {
        group_.use(web::middleware::timeout(dur));
        return *this;
    }

    ControllerGroup& rate_limit(std::size_t max_concurrent) {
        group_.use(web::middleware::rate_limit(max_concurrent));
        return *this;
    }

    template <typename MethodPtr>
        requires std::is_member_function_pointer_v<std::decay_t<MethodPtr>>
    ControllerGroup& handle(std::string_view method, std::string_view path, MethodPtr fn) {
        using Traits = detail::FunctionTraits<std::decay_t<MethodPtr>>;
        static_assert(
            std::is_base_of_v<typename Traits::class_type, Controller>,
            "Member function pointer must belong to this Controller class."
        );
        group_.handle(method, path, fn);
        return *this;
    }

    template <typename MethodPtr>
    ControllerGroup& get(std::string_view path, MethodPtr fn) { return handle("GET", path, fn); }

    template <typename MethodPtr>
    ControllerGroup& post(std::string_view path, MethodPtr fn) { return handle("POST", path, fn); }

    template <typename MethodPtr>
    ControllerGroup& put(std::string_view path, MethodPtr fn) { return handle("PUT", path, fn); }

    template <typename MethodPtr>
    ControllerGroup& del(std::string_view path, MethodPtr fn) { return handle("DELETE", path, fn); }

    template <typename MethodPtr>
    ControllerGroup& patch(std::string_view path, MethodPtr fn) { return handle("PATCH", path, fn); }
};

/**
 * @class WebGroup
 * @brief Fluent wrapper over `web::RouteGroup` adding middleware shortcuts and nested `.controller<C>()`.
 */
class WebGroup {
    std::shared_ptr<void> app_state_;
    WebApp* app_owner_{nullptr};
    web::RouteGroup group_;

    friend class WebApp;
    WebGroup(std::shared_ptr<void> app_state, WebApp* owner, web::RouteGroup group)
        : app_state_(std::move(app_state)), app_owner_(owner), group_(std::move(group)) {}

public:
    WebGroup& use(web::HandlerFunc mw) {
        group_.use(std::move(mw));
        return *this;
    }

    WebGroup& timeout(std::chrono::milliseconds dur) {
        group_.use(web::middleware::timeout(dur));
        return *this;
    }

    WebGroup& rate_limit(std::size_t max_concurrent) {
        group_.use(web::middleware::rate_limit(max_concurrent));
        return *this;
    }

    template <typename Validator>
    WebGroup& bearer_auth(Validator&& validator) {
        group_.use(web::middleware::bearer_auth(std::forward<Validator>(validator)));
        return *this;
    }

    [[nodiscard]] WebGroup group(std::string_view sub_prefix) {
        return WebGroup(app_state_, app_owner_, group_.group(sub_prefix));
    }

    template <typename Controller, typename... Deps>
    [[nodiscard]] ControllerGroup<Controller> controller(std::string_view sub_prefix = "");

    template <typename Fn>
    WebGroup& handle(std::string_view method, std::string_view path, Fn&& fn) {
        group_.handle(method, path, std::forward<Fn>(fn));
        return *this;
    }

    template <typename Fn>
    WebGroup& get(std::string_view path, Fn&& fn) { return handle("GET", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebGroup& post(std::string_view path, Fn&& fn) { return handle("POST", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebGroup& put(std::string_view path, Fn&& fn) { return handle("PUT", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebGroup& del(std::string_view path, Fn&& fn) { return handle("DELETE", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebGroup& patch(std::string_view path, Fn&& fn) { return handle("PATCH", path, std::forward<Fn>(fn)); }
};

/**
 * @class WebApp
 * @brief Lightweight ergonomic application handle unifying DI, Router, Observability,
 *        and `HttpServer` in ~10 lines of C++20. Uses shared handle semantics so fluent chaining
 *        like `auto app = WebApp::create({.port = 8080}).singleton<...>().use_defaults();` works seamlessly.
 */
class WebApp {
    struct State {
        WebAppConfig config;
        AppBuilder builder;
        std::shared_ptr<web::Router> router;
        std::shared_ptr<openapi::OpenApiBuilder> openapi_builder;
        std::shared_ptr<blade::BladeEngine> blade_engine;
        std::shared_ptr<live::LiveEngine> live_engine;
        std::shared_ptr<bus::EventBus> event_bus;
        std::shared_ptr<cache::JsonCache> json_cache;
        std::shared_ptr<sched::Scheduler> scheduler;
        std::shared_ptr<obs::StructuredLogger> logger;
        std::shared_ptr<obs::MetricsRegistry> metrics;
        std::shared_ptr<obs::HealthRegistry> health;
        std::unique_ptr<App> app;
        bool defaults_applied{false};
        bool live_runtime_mounted{false};

        explicit State(WebAppConfig cfg)
            : config(std::move(cfg))
            , router(std::make_shared<web::Router>())
            , openapi_builder(std::make_shared<openapi::OpenApiBuilder>())
            , blade_engine(std::make_shared<blade::BladeEngine>())
            , live_engine(std::make_shared<live::LiveEngine>())
            , event_bus(std::make_shared<bus::EventBus>())
            , json_cache(std::make_shared<cache::JsonCache>())
            , scheduler(std::make_shared<sched::Scheduler>())
            , logger(std::make_shared<obs::StructuredLogger>())
            , metrics(std::make_shared<obs::MetricsRegistry>())
            , health(std::make_shared<obs::HealthRegistry>()) {}

        void ensure_live_mounted() {
            if (!live_runtime_mounted) {
                live_runtime_mounted = true;
                live_engine->mount_runtime(*router);
            }
        }

        void ensure_built() {
            if (app) return;

            builder.with_config(AppConfig{
                .start_timeout = config.start_timeout,
                .stop_timeout = config.stop_timeout,
                .blocking_pool_threads = config.blocking_pool_threads
            });

            builder.provide_instance(router);
            builder.provide_instance(blade_engine);
            builder.provide_instance(live_engine);
            builder.provide_instance(event_bus);
            builder.provide_instance(json_cache);
            builder.provide_instance(scheduler);
            builder.provide_instance(logger);
            builder.provide_instance(metrics);
            builder.provide_instance(health);

            builder.invoke([eb = event_bus, sc = scheduler](Lifecycle& lc) {
                eb->attach_lifecycle(lc, "event-bus");
                sc->attach_lifecycle(lc, "scheduler");
            });

#if !defined(GORUN_DISABLE_NET)
            http::HttpServerConfig srv_cfg;
            srv_cfg.host = config.host;
            srv_cfg.port = config.port;
            srv_cfg.io_threads = config.io_threads;
            srv_cfg.max_connections = config.max_connections;
            srv_cfg.read_timeout = config.read_timeout;
            srv_cfg.write_timeout = config.write_timeout;

            builder.provide_instance(srv_cfg);
            builder.provide([](const http::HttpServerConfig& cfg,
                               web::Router& r,
                               ServiceProvider& sp,
                               Lifecycle& lc) {
                auto srv = std::make_shared<http::HttpServer>(cfg, r.to_http_handler(&sp));
                srv->attach_lifecycle(lc, "http-server");
                return srv;
            });
            builder.invoke([](http::HttpServer&) {});
#endif

            app = builder.build();
        }
    };

    std::shared_ptr<State> state_;

    friend class WebGroup;

    template <typename Controller, typename... Deps>
    static void register_controller_in_state(State& st) {
        if constexpr (sizeof...(Deps) > 0) {
            st.builder.provide_scoped<Controller, Deps...>();
        } else if (!st.builder.services().template has<Controller>()) {
            static_assert(
                std::is_default_constructible_v<Controller>,
                "Controller with constructor dependencies must either be registered via "
                "app.scoped<MyController, Dep1, ...>() or app.controller<MyController, Dep1, ...>(prefix)."
            );
            st.builder.provide_scoped<Controller>();
        }
    }

public:
    explicit WebApp(WebAppConfig cfg = {})
        : state_(std::make_shared<State>(std::move(cfg))) {}

    WebApp(const WebApp&) = default;
    WebApp& operator=(const WebApp&) = default;
    WebApp(WebApp&&) noexcept = default;
    WebApp& operator=(WebApp&&) noexcept = default;

    /// Factory entry point: `auto app = goforge::WebApp::create({.port = 8080});`
    [[nodiscard]] static WebApp create(WebAppConfig cfg = {}) {
        return WebApp(std::move(cfg));
    }

    /**
     * @brief Builds a `WebApp` wired from a layered `goforge::Config` snapshot.
     *
     * Reads `http.{host,port,max_connections,read_timeout_ms,write_timeout_ms}`,
     * `app.{start_timeout_ms,stop_timeout_ms,blocking_pool_threads,log_level}`,
     * and `views.{dir,hot_reload}`, and registers `cfg` as a DI Singleton (`const Config&`).
     */
    [[nodiscard]] static WebApp from_config(const Config& cfg) {
        WebAppConfig wc;
        wc.host = cfg.get_string("http.host", wc.host);
        wc.port = static_cast<std::uint16_t>(cfg.get_int("http.port", wc.port));
        wc.max_connections = static_cast<std::size_t>(cfg.get_int("http.max_connections", static_cast<std::int64_t>(wc.max_connections)));
        wc.blocking_pool_threads = static_cast<std::size_t>(cfg.get_int("app.blocking_pool_threads", static_cast<std::int64_t>(wc.blocking_pool_threads)));
        wc.read_timeout  = std::chrono::milliseconds(cfg.get_int("http.read_timeout_ms", wc.read_timeout.count()));
        wc.write_timeout = std::chrono::milliseconds(cfg.get_int("http.write_timeout_ms", wc.write_timeout.count()));
        wc.start_timeout = std::chrono::milliseconds(cfg.get_int("app.start_timeout_ms", wc.start_timeout.count()));
        wc.stop_timeout  = std::chrono::milliseconds(cfg.get_int("app.stop_timeout_ms", wc.stop_timeout.count()));

        WebApp app(std::move(wc));
        app.instance(cfg);

        auto lvl = config_detail::to_lower_ascii(cfg.get_string("app.log_level", "info"));
        if (lvl == "debug")      app.logger().set_level(obs::LogLevel::Debug);
        else if (lvl == "warn")  app.logger().set_level(obs::LogLevel::Warn);
        else if (lvl == "error") app.logger().set_level(obs::LogLevel::Error);
        else                     app.logger().set_level(obs::LogLevel::Info);

        if (auto views_dir = cfg.get_string("views.dir"); !views_dir.empty()) {
            const bool hot = cfg.get_bool("views.hot_reload", cfg.is_development());
            app.templates().set_views_dir(views_dir, hot);
        }
        return app;
    }

    // ---- Concise DI Registration (auto-detects Interface -> Impl bindings!) ----

    template <typename T>
    WebApp& singleton() {
        state_->builder.provide_singleton<T>();
        return *this;
    }

    template <typename T1, typename T2, typename... Rest>
    WebApp& singleton() {
        if constexpr (!std::is_same_v<T1, T2> && std::is_base_of_v<T1, T2>) {
            state_->builder.provide_singleton_as<T1, T2, Rest...>();
        } else {
            state_->builder.provide_singleton<T1, T2, Rest...>();
        }
        return *this;
    }

    template <typename T>
    WebApp& scoped() {
        state_->builder.provide_scoped<T>();
        return *this;
    }

    template <typename T1, typename T2, typename... Rest>
    WebApp& scoped() {
        if constexpr (!std::is_same_v<T1, T2> && std::is_base_of_v<T1, T2>) {
            state_->builder.provide_scoped_as<T1, T2, Rest...>();
        } else {
            state_->builder.provide_scoped<T1, T2, Rest...>();
        }
        return *this;
    }

    template <typename T>
    WebApp& transient() {
        state_->builder.provide_transient<T>();
        return *this;
    }

    template <typename T1, typename T2, typename... Rest>
    WebApp& transient() {
        if constexpr (!std::is_same_v<T1, T2> && std::is_base_of_v<T1, T2>) {
            state_->builder.provide_transient_as<T1, T2, Rest...>();
        } else {
            state_->builder.provide_transient<T1, T2, Rest...>();
        }
        return *this;
    }

    template <typename Interface, typename Impl>
        requires std::is_base_of_v<Interface, Impl>
    WebApp& instance(std::shared_ptr<Impl> ptr) {
        state_->builder.services().template add_instance<Interface>(
            std::static_pointer_cast<Interface>(std::move(ptr))
        );
        return *this;
    }

    template <typename T>
    WebApp& instance(T&& value) {
        state_->builder.provide_instance(std::forward<T>(value));
        return *this;
    }

    template <typename Factory>
    WebApp& provide(Factory&& factory, Lifetime lifetime = Lifetime::Singleton) {
        state_->builder.provide(std::forward<Factory>(factory), lifetime);
        return *this;
    }

    template <typename Fn>
    WebApp& invoke(Fn&& fn) {
        state_->builder.invoke(std::forward<Fn>(fn));
        return *this;
    }

    // ---- Middleware & Built-in Observability ----

    WebApp& use(web::HandlerFunc mw) {
        state_->router->use(std::move(mw));
        return *this;
    }

    /// Installs metrics, panic recovery, JSON access logging, and mounts `/healthz`, `/readyz`, `/metrics`.
    WebApp& use_defaults(bool enable_access_log = true) {
        if (!state_->defaults_applied) {
            state_->defaults_applied = true;
            state_->router->use(state_->metrics->middleware());
            state_->router->use(web::middleware::recovery());
            if (enable_access_log) {
                state_->router->use(state_->logger->access_log_middleware());
            }
            state_->health->mount(*state_->router, *state_->metrics);
        }
        return *this;
    }

    WebApp& use_recovery() { return use(web::middleware::recovery()); }
    WebApp& use_metrics() { return use(state_->metrics->middleware()); }
    WebApp& use_access_log() { return use(state_->logger->access_log_middleware()); }
    WebApp& use_timeout(std::chrono::milliseconds dur) { return use(web::middleware::timeout(dur)); }
    WebApp& use_rate_limit(std::size_t max_concurrent) { return use(web::middleware::rate_limit(max_concurrent)); }
    WebApp& use_rate_limit_rps(web::middleware::RateLimitRpsConfig cfg = {}) { return use(web::middleware::rate_limit_rps(std::move(cfg))); }
    WebApp& use_cors(web::middleware::CorsConfig cfg = {}) { return use(web::middleware::cors(std::move(cfg))); }
    WebApp& use_security_headers(web::middleware::SecurityHeadersConfig cfg = {}) { return use(web::middleware::security_headers(std::move(cfg))); }
    WebApp& use_request_id(std::string header_name = "X-Request-Id") { return use(web::middleware::request_id(std::move(header_name))); }

    /// Mounts a safe static asset handler at `<prefix>/*filepath` with ETag (`304`) and path-traversal protection.
    WebApp& serve_static(std::string_view url_prefix,
                         std::filesystem::path root_dir,
                         std::string cache_control = "public, max-age=3600") {
        std::string route_pat(url_prefix);
        while (!route_pat.empty() && route_pat.back() == '/') route_pat.pop_back();
        if (route_pat.empty() || route_pat.front() != '/') route_pat.insert(route_pat.begin(), '/');
        route_pat += "/*filepath";
        web::StaticFilesConfig scfg;
        scfg.root_dir = std::move(root_dir);
        scfg.cache_control = std::move(cache_control);
        state_->router->get(route_pat, web::make_static_handler(std::move(scfg)));
        return *this;
    }

    // ---- Direct Routes, Groups & Controllers ----

    [[nodiscard]] WebGroup group(std::string_view prefix) {
        return WebGroup(state_, this, state_->router->group(prefix));
    }

    template <typename Controller, typename... Deps>
    [[nodiscard]] ControllerGroup<Controller> controller(std::string_view prefix = "") {
        register_controller_in_state<Controller, Deps...>(*state_);
        return ControllerGroup<Controller>(state_->router->group(prefix));
    }

    /// Mounts a Forge Pulse server-driven reactive component at `path` (automatically registered as Transient in DI).
    template <typename Comp, typename... Deps>
        requires std::derived_from<Comp, live::Component>
    WebApp& pulse(std::string_view path, std::initializer_list<std::string_view> param_names = {}) {
        state_->ensure_live_mounted();
        if constexpr (sizeof...(Deps) > 0) {
            state_->builder.provide_transient<Comp, Deps...>();
        } else if (!state_->builder.services().template has<Comp>()) {
            state_->builder.provide_transient<Comp>();
        }
        state_->live_engine->template route_di<Comp>(*state_->router, path, param_names);
        return *this;
    }

    /// Backwards-compatible alias for `pulse<Comp, Deps...>(path, param_names)`.
    template <typename Comp, typename... Deps>
        requires std::derived_from<Comp, live::Component>
    WebApp& live(std::string_view path, std::initializer_list<std::string_view> param_names = {}) {
        return pulse<Comp, Deps...>(path, param_names);
    }

    template <typename Fn>
    WebApp& handle(std::string_view method, std::string_view path, Fn&& fn) {
        state_->router->handle(method, path, std::forward<Fn>(fn));
        return *this;
    }

    template <typename Fn>
    WebApp& get(std::string_view path, Fn&& fn) { return handle("GET", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebApp& post(std::string_view path, Fn&& fn) { return handle("POST", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebApp& put(std::string_view path, Fn&& fn) { return handle("PUT", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebApp& del(std::string_view path, Fn&& fn) { return handle("DELETE", path, std::forward<Fn>(fn)); }

    template <typename Fn>
    WebApp& patch(std::string_view path, Fn&& fn) { return handle("PATCH", path, std::forward<Fn>(fn)); }

    /// Registers a periodic background job managed automatically by `Lifecycle`.
    WebApp& every(std::chrono::milliseconds interval,
                  std::string name,
                  std::function<void(gorun::Context)> fn,
                  bool run_immediately = false) {
        state_->scheduler->every(interval, std::move(name), std::move(fn), run_immediately);
        return *this;
    }

    // ---- Component Accessors ----
    [[nodiscard]] web::Router& router() noexcept { return *state_->router; }
    [[nodiscard]] const std::vector<web::RouteInfo>& routes() const noexcept { return state_->router->routes(); }
    [[nodiscard]] openapi::OpenApiBuilder& openapi() noexcept { return *state_->openapi_builder; }

    /// Mounts `GET /openapi.json` (OpenAPI 3.1.0 spec) and `GET /docs` (offline Forge API Explorer).
    WebApp& mount_openapi(std::string json_path = "/openapi.json", std::string docs_path = "/docs") {
        openapi::OpenApiBuilder::mount_shared(state_->openapi_builder, *state_->router, std::move(json_path), std::move(docs_path));
        return *this;
    }

    [[nodiscard]] tpl::TemplateEngine& templates() noexcept { return *state_->blade_engine; }
    [[nodiscard]] blade::BladeEngine& blade() noexcept { return *state_->blade_engine; }
    [[nodiscard]] pulse::PulseEngine& pulse_engine() noexcept { return *state_->live_engine; }
    [[nodiscard]] bus::EventBus& events() noexcept { return *state_->event_bus; }
    [[nodiscard]] cache::JsonCache& cache() noexcept { return *state_->json_cache; }
    [[nodiscard]] sched::Scheduler& scheduler() noexcept { return *state_->scheduler; }
    [[nodiscard]] obs::StructuredLogger& logger() noexcept { return *state_->logger; }
    [[nodiscard]] obs::MetricsRegistry& metrics() noexcept { return *state_->metrics; }
    [[nodiscard]] obs::HealthRegistry& health() noexcept { return *state_->health; }

    [[nodiscard]] App& app() {
        state_->ensure_built();
        return *state_->app;
    }

    // ---- Execution & In-Memory Dispatch (works with or without Asio!) ----

    void start() {
        state_->ensure_built();
        state_->app->start();
    }

    std::vector<std::string> stop() {
        if (!state_->app) return {};
        return state_->app->stop();
    }

    void run() {
        state_->ensure_built();
        state_->app->run_until_signal();
    }

    /// Dispatches a synthetic `HttpRequest` directly through the DI + Router pipeline (ideal for tests & playgrounds).
    [[nodiscard]] http::HttpResponse dispatch(const http::HttpRequest& req,
                                              gorun::Context go_ctx = gorun::background()) {
        state_->ensure_built();
        return state_->router->dispatch(req, std::move(go_ctx), &state_->app->services());
    }

#if !defined(GORUN_DISABLE_NET)
    [[nodiscard]] std::uint16_t bound_port() {
        state_->ensure_built();
        return state_->app->services().resolve<http::HttpServer>().port();
    }
#endif
};

template <typename Controller, typename... Deps>
inline ControllerGroup<Controller> WebGroup::controller(std::string_view sub_prefix) {
    auto st = std::static_pointer_cast<WebApp::State>(app_state_);
    WebApp::register_controller_in_state<Controller, Deps...>(*st);
    return ControllerGroup<Controller>(group_.group(sub_prefix));
}

} // namespace goforge
// ---- end goforge/web_app.hpp ----

// ---- begin goforge/data/sql_compiler.hpp ----

/**
 * @file sql_compiler.hpp
 * @brief Compile-time SQL dialect compiler translating `goforge::query` Expression Trees (AST)
 *        and `GOFORGE_MODEL` / `GOFORGE_MODEL_TABLE` reflection metadata into parameterized,
 *        SQL-injection-proof SQL (SQLite, PostgreSQL, MySQL) plus struct hydration.
 */

#include <concepts>
#include <cstdint>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>



namespace goforge::data {

/// Supported SQL dialects for identifier quoting, bind placeholders, DDL types, and LIKE semantics.
enum class SqlDialect : std::uint8_t {
    SQLite,
    Postgres,
    MySQL
};

/**
 * @struct SqlValue
 * @brief Strongly-typed SQL bind parameter / result cell value.
 */
struct SqlValue {
    using Storage = std::variant<std::monostate, std::int64_t, double, bool, std::string>;
    Storage data{std::monostate{}};

    SqlValue() = default;
    SqlValue(std::nullptr_t) noexcept : data(std::monostate{}) {}
    SqlValue(std::monostate) noexcept : data(std::monostate{}) {}
    SqlValue(bool v) noexcept : data(v) {}

    template <std::integral T>
        requires (!std::is_same_v<std::remove_cvref_t<T>, bool>)
    SqlValue(T v) noexcept : data(static_cast<std::int64_t>(v)) {}

    template <std::floating_point T>
    SqlValue(T v) noexcept : data(static_cast<double>(v)) {}

    SqlValue(std::string v) noexcept : data(std::move(v)) {}
    SqlValue(std::string_view v) : data(std::string(v)) {}
    SqlValue(const char* v) : data(v ? Storage(std::string(v)) : Storage(std::monostate{})) {}

    template <typename T>
    SqlValue(const std::optional<T>& opt) {
        if (opt.has_value()) {
            *this = SqlValue(*opt);
        } else {
            data = std::monostate{};
        }
    }

    [[nodiscard]] bool is_null() const noexcept { return std::holds_alternative<std::monostate>(data); }

    [[nodiscard]] std::int64_t as_int64() const {
        if (const auto* p = std::get_if<std::int64_t>(&data)) return *p;
        if (const auto* b = std::get_if<bool>(&data)) return *b ? 1 : 0;
        if (const auto* d = std::get_if<double>(&data)) return static_cast<std::int64_t>(*d);
        if (const auto* s = std::get_if<std::string>(&data)) return std::stoll(*s);
        throw std::runtime_error("SqlValue is NULL (expected integer)");
    }

    [[nodiscard]] double as_double() const {
        if (const auto* d = std::get_if<double>(&data)) return *d;
        if (const auto* p = std::get_if<std::int64_t>(&data)) return static_cast<double>(*p);
        if (const auto* s = std::get_if<std::string>(&data)) return std::stod(*s);
        throw std::runtime_error("SqlValue is NULL (expected double)");
    }

    [[nodiscard]] bool as_bool() const {
        if (const auto* b = std::get_if<bool>(&data)) return *b;
        if (const auto* p = std::get_if<std::int64_t>(&data)) return *p != 0;
        if (const auto* s = std::get_if<std::string>(&data)) return *s == "1" || *s == "true" || *s == "t";
        throw std::runtime_error("SqlValue is NULL (expected bool)");
    }

    [[nodiscard]] std::string as_string() const {
        if (const auto* s = std::get_if<std::string>(&data)) return *s;
        if (const auto* p = std::get_if<std::int64_t>(&data)) return std::to_string(*p);
        if (const auto* d = std::get_if<double>(&data)) return std::to_string(*d);
        if (const auto* b = std::get_if<bool>(&data)) return *b ? "true" : "false";
        return "";
    }

    [[nodiscard]] std::string debug_string() const {
        if (is_null()) return "NULL";
        if (const auto* s = std::get_if<std::string>(&data)) return "'" + *s + "'";
        if (const auto* b = std::get_if<bool>(&data)) return *b ? "true" : "false";
        if (const auto* p = std::get_if<std::int64_t>(&data)) return std::to_string(*p);
        if (const auto* d = std::get_if<double>(&data)) {
            std::ostringstream oss;
            oss << *d;
            return oss.str();
        }
        return "NULL";
    }
};

/**
 * @struct SqlRow
 * @brief Result row returned by `IDbDriver::query()`.
 */
struct SqlRow {
    std::vector<std::pair<std::string, SqlValue>> columns;

    [[nodiscard]] const SqlValue* find(std::string_view name) const noexcept {
        for (const auto& [k, v] : columns) {
            if (k == name) return &v;
        }
        return nullptr;
    }

    [[nodiscard]] const SqlValue& at(std::size_t idx) const {
        return columns.at(idx).second;
    }

    [[nodiscard]] std::size_t size() const noexcept { return columns.size(); }
    [[nodiscard]] bool empty() const noexcept { return columns.empty(); }
};

/**
 * @struct CompiledQuery
 * @brief Parameterized SQL query + bound parameter vector produced by `SqlCompiler` / `DbSet<T>`.
 */
struct CompiledQuery {
    std::string sql;
    std::vector<SqlValue> params;
};

namespace detail {

template <typename T>
struct IsOpt : std::false_type {};

template <typename T>
struct IsOpt<std::optional<T>> : std::true_type {
    using inner_type = T;
};

template <typename T>
constexpr bool is_sql_primitive_v =
    std::is_same_v<T, bool> ||
    std::is_integral_v<T> ||
    std::is_floating_point_v<T> ||
    std::is_same_v<T, std::string>;

template <typename T>
constexpr bool is_sql_scalar_v = []() {
    using Clean = std::remove_cvref_t<T>;
    if constexpr (is_sql_primitive_v<Clean>) {
        return true;
    } else if constexpr (IsOpt<Clean>::value) {
        return is_sql_primitive_v<typename IsOpt<Clean>::inner_type>;
    } else {
        return false;
    }
}();

inline std::string quote_ident(std::string_view name, SqlDialect dialect) {
    const char q = (dialect == SqlDialect::MySQL) ? '`' : '"';
    std::string out;
    out.reserve(name.size() + 2);
    out.push_back(q);
    for (char c : name) {
        if (c == q) out.push_back(q);
        out.push_back(c);
    }
    out.push_back(q);
    return out;
}

inline std::string placeholder(std::size_t one_based_index, SqlDialect dialect) {
    switch (dialect) {
        case SqlDialect::SQLite:   return "?" + std::to_string(one_based_index);
        case SqlDialect::Postgres: return "$" + std::to_string(one_based_index);
        case SqlDialect::MySQL:    return "?";
    }
    return "?";
}

inline std::string escape_like_pattern(std::string_view raw) {
    std::string out;
    out.reserve(raw.size() + 4);
    for (char c : raw) {
        if (c == '%' || c == '_' || c == '\\') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return out;
}

template <typename MemberT>
inline std::string sql_column_ddl(std::string_view col_name, SqlDialect dialect) {
    using Clean = std::remove_cvref_t<MemberT>;
    constexpr bool nullable = IsOpt<Clean>::value;
    using BaseT = typename std::conditional_t<nullable, IsOpt<Clean>, std::type_identity<Clean>>::type;
    // Note: when nullable is true, extract inner_type cleanly below:
    auto base_type_sql = [&]() -> std::string {
        if constexpr (nullable) {
            using Inner = typename IsOpt<Clean>::inner_type;
            if constexpr (std::is_same_v<Inner, bool>) {
                return dialect == SqlDialect::Postgres ? "BOOLEAN" : "INTEGER";
            } else if constexpr (std::is_integral_v<Inner>) {
                return dialect == SqlDialect::SQLite ? "INTEGER" : "BIGINT";
            } else if constexpr (std::is_floating_point_v<Inner>) {
                return dialect == SqlDialect::Postgres ? "DOUBLE PRECISION" : "REAL";
            } else {
                return "TEXT";
            }
        } else {
            if constexpr (std::is_same_v<Clean, bool>) {
                return dialect == SqlDialect::Postgres ? "BOOLEAN" : "INTEGER";
            } else if constexpr (std::is_integral_v<Clean>) {
                return dialect == SqlDialect::SQLite ? "INTEGER" : "BIGINT";
            } else if constexpr (std::is_floating_point_v<Clean>) {
                return dialect == SqlDialect::Postgres ? "DOUBLE PRECISION" : "REAL";
            } else {
                return "TEXT";
            }
        }
    };
    (void)sizeof(BaseT);

    std::string q = quote_ident(col_name, dialect);
    if (col_name == "id") {
        switch (dialect) {
            case SqlDialect::SQLite:   return q + " INTEGER PRIMARY KEY AUTOINCREMENT";
            case SqlDialect::Postgres: return q + " BIGSERIAL PRIMARY KEY";
            case SqlDialect::MySQL:    return q + " BIGINT AUTO_INCREMENT PRIMARY KEY";
        }
    }
    return q + " " + base_type_sql() + (nullable ? "" : " NOT NULL");
}

template <typename T>
inline void assign_from_sql_value(T& dst, const SqlValue& v) {
    using Clean = std::remove_cvref_t<T>;
    if constexpr (IsOpt<Clean>::value) {
        if (v.is_null()) {
            dst = std::nullopt;
        } else {
            typename IsOpt<Clean>::inner_type inner{};
            assign_from_sql_value(inner, v);
            dst = std::move(inner);
        }
    } else if constexpr (std::is_same_v<Clean, bool>) {
        if (!v.is_null()) dst = v.as_bool();
    } else if constexpr (std::is_integral_v<Clean>) {
        if (!v.is_null()) dst = static_cast<Clean>(v.as_int64());
    } else if constexpr (std::is_floating_point_v<Clean>) {
        if (!v.is_null()) dst = static_cast<Clean>(v.as_double());
    } else if constexpr (std::is_same_v<Clean, std::string>) {
        if (!v.is_null()) dst = v.as_string();
    }
}

// ---- AST Node Type Detection Helpers ----
template <typename T> struct IsColExpr : std::false_type {};
template <typename Obj, typename M> struct IsColExpr<query::ColExpr<Obj, M>> : std::true_type {};

template <typename T> struct IsLiteralExpr : std::false_type {};
template <typename V> struct IsLiteralExpr<query::LiteralExpr<V>> : std::true_type {};

template <typename T> struct IsCmpExpr : std::false_type {};
template <query::CmpOp Op, typename L, typename R>
struct IsCmpExpr<query::CmpExpr<Op, L, R>> : std::true_type {};

template <typename T> struct IsLogicExpr : std::false_type {};
template <query::LogicOp Op, typename L, typename R>
struct IsLogicExpr<query::LogicExpr<Op, L, R>> : std::true_type {};

template <typename T> struct IsNotExpr : std::false_type {};
template <typename Inner>
struct IsNotExpr<query::NotExpr<Inner>> : std::true_type {};

template <typename T> struct IsArithExpr : std::false_type {};
template <query::ArithOp Op, typename L, typename R>
struct IsArithExpr<query::ArithExpr<Op, L, R>> : std::true_type {};

template <typename T> struct IsStrExpr : std::false_type {};
template <query::StrOp Op, typename Target>
struct IsStrExpr<query::StrExpr<Op, Target>> : std::true_type {};

template <typename T> struct IsInExpr : std::false_type {};
template <typename Target, typename ValT, bool Neg>
struct IsInExpr<query::InExpr<Target, ValT, Neg>> : std::true_type {};

template <typename T> struct IsBetweenExpr : std::false_type {};
template <typename Target, typename Lo, typename Hi>
struct IsBetweenExpr<query::BetweenExpr<Target, Lo, Hi>> : std::true_type {};

template <typename T> struct IsNullCheckExpr : std::false_type {};
template <typename Target, bool ExpectNull>
struct IsNullCheckExpr<query::NullCheckExpr<Target, ExpectNull>> : std::true_type {};

} // namespace detail

/**
 * @struct SqlCompiler
 * @brief Compiles `goforge::query` AST expressions and `EntityMeta<T>` models into parameterized SQL.
 */
struct SqlCompiler {
    /// Compiles any `goforge::query` AST node into SQL fragment + appended bind parameters.
    template <typename Expr>
    static std::string compile_expr(const Expr& expr,
                                    std::vector<SqlValue>& params,
                                    SqlDialect dialect) {
        using E = std::remove_cvref_t<Expr>;

        if constexpr (detail::IsColExpr<E>::value) {
            if (expr.name.empty()) {
                throw std::invalid_argument(
                    "ColExpr has empty column name. Declare model with GOFORGE_MODEL / GOFORGE_MODEL_TABLE "
                    "or pass explicit name: col(&Type::field, \"column_name\")."
                );
            }
            return detail::quote_ident(expr.name, dialect);
        } else if constexpr (detail::IsLiteralExpr<E>::value) {
            params.emplace_back(expr.value);
            return detail::placeholder(params.size(), dialect);
        } else if constexpr (detail::IsCmpExpr<E>::value) {
            std::string l = compile_expr(expr.lhs, params, dialect);
            std::string r = compile_expr(expr.rhs, params, dialect);
            const char* sym = "=";
            switch (E::op) {
                case query::CmpOp::Eq: sym = "="; break;
                case query::CmpOp::Ne: sym = "<>"; break;
                case query::CmpOp::Lt: sym = "<"; break;
                case query::CmpOp::Le: sym = "<="; break;
                case query::CmpOp::Gt: sym = ">"; break;
                case query::CmpOp::Ge: sym = ">="; break;
            }
            return l + " " + sym + " " + r;
        } else if constexpr (detail::IsLogicExpr<E>::value) {
            std::string l = compile_expr(expr.lhs, params, dialect);
            std::string r = compile_expr(expr.rhs, params, dialect);
            const char* sym = (E::op == query::LogicOp::And) ? " AND " : " OR ";
            return "(" + l + sym + r + ")";
        } else if constexpr (detail::IsNotExpr<E>::value) {
            std::string inner = compile_expr(expr.inner, params, dialect);
            return "(NOT (" + inner + "))";
        } else if constexpr (detail::IsArithExpr<E>::value) {
            std::string l = compile_expr(expr.lhs, params, dialect);
            std::string r = compile_expr(expr.rhs, params, dialect);
            const char* sym = "+";
            switch (E::op) {
                case query::ArithOp::Add: sym = "+"; break;
                case query::ArithOp::Sub: sym = "-"; break;
                case query::ArithOp::Mul: sym = "*"; break;
                case query::ArithOp::Div: sym = "/"; break;
            }
            return "(" + l + " " + sym + " " + r + ")";
        } else if constexpr (detail::IsStrExpr<E>::value) {
            std::string target = compile_expr(expr.target, params, dialect);
            std::string escaped = detail::escape_like_pattern(expr.pattern);
            std::string pat;
            if constexpr (E::op == query::StrOp::Contains || E::op == query::StrOp::IContains) {
                pat = "%" + escaped + "%";
            } else if constexpr (E::op == query::StrOp::StartsWith) {
                pat = escaped + "%";
            } else {
                pat = "%" + escaped;
            }
            params.emplace_back(std::move(pat));
            std::string ph = detail::placeholder(params.size(), dialect);
            if constexpr (E::op == query::StrOp::IContains) {
                if (dialect == SqlDialect::Postgres) {
                    return target + " ILIKE " + ph + " ESCAPE '\\'";
                }
                return "LOWER(" + target + ") LIKE LOWER(" + ph + ") ESCAPE '\\'";
            } else {
                return target + " LIKE " + ph + " ESCAPE '\\'";
            }
        } else if constexpr (detail::IsInExpr<E>::value) {
            if (expr.values.empty()) {
                return E::negated ? "1 = 1" : "1 = 0";
            }
            std::string target = compile_expr(expr.target, params, dialect);
            std::string out = target + (E::negated ? " NOT IN (" : " IN (");
            for (std::size_t i = 0; i < expr.values.size(); ++i) {
                if (i > 0) out += ", ";
                params.emplace_back(expr.values[i]);
                out += detail::placeholder(params.size(), dialect);
            }
            out += ")";
            return out;
        } else if constexpr (detail::IsBetweenExpr<E>::value) {
            std::string target = compile_expr(expr.target, params, dialect);
            params.emplace_back(expr.lo);
            std::string lo_ph = detail::placeholder(params.size(), dialect);
            params.emplace_back(expr.hi);
            std::string hi_ph = detail::placeholder(params.size(), dialect);
            return target + " BETWEEN " + lo_ph + " AND " + hi_ph;
        } else if constexpr (detail::IsNullCheckExpr<E>::value) {
            std::string target = compile_expr(expr.target, params, dialect);
            return target + (E::expect_null ? " IS NULL" : " IS NOT NULL");
        } else {
            static_assert(detail::IsColExpr<E>::value,
                          "Unsupported expression in SQL query. Use goforge::query AST expressions "
                          "(col(&Model::field) == value, .contains(), .in(), .between(), .is_null(), &&, ||, !).");
            return "";
        }
    }

    /// Generates `CREATE TABLE IF NOT EXISTS "table" (...)` from `EntityMeta<T>`.
    template <typename T>
    static std::string build_create_table_sql(SqlDialect dialect) {
        static_assert(query::EntityMeta<T>::registered,
                      "Model must be registered with GOFORGE_MODEL or GOFORGE_MODEL_TABLE.");
        std::string sql = "CREATE TABLE IF NOT EXISTS " +
                          detail::quote_ident(query::EntityMeta<T>::table_name, dialect) + " (";
        bool first = true;
        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(std::declval<const T&>().*(f.ptr))>;
                if constexpr (detail::is_sql_scalar_v<FieldT>) {
                    if (!first) sql += ", ";
                    first = false;
                    sql += detail::sql_column_ddl<FieldT>(f.name, dialect);
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());
        sql += ")";
        return sql;
    }

    /// Generates quoted column list: `"id", "name", "email", ...`
    template <typename T>
    static std::string build_select_columns(SqlDialect dialect) {
        static_assert(query::EntityMeta<T>::registered,
                      "Model must be registered with GOFORGE_MODEL or GOFORGE_MODEL_TABLE.");
        std::string cols;
        bool first = true;
        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(std::declval<const T&>().*(f.ptr))>;
                if constexpr (detail::is_sql_scalar_v<FieldT>) {
                    if (!first) cols += ", ";
                    first = false;
                    cols += detail::quote_ident(f.name, dialect);
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());
        return cols;
    }

    /// Extracts the integer primary key (`id`) from `entity`, or `0` if absent.
    template <typename T>
    static std::int64_t get_entity_id(const T& entity) noexcept {
        static_assert(query::EntityMeta<T>::registered);
        std::int64_t result = 0;
        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(entity.*(f.ptr))>;
                if constexpr (std::is_integral_v<FieldT> && !std::is_same_v<FieldT, bool>) {
                    if (f.name == "id") {
                        result = static_cast<std::int64_t>(entity.*(f.ptr));
                    }
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());
        return result;
    }

    /// Sets the integer primary key (`id`) on `entity` (e.g. after AUTOINCREMENT `INSERT`).
    template <typename T>
    static void set_entity_id(T& entity, std::int64_t new_id) noexcept {
        static_assert(query::EntityMeta<T>::registered);
        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(entity.*(f.ptr))>;
                if constexpr (std::is_integral_v<FieldT> && !std::is_same_v<FieldT, bool>) {
                    if (f.name == "id") {
                        entity.*(f.ptr) = static_cast<FieldT>(new_id);
                    }
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());
    }

    /// Builds a parameterized `INSERT INTO "table" (...) VALUES (...)` query.
    /// Automatically omits `"id"` when `entity.id == 0` so AUTOINCREMENT assigns a new key.
    template <typename T>
    static CompiledQuery build_insert_sql(const T& entity, SqlDialect dialect) {
        static_assert(query::EntityMeta<T>::registered);
        CompiledQuery q;
        std::string cols;
        std::string vals;
        bool first = true;

        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(entity.*(f.ptr))>;
                if constexpr (detail::is_sql_scalar_v<FieldT>) {
                    bool skip_auto_id = false;
                    if constexpr (std::is_integral_v<FieldT> && !std::is_same_v<FieldT, bool>) {
                        if (f.name == "id" && entity.*(f.ptr) == 0) {
                            skip_auto_id = true;
                        }
                    }
                    if (!skip_auto_id) {
                        if (!first) {
                            cols += ", ";
                            vals += ", ";
                        }
                        first = false;
                        cols += detail::quote_ident(f.name, dialect);
                        q.params.emplace_back(entity.*(f.ptr));
                        vals += detail::placeholder(q.params.size(), dialect);
                    }
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());

        if (cols.empty()) {
            q.sql = "INSERT INTO " + detail::quote_ident(query::EntityMeta<T>::table_name, dialect) +
                    (dialect == SqlDialect::MySQL ? " () VALUES ()" : " DEFAULT VALUES");
        } else {
            q.sql = "INSERT INTO " + detail::quote_ident(query::EntityMeta<T>::table_name, dialect) +
                    " (" + cols + ") VALUES (" + vals + ")";
        }
        if (dialect == SqlDialect::Postgres) {
            q.sql += " RETURNING " + detail::quote_ident("id", dialect);
        }
        return q;
    }

    /// Builds a parameterized `UPDATE "table" SET ... WHERE "id" = ?N` query.
    template <typename T>
    static CompiledQuery build_update_sql(const T& entity, SqlDialect dialect) {
        static_assert(query::EntityMeta<T>::registered);
        CompiledQuery q;
        std::string sets;
        bool first = true;

        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(entity.*(f.ptr))>;
                if constexpr (detail::is_sql_scalar_v<FieldT>) {
                    if (f.name != "id") {
                        if (!first) sets += ", ";
                        first = false;
                        q.params.emplace_back(entity.*(f.ptr));
                        sets += detail::quote_ident(f.name, dialect) + " = " +
                                detail::placeholder(q.params.size(), dialect);
                    }
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());

        if (sets.empty()) {
            throw std::invalid_argument(
                "Cannot build UPDATE SQL for model '" + std::string(query::EntityMeta<T>::table_name) +
                "' with no updatable non-id columns."
            );
        }

        q.params.emplace_back(get_entity_id(entity));
        q.sql = "UPDATE " + detail::quote_ident(query::EntityMeta<T>::table_name, dialect) +
                " SET " + sets + " WHERE " + detail::quote_ident("id", dialect) + " = " +
                detail::placeholder(q.params.size(), dialect);
        return q;
    }

    /// Builds a parameterized `DELETE FROM "table" WHERE "id" = ?1` query.
    template <typename T>
    static CompiledQuery build_delete_by_id_sql(std::int64_t id, SqlDialect dialect) {
        static_assert(query::EntityMeta<T>::registered);
        CompiledQuery q;
        q.params.emplace_back(id);
        q.sql = "DELETE FROM " + detail::quote_ident(query::EntityMeta<T>::table_name, dialect) +
                " WHERE " + detail::quote_ident("id", dialect) + " = " +
                detail::placeholder(1, dialect);
        return q;
    }

    /// Hydrates a C++ model struct `T` from a `SqlRow` using compile-time `EntityMeta<T>`.
    template <typename T>
    static T hydrate_entity(const SqlRow& row) {
        static_assert(query::EntityMeta<T>::registered);
        T entity{};
        std::apply([&](const auto&... f) {
            (([&] {
                using FieldT = std::remove_cvref_t<decltype(entity.*(f.ptr))>;
                if constexpr (detail::is_sql_scalar_v<FieldT>) {
                    if (const SqlValue* cell = row.find(f.name)) {
                        detail::assign_from_sql_value(entity.*(f.ptr), *cell);
                    }
                }
            }()), ...);
        }, query::EntityMeta<T>::fields());
        return entity;
    }
};

} // namespace goforge::data
// ---- end goforge/data/sql_compiler.hpp ----
// ---- begin goforge/data/driver.hpp ----

/**
 * @file driver.hpp
 * @brief Pluggable database driver interface (`IDbDriver`) and lightweight `RecordingDbDriver`
 *        for SQL inspection, unit tests, and header-only playgrounds.
 */

#include <cstdint>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>



namespace goforge::data {

/// Exception thrown on database connection, constraint, or SQL execution errors.
class DbError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// Result of executing a DML/DDL statement (`INSERT`, `UPDATE`, `DELETE`, `CREATE TABLE`).
struct ExecResult {
    std::uint64_t rows_affected{0};
    std::int64_t last_insert_id{0};
};

/**
 * @struct IDbDriver
 * @brief Backend-agnostic SQL driver contract (implemented by `SqliteDriver`, future `PostgresDriver`, etc.).
 */
struct IDbDriver {
    virtual ~IDbDriver() = default;

    [[nodiscard]] virtual SqlDialect dialect() const noexcept = 0;

    virtual ExecResult execute(const std::string& sql, const std::vector<SqlValue>& params = {}) = 0;

    virtual std::vector<SqlRow> query(const std::string& sql, const std::vector<SqlValue>& params = {}) = 0;

    virtual void begin_tx() { (void)execute("BEGIN TRANSACTION"); }
    virtual void commit_tx() { (void)execute("COMMIT"); }
    virtual void rollback_tx() { (void)execute("ROLLBACK"); }

    /// Executes `fn()` atomically inside a driver-serialized transaction (commit on success, rollback on throw).
    virtual void with_transaction(const std::function<void()>& fn) {
        begin_tx();
        try {
            fn();
            commit_tx();
        } catch (...) {
            try { rollback_tx(); } catch (...) {}
            throw;
        }
    }
};

/**
 * @class RecordingDbDriver
 * @brief Lightweight dry-run driver recording every executed SQL statement & bind parameters.
 *        Useful for dialect verification (`SQLite` vs `Postgres` vs `MySQL`), unit tests, and playgrounds.
 */
class RecordingDbDriver final : public IDbDriver {
    SqlDialect dialect_;
    mutable std::mutex mtx_;
    std::vector<CompiledQuery> history_;
    std::int64_t next_id_{1};

public:
    explicit RecordingDbDriver(SqlDialect d = SqlDialect::Postgres) noexcept : dialect_(d) {}

    [[nodiscard]] SqlDialect dialect() const noexcept override { return dialect_; }

    ExecResult execute(const std::string& sql, const std::vector<SqlValue>& params = {}) override {
        std::lock_guard lk(mtx_);
        history_.push_back(CompiledQuery{sql, params});
        return ExecResult{1, next_id_++};
    }

    std::vector<SqlRow> query(const std::string& sql, const std::vector<SqlValue>& params = {}) override {
        std::lock_guard lk(mtx_);
        history_.push_back(CompiledQuery{sql, params});
        return {};
    }

    [[nodiscard]] std::vector<CompiledQuery> history() const {
        std::lock_guard lk(mtx_);
        return history_;
    }

    void clear() {
        std::lock_guard lk(mtx_);
        history_.clear();
    }
};

} // namespace goforge::data
// ---- end goforge/data/driver.hpp ----
// ---- begin goforge/data/db_context.hpp ----

/**
 * @file db_context.hpp
 * @brief Forge Data ORM `DbContext`, fluent SQL-compiled `DbSet<T>` (with SQL aggregates
 *        `sum`/`avg`/`min`/`max` and automatic `deleted_at` soft deletes), Unit of Work
 *        (`add` / `update` / `remove` / atomic `save_changes()`), `ensure_created<Models...>()`,
 *        and versioned `Migration` runner — seamlessly offloading blocking DB I/O to `BlockingPool`
 *        so `gorun` M:N green-thread workers never stall.
 */

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <functional>
#include <iomanip>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>






namespace goforge::data {

/**
 * @struct Migration
 * @brief Versioned schema migration tracked in `_goforge_migrations`.
 */
struct Migration {
    std::string version;
    std::string name;
    std::vector<std::string> up_sql;
};

class DbContext;

namespace detail {

template <typename T>
constexpr bool has_soft_delete_column_v = []() {
    bool found = false;
    std::apply([&](const auto&... f) {
        (([&] {
            if (f.name == "deleted_at") found = true;
        }()), ...);
    }, query::EntityMeta<T>::fields());
    return found;
}();

template <typename T>
constexpr bool soft_delete_is_string_v = []() {
    bool is_str = true;
    std::apply([&](const auto&... f) {
        (([&] {
            if (f.name == "deleted_at") {
                using FieldPtr = decltype(f.ptr);
                using MemberT = std::remove_cvref_t<decltype(std::declval<T>().*std::declval<FieldPtr>())>;
                if constexpr (IsOpt<MemberT>::value) {
                    using Inner = typename IsOpt<MemberT>::inner_type;
                    is_str = std::is_same_v<Inner, std::string>;
                } else {
                    is_str = std::is_same_v<MemberT, std::string>;
                }
            }
        }()), ...);
    }, query::EntityMeta<T>::fields());
    return is_str;
}();

inline std::string current_utc_iso8601() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm utc_tm{};
#if defined(_WIN32)
    gmtime_s(&utc_tm, &tt);
#else
    gmtime_r(&tt, &utc_tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&utc_tm, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

inline std::int64_t current_unix_seconds() noexcept {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch()
           ).count();
}

template <typename T>
inline SqlValue make_soft_delete_stamp() {
    if constexpr (soft_delete_is_string_v<T>) {
        return SqlValue(current_utc_iso8601());
    } else {
        return SqlValue(current_unix_seconds());
    }
}

} // namespace detail

/**
 * @class DbSet
 * @brief Forge Data ORM fluent query & repository handle for entity type `T`.
 *
 * Translates the exact same `goforge::query` compile-time AST (`col(&User::age) >= 18 && ...`)
 * into a single parameterized SQL query executed on `IDbDriver` (via `BlockingPool` when attached).
 * Automatically filters `deleted_at IS NULL` when `T` declares a `deleted_at` column.
 */
template <typename T>
class DbSet {
    static_assert(query::EntityMeta<T>::registered,
                  "DbSet<T> requires T to be declared with GOFORGE_MODEL or GOFORGE_MODEL_TABLE.");

    DbContext* ctx_;
    std::vector<std::function<std::string(std::vector<SqlValue>&, SqlDialect)>> where_builders_;
    std::vector<std::pair<std::string, bool>> order_clauses_; // {col_name, ascending}
    std::optional<std::size_t> limit_;
    std::optional<std::size_t> offset_;
    bool include_deleted_{false};
    bool only_deleted_{false};

    template <typename KeySelector>
    static std::string resolve_column_name(const KeySelector& key) {
        using K = std::remove_cvref_t<KeySelector>;
        if constexpr (detail::IsColExpr<K>::value) {
            if (key.name.empty()) {
                throw std::invalid_argument("ColExpr column name is empty.");
            }
            return std::string(key.name);
        } else if constexpr (std::is_member_object_pointer_v<K>) {
            std::string_view name = query::column_name_of(key);
            if (name.empty()) {
                throw std::invalid_argument(
                    "Member pointer not found in EntityMeta<T>. Ensure field is listed in GOFORGE_MODEL."
                );
            }
            return std::string(name);
        } else {
            static_assert(std::is_member_object_pointer_v<K>,
                          "order_by / then_by expects &Model::field or col(&Model::field).");
            return "";
        }
    }

    void append_where_sql(std::string& sql,
                          std::vector<SqlValue>& params,
                          SqlDialect dialect,
                          bool apply_soft_delete = true) const {
        bool has_sd_clause = false;
        std::string sd_clause;
        if constexpr (detail::has_soft_delete_column_v<T>) {
            if (only_deleted_) {
                sd_clause = detail::quote_ident("deleted_at", dialect) + " IS NOT NULL";
                has_sd_clause = true;
            } else if (apply_soft_delete && !include_deleted_) {
                sd_clause = detail::quote_ident("deleted_at", dialect) + " IS NULL";
                has_sd_clause = true;
            }
        }
        if (!has_sd_clause && where_builders_.empty()) return;
        sql += " WHERE ";
        bool first_clause = true;
        if (has_sd_clause) {
            sql += sd_clause;
            first_clause = false;
        }
        for (std::size_t i = 0; i < where_builders_.size(); ++i) {
            if (!first_clause) sql += " AND ";
            sql += where_builders_[i](params, dialect);
            first_clause = false;
        }
    }

    void append_order_sql(std::string& sql, SqlDialect dialect) const {
        if (order_clauses_.empty()) return;
        sql += " ORDER BY ";
        for (std::size_t i = 0; i < order_clauses_.size(); ++i) {
            if (i > 0) sql += ", ";
            sql += detail::quote_ident(order_clauses_[i].first, dialect);
            sql += order_clauses_[i].second ? " ASC" : " DESC";
        }
    }

public:
    explicit DbSet(DbContext& ctx) noexcept : ctx_(&ctx) {}

    // ---- Fluent Query Construction (compiles AST -> SQL) ----

    template <query::IsExpr Expr>
    [[nodiscard]] DbSet<T> where(Expr expr) const {
        DbSet<T> copy = *this;
        copy.where_builders_.push_back(
            [e = std::move(expr)](std::vector<SqlValue>& params, SqlDialect dialect) {
                return SqlCompiler::compile_expr(e, params, dialect);
            }
        );
        return copy;
    }

    template <typename KeySelector>
    [[nodiscard]] DbSet<T> order_by(const KeySelector& key) const {
        DbSet<T> copy = *this;
        copy.order_clauses_.clear();
        copy.order_clauses_.emplace_back(resolve_column_name(key), true);
        return copy;
    }

    template <typename KeySelector>
    [[nodiscard]] DbSet<T> order_by_desc(const KeySelector& key) const {
        DbSet<T> copy = *this;
        copy.order_clauses_.clear();
        copy.order_clauses_.emplace_back(resolve_column_name(key), false);
        return copy;
    }

    template <typename KeySelector>
    [[nodiscard]] DbSet<T> then_by(const KeySelector& key) const {
        DbSet<T> copy = *this;
        copy.order_clauses_.emplace_back(resolve_column_name(key), true);
        return copy;
    }

    template <typename KeySelector>
    [[nodiscard]] DbSet<T> then_by_desc(const KeySelector& key) const {
        DbSet<T> copy = *this;
        copy.order_clauses_.emplace_back(resolve_column_name(key), false);
        return copy;
    }

    [[nodiscard]] DbSet<T> skip(std::size_t n) const {
        DbSet<T> copy = *this;
        copy.offset_ = n;
        return copy;
    }

    [[nodiscard]] DbSet<T> take(std::size_t n) const {
        DbSet<T> copy = *this;
        copy.limit_ = n;
        return copy;
    }

    /// Includes soft-deleted rows (`deleted_at IS NOT NULL`) in query results.
    [[nodiscard]] DbSet<T> with_deleted() const {
        DbSet<T> copy = *this;
        copy.include_deleted_ = true;
        copy.only_deleted_ = false;
        return copy;
    }

    /// Queries exclusively soft-deleted rows (`deleted_at IS NOT NULL`).
    [[nodiscard]] DbSet<T> only_deleted() const {
        DbSet<T> copy = *this;
        copy.include_deleted_ = true;
        copy.only_deleted_ = true;
        return copy;
    }

    // ---- SQL Compilation & Inspection ----

    [[nodiscard]] CompiledQuery to_sql() const;
    [[nodiscard]] CompiledQuery to_count_sql() const;
    [[nodiscard]] CompiledQuery to_delete_sql() const;

    template <typename KeySelector>
    [[nodiscard]] CompiledQuery to_aggregate_sql(std::string_view fn_name, const KeySelector& key) const;

    // ---- Query Execution ----

    [[nodiscard]] std::vector<T> to_vec() const;
    [[nodiscard]] std::optional<T> first() const;

    template <query::IsExpr Expr>
    [[nodiscard]] std::optional<T> first(Expr expr) const {
        return where(std::move(expr)).first();
    }

    [[nodiscard]] std::optional<T> find(std::int64_t id) const;
    [[nodiscard]] std::size_t count() const;

    template <query::IsExpr Expr>
    [[nodiscard]] std::size_t count(Expr expr) const {
        return where(std::move(expr)).count();
    }

    // ---- SQL Aggregates (`SUM`, `AVG`, `MIN`, `MAX`) ----

    template <typename KeySelector>
    [[nodiscard]] double sum(const KeySelector& key) const;

    template <typename KeySelector>
    [[nodiscard]] std::optional<double> avg(const KeySelector& key) const;

    template <typename KeySelector>
    [[nodiscard]] std::optional<double> min(const KeySelector& key) const;

    template <typename KeySelector>
    [[nodiscard]] std::optional<double> max(const KeySelector& key) const;

    [[nodiscard]] bool any() const { return count() > 0; }

    template <query::IsExpr Expr>
    [[nodiscard]] bool any(Expr expr) const {
        return where(std::move(expr)).any();
    }

    /// Executes `COUNT(*)` + `LIMIT`/`OFFSET` and returns a JSON-serializable `Page<T>`.
    [[nodiscard]] query::Page<T> paginate(std::size_t page, std::size_t page_size) const;

    /// Executes bulk `DELETE FROM "table" WHERE ...` and returns number of deleted rows.
    std::uint64_t delete_where() const;

    template <query::IsExpr Expr>
    std::uint64_t delete_where(Expr expr) const {
        return where(std::move(expr)).delete_where();
    }

    // ---- Soft Delete & Restore (for models with `deleted_at`) ----

    std::uint64_t soft_delete_now(std::int64_t id);
    std::uint64_t soft_delete_where();

    template <query::IsExpr Expr>
    std::uint64_t soft_delete_where(Expr expr) {
        return where(std::move(expr)).soft_delete_where();
    }

    std::uint64_t restore_now(std::int64_t id);
    std::uint64_t restore_where();

    template <query::IsExpr Expr>
    std::uint64_t restore_where(Expr expr) {
        return where(std::move(expr)).restore_where();
    }

    // ---- Unit of Work Staging & Immediate Mutations ----

    void add(T& entity);
    void add(const T& entity);
    void update(const T& entity);
    void remove(std::int64_t id);
    void remove(const T& entity);

    /// Inserts immediately (outside pending UoW batch), sets `entity.id`, and returns `entity`.
    T& insert_now(T& entity);
    std::uint64_t update_now(const T& entity);
    std::uint64_t remove_now(std::int64_t id);
};

/**
 * @class DbContext
 * @brief Forge Data ORM database session managing `DbSet<T>` queries, atomic Unit of Work
 *        (`add`/`update`/`remove` + `save_changes()`), transactions, auto-schema creation, and migrations.
 *
 * When a `BlockingPool` is provided (e.g. via DI), every synchronous SQL driver call automatically
 * offloads to `BlockingPool::run(...)`, parking the calling `gorun` green routine without blocking workers.
 */
class DbContext {
    std::shared_ptr<IDbDriver> driver_;
    BlockingPool* pool_{nullptr};

    struct PendingOp {
        std::function<std::uint64_t(IDbDriver&)> apply;
    };
    std::vector<PendingOp> pending_ops_;

    static int& pool_reentrancy_depth() noexcept {
        static thread_local int depth = 0;
        return depth;
    }

    template <typename Fn>
    decltype(auto) run_db(Fn&& fn) const {
        if (pool_ && pool_reentrancy_depth() == 0) {
            return pool_->run([&]() -> decltype(auto) {
                struct DepthGuard {
                    int& d;
                    DepthGuard(int& ref) noexcept : d(ref) { ++d; }
                    ~DepthGuard() noexcept { --d; }
                } guard(pool_reentrancy_depth());
                return fn();
            });
        }
        return fn();
    }

public:
    explicit DbContext(std::shared_ptr<IDbDriver> driver, BlockingPool* pool = nullptr)
        : driver_(std::move(driver)), pool_(pool) {
        if (!driver_) {
            throw DbError("DbContext requires a non-null IDbDriver.");
        }
    }

    /// DI-friendly constructor: `app.scoped<DbContext, std::shared_ptr<IDbDriver>, BlockingPool>()`
    DbContext(std::shared_ptr<IDbDriver> driver, BlockingPool& pool)
        : DbContext(std::move(driver), &pool) {}

    virtual ~DbContext() = default;

    [[nodiscard]] SqlDialect dialect() const noexcept { return driver_->dialect(); }
    [[nodiscard]] IDbDriver& driver() noexcept { return *driver_; }
    [[nodiscard]] const IDbDriver& driver() const noexcept { return *driver_; }

    /// Returns a fluent `DbSet<T>` handle for querying and mutating model `T`.
    template <typename T>
    [[nodiscard]] DbSet<T> set() noexcept {
        return DbSet<T>(*this);
    }

    /// Creates tables (`CREATE TABLE IF NOT EXISTS`) for all listed `GOFORGE_MODEL` types.
    template <typename... Models>
    void ensure_created() {
        run_db([&]() {
            (([&] {
                std::string ddl = SqlCompiler::build_create_table_sql<Models>(driver_->dialect());
                (void)driver_->execute(ddl);
            }()), ...);
        });
    }

    /// Applies any pending versioned migrations atomically, recording history in `_goforge_migrations`.
    std::size_t migrate(const std::vector<Migration>& migrations) {
        return run_db([&]() -> std::size_t {
            const SqlDialect d = driver_->dialect();
            const std::string tbl = detail::quote_ident("_goforge_migrations", d);
            (void)driver_->execute(
                "CREATE TABLE IF NOT EXISTS " + tbl + " (" +
                detail::quote_ident("version", d) + " TEXT PRIMARY KEY, " +
                detail::quote_ident("name", d) + " TEXT NOT NULL)"
            );

            auto applied_rows = driver_->query(
                "SELECT " + detail::quote_ident("version", d) + " FROM " + tbl
            );
            std::unordered_set<std::string> applied;
            for (const auto& r : applied_rows) {
                if (!r.empty()) applied.insert(r.at(0).as_string());
            }

            std::size_t newly_applied = 0;
            for (const auto& m : migrations) {
                if (applied.contains(m.version)) continue;

                driver_->with_transaction([&]() {
                    for (const auto& stmt : m.up_sql) {
                        (void)driver_->execute(stmt);
                    }
                    std::string ins =
                        "INSERT INTO " + tbl + " (" +
                        detail::quote_ident("version", d) + ", " +
                        detail::quote_ident("name", d) + ") VALUES (" +
                        detail::placeholder(1, d) + ", " +
                        detail::placeholder(2, d) + ")";
                    (void)driver_->execute(ins, {SqlValue(m.version), SqlValue(m.name)});
                });
                ++newly_applied;
            }
            return newly_applied;
        });
    }

    // ---- Unit of Work Staging ----

    /// Stages an `INSERT` for `entity` and automatically populates `entity.id` when `save_changes()` commits.
    template <typename T>
    void add(T& entity) {
        static_assert(query::EntityMeta<T>::registered);
        T* ptr = &entity;
        pending_ops_.push_back(PendingOp{
            [ptr](IDbDriver& drv) -> std::uint64_t {
                auto q = SqlCompiler::build_insert_sql(*ptr, drv.dialect());
                auto res = drv.execute(q.sql, q.params);
                if (res.last_insert_id != 0 && SqlCompiler::get_entity_id(*ptr) == 0) {
                    SqlCompiler::set_entity_id(*ptr, res.last_insert_id);
                }
                return res.rows_affected;
            }
        });
    }

    /// Stages an `INSERT` for a value/const copy of `entity`.
    template <typename T>
    void add(const T& entity) {
        static_assert(query::EntityMeta<T>::registered);
        pending_ops_.push_back(PendingOp{
            [copy = entity](IDbDriver& drv) -> std::uint64_t {
                auto q = SqlCompiler::build_insert_sql(copy, drv.dialect());
                return drv.execute(q.sql, q.params).rows_affected;
            }
        });
    }

    /// Stages an `UPDATE` by primary key (`id`).
    template <typename T>
    void update(const T& entity) {
        static_assert(query::EntityMeta<T>::registered);
        pending_ops_.push_back(PendingOp{
            [copy = entity](IDbDriver& drv) -> std::uint64_t {
                auto q = SqlCompiler::build_update_sql(copy, drv.dialect());
                return drv.execute(q.sql, q.params).rows_affected;
            }
        });
    }

    /// Stages a `DELETE` by primary key (`id`).
    template <typename T>
    void remove(std::int64_t id) {
        static_assert(query::EntityMeta<T>::registered);
        pending_ops_.push_back(PendingOp{
            [id](IDbDriver& drv) -> std::uint64_t {
                auto q = SqlCompiler::build_delete_by_id_sql<T>(id, drv.dialect());
                return drv.execute(q.sql, q.params).rows_affected;
            }
        });
    }

    /// Stages a `DELETE` for `entity` using its `id` field.
    template <typename T>
    void remove(const T& entity) {
        remove<T>(SqlCompiler::get_entity_id(entity));
    }

    [[nodiscard]] std::size_t pending_changes() const noexcept { return pending_ops_.size(); }
    void discard_changes() noexcept { pending_ops_.clear(); }

    /// Atomically commits all staged `add`/`update`/`remove` changes inside a single transaction.
    std::uint64_t save_changes() {
        if (pending_ops_.empty()) return 0;
        auto ops = std::move(pending_ops_);
        pending_ops_.clear();

        return run_db([&]() -> std::uint64_t {
            std::uint64_t total_affected = 0;
            driver_->with_transaction([&]() {
                for (auto& op : ops) {
                    total_affected += op.apply(*driver_);
                }
            });
            return total_affected;
        });
    }

    /// Executes `fn()` inside an explicit driver-serialized transaction (`COMMIT` on normal return, `ROLLBACK` on throw).
    template <typename Fn>
    decltype(auto) transaction(Fn&& fn) {
        if constexpr (std::is_void_v<std::invoke_result_t<Fn>>) {
            run_db([&]() {
                driver_->with_transaction([&]() { fn(); });
            });
        } else {
            using R = std::invoke_result_t<Fn>;
            return run_db([&]() -> R {
                std::optional<R> res;
                driver_->with_transaction([&]() { res.emplace(fn()); });
                return std::move(*res);
            });
        }
    }

    // ---- Raw SQL Escape Hatch (automatically offloaded to BlockingPool) ----

    ExecResult execute_raw(const std::string& sql, const std::vector<SqlValue>& params = {}) {
        return run_db([&]() { return driver_->execute(sql, params); });
    }

    std::vector<SqlRow> query_raw(const std::string& sql, const std::vector<SqlValue>& params = {}) const {
        return run_db([&]() { return driver_->query(sql, params); });
    }
};

// ============================================================================
// DbSet<T> Out-of-Line Method Definitions
// ============================================================================

template <typename T>
inline CompiledQuery DbSet<T>::to_sql() const {
    const SqlDialect d = ctx_->dialect();
    CompiledQuery q;
    q.sql = "SELECT " + SqlCompiler::build_select_columns<T>(d) +
            " FROM " + detail::quote_ident(query::EntityMeta<T>::table_name, d);
    append_where_sql(q.sql, q.params, d);
    append_order_sql(q.sql, d);
    if (limit_.has_value()) {
        q.sql += " LIMIT " + std::to_string(*limit_);
    } else if (offset_.has_value()) {
        if (d == SqlDialect::SQLite) {
            q.sql += " LIMIT -1";
        } else if (d == SqlDialect::MySQL) {
            q.sql += " LIMIT 18446744073709551615";
        } else {
            q.sql += " LIMIT ALL";
        }
    }
    if (offset_.has_value()) {
        q.sql += " OFFSET " + std::to_string(*offset_);
    }
    return q;
}

template <typename T>
inline CompiledQuery DbSet<T>::to_count_sql() const {
    const SqlDialect d = ctx_->dialect();
    CompiledQuery q;
    q.sql = "SELECT COUNT(*) FROM " + detail::quote_ident(query::EntityMeta<T>::table_name, d);
    append_where_sql(q.sql, q.params, d);
    return q;
}

template <typename T>
inline CompiledQuery DbSet<T>::to_delete_sql() const {
    const SqlDialect d = ctx_->dialect();
    CompiledQuery q;
    q.sql = "DELETE FROM " + detail::quote_ident(query::EntityMeta<T>::table_name, d);
    append_where_sql(q.sql, q.params, d, /*apply_soft_delete=*/false);
    return q;
}

template <typename T>
template <typename KeySelector>
inline CompiledQuery DbSet<T>::to_aggregate_sql(std::string_view fn_name, const KeySelector& key) const {
    const SqlDialect d = ctx_->dialect();
    const std::string col_name = resolve_column_name(key);
    CompiledQuery q;
    q.sql = "SELECT ";
    q.sql.append(fn_name);
    q.sql += "(" + detail::quote_ident(col_name, d) + ") FROM " +
             detail::quote_ident(query::EntityMeta<T>::table_name, d);
    append_where_sql(q.sql, q.params, d);
    return q;
}

template <typename T>
inline std::vector<T> DbSet<T>::to_vec() const {
    auto compiled = to_sql();
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    std::vector<T> out;
    out.reserve(rows.size());
    for (const auto& row : rows) {
        out.push_back(SqlCompiler::hydrate_entity<T>(row));
    }
    return out;
}

template <typename T>
inline std::optional<T> DbSet<T>::first() const {
    auto vec = take(1).to_vec();
    if (vec.empty()) return std::nullopt;
    return std::move(vec.front());
}

template <typename T>
inline std::optional<T> DbSet<T>::find(std::int64_t id) const {
    const SqlDialect d = ctx_->dialect();
    std::string sql = "SELECT " + SqlCompiler::build_select_columns<T>(d) +
                      " FROM " + detail::quote_ident(query::EntityMeta<T>::table_name, d) +
                      " WHERE " + detail::quote_ident("id", d) + " = " +
                      detail::placeholder(1, d);
    if constexpr (detail::has_soft_delete_column_v<T>) {
        if (only_deleted_) {
            sql += " AND " + detail::quote_ident("deleted_at", d) + " IS NOT NULL";
        } else if (!include_deleted_) {
            sql += " AND " + detail::quote_ident("deleted_at", d) + " IS NULL";
        }
    }
    sql += " LIMIT 1";
    auto rows = ctx_->query_raw(sql, {SqlValue(id)});
    if (rows.empty()) return std::nullopt;
    return SqlCompiler::hydrate_entity<T>(rows.front());
}

template <typename T>
inline std::size_t DbSet<T>::count() const {
    auto compiled = to_count_sql();
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    if (rows.empty() || rows.front().empty()) return 0;
    return static_cast<std::size_t>(rows.front().at(0).as_int64());
}

template <typename T>
template <typename KeySelector>
inline double DbSet<T>::sum(const KeySelector& key) const {
    auto compiled = to_aggregate_sql("SUM", key);
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    if (rows.empty() || rows.front().empty() || rows.front().at(0).is_null()) return 0.0;
    return rows.front().at(0).as_double();
}

template <typename T>
template <typename KeySelector>
inline std::optional<double> DbSet<T>::avg(const KeySelector& key) const {
    auto compiled = to_aggregate_sql("AVG", key);
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    if (rows.empty() || rows.front().empty() || rows.front().at(0).is_null()) return std::nullopt;
    return rows.front().at(0).as_double();
}

template <typename T>
template <typename KeySelector>
inline std::optional<double> DbSet<T>::min(const KeySelector& key) const {
    auto compiled = to_aggregate_sql("MIN", key);
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    if (rows.empty() || rows.front().empty() || rows.front().at(0).is_null()) return std::nullopt;
    return rows.front().at(0).as_double();
}

template <typename T>
template <typename KeySelector>
inline std::optional<double> DbSet<T>::max(const KeySelector& key) const {
    auto compiled = to_aggregate_sql("MAX", key);
    auto rows = ctx_->query_raw(compiled.sql, compiled.params);
    if (rows.empty() || rows.front().empty() || rows.front().at(0).is_null()) return std::nullopt;
    return rows.front().at(0).as_double();
}

template <typename T>
inline std::uint64_t DbSet<T>::soft_delete_now(std::int64_t id) {
    static_assert(detail::has_soft_delete_column_v<T>,
                  "soft_delete_now() requires model T to declare a 'deleted_at' field in GOFORGE_MODEL.");
    const SqlDialect d = ctx_->dialect();
    std::vector<SqlValue> params;
    params.push_back(detail::make_soft_delete_stamp<T>());
    params.push_back(SqlValue(id));
    std::string sql = "UPDATE " + detail::quote_ident(query::EntityMeta<T>::table_name, d) +
                      " SET " + detail::quote_ident("deleted_at", d) + " = " + detail::placeholder(1, d) +
                      " WHERE " + detail::quote_ident("id", d) + " = " + detail::placeholder(2, d) +
                      " AND " + detail::quote_ident("deleted_at", d) + " IS NULL";
    return ctx_->execute_raw(sql, params).rows_affected;
}

template <typename T>
inline std::uint64_t DbSet<T>::soft_delete_where() {
    static_assert(detail::has_soft_delete_column_v<T>,
                  "soft_delete_where() requires model T to declare a 'deleted_at' field in GOFORGE_MODEL.");
    const SqlDialect d = ctx_->dialect();
    std::vector<SqlValue> params;
    params.push_back(detail::make_soft_delete_stamp<T>());
    std::string sql = "UPDATE " + detail::quote_ident(query::EntityMeta<T>::table_name, d) +
                      " SET " + detail::quote_ident("deleted_at", d) + " = " + detail::placeholder(1, d);
    append_where_sql(sql, params, d, /*apply_soft_delete=*/true);
    return ctx_->execute_raw(sql, params).rows_affected;
}

template <typename T>
inline std::uint64_t DbSet<T>::restore_now(std::int64_t id) {
    static_assert(detail::has_soft_delete_column_v<T>,
                  "restore_now() requires model T to declare a 'deleted_at' field in GOFORGE_MODEL.");
    const SqlDialect d = ctx_->dialect();
    std::string sql = "UPDATE " + detail::quote_ident(query::EntityMeta<T>::table_name, d) +
                      " SET " + detail::quote_ident("deleted_at", d) + " = NULL" +
                      " WHERE " + detail::quote_ident("id", d) + " = " + detail::placeholder(1, d) +
                      " AND " + detail::quote_ident("deleted_at", d) + " IS NOT NULL";
    return ctx_->execute_raw(sql, {SqlValue(id)}).rows_affected;
}

template <typename T>
inline std::uint64_t DbSet<T>::restore_where() {
    static_assert(detail::has_soft_delete_column_v<T>,
                  "restore_where() requires model T to declare a 'deleted_at' field in GOFORGE_MODEL.");
    const SqlDialect d = ctx_->dialect();
    std::vector<SqlValue> params;
    std::string sql = "UPDATE " + detail::quote_ident(query::EntityMeta<T>::table_name, d) +
                      " SET " + detail::quote_ident("deleted_at", d) + " = NULL";
    DbSet<T> deleted_scope = only_deleted();
    deleted_scope.append_where_sql(sql, params, d, /*apply_soft_delete=*/false);
    return ctx_->execute_raw(sql, params).rows_affected;
}

template <typename T>
inline query::Page<T> DbSet<T>::paginate(std::size_t page, std::size_t page_size) const {
    if (page == 0) page = 1;
    if (page_size == 0) page_size = 20;

    query::Page<T> p;
    p.total = count();
    p.page = page;
    p.page_size = page_size;
    p.total_pages = (p.total == 0) ? 0 : (1 + (p.total - 1) / page_size);
    p.has_prev = page > 1 && p.total > 0;
    p.has_next = page < p.total_pages;

    if (p.total > 0 && (page - 1) <= (p.total - 1) / page_size) {
        const std::size_t off = (page - 1) * page_size;
        p.items = skip(off).take(page_size).to_vec();
    }
    return p;
}

template <typename T>
inline std::uint64_t DbSet<T>::delete_where() const {
    auto compiled = to_delete_sql();
    return ctx_->execute_raw(compiled.sql, compiled.params).rows_affected;
}

template <typename T>
inline void DbSet<T>::add(T& entity) { ctx_->add(entity); }

template <typename T>
inline void DbSet<T>::add(const T& entity) { ctx_->add(entity); }

template <typename T>
inline void DbSet<T>::update(const T& entity) { ctx_->update(entity); }

template <typename T>
inline void DbSet<T>::remove(std::int64_t id) { ctx_->remove<T>(id); }

template <typename T>
inline void DbSet<T>::remove(const T& entity) { ctx_->remove(entity); }

template <typename T>
inline T& DbSet<T>::insert_now(T& entity) {
    auto q = SqlCompiler::build_insert_sql(entity, ctx_->dialect());
    auto res = ctx_->execute_raw(q.sql, q.params);
    if (res.last_insert_id != 0 && SqlCompiler::get_entity_id(entity) == 0) {
        SqlCompiler::set_entity_id(entity, res.last_insert_id);
    }
    return entity;
}

template <typename T>
inline std::uint64_t DbSet<T>::update_now(const T& entity) {
    auto q = SqlCompiler::build_update_sql(entity, ctx_->dialect());
    return ctx_->execute_raw(q.sql, q.params).rows_affected;
}

template <typename T>
inline std::uint64_t DbSet<T>::remove_now(std::int64_t id) {
    auto q = SqlCompiler::build_delete_by_id_sql<T>(id, ctx_->dialect());
    return ctx_->execute_raw(q.sql, q.params).rows_affected;
}

} // namespace goforge::data
// ---- end goforge/data/db_context.hpp ----

// ---- end goforge/goforge.hpp ----

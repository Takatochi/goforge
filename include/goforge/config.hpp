#pragma once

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

#include "goforge/json.hpp"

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

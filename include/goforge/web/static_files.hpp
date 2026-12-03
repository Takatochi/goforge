#pragma once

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

#include "goforge/web/context.hpp"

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

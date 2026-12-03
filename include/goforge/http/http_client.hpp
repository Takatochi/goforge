#pragma once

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

#include "goforge/http/http_types.hpp"
#include "goforge/json.hpp"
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

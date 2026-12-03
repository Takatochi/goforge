#pragma once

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

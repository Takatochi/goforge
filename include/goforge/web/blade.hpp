#pragma once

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

#include "goforge/json.hpp"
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

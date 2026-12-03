#pragma once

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

#include "goforge/json.hpp"
#include "goforge/web/blade.hpp"
#include "goforge/web/context.hpp"
#include "goforge/web/router.hpp"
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

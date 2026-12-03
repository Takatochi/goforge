#pragma once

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

#include "goforge/json.hpp"
#include "goforge/query.hpp"
#include "goforge/web/router.hpp"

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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "goforge/goforge.hpp"

using namespace goforge;

#define GF_CHECK(cond)                                                                        \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            std::cerr << "[FAIL] " << #cond << " at " << __FILE__ << ":" << __LINE__ << "\n"; \
            std::exit(1);                                                                     \
        }                                                                                     \
    } while (0)

struct SecuritySection {
    Secret jwt_secret;
    int token_ttl_sec{3600};

    std::optional<std::string> validate() const {
        if (jwt_secret.size() < 16) return "jwt_secret must be at least 16 bytes";
        if (token_ttl_sec <= 0) return "token_ttl_sec must be positive";
        return std::nullopt;
    }
};
GOFORGE_JSON_DTO_DEFAULT(SecuritySection, jwt_secret, token_ttl_sec)

class PulseBanner final : public pulse::TemplateComponent {
    std::string status_{"forged"};
public:
    explicit PulseBanner(tpl::TemplateEngine& engine) : pulse::TemplateComponent(&engine) {}
    std::string view_name() const override { return "banner"; }
    std::string page_title() const override { return "Forge Pulse Test"; }
    void on_event(const pulse::ActionEvent& ev) override {
        if (ev.name == "ignite") {
            status_ = "ignited";
            notify("Forge ignited!");
        }
    }
    Json view_data() const override {
        return H{{"status", status_}};
    }
};

static void test_01_layered_config_secret_and_validation() {
    auto tmp_dir = std::filesystem::temp_directory_path() / "goforge_stage9_cfg_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    {
        std::ofstream(tmp_dir / "config.json") << R"({
            "http": { "host": "0.0.0.0", "port": 8080 },
            "security": { "jwt_secret": "short", "token_ttl_sec": 900 },
            "debug": true
        })";
        std::ofstream(tmp_dir / "config.production.json") << R"({
            "http": { "port": 8443 },
            "security": { "jwt_secret": "prod-super-strong-secret-key-2026" }
        })";
    }

    const char* argv[] = {"app", "--http.port=9090", "--no-debug", "--app.name", "forge-node"};
    const int argc = static_cast<int>(sizeof(argv) / sizeof(argv[0]));

    auto cfg = Config::builder()
        .with_profile("production")
        .add_defaults(H{{"http", H{{"host", "127.0.0.1"}, {"port", 3000}}}})
        .add_json_file(tmp_dir / "config.json")
        .add_profile_json(tmp_dir)
        .add_dotenv_string(
            "# Sample .env\n"
            "BASE_HOST=api.forge.local\n"
            "PUBLIC_URL=\"https://${BASE_HOST}/v1\"\n"
            "export HTTP__MAX_CONNECTIONS=2048\n"
            "DB__PASSWORD=top_secret_pw\n"
        )
        .add_cli(argc, argv)
        .build();

    // Precedence: defaults < config.json < config.production.json < .env < CLI
    GF_CHECK(cfg.is_production());
    GF_CHECK(cfg.get_string("http.host") == "0.0.0.0");
    GF_CHECK(cfg.get_int("http.port") == 9090); // CLI overrode production 8443!
    GF_CHECK(cfg.get_int("http.max_connections") == 2048); // from .env!
    GF_CHECK(cfg.get_string("public_url") == "https://api.forge.local/v1"); // ${BASE_HOST} interpolated!
    GF_CHECK(cfg.get_bool("debug", true) == false); // --no-debug!
    GF_CHECK(cfg.get_string("app.name") == "forge-node");

    // Secret redaction checks
    auto sec = cfg.bind<SecuritySection>("security");
    GF_CHECK(sec.jwt_secret.expose() == "prod-super-strong-secret-key-2026");
    GF_CHECK(sec.token_ttl_sec == 900);
    GF_CHECK(sec.jwt_secret.log_string() == "[REDACTED]");
    GF_CHECK(Json(sec.jwt_secret).get<std::string>() == "[REDACTED]");
    std::ostringstream oss;
    oss << sec.jwt_secret;
    GF_CHECK(oss.str() == "[REDACTED]");

    const std::string safe_dump = cfg.dump_safe();
    GF_CHECK(safe_dump.find("prod-super-strong-secret-key-2026") == std::string::npos);
    GF_CHECK(safe_dump.find("top_secret_pw") == std::string::npos);
    GF_CHECK(safe_dump.find("[REDACTED]") != std::string::npos);

    // Fail-fast validation rejection on short secret
    auto bad_cfg = Config::builder()
        .add_json_string(R"({"security": {"jwt_secret": "too-short"}})")
        .build();
    bool threw = false;
    try {
        (void)bad_cfg.bind<SecuritySection>("security");
    } catch (const ConfigError&) {
        threw = true;
    }
    GF_CHECK(threw);

    std::filesystem::remove_all(tmp_dir, ec);
    std::cout << "[PASS] Test 1: Forge Config (layered JSON/profile/.env/CLI, Secret redaction, bind+validate)\n";
}

static void test_02_webapp_from_config_and_forge_templates_pulse() {
    auto tmp_views = std::filesystem::temp_directory_path() / "goforge_stage9_views";
    std::error_code ec;
    std::filesystem::remove_all(tmp_views, ec);
    std::filesystem::create_directories(tmp_views, ec);

    {
        std::ofstream(tmp_views / "banner.forge.html") << R"(<section>Forge Status: <b>{{ status }}</b></section>)";
    }

    auto cfg = Config::builder()
        .with_profile("development")
        .add_json_string(H{
            {"http", H{{"host", "127.0.0.1"}, {"port", 0}}},
            {"app",  H{{"log_level", "error"}, {"blocking_pool_threads", 2}}},
            {"views", H{{"dir", tmp_views.string()}, {"hot_reload", true}}}
        }.dump())
        .build();

    auto app = WebApp::from_config(cfg);
    app.pulse<PulseBanner, tpl::TemplateEngine>("/pulse");
    app.get("/cfg-profile", [](web::HttpContext& c, const Config& injected_cfg) {
        c.json(200, H{{"profile", injected_cfg.profile()}});
    });

    // Config auto-registered in DI
    http::HttpRequest r_cfg;
    r_cfg.method = "GET";
    r_cfg.path = "/cfg-profile";
    auto resp_cfg = app.dispatch(r_cfg);
    GF_CHECK(resp_cfg.status == 200 && Json::parse(resp_cfg.body)["profile"] == "development");

    // .forge.html loaded & rendered via Forge Pulse
    http::HttpRequest r_get;
    r_get.method = "GET";
    r_get.path = "/pulse";
    auto resp_get = app.dispatch(r_get);
    GF_CHECK(resp_get.status == 200 && resp_get.body.find("Forge Status: <b>forged</b>") != std::string::npos);
    const std::string sid = resp_get.headers.get_or("X-GF-Live-Session");
    GF_CHECK(sid.starts_with("gfl_"));

    http::HttpRequest r_act;
    r_act.method = "POST";
    r_act.path = "/__goforge/live/action";
    r_act.body = Json{{"session_id", sid}, {"action", "ignite"}}.dump();
    auto resp_act = app.dispatch(r_act);
    GF_CHECK(resp_act.status == 200);
    auto j = Json::parse(resp_act.body);
    GF_CHECK(j["html"].get<std::string>().find("<b>ignited</b>") != std::string::npos);
    GF_CHECK(j["toast"] == "Forge ignited!");

    std::filesystem::remove_all(tmp_views, ec);
    std::cout << "[PASS] Test 2: WebApp::from_config() + Forge Templates (.forge.html) + Forge Pulse\n";
}

static void test_03_cookies_and_static_files() {
    auto tmp_pub = std::filesystem::temp_directory_path() / "goforge_stage9_public";
    std::error_code ec;
    std::filesystem::remove_all(tmp_pub, ec);
    std::filesystem::create_directories(tmp_pub, ec);

    {
        std::ofstream(tmp_pub / "app.css") << "body { color: #38bdf8; }";
        std::ofstream(tmp_pub / "index.html") << "<h1>Index</h1>";
    }

    auto app = WebApp::create({.port = 0}).use_defaults(false);
    app.serve_static("/assets", tmp_pub);

    app.get("/cookie-demo", [](web::HttpContext& c) {
        auto theme = c.cookie_or("theme", "light");
        c.set_cookie(web::Cookie{.name = "sid", .value = "abc123", .max_age_seconds = 3600, .http_only = true, .secure = true, .same_site = web::SameSite::Strict});
        c.set_cookie(web::Cookie{.name = "theme", .value = "dark", .http_only = false});
        c.clear_cookie("old_tok");
        c.json(200, H{{"incoming_theme", theme}});
    });

    http::HttpRequest r_ck;
    r_ck.method = "GET";
    r_ck.path = "/cookie-demo";
    r_ck.headers.set("Cookie", "theme=midnight; other=\"quoted\"");
    auto resp_ck = app.dispatch(r_ck);
    GF_CHECK(resp_ck.status == 200 && Json::parse(resp_ck.body)["incoming_theme"] == "midnight");
    GF_CHECK(resp_ck.set_cookies.size() == 3);
    const std::string wire = resp_ck.serialize(true);
    GF_CHECK(wire.find("Set-Cookie: sid=abc123; Path=/; Max-Age=3600; HttpOnly; Secure; SameSite=Strict\r\n") != std::string::npos);
    GF_CHECK(wire.find("Set-Cookie: old_tok=; Path=/; Max-Age=0;") != std::string::npos);

    // Static file 200 + MIME + ETag
    http::HttpRequest r_css;
    r_css.method = "GET";
    r_css.path = "/assets/app.css";
    auto resp_css = app.dispatch(r_css);
    GF_CHECK(resp_css.status == 200);
    GF_CHECK(resp_css.headers.get_or("Content-Type").find("text/css") != std::string::npos);
    const std::string etag = resp_css.headers.get_or("ETag");
    GF_CHECK(etag.starts_with("W/\""));

    // Conditional ETag -> 304 Not Modified
    r_css.headers.set("If-None-Match", etag);
    auto resp_304 = app.dispatch(r_css);
    GF_CHECK(resp_304.status == 304 && resp_304.body.empty());

    // Path traversal blocked -> 403 Forbidden
    http::HttpRequest r_trav;
    r_trav.method = "GET";
    r_trav.path = "/assets/../secret.txt";
    auto resp_trav = app.dispatch(r_trav);
    GF_CHECK(resp_trav.status == 403);

    std::filesystem::remove_all(tmp_pub, ec);
    std::cout << "[PASS] Test 3: RFC 6265 Multi-Cookies + Static File Server (MIME, ETag 304, Traversal 403)\n";
}

static void test_04_cors_security_headers_request_id_and_rps_limiter() {
    auto app = WebApp::create({.port = 0})
        .use_request_id()
        .use_security_headers({.content_security_policy = "default-src 'self'"})
        .use_cors({.allowed_origins = {"https://app.forge.dev"}, .allow_credentials = true})
        .use_rate_limit_rps({.requests_per_sec = 1.0, .burst = 2});

    app.get("/api/data", [](web::HttpContext& c) {
        c.json(200, H{{"req_id", c.get<std::string>("request_id").value_or("")}});
    });

    // 1. Preflight OPTIONS -> 204 with CORS headers
    http::HttpRequest r_opt;
    r_opt.method = "OPTIONS";
    r_opt.path = "/api/data";
    r_opt.headers.set("Origin", "https://app.forge.dev");
    auto resp_opt = app.dispatch(r_opt);
    GF_CHECK(resp_opt.status == 204);
    GF_CHECK(resp_opt.headers.get_or("Access-Control-Allow-Origin") == "https://app.forge.dev");
    GF_CHECK(resp_opt.headers.get_or("Access-Control-Allow-Credentials") == "true");
    GF_CHECK(resp_opt.headers.get_or("Vary") == "Origin");
    GF_CHECK(resp_opt.headers.get_or("X-Content-Type-Options") == "nosniff");
    GF_CHECK(resp_opt.headers.get_or("X-Frame-Options") == "DENY");
    GF_CHECK(resp_opt.headers.get_or("Content-Security-Policy") == "default-src 'self'");

    // 2. Token bucket burst = 2 (same IP): 1st and 2nd pass, 3rd returns 429 + Retry-After
    auto make_api_req = [](std::string ip, std::string rid = "") {
        http::HttpRequest r;
        r.method = "GET";
        r.path = "/api/data";
        r.remote_addr = ip + ":51234";
        if (!rid.empty()) r.headers.set("X-Request-Id", std::move(rid));
        return r;
    };

    auto r1 = app.dispatch(make_api_req("10.0.0.5", "client-trace-42"));
    GF_CHECK(r1.status == 200);
    GF_CHECK(r1.headers.get_or("X-Request-Id") == "client-trace-42");
    GF_CHECK(Json::parse(r1.body)["req_id"] == "client-trace-42");
    GF_CHECK(r1.headers.get_or("X-RateLimit-Remaining") == "1");

    auto r2 = app.dispatch(make_api_req("10.0.0.5"));
    GF_CHECK(r2.status == 200);
    GF_CHECK(r2.headers.get_or("X-Request-Id").starts_with("gf_"));
    GF_CHECK(r2.headers.get_or("X-RateLimit-Remaining") == "0");

    auto r3 = app.dispatch(make_api_req("10.0.0.5"));
    GF_CHECK(r3.status == 429);
    GF_CHECK(!r3.headers.get_or("Retry-After").empty());

    // Different IP gets its own fresh bucket
    auto r_other = app.dispatch(make_api_req("10.0.0.9"));
    GF_CHECK(r_other.status == 200);

    std::cout << "[PASS] Test 4: CORS Preflight, Security Headers, Request-Id & Token-Bucket RPS Rate Limiter\n";
}

int main() {
    std::cout << "==============================================================\n";
    std::cout << "  goforge Stage 9 Tests: Forge Config, Cookies, Static & MW\n";
    std::cout << "==============================================================\n";
    test_01_layered_config_secret_and_validation();
    test_02_webapp_from_config_and_forge_templates_pulse();
    test_03_cookies_and_static_files();
    test_04_cors_security_headers_request_id_and_rps_limiter();
    std::cout << "==============================================================\n";
    std::cout << "  ALL 4 STAGE 9 TESTS PASSED!\n";
    std::cout << "==============================================================\n";
    return 0;
}

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

#include "goforge/goforge.hpp"

using namespace std::chrono_literals;
using namespace goforge;

#define GF_CHECK(cond)                                                                        \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            std::cerr << "[FAIL] " << #cond << " at " << __FILE__ << ":" << __LINE__ << "\n"; \
            std::exit(1);                                                                     \
        }                                                                                     \
    } while (0)

struct OrderPaidEvent {
    std::int64_t order_id{0};
    std::int64_t amount_cents{0};
};

static void test_01_crypto_jwt_purpose_isolation_and_csrf() {
    // 1. FIPS 180-4 SHA-256 vector for "abc"
    GF_CHECK(security::sha256_hex("abc") ==
             "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    // 2. RFC 4231 Test Case 2 HMAC-SHA256 ("Jefe", "what do ya want for nothing?")
    GF_CHECK(security::hmac_sha256_hex("Jefe", "what do ya want for nothing?") ==
             "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");

    // 3. Constant-time equal & webhook HMAC verifier
    GF_CHECK(security::constant_time_equal("abcdef", "abcdef"));
    GF_CHECK(!security::constant_time_equal("abcdef", "abcdeg"));
    GF_CHECK(!security::constant_time_equal("abcdef", "abc"));

    const std::string body = R"({"event":"payment.captured","id":42})";
    const std::string sig = "sha256=" + security::hmac_sha256_hex("whsec_live", body);
    GF_CHECK(security::verify_hmac_signature("whsec_live", body, sig));
    GF_CHECK(!security::verify_hmac_signature("whsec_wrong", body, sig));

    // 4. HS256 JWT with purpose-claim isolation & role middleware
    security::JwtEngine jwt(Secret("super-strong-forge-jwt-secret-2026"));
    const std::string api_tok = jwt.issue({.sub = "usr_7", .purpose = "api_access", .role = "member"}, 300s);
    const std::string adm_tok = jwt.issue({.sub = "adm_1", .purpose = "admin_panel", .role = "admin"}, 300s);

    auto ok_api = jwt.verify(api_tok, "api_access");
    GF_CHECK(ok_api.has_value() && ok_api->sub == "usr_7" && ok_api->role == "member");
    // Purpose isolation: api_access token MUST NOT verify as admin_panel!
    GF_CHECK(!jwt.verify(api_tok, "admin_panel").has_value());
    // Tampered token rejected
    std::string tampered = api_tok;
    tampered.back() = (tampered.back() == 'A') ? 'B' : 'A';
    GF_CHECK(!jwt.verify(tampered, "api_access").has_value());
    // Expired token rejected
    const std::string expired = jwt.issue({.sub = "old", .purpose = "api_access", .role = "member"}, std::chrono::seconds(-10));
    GF_CHECK(!jwt.verify(expired, "api_access").has_value());

    // 5. JWT middleware + CSRF middleware on WebApp
    security::CsrfGuard csrf(Secret("csrf-secret-key-2026"));
    auto app = WebApp::create({.port = 0}).use_defaults(false);

    auto admin_grp = app.group("/admin");
    admin_grp.use(jwt.bearer_middleware("admin_panel", "admin"));
    admin_grp.use(csrf.middleware("sid", "X-CSRF-Token"));
    admin_grp.post("/action", [](web::HttpContext& c) {
        c.json(200, H{{"sub", c.get<std::string>("auth_subject").value_or("")}});
    });

    auto make_post = [&](std::string bearer, std::string cookie_hdr, std::string csrf_hdr) {
        http::HttpRequest r;
        r.method = "POST";
        r.path = "/admin/action";
        if (!bearer.empty()) r.headers.set("Authorization", "Bearer " + bearer);
        if (!cookie_hdr.empty()) r.headers.set("Cookie", cookie_hdr);
        if (!csrf_hdr.empty()) r.headers.set("X-CSRF-Token", csrf_hdr);
        return r;
    };

    GF_CHECK(app.dispatch(make_post("", "", "")).status == 401);
    GF_CHECK(app.dispatch(make_post(api_tok, "", "")).status == 401); // wrong purpose
    GF_CHECK(app.dispatch(make_post(adm_tok, "sid=sess_99", "")).status == 403); // missing CSRF
    const std::string valid_csrf = csrf.generate("sess_99");
    auto r_ok = app.dispatch(make_post(adm_tok, "sid=sess_99", valid_csrf));
    GF_CHECK(r_ok.status == 200 && Json::parse(r_ok.body)["sub"] == "adm_1");

    std::cout << "[PASS] Test 1: Forge Security (SHA-256, HMAC-SHA256, HS256 JWT purpose isolation & CSRF)\n";
}

static void test_02_event_bus_async_dispatch_and_graceful_drain() {
    bus::EventBus eb(128);
    std::atomic<std::int64_t> total_cents{0};
    std::atomic<int> topic_hits{0};
    std::atomic<int> err_hits{0};

    eb.set_error_handler([&](std::string_view, const std::string&) {
        err_hits.fetch_add(1, std::memory_order_relaxed);
    });

    auto sub1 = eb.subscribe<OrderPaidEvent>([&](const OrderPaidEvent& ev) {
        total_cents.fetch_add(ev.amount_cents, std::memory_order_relaxed);
    });
    auto sub_bad = eb.subscribe<OrderPaidEvent>([](const OrderPaidEvent&) {
        throw std::runtime_error("subscriber fault isolated");
    });
    auto sub_topic = eb.subscribe_topic("webhooks.sent", [&](const Json& j) {
        if (j.value("ok", false)) topic_hits.fetch_add(1, std::memory_order_relaxed);
    });
    GF_CHECK(eb.subscriber_count() == 3);

    eb.start();
    for (int i = 1; i <= 10; ++i) {
        eb.publish(OrderPaidEvent{i, 100});
        eb.publish_topic("webhooks.sent", H{{"ok", true}, {"id", i}});
    }
    // stop() drains every queued event deterministically before returning!
    eb.stop();

    GF_CHECK(total_cents.load() == 1000);
    GF_CHECK(topic_hits.load() == 10);
    GF_CHECK(err_hits.load() == 10);
    GF_CHECK(eb.error_count() == 10);

    GF_CHECK(eb.unsubscribe(sub1));
    GF_CHECK(eb.unsubscribe(sub_bad));
    GF_CHECK(eb.unsubscribe(sub_topic));
    GF_CHECK(eb.subscriber_count() == 0);

    std::cout << "[PASS] Test 2: Forge Bus (typed & JSON topic pub/sub, error isolation, graceful drain)\n";
}

static void test_03_memory_cache_lru_ttl_and_metrics() {
    cache::MemoryCache<std::string, int> c({.max_entries = 2, .default_ttl = 5000ms});
    c.put("a", 1);
    c.put("b", 2);
    // Access "a" so "b" becomes LRU
    auto va = c.get("a");
    GF_CHECK(va.has_value() && *va == 1);

    // Insert "c" -> evicts "b"
    c.put("c", 3);
    GF_CHECK(!c.get("b").has_value());
    GF_CHECK(c.evictions() == 1);
    GF_CHECK(c.get("c").value_or(0) == 3);

    // Cache-aside get_or_set
    int loads = 0;
    int v1 = c.get_or_set("computed", [&]() { ++loads; return 42; });
    int v2 = c.get_or_set("computed", [&]() { ++loads; return 99; });
    GF_CHECK(v1 == 42 && v2 == 42 && loads == 1);

    // TTL expiration
    c.put("ephemeral", 77, 20ms);
    GF_CHECK(c.get("ephemeral").value_or(0) == 77);
    gorun::sleep_for(35ms);
    GF_CHECK(!c.get("ephemeral").has_value());
    GF_CHECK(c.hit_rate() > 0.5);

    std::cout << "[PASS] Test 3: Forge Cache (O(1) LRU eviction, TTL expiry, get_or_set & hit-rate)\n";
}

static void test_04_scheduler_and_webapp_integration() {
    auto app = WebApp::create({.port = 0}).use_defaults(false);

    std::atomic<int> ticks{0};
    std::atomic<int> job_errors{0};
    app.scheduler().set_error_handler([&](std::string_view, const std::string&) {
        job_errors.fetch_add(1, std::memory_order_relaxed);
    });

    app.every(15ms, "heartbeat", [&](gorun::Context) {
        ticks.fetch_add(1, std::memory_order_relaxed);
    }, /*run_immediately=*/true);

    app.every(20ms, "flaky-job", [&](gorun::Context) {
        throw std::runtime_error("transient error");
    }, /*run_immediately=*/true);

    app.get("/cached", [](web::HttpContext& c, cache::JsonCache& jc, bus::EventBus& eb) {
        auto val = jc.get_or_set("greeting", []() { return H{{"msg", "from-cache"}}; });
        eb.publish_topic("cache.read", val);
        c.json(200, val);
    });

    std::atomic<int> bus_reads{0};
    app.events().subscribe_topic("cache.read", [&](const Json&) {
        bus_reads.fetch_add(1, std::memory_order_relaxed);
    });

    app.start();
    gorun::sleep_for(65ms);

    http::HttpRequest req;
    req.method = "GET";
    req.path = "/cached";
    auto r = app.dispatch(req);
    GF_CHECK(r.status == 200 && Json::parse(r.body)["msg"] == "from-cache");

    // Graceful stop drains HTTP, Scheduler, and EventBus cleanly
    auto stop_errs = app.stop();
    GF_CHECK(stop_errs.empty());
    GF_CHECK(ticks.load() >= 2);
    GF_CHECK(job_errors.load() >= 1);
    GF_CHECK(bus_reads.load() == 1);

    auto stats = app.scheduler().stats();
    GF_CHECK(stats.size() == 2 && stats[0].name == "heartbeat" && stats[0].runs >= 2);
    GF_CHECK(stats[1].name == "flaky-job" && stats[1].failures >= 1);

    std::cout << "[PASS] Test 4: Forge Scheduler (periodic ticks, fault isolation) & WebApp DI integration\n";
}

int main() {
    std::cout << "==============================================================\n";
    std::cout << "  goforge Stage 10 Tests: Security, EventBus, Cache, Scheduler\n";
    std::cout << "==============================================================\n";
    test_01_crypto_jwt_purpose_isolation_and_csrf();
    test_02_event_bus_async_dispatch_and_graceful_drain();
    test_03_memory_cache_lru_ttl_and_metrics();
    test_04_scheduler_and_webapp_integration();
    std::cout << "==============================================================\n";
    std::cout << "  ALL 4 STAGE 10 TESTS PASSED!\n";
    std::cout << "==============================================================\n";
    return 0;
}

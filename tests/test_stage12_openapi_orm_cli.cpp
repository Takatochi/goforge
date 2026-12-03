#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "goforge/goforge.hpp"

using namespace goforge;
using namespace goforge::query;
using namespace goforge::data;

namespace {

int g_failed = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] Line " << line << ": " << expr << "\n";
        ++g_failed;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

struct Invoice {
    std::int64_t id{0};
    std::string customer;
    std::string status{"open"};
    double amount{0.0};
    std::optional<std::string> notes;
    std::optional<std::string> deleted_at;
};

struct AuditToken {
    std::int64_t id{0};
    std::string label;
    std::optional<std::int64_t> deleted_at;
};

} // namespace

GOFORGE_MODEL_TABLE(Invoice, "invoices", id, customer, status, amount, notes, deleted_at)
GOFORGE_MODEL_TABLE(AuditToken, "audit_tokens", id, label, deleted_at)

namespace {

bool approx(double a, double b, double eps = 1e-6) {
    return std::fabs(a - b) <= eps;
}

void test_01_orm_aggregates() {
    // 1. Verify Postgres SQL compilation for aggregates + soft-delete filter
    auto pg_drv = std::make_shared<RecordingDbDriver>(SqlDialect::Postgres);
    DbContext pg_db(pg_drv);
    auto pg_q = pg_db.set<Invoice>()
        .where(col(&Invoice::status) == std::string("paid"))
        .to_aggregate_sql("SUM", &Invoice::amount);
    CHECK(pg_q.sql.find("SELECT SUM(\"amount\") FROM \"invoices\" WHERE \"deleted_at\" IS NULL AND \"status\" = $1") != std::string::npos);
    CHECK(pg_q.params.size() == 1);

#if defined(GOFORGE_HAS_SQLITE) && GOFORGE_HAS_SQLITE
    auto drv = std::make_shared<SqliteDriver>(":memory:");
    DbContext db(drv);
    db.ensure_created<Invoice>();

    // Empty table semantics
    CHECK(approx(db.set<Invoice>().sum(&Invoice::amount), 0.0));
    CHECK(!db.set<Invoice>().avg(&Invoice::amount).has_value());
    CHECK(!db.set<Invoice>().min(&Invoice::amount).has_value());
    CHECK(!db.set<Invoice>().max(&Invoice::amount).has_value());

    db.add(Invoice{0, "Acme", "paid", 100.50, "Q1", std::nullopt});
    db.add(Invoice{0, "Beta", "paid", 250.00, std::nullopt, std::nullopt});
    db.add(Invoice{0, "Gamma", "open", 49.50, std::nullopt, std::nullopt});
    db.add(Invoice{0, "Delta", "paid", 400.00, "VIP", std::nullopt});
    db.save_changes();

    CHECK(approx(db.set<Invoice>().sum(&Invoice::amount), 800.00));
    CHECK(approx(*db.set<Invoice>().avg(&Invoice::amount), 200.00));
    CHECK(approx(*db.set<Invoice>().min(&Invoice::amount), 49.50));
    CHECK(approx(*db.set<Invoice>().max(&Invoice::amount), 400.00));

    auto paid = db.set<Invoice>().where(col(&Invoice::status) == std::string("paid"));
    CHECK(approx(paid.sum(&Invoice::amount), 750.50));
    CHECK(approx(*paid.min(&Invoice::amount), 100.50));
    CHECK(approx(*paid.max(&Invoice::amount), 400.00));
#endif

    std::cout << "[PASS] Test 1: Forge Data ORM SQL Aggregates (SUM/AVG/MIN/MAX + multi-dialect SQL)\n";
}

void test_02_orm_soft_deletes_and_restore() {
#if defined(GOFORGE_HAS_SQLITE) && GOFORGE_HAS_SQLITE
    auto drv = std::make_shared<SqliteDriver>(":memory:");
    DbContext db(drv);
    db.ensure_created<Invoice, AuditToken>();

    Invoice i1{0, "Acme", "paid", 100.0, std::nullopt, std::nullopt};
    Invoice i2{0, "Beta", "open", 200.0, std::nullopt, std::nullopt};
    Invoice i3{0, "Gamma", "open", 300.0, std::nullopt, std::nullopt};
    db.add(i1);
    db.add(i2);
    db.add(i3);
    db.save_changes();

    CHECK(db.set<Invoice>().count() == 3);

    // Soft-delete i2 (ISO-8601 UTC string stamp)
    CHECK(db.set<Invoice>().soft_delete_now(i2.id) == 1);
    CHECK(db.set<Invoice>().soft_delete_now(i2.id) == 0); // already soft-deleted

    // Default queries automatically exclude soft-deleted rows!
    CHECK(db.set<Invoice>().count() == 2);
    CHECK(!db.set<Invoice>().find(i2.id).has_value());
    CHECK(approx(db.set<Invoice>().sum(&Invoice::amount), 400.0));

    // with_deleted() sees all 3; only_deleted() sees only i2 with populated ISO-8601 deleted_at
    CHECK(db.set<Invoice>().with_deleted().count() == 3);
    auto found_deleted = db.set<Invoice>().with_deleted().find(i2.id);
    CHECK(found_deleted.has_value());
    CHECK(found_deleted->deleted_at.has_value() && found_deleted->deleted_at->size() == 20);
    CHECK(found_deleted->deleted_at->back() == 'Z');

    auto trash = db.set<Invoice>().only_deleted().to_vec();
    CHECK(trash.size() == 1 && trash[0].id == i2.id);

    // Restore i2
    CHECK(db.set<Invoice>().restore_now(i2.id) == 1);
    CHECK(db.set<Invoice>().count() == 3);
    CHECK(db.set<Invoice>().find(i2.id).has_value());

    // Bulk soft_delete_where + purge with only_deleted().delete_where()
    CHECK(db.set<Invoice>().soft_delete_where(col(&Invoice::status) == std::string("open")) == 2);
    CHECK(db.set<Invoice>().count() == 1);
    CHECK(db.set<Invoice>().only_deleted().count() == 2);
    CHECK(db.set<Invoice>().only_deleted().delete_where() == 2);
    CHECK(db.set<Invoice>().with_deleted().count() == 1);

    // Integer Unix-epoch soft-delete column (AuditToken)
    AuditToken tok{0, "session-1", std::nullopt};
    db.set<AuditToken>().insert_now(tok);
    CHECK(db.set<AuditToken>().soft_delete_now(tok.id) == 1);
    auto deleted_tok = db.set<AuditToken>().only_deleted().first();
    CHECK(deleted_tok.has_value() && deleted_tok->deleted_at.has_value() && *deleted_tok->deleted_at > 1700000000);
    CHECK(db.set<AuditToken>().restore_where() == 1);
    CHECK(db.set<AuditToken>().count() == 1);
#endif

    std::cout << "[PASS] Test 2: Automatic Soft Deletes (ISO-8601 & Unix epoch), with_deleted/only_deleted & Restore\n";
}

void test_03_auto_openapi_3_1_and_explorer() {
    auto app = WebApp::create().use_defaults(false);

    app.get("/api/v1/invoices", [](web::HttpContext& c) { c.json(200, Json::array()); });
    app.post("/api/v1/invoices", [](web::HttpContext& c) { c.json(201, H{{"ok", true}}); });
    app.get("/api/v1/invoices/:id", [](web::HttpContext& c) { c.json(200, H{{"id", c.param("id")}}); });
    app.get("/__goforge/internal/ping", [](web::HttpContext& c) { c.text(200, "pong"); });

    app.openapi()
       .info({.title = "Billing Forge API", .version = "1.0.0", .description = "Invoice ledger API", .server_url = "https://api.example.com"})
       .add_bearer_security("BearerAuth")
       .register_model<Invoice>("Invoice")
       .annotate("POST", "/api/v1/invoices", {
           .summary = "Create an invoice",
           .description = "Persists a new invoice into the ledger",
           .tag = "billing",
           .request_schema = "Invoice",
           .response_schema = "Invoice",
           .success_status = 201,
           .bearer_auth = true
       });
    app.mount_openapi("/openapi.json", "/docs");

    // Verify Router::routes() introspection
    CHECK(app.routes().size() >= 6);

    // Fetch /openapi.json via zero-socket dispatch
    http::HttpRequest spec_req;
    spec_req.method = "GET";
    spec_req.path = "/openapi.json";
    auto spec_res = app.dispatch(spec_req);
    CHECK(spec_res.status == 200);

    auto spec = Json::parse(spec_res.body);
    CHECK(spec["openapi"] == "3.1.0");
    CHECK(spec["info"]["title"] == "Billing Forge API");
    CHECK(spec["servers"][0]["url"] == "https://api.example.com");

    // Internal /__goforge/* and /openapi.json / /docs routes are excluded from paths
    CHECK(!spec["paths"].contains("/__goforge/internal/ping"));
    CHECK(!spec["paths"].contains("/openapi.json"));
    CHECK(!spec["paths"].contains("/docs"));

    // Path param :id -> {id} conversion + automatic parameter definition
    CHECK(spec["paths"].contains("/api/v1/invoices/{id}"));
    auto& get_by_id = spec["paths"]["/api/v1/invoices/{id}"]["get"];
    CHECK(get_by_id["parameters"].size() == 1);
    CHECK(get_by_id["parameters"][0]["name"] == "id");
    CHECK(get_by_id["parameters"][0]["in"] == "path");
    CHECK(get_by_id["tags"][0] == "invoices");

    // Annotated POST route
    auto& post_inv = spec["paths"]["/api/v1/invoices"]["post"];
    CHECK(post_inv["summary"] == "Create an invoice");
    CHECK(post_inv["tags"][0] == "billing");
    CHECK(post_inv["requestBody"]["content"]["application/json"]["schema"]["$ref"] == "#/components/schemas/Invoice");
    CHECK(post_inv["responses"].contains("201"));
    CHECK(post_inv["security"][0].contains("BearerAuth"));

    // Compile-time schema_for<Invoice>() verification
    auto& inv_schema = spec["components"]["schemas"]["Invoice"];
    CHECK(inv_schema["type"] == "object");
    CHECK(inv_schema["properties"]["id"]["type"] == "integer");
    CHECK(inv_schema["properties"]["amount"]["type"] == "number");
    CHECK(inv_schema["properties"]["customer"]["type"] == "string");
    // Optional field -> OpenAPI 3.1 nullable array ["string", "null"] and NOT in required
    CHECK(inv_schema["properties"]["notes"]["type"].is_array());
    CHECK(inv_schema["properties"]["notes"]["type"][0] == "string");
    CHECK(inv_schema["properties"]["notes"]["type"][1] == "null");
    const auto req_fields = inv_schema["required"].get<std::vector<std::string>>();
    CHECK(std::find(req_fields.begin(), req_fields.end(), "customer") != req_fields.end());
    CHECK(std::find(req_fields.begin(), req_fields.end(), "notes") == req_fields.end());

    // Fetch /docs offline interactive Forge API Explorer
    http::HttpRequest docs_req;
    docs_req.method = "GET";
    docs_req.path = "/docs";
    auto docs_res = app.dispatch(docs_req);
    CHECK(docs_res.status == 200);
    CHECK(docs_res.body.find("Billing Forge API") != std::string::npos);
    CHECK(docs_res.body.find("/openapi.json") != std::string::npos);

    std::cout << "[PASS] Test 3: Zero-Tool Auto OpenAPI 3.1.0 Generator & Offline Forge API Explorer\n";
}

void test_04_standalone_openapi_mount_and_route_dedup() {
    web::Router router;
    router.get("/items/:slug", [](web::HttpContext& c) { c.text(200, "v1"); });
    router.get("/items/:slug", [](web::HttpContext& c) { c.text(200, "v2"); }); // override same route
    CHECK(router.routes().size() == 1);

    // Mount from a temporary OpenApiBuilder (must copy safely without dangling `this`)
    openapi::OpenApiBuilder{}
        .info({.title = "TempSafe API", .version = "1.0.0"})
        .mount(router, "/spec.json", "/explorer");

    http::HttpRequest req;
    req.method = "GET";
    req.path = "/spec.json";
    auto res = router.dispatch(req);
    CHECK(res.status == 200);
    auto j = Json::parse(res.body);
    CHECK(j["info"]["title"] == "TempSafe API");
    CHECK(j["paths"].contains("/items/{slug}"));

    std::cout << "[PASS] Test 4: Temporary-Safe OpenApiBuilder::mount() & Router Route Deduplication\n";
}

} // namespace

int main() {
    std::cout << std::unitbuf;
    std::cout << "==============================================================\n";
    std::cout << "  goforge Stage 12 Tests: OpenAPI 3.1, ORM Aggregates & SoftDelete\n";
    std::cout << "==============================================================\n";

    try {
        test_01_orm_aggregates();
        test_02_orm_soft_deletes_and_restore();
        test_03_auto_openapi_3_1_and_explorer();
        test_04_standalone_openapi_mount_and_route_dedup();
    } catch (const std::exception& ex) {
        std::cerr << "[EXCEPTION] " << ex.what() << "\n";
        return 1;
    }

    if (g_failed > 0) {
        std::cerr << "\n" << g_failed << " assertion(s) FAILED.\n";
        return 1;
    }
    std::cout << "==============================================================\n";
    std::cout << "  ALL 4 STAGE 12 TESTS PASSED!\n";
    std::cout << "==============================================================\n";
    return 0;
}

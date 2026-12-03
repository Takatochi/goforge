# Changelog

All notable changes to `goforge` are documented in this file.

## [v1.0.0] - 2026-12-03

### Added
- **Zero-Tool Auto OpenAPI 3.1.0 & Offline Forge API Explorer (`include/goforge/web/openapi.hpp`, `web/router.hpp`, `web_app.hpp` — Stage 12):**
  - Added `Router::routes()` / `WebApp::routes()` route introspection (`RouteInfo` with method, normalized path, and captured `:param`/`*wildcard` names) with automatic route-override deduplication.
  - Added compile-time JSON Schema 2020-12 generator `goforge::openapi::schema_for<Model>()` from `GOFORGE_MODEL` / `GOFORGE_MODEL_TABLE` metadata (mapping `std::optional<T>` to nullable `[type, "null"]` and auto-populating `required`).
  - Added `OpenApiBuilder` (`info()`, `register_model<M>()`, `register_schema()`, `add_bearer_security()`, `annotate()`, `build()`, `mount()`, `mount_shared()`) and `WebApp::openapi()` / `WebApp::mount_openapi("/openapi.json", "/docs")` serving a zero-CDN interactive dark API Explorer.
- **Forge Data ORM SQL Aggregates & Automatic Soft Deletes (`include/goforge/data/db_context.hpp` — Stage 12):**
  - Added parameterized SQL aggregate methods on `DbSet<T>`: `to_aggregate_sql()`, `sum()`, `avg()`, `min()`, and `max()` across SQLite, PostgreSQL, and MySQL.
  - Added zero-macro compile-time `deleted_at` soft-delete detection (supports both ISO-8601 UTC `std::optional<std::string>` and Unix-epoch `std::optional<std::int64_t>`): default queries filter `"deleted_at" IS NULL`; added `with_deleted()`, `only_deleted()`, `soft_delete_now()`, `soft_delete_where()`, `restore_now()`, and `restore_where()`.
- **Official Native C++20 `forge` CLI (`tools/forge_cli.cpp` — Stage 12):**
  - Added `forge` executable target (`GOFORGE_BUILD_TOOLS=ON`) with `forge version`, `forge list`, `forge new <template> <dir> [--name=<proj>] [--force]`, `forge config check <file> [--prefix=APP_]` (with automatic `Secret` redaction), and `forge doctor`.
- **Stage 12 Test Suite (`tests/test_stage12_openapi_orm_cli.cpp`) & Docs:**
  - Added 4 comprehensive tests covering SQL aggregates, ISO-8601 & Unix-epoch soft deletes/restore, Auto OpenAPI 3.1 + offline Explorer, and standalone safe `mount()` (**67 tests across 12 suites**).
  - Added dedicated `docs/openapi-cli.html` (23-page documentation portal) and regenerated `single_include/goforge/goforge.hpp` (**31 inlined headers**).

## [v0.8.0] - 2026-12-03

### Added
- **URL-Encoded Forms & RFC 7578 Multipart File Upload Parser (`include/goforge/web/forms.hpp` — Stage 11):**
  - Added `parse_urlencoded_form()`, `extract_multipart_boundary()`, `parse_multipart_form()`, `UploadedFile`, and `MultipartForm` (`field()`, `file()`, `files_named()`), binary-safe with embedded NUL preservation.
  - Added `HttpContext::form_fields()` and `HttpContext::multipart()` helpers.
- **Cooperative SSE & Streaming Responses (`include/goforge/http/http_types.hpp`, `http/http_server.hpp`, `web/context.hpp` — Stage 11):**
  - Added `StreamWriter` (`write()`, `write_sse()`, `write_sse_comment()`), `HttpResponse::stream_fn`, `serialize_headers_only()`, zero-socket unit-test helper `HttpResponse::capture_stream()`, and `HttpContext::sse()` / `HttpContext::stream()`.
  - Upgraded `HttpServer::handle_connection()` to flush headers immediately and execute streaming callbacks cooperatively on the connection's `gorun` fiber.
- **Native `gorun::net` Async `HttpClient` (`include/goforge/http/http_client.hpp` — Stage 11):**
  - Zero-dependency outbound HTTP/1.1 client built directly on `gorun::net::TcpStream` (no libcurl, no Asio) with `get()`, `post_json()`, `put_json()`, `del()`, `send()`, `localhost` fast-path + `getaddrinfo` DNS, `Content-Length`, `Transfer-Encoding: chunked`, and EOF decoding.
- **Forge Pulse Real-Time SSE Push (`include/goforge/web/live.hpp`, `web_app.hpp` — Stage 11):**
  - Added `Component::enable_sse_push()`, automatic `GET /__goforge/live/stream?sid=<id>` SSE endpoint in `LiveEngine::mount_runtime()`, `EventSource` live DOM morphing in `kLiveClientJs`, `LiveEngine::push_update()`, `LiveEngine::broadcast_update()`, and `WebApp::pulse_engine()`.
- **Stage 11 Test Suite (`tests/test_stage11_realtime_client.cpp`) & Docs:**
  - Added 4 tests covering URL-encoded & multipart file uploads, live TCP `HttpClient` + SSE streaming, zero-socket `capture_stream()`, and Forge Pulse real-time SSE `broadcast_update()` (**63 tests across 11 suites**).
  - Added dedicated `docs/realtime-client.html` (22-page documentation portal) and regenerated `single_include/goforge/goforge.hpp` (**30 inlined headers**).

## [v0.7.0] - 2026-12-03

### Added
- **Forge Security Kit (`include/goforge/security/crypto.hpp` — Stage 10):**
  - Zero-dependency pure C++20 FIPS 180-4 SHA-256 (`sha256_bytes`, `sha256_hex`), RFC 2104 HMAC-SHA256 (`hmac_sha256_bytes`, `hmac_sha256_hex`), timing-safe `constant_time_equal`, RFC 4648 Base64URL (`base64url_encode`, `base64url_decode`), and webhook signature verifier (`verify_hmac_signature`).
  - Stateless HS256 `JwtEngine` with mandatory `purpose`-claim isolation, expiry checks, and ready-to-mount `bearer_middleware(expected_purpose, required_role)` (`401`/`403`).
  - Stateless HMAC-bound `CsrfGuard` + mutating-verb CSRF middleware (`403`).
- **Forge Bus (`include/goforge/event_bus.hpp` — Stage 10):**
  - Fiber-backed in-process Pub/Sub `EventBus` on `gorun::Channel` supporting both strongly-typed C++ events (`publish<E>`) and string-topic JSON events (`publish_topic`), subscriber panic isolation, `unsubscribe`, and deterministic graceful draining on `Lifecycle` stop.
- **Forge Cache (`include/goforge/cache.hpp` — Stage 10):**
  - Cooperative fiber-safe O(1) LRU + per-entry TTL `MemoryCache<K, V>` (`JsonCache`, `StringCache`) with `get_or_set()`, `purge_expired()`, and lock-free `hits()` / `misses()` / `evictions()` / `hit_rate()` metrics.
- **Forge Scheduler (`include/goforge/scheduler.hpp` — Stage 10):**
  - Periodic background job runner (`Scheduler::every()`, `WebApp::every()`) built on `gorun::select` with fault isolation, per-job `runs`/`failures`/`last_duration_us` stats, and sub-millisecond graceful cancellation via `Lifecycle`.
- **Stage 10 Test Suite (`tests/test_stage10_platform_kit.cpp`) & Docs:**
  - Added 4 comprehensive tests covering all 4 new subsystems (**59 tests across 10 suites**).
  - Added dedicated `docs/platform-kit.html` (21-page documentation portal) and regenerated `single_include/goforge/goforge.hpp` (**28 inlined headers**).

## [v0.6.0] - 2026-12-03

### Added
- **Forge Config (`include/goforge/config.hpp` — Stage 9):**
  - Layered configuration builder (`Config::builder()`) with strict precedence: Defaults < JSON file < Profile override (`config.<env>.json`) < `.env` file (`#` comments, `export`, quotes, `${VAR}` interpolation, `__` nesting) < Environment variables (`APP_HTTP__PORT`) < CLI flags (`--http.port=9090`, `--no-debug`) < programmatic `.set()`.
  - Built-in `goforge::Secret` redacted type (prints `"[REDACTED]"` in `std::ostream`, JSON, and `Config::dump_safe()`, which also auto-redacts sensitive keys like `secret`/`password`/`token`/`dsn`).
  - Typed section binding (`cfg.bind<Section>("section")`) with automatic `.validate()` fail-fast checks, `cfg.register_section<Section>(builder, path)`, and `WebApp::from_config(cfg)` auto-wiring.
- **HTTP Essentials (`web/cookies.hpp`, `web/static_files.hpp`, `web/middleware.hpp` — Stage 9):**
  - RFC 6265 multi-cookie support (`HttpResponse::set_cookies`, `HttpContext::cookie()`, `cookie_or()`, `set_cookie()`, `clear_cookie()`).
  - Safe static asset server (`WebApp::serve_static()`, `make_static_handler()`) with built-in MIME map, path-traversal protection (`403`), `Cache-Control`, and weak `ETag` (`304 Not Modified`).
  - Production middleware: `cors(CorsConfig)` (preflight `OPTIONS 204` + `Vary: Origin`), `security_headers(SecurityHeadersConfig)`, `request_id()` (`X-Request-Id`), and `rate_limit_rps(RateLimitRpsConfig)` (bounded per-IP/key token bucket with `429` + `Retry-After` + `X-RateLimit-Remaining`).
- **Original `goforge` Subsystem Identity (100% Backwards-Compatible):**
  - Added primary namespaces **`goforge::tpl`** (Forge Templates with `.forge.html` primary resolution + full `.blade.html` compatibility) and **`goforge::pulse`** (Forge Pulse fiber-backed reactive UI with full `goforge::live` compatibility), plus `WebApp::templates()` and `WebApp::pulse<Comp, Deps...>()`.
- **Stage 9 Test Suite (`tests/test_stage9_config_and_web.cpp`):**
  - Added 4 comprehensive tests covering layered config, `Secret` redaction, `WebApp::from_config()`, `.forge.html` + Forge Pulse, multi-cookies, static ETag/`304`/traversal `403`, CORS, security headers, `X-Request-Id`, and token-bucket RPS rate limiting (**55 tests across 9 suites**).
- **Documentation Portal Expanded to 20 Pages:**
  - Added dedicated `docs/config.html` and rebranded `README.md`, `docs/`, and packaging metadata around `goforge`'s own cohesive C++20 identity (**Forge Config**, **Forge Wire**, **Forge Router**, **Forge Query & Data**, **Forge Templates**, **Forge Pulse**).

### Changed
- Regenerated `single_include/goforge/goforge.hpp` (**24 inlined headers**).

## [v0.5.1] - 2026-12-02

### Added
- **Laravel / Go-Scale 19-Page Documentation Portal (`docs/`):**
  - Built a 3-column dark Darcula documentation site (`docs/docs.css`, `docs/docs.js`) featuring a left module sidebar, right sticky scrollspy Table of Contents, responsive mobile drawer, `Prev`/`Next` navigation, C++20 syntax highlighting, and 1-click code copy buttons.
  - Added **Ctrl+K / `/` instant global full-text search** backed by auto-generated `docs/search-index.js` (`scripts/build_docs_search_index.py`, indexing 126 sections, classes, directives, and recipes across all 19 pages).
  - Created **18 dedicated deep-dive pages** covering every header and concept:
    - Prologue & Guides: `getting-started.html`, `architecture.html`
    - Core, HTTP & Web: `di.html`, `lifecycle.html`, `http.html`, `router.html`, `webapp-json.html`
    - Data & UI: `query.html`, `orm.html`, `blade.html`, `livewire.html`
    - Security, Testing & Operations: `security.html`, `testing.html`, `observability.html`, `deployment.html`, `benchmarks.html` (microsecond-by-microsecond request anatomy)
    - Recipes & Boilerplates: `cookbook.html` (8 production recipes) and `templates.html` (interactive tabbed viewer + 1-click Copy/Download)
- **4 Verified Ready-to-Build Starter Project Templates (`templates/`):**
  - `templates/01-minimal-api/` — 30-line high-speed JSON API with DTO validation (no SQLite dependency).
  - `templates/02-rest-sqlite-crud/` — Full EF-style SQLite 3 ORM CRUD API with search & pagination.
  - `templates/03-blade-livewire-dashboard/` — Laravel Blade layouts (`views/*.blade.html`) + Livewire 3s polling dashboard with live hot-reload.
  - `templates/04-clean-architecture-service/` — Enterprise SOLID 5/5 `AppBuilder` microservice + multi-stage non-root `Dockerfile`.
  - All 4 templates syntax-checked with `GCC -std=c++20 -Wall -Wextra -Wpedantic` (0 warnings).

### Changed
- Updated `README.md`, `docs/index.html`, CMake version, and Conan/vcpkg package metadata to `v0.5.1`.

## [v0.5.0] - 2026-12-01

### Added
- **Laravel Blade Template Engine (`goforge::blade`, `include/goforge/web/blade.hpp` — Stage 8):**
  - Full AST-compiling template engine supporting `{{ expr }}` (automatic XSS HTML-escaping), `{!! expr !!}` (raw HTML), `{{-- comments --}}`, dot-path resolution (`kpi.gmv`, optional `$user.name` prefix), null-coalescing (`??`), comparisons and boolean expressions.
  - Directives: `@if` / `@elseif` / `@else` / `@endif`, `@unless` / `@endunless`, `@isset` / `@endisset`, `@empty` / `@endempty`, `@foreach` / `@endforeach`, `@forelse` / `@empty` / `@endforelse` (with `loop.{index,iteration,first,last,count}`), plus inline attribute helpers `@selected`, `@checked`, and `@disabled`.
  - Template inheritance & partials: `@extends('layouts.app')`, `@section` / `@endsection`, `@yield('content', 'default')`, and `@include('partials.header')`.
  - Filesystem view loader with dot-notation resolution (`"partials.header"` -> `views/partials/header.blade.html`), AST caching, and **live hot-reload** (`hot_reload = true`) by `last_write_time`.
  - Inline directive support inside HTML attributes (`class="btn @if(active)active@endif"`) without colliding with email literals (`support@empty.com`).
- **Livewire / Blazor-Style Server-Driven Reactive HTML (`goforge::live`, `include/goforge/web/live.hpp` — Stage 8):**
  - Server-side `Component` and `BladeComponent` base classes with stateful sessions, automatic DI injection (`LiveEngine::route_di<Comp>()` and `WebApp::live<Comp, Deps...>()`), and `view_name()` + `view_data()` rendering.
  - Built-in ~3 KB zero-dependency DOM-morphing browser runtime (`/__goforge/live.js`) supporting `gf-click`, `gf-submit`, `gf-change`, `gf-model`, `gf-poll`, `gf-arg-*`, toast notifications (`notify()`), and redirects (`redirect()`), plus `HtmlBuilder` / `TagBuilder` for optional type-safe C++ HTML construction.
- **WebApp Facade (`include/goforge/web_app.hpp`):**
  - Added `app.blade()` to configure `BladeEngine` views directory / hot-reload / in-memory templates and `app.live<Comp, Deps...>("/route")` to register reactive components in one line.
- **Stage 8 Test Suite (`tests/test_stage8_live_ui.cpp`):**
  - Added 3 comprehensive tests covering XSS escaping, Livewire SSR/actions/sessions/effects, and full Blade directive/layout/partial + `BladeComponent` integration (**51 tests across 8 suites**).

### Changed
- Regenerated `single_include/goforge/goforge.hpp` (**21 inlined headers**, now including `blade.hpp` and `live.hpp`).
- Updated `README.md` and `docs/index.html` with full Laravel Blade & Livewire usage guides and interactive playground example.

## [v0.4.1] - 2026-12-01

### Security & Bug Fixes
- **DI Container (`include/goforge/di.hpp`, `include/goforge/web/router.hpp`):**
  - Prevented dangling references (use-after-free) when resolving `Lifetime::Transient` services by reference: `ServiceProvider::resolve<T>()` and `ServiceScope::resolve<T>()` now throw `DiError` directing callers to `resolve_ptr<T>()`, while `invoke()` and adapted `Router` handlers/controllers pin `Transient` `std::shared_ptr` instances for the full duration of the call.
  - Added a null-state check in `ServiceProvider::resolve_erased()` so calling resolve on a default-constructed `ServiceProvider` throws `ServiceNotFoundError` instead of dereferencing `nullptr`.
- **Application Lifecycle (`include/goforge/app.hpp`):**
  - Tracked the `App::run_until_signal()` signal-polling green routine via `spawn_background()` and `gorun::select(..., ctx.on_done(...))`, eliminating a potential use-after-free on immediate teardown, and restored previous `SIGINT`/`SIGTERM` handlers on exit.
- **HTTP/1.1 Parser Hardening (`include/goforge/http/http_types.hpp`):**
  - Rejected duplicate `Content-Length` headers, unsupported `Transfer-Encoding` headers, and whitespace inside header field names (RFC 9112 §5.1 / §6.3) with `400 Bad Request` to prevent HTTP request smuggling and Keep-Alive desynchronization.
- **SQLite 3 Driver & Multi-Dialect ORM (`include/goforge/data/`):**
  - Guarded `SqliteDriver::query()` against `nullptr` / zero-length `SQLITE_BLOB` and `SQLITE_TEXT` columns to eliminate `std::string(nullptr, 0)` undefined behavior.
  - Fixed MySQL `OFFSET` without `LIMIT` in `DbSet<T>::to_sql()` (`LIMIT 18446744073709551615` instead of invalid `LIMIT ALL`), added identifier quote escaping in `quote_ident()`, and handled edge-case `INSERT`/`UPDATE` statements for `id`-only models.
- **Pagination & Web Ergonomics (`include/goforge/query.hpp`, `include/goforge/data/db_context.hpp`, `include/goforge/web/`):**
  - Eliminated `std::size_t` overflow in `QuerySeq<T>::paginate()` and `DbSet<T>::paginate()` for very large `page` or `page_size` values.
  - Added `bool` parsing support to `HttpContext::param_as<bool>()` and `query_as<bool>()` (fixing C++20 `std::from_chars` compilation failure) and guarded `write_handler_result()` against `nullptr` `const char*` returns.

### Changed
- Regenerated `single_include/goforge/goforge.hpp` (19 inlined headers).
- Expanded automated verification suite to **48 tests across 7 test suites** with dedicated regression coverage for every fix above.

## [v0.4.0] - 2026-11-22

### Changed / Breaking
- **100% Native `gorun::net` Networking (Standalone Asio Removed):**
  - Aligned release version with `gorun v0.4.0`.
  - Removed Standalone Asio completely (`include/goforge/net/asio_bridge.hpp`, `benchmarks/bench_asio_classic.cpp`, `GOFORGE_ENABLE_ASIO`, and Asio `FetchContent`).
  - Rewrote `HttpServer` (`include/goforge/http/http_server.hpp`), `WebApp`, integration tests (`test_stage2`–`test_stage6`), examples (`02`, `03`), and benchmarks onto native `gorun::net` (`TcpListener` / `TcpStream` over Windows IOCP, Linux `epoll`, and macOS/BSD `kqueue`).
  - Added configurable per-connection green routine stack size (`ServerOptions::connection_stack_size`) and graceful connection wake/drain via `TcpStream::cancel_handle()`.
  - Benchmarks on 16 cores (Windows x64, GCC 16.2 `-O3`): **142,643 req/s**, **p50: 69 us** (33% lower median latency than the previous Asio bridge) and **48.4 ms** for 300 concurrent 10 ms I/O handlers (14.3% faster than Asio, zero external networking dependencies).
- Added macOS Apple Silicon (ARM64) job to GitHub Actions CI.

### Added
- **EF-Style ORM Layer (`goforge::data` — Stage 7):**
  - `DbContext` and `DbSet<T>` with Unit of Work (`add`, `update`, `remove`, `save_changes` with atomic transaction and auto-increment ID backfill).
  - Multi-dialect SQL AST Compiler (`SqlCompiler`) translating `goforge::query` compile-time Expression Trees directly into parameterized SQL for **SQLite**, **PostgreSQL**, and **MySQL** (zero SQL injection).
  - Embedded **SQLite 3** driver (`SqliteDriver`, WAL mode, foreign keys, thread-safe transactional locking) offloaded automatically onto `goforge::BlockingPool`.
  - Schema auto-creation (`ensure_created<T>`) and versioned `MigrationRunner` (`__goforge_migrations`).
  - Stage 7 test suite (`tests/test_stage7_orm_data.cpp`, 5 tests) and full SQLite REST API example (`examples/05_orm_sqlite_rest_api.cpp`).
- **Ergonomic `WebApp`, Zero-Lambda Controllers & Fluent Query AST (Stage 6):**
  - `WebApp::create()` fluent facade with `.singleton<>()`, `.scoped<>()`, `.use_defaults()`, and `.controller<Controller, Deps...>("/prefix")`.
  - Compile-time typed extractors (`Body<T>`, `Path<"id", int>`, `Query<"q">`, `Header<"X-Api-Key">`) and smart return types (`T`, `std::optional<T>`, `Result<T>`, `Page<T>`, `ApiResponse`).
  - Fluent LINQ-style query engine (`goforge::query`) with compile-time Expression Trees (`col(&User::age) >= 18`, `.in(...)`, `.icontains(...)`, `.is_not_null()`, identity placeholder `it`, `GF_FN` shorthand, multi-key sorting, projections, and pagination) plus `GOFORGE_MODEL_TABLE` reflection macro.
  - Stage 6 test suite (`tests/test_stage6_ergonomics_query.cpp`, 5 tests) and example (`examples/04_ergonomic_webapp_and_query.cpp`).
- **First-Class Typed JSON & DTO Validation (Stage 5):**
  - Integrated `nlohmann/json` (`v3.11.3`) with `goforge::Json`, `goforge::H`, `GOFORGE_JSON_DTO`, `GOFORGE_JSON_DTO_DEFAULT`, automatic `std::optional<T>` serialization, `c.bind_json<T>()` (`400 Bad Request` / `422 Unprocessable Entity` with `.validate()`), and `c.error(...)`.
  - Stage 5 test suite (`tests/test_stage5_json.cpp`, 6 tests).
- **Packaging & Ecosystem:**
  - Added **vcpkg** port files (`packaging/vcpkg/vcpkg.json`, `packaging/vcpkg/portfile.cmake` with optional `sqlite` feature) and **Conan 2.0** recipe (`packaging/conan/conanfile.py` + `packaging/conan/test_package/`).
  - Added CMake `find_package(goforge CONFIG REQUIRED)` export/install configuration (`GOFORGE_INSTALL=ON`, `cmake/goforgeConfig.cmake.in`) with automatic `find_package` detection for `gorun`, `nlohmann_json`, and `SQLite3`.
- **Performance & Documentation:**
  - Zero-copy router middleware chain and lock-free `MetricsRegistry`.
  - Single-header distribution (`single_include/goforge/goforge.hpp`, 19 inlined headers) and interactive GitHub Pages documentation with live GCC 14.2 Compiler Explorer playground (`docs/index.html`).

## [v0.2.0-alpha] - 2026-11-21

### Added
- Production Observability (`StructuredLogger` RFC-8259 JSON, `MetricsRegistry` with `p50`/`p95`/`p99` & Prometheus `/metrics`, `HealthRegistry` `/healthz` & `/readyz`, graceful draining on `SIGINT`/`SIGTERM`).
- Gin-style Segment Trie `Router` (`:param`, `*wildcard`, `RouteGroup`, `404`/`405` + `Allow`), DI-injected route handlers with per-request `ServiceScope`, and production middleware (`recovery`, `timeout`, `rate_limit`, `bearer_auth`).
- Interactive documentation site (`docs/index.html`) and initial HTTP benchmarks (`goforge` vs Go 1.27 vs `std::jthread`).

## [v0.1.0-alpha] - 2026-11-20

### Added
- Initial Uber Fx-style Dependency Injection container (`ServiceCollection`, `ServiceProvider`, `ServiceScope`, `Singleton`/`Transient`/`Scoped`, compile-time typed auto-DI, cycle & captive scope validation).
- Ordered `Lifecycle` hooks (FIFO `on_start` with rollback, LIFO `on_stop`), `AppBuilder` / `App`, and `BlockingPool` for synchronous C drivers.
- HTTP/1.1 parser, response builder, and initial server implementation.

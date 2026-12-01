# Changelog

All notable changes to `goforge` are documented in this file.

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

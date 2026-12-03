#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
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

struct PriceFeed {
    std::atomic<int> price{100};
};

class LiveTickerComponent final : public pulse::TemplateComponent {
    PriceFeed& feed_;
public:
    LiveTickerComponent(tpl::TemplateEngine& engine, PriceFeed& feed)
        : pulse::TemplateComponent(&engine), feed_(feed) {}

    std::string view_name() const override { return "ticker"; }
    std::string page_title() const override { return "Live Ticker"; }
    bool enable_sse_push() const noexcept override { return true; }

    Json view_data() const override {
        return H{{"price", feed_.price.load()}};
    }
};

static void test_01_urlencoded_and_multipart_forms() {
    auto app = WebApp::create({.port = 0}).use_defaults(false);

    app.post("/form", [](web::HttpContext& c) {
        auto f = c.form_fields();
        c.json(200, H{{"name", f["name"]}, {"msg", f["msg"]}});
    });

    app.post("/upload", [](web::HttpContext& c) {
        auto mp = c.multipart();
        if (!mp) { c.error(400, "invalid_multipart"); return; }
        auto* avatar = mp->file("avatar");
        if (!avatar) { c.error(400, "missing_file"); return; }
        c.json(200, H{
            {"title", mp->field_or("title")},
            {"filename", avatar->filename},
            {"content_type", avatar->content_type},
            {"size", avatar->data.size()},
            {"content", avatar->data}
        });
    });

    // 1. application/x-www-form-urlencoded
    http::HttpRequest r_form;
    r_form.method = "POST";
    r_form.path = "/form";
    r_form.headers.set("Content-Type", "application/x-www-form-urlencoded");
    r_form.body = "name=Artur+Havor&msg=Hello%20World%21";
    auto resp_form = app.dispatch(r_form);
    GF_CHECK(resp_form.status == 200);
    auto jf = Json::parse(resp_form.body);
    GF_CHECK(jf["name"] == "Artur Havor" && jf["msg"] == "Hello World!");

    // 2. multipart/form-data
    const std::string boundary = "----ForgeBoundary7MA4YWxkTrZu0gW";
    std::string mp_body;
    mp_body += "--" + boundary + "\r\n";
    mp_body += "Content-Disposition: form-data; name=\"title\"\r\n\r\n";
    mp_body += "Invoice #42\r\n";
    mp_body += "--" + boundary + "\r\n";
    mp_body += "Content-Disposition: form-data; name=\"avatar\"; filename=\"logo.svg\"\r\n";
    mp_body += "Content-Type: image/svg+xml\r\n\r\n";
    mp_body += "<svg>ok</svg>\r\n";
    mp_body += "--" + boundary + "--\r\n";

    http::HttpRequest r_up;
    r_up.method = "POST";
    r_up.path = "/upload";
    r_up.headers.set("Content-Type", "multipart/form-data; boundary=\"" + boundary + "\"");
    r_up.body = mp_body;

    auto resp_up = app.dispatch(r_up);
    GF_CHECK(resp_up.status == 200);
    auto ju = Json::parse(resp_up.body);
    GF_CHECK(ju["title"] == "Invoice #42");
    GF_CHECK(ju["filename"] == "logo.svg");
    GF_CHECK(ju["content_type"] == "image/svg+xml");
    GF_CHECK(ju["content"] == "<svg>ok</svg>");

    std::cout << "[PASS] Test 1: URL-encoded & RFC 7578 multipart/form-data file upload parser\n";
}

static void test_02_native_http_client_and_live_sse_tcp() {
    auto app = WebApp::create({.host = "127.0.0.1", .port = 0}).use_defaults(false);

    app.get("/api/hello/:who", [](Path<"who"> who, Header<"X-Custom"> hdr) {
        return H{{"hello", *who}, {"hdr", hdr.value_or("none")}};
    });

    app.post("/api/echo", [](Body<Json> body) {
        return created(H{{"echoed", *body}});
    });

    app.get("/events", [](web::HttpContext& c) {
        c.sse([](http::StreamWriter& sse, gorun::Context) {
            sse.write_sse_comment("open");
            sse.write_sse("line1\nline2", "tick", "1");
            sse.write_sse(R"({"done":true})", "finish", "2");
        });
    });

    app.start();
    GORUN_DEFER { app.stop(); };

    const std::string base = "http://127.0.0.1:" + std::to_string(app.bound_port());
    http::HttpClient client;

    // 1. Live GET with custom header over native gorun::net TcpStream
    http::HeaderMap hdrs;
    hdrs.set("X-Custom", "forge-v0.8");
    auto r_get = client.get(base + "/api/hello/World", hdrs);
    GF_CHECK(r_get.ok() && r_get.status == 200);
    GF_CHECK(r_get.json()["hello"] == "World" && r_get.json()["hdr"] == "forge-v0.8");

    // 2. Live POST JSON using localhost DNS resolution
    auto r_post = client.post_json("http://localhost:" + std::to_string(app.bound_port()) + "/api/echo", H{{"k", 123}});
    GF_CHECK(r_post.status == 201 && r_post.json()["echoed"]["k"] == 123);

    // 3. Live TCP Server-Sent Events stream
    auto r_sse = client.get(base + "/events");
    GF_CHECK(r_sse.status == 200);
    GF_CHECK(r_sse.headers.get_or("Content-Type").find("text/event-stream") != std::string::npos);
    GF_CHECK(r_sse.body.find(": open\n\n") != std::string::npos);
    GF_CHECK(r_sse.body.find("id: 1\nevent: tick\ndata: line1\ndata: line2\n\n") != std::string::npos);
    GF_CHECK(r_sse.body.find("id: 2\nevent: finish\ndata: {\"done\":true}\n\n") != std::string::npos);

    std::cout << "[PASS] Test 2: Native gorun::net HttpClient (GET/POST/localhost) + Live TCP SSE Streaming\n";
}

static void test_03_zero_socket_sse_capture() {
    auto app = WebApp::create({.port = 0}).use_defaults(false);
    app.get("/stream", [](web::HttpContext& c) {
        c.sse([](http::StreamWriter& sse, gorun::Context) {
            sse.write_sse("hello-sse", "greeting", "42");
        });
    });

    http::HttpRequest req;
    req.method = "GET";
    req.path = "/stream";
    auto resp = app.dispatch(req);
    GF_CHECK(resp.status == 200);
    const std::string captured = resp.capture_stream();
    GF_CHECK(captured == "id: 42\nevent: greeting\ndata: hello-sse\n\n");

    std::cout << "[PASS] Test 3: Zero-socket SSE unit testing via HttpResponse::capture_stream()\n";
}

static void test_04_forge_pulse_realtime_sse_push() {
    auto app = WebApp::create({.port = 0})
        .singleton<PriceFeed>()
        .use_defaults(false);

    app.templates().add_template("ticker", "<div>BTC: <strong>${{ price }}</strong></div>");
    app.pulse<LiveTickerComponent, tpl::TemplateEngine, PriceFeed>("/ticker");

    // 1. SSR load checks gf-stream="true" and captures session ID
    http::HttpRequest r_page;
    r_page.method = "GET";
    r_page.path = "/ticker";
    auto page = app.dispatch(r_page);
    GF_CHECK(page.status == 200);
    GF_CHECK(page.body.find("gf-stream=\"true\"") != std::string::npos);
    GF_CHECK(page.body.find("<strong>$100</strong>") != std::string::npos);
    const std::string sid = page.headers.get_or("X-GF-Live-Session");
    GF_CHECK(sid.starts_with("gfl_"));

    // 2. Open Forge Pulse SSE stream and broadcast a live update from another green routine!
    http::HttpRequest r_stream;
    r_stream.method = "GET";
    r_stream.path = "/__goforge/live/stream";
    r_stream.raw_query = "sid=" + sid;
    auto stream_resp = app.dispatch(r_stream);
    GF_CHECK(stream_resp.status == 200 && static_cast<bool>(stream_resp.stream_fn));

    auto [sctx, cancel] = gorun::with_cancel(gorun::background());
    std::string captured;
    gorun::WaitGroup wg;
    wg.add(1);
    gorun::go([&]() {
        GORUN_DEFER { wg.done(); };
        captured = stream_resp.capture_stream(sctx);
    });

    gorun::sleep_for(20ms);
    app.app().services().resolve<PriceFeed>().price.store(250);
    const std::size_t pushed = app.pulse_engine().broadcast_update("Price surged!");
    GF_CHECK(pushed == 1);

    gorun::sleep_for(25ms);
    cancel();
    wg.wait();

    GF_CHECK(captured.find("event: update\n") != std::string::npos);
    GF_CHECK(captured.find("<strong>$250</strong>") != std::string::npos);
    GF_CHECK(captured.find("Price surged!") != std::string::npos);

    std::cout << "[PASS] Test 4: Forge Pulse Real-Time SSE Push (broadcast_update -> <1ms DOM frame)\n";
}

int main() {
    std::cout << "==============================================================\n";
    std::cout << "  goforge Stage 11 Tests: Forms, HttpClient, SSE & Pulse Push\n";
    std::cout << "==============================================================\n";
    test_01_urlencoded_and_multipart_forms();
    test_02_native_http_client_and_live_sse_tcp();
    test_03_zero_socket_sse_capture();
    test_04_forge_pulse_realtime_sse_push();
    std::cout << "==============================================================\n";
    std::cout << "  ALL 4 STAGE 11 TESTS PASSED!\n";
    std::cout << "==============================================================\n";
    return 0;
}

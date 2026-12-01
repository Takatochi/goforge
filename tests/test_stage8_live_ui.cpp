#include <cstdlib>
#include <iostream>
#include <string>

#include "goforge/goforge.hpp"

using namespace goforge;
using namespace goforge::live;

#define GF_CHECK(cond)                                                                        \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            std::cerr << "[FAIL] " << #cond << " at " << __FILE__ << ":" << __LINE__ << "\n"; \
            std::exit(1);                                                                     \
        }                                                                                     \
    } while (0)

struct CounterService {
    int default_step{1};
};

class CounterComponent final : public Component {
    CounterService& svc_;
    int count_{0};
    std::string label_{"clicks"};

public:
    explicit CounterComponent(CounterService& svc) : svc_(svc) {}

    std::string page_title() const override { return "Live Counter"; }
    std::uint32_t poll_interval_ms() const noexcept override { return 2000; }

    void mount(const MountContext& ctx) override {
        if (auto it = ctx.params.find("initial"); it != ctx.params.end()) {
            count_ = std::stoi(it->second);
        }
    }

    void on_event(const ActionEvent& ev) override {
        if (ev.name == "inc") {
            const int step = std::stoi(ev.arg_or("step", std::to_string(svc_.default_step)));
            count_ += step;
            notify("Incremented to " + std::to_string(count_));
        } else if (ev.name == "rename") {
            label_ = ev.input_or("label", label_);
        } else if (ev.name == "go_home") {
            redirect("/done");
        }
    }

    void render(HtmlBuilder& h) const override {
        h.div("counter-box", [&](HtmlBuilder& b) {
            b.el("h1").text(label_ + ": " + std::to_string(count_));
            b.el("button").on_click("inc", {{"step", "5"}}).text("+5");
            b.input_field("label", label_);
        });
    }
};

static void test_01_html_builder_xss_escaping() {
    HtmlBuilder h;
    h.div("box", [](HtmlBuilder& b) {
        b.el("p").attr("title", "a\"b<c>").text("<script>alert('xss')</script>");
    });
    const std::string html = h.str();
    GF_CHECK(html.find("<script>") == std::string::npos);
    GF_CHECK(html.find("&lt;script&gt;alert(&#39;xss&#39;)&lt;/script&gt;") != std::string::npos);
    GF_CHECK(html.find("title=\"a&quot;b&lt;c&gt;\"") != std::string::npos);
    std::cout << "[PASS] Test 1: HtmlBuilder automatic XSS HTML & attribute escaping\n";
}

static void test_02_live_ssr_actions_sessions_and_effects() {
    auto app = WebApp::create({.port = 0})
        .singleton<CounterService>()
        .live<CounterComponent, CounterService>("/counter/:initial", {"initial"});

    auto make_req = [](std::string method, std::string path, std::string body = "") {
        http::HttpRequest r;
        r.method = std::move(method);
        r.path = std::move(path);
        r.body = std::move(body);
        return r;
    };

    // 1. Live client JS runtime served automatically
    auto r_js = app.dispatch(make_req("GET", "/__goforge/live.js"));
    GF_CHECK(r_js.status == 200);
    GF_CHECK(r_js.body.find("morphChildren") != std::string::npos);

    // 2. Initial SSR renders full HTML document with session id & gf-poll
    auto r_s1 = app.dispatch(make_req("GET", "/counter/10"));
    GF_CHECK(r_s1.status == 200);
    const std::string sid1 = r_s1.headers.get_or("X-GF-Live-Session");
    GF_CHECK(sid1.starts_with("gfl_"));
    GF_CHECK(r_s1.body.find("clicks: 10") != std::string::npos);
    GF_CHECK(r_s1.body.find("gf-poll=\"2000\"") != std::string::npos);
    GF_CHECK(r_s1.body.find("/__goforge/live.js") != std::string::npos);

    // 3. Second browser tab gets an isolated session with its own state
    auto r_s2 = app.dispatch(make_req("GET", "/counter/100"));
    const std::string sid2 = r_s2.headers.get_or("X-GF-Live-Session");
    GF_CHECK(sid2 != sid1);
    GF_CHECK(r_s2.body.find("clicks: 100") != std::string::npos);

    // 4. Trigger gf-click action on session 1 -> mutates server C++ state, returns morphed HTML + toast
    auto r_inc = app.dispatch(make_req("POST", "/__goforge/live/action", Json{
        {"session_id", sid1},
        {"action", "inc"},
        {"args", {{"step", "5"}}},
        {"inputs", Json::object()}
    }.dump()));
    GF_CHECK(r_inc.status == 200);
    auto j_inc = Json::parse(r_inc.body);
    GF_CHECK(j_inc["html"].get<std::string>().find("clicks: 15") != std::string::npos);
    GF_CHECK(j_inc["toast"] == "Incremented to 15");

    // 5. Trigger form input binding + XSS-safe re-render
    auto r_ren = app.dispatch(make_req("POST", "/__goforge/live/action", Json{
        {"session_id", sid1},
        {"action", "rename"},
        {"args", Json::object()},
        {"inputs", {{"label", "<b>Safe</b>"}}}
    }.dump()));
    GF_CHECK(r_ren.status == 200);
    auto html_ren = Json::parse(r_ren.body)["html"].get<std::string>();
    GF_CHECK(html_ren.find("&lt;b&gt;Safe&lt;/b&gt;: 15") != std::string::npos);

    // 6. Session 2 remains untouched (still 100)
    auto r_poll2 = app.dispatch(make_req("POST", "/__goforge/live/action", Json{
        {"session_id", sid2},
        {"action", "$poll"}
    }.dump()));
    GF_CHECK(r_poll2.status == 200);
    GF_CHECK(Json::parse(r_poll2.body)["html"].get<std::string>().find("clicks: 100") != std::string::npos);

    // 7. Redirect effect
    auto r_red = app.dispatch(make_req("POST", "/__goforge/live/action", Json{
        {"session_id", sid1},
        {"action", "go_home"}
    }.dump()));
    GF_CHECK(r_red.status == 200 && Json::parse(r_red.body)["redirect"] == "/done");

    // 8. Unknown session -> 404
    auto r_404 = app.dispatch(make_req("POST", "/__goforge/live/action", Json{
        {"session_id", "gfl_expired"},
        {"action", "inc"}
    }.dump()));
    GF_CHECK(r_404.status == 404);

    std::cout << "[PASS] Test 2: Livewire/Blazor SSR, gf-click/inputs, session isolation, toast & redirect\n";
}

class BladeTodoComponent final : public BladeComponent {
    std::vector<std::string> items_{"Integrate Blade"};

public:
    explicit BladeTodoComponent(blade::BladeEngine& engine) : BladeComponent(&engine) {}

    std::string view_name() const override { return "todo"; }

    Json view_data() const override {
        return H{{"items", items_}, {"total", items_.size()}};
    }

    void on_event(const ActionEvent& ev) override {
        if (ev.name == "add") {
            const std::string title = ev.input_or("title");
            if (!title.empty()) {
                items_.push_back(title);
                notify("Added: " + title);
            }
        }
    }
};

static void test_03_blade_engine_directives_layouts_and_live_component() {
    blade::BladeEngine blade;
    blade.add_template("layouts.app", R"BLADE(
<shell title="@yield('title', 'Default')">
  <main>@yield('content')</main>
</shell>)BLADE");

    blade.add_template("partials.badge", R"BLADE(<span class="b">{{ label ?? 'none' }}</span>)BLADE");

    blade.add_template("page", R"BLADE(
@extends('layouts.app')
@section('title', 'Blade Demo')
@section('content')
{{-- hidden blade comment --}}
<h1>{{ $user.name }}</h1>
<div>{!! raw_html !!}</div>
@include('partials.badge')
@if(score >= 90)
  <p>Grade A</p>
@elseif(score >= 70)
  <p>Grade B</p>
@else
  <p>Grade C</p>
@endif
@unless(disabled)
  <option @selected(currency == 'UAH')>UAH</option>
@endunless
<ul>
@forelse(items as item)
  <li class="it @if(loop.first)active@endif">{{ loop.iteration }}:{{ item }}@if(loop.last)!@endif</li>
@empty
  <li>empty</li>
@endforelse
</ul>
<a href="mailto:support@empty.com">support@empty.com</a>
@endsection)BLADE");

    const std::string rendered = blade.render("page", H{
        {"user", H{{"name", "<Artur>"}}},
        {"raw_html", "<b>OK</b>"},
        {"label", "LIVE"},
        {"score", 95},
        {"disabled", false},
        {"currency", "UAH"},
        {"items", Json::array({"One", "Two"})}
    });

    GF_CHECK(rendered.find("hidden blade comment") == std::string::npos);
    GF_CHECK(rendered.find("<shell title=\"Blade Demo\">") != std::string::npos);
    GF_CHECK(rendered.find("<h1>&lt;Artur&gt;</h1>") != std::string::npos);
    GF_CHECK(rendered.find("<div><b>OK</b></div>") != std::string::npos);
    GF_CHECK(rendered.find("<span class=\"b\">LIVE</span>") != std::string::npos);
    GF_CHECK(rendered.find("<p>Grade A</p>") != std::string::npos);
    GF_CHECK(rendered.find("<option selected>UAH</option>") != std::string::npos);
    GF_CHECK(rendered.find("<li class=\"it active\">1:One</li>") != std::string::npos);
    GF_CHECK(rendered.find("<li class=\"it \">2:Two!</li>") != std::string::npos);
    GF_CHECK(rendered.find("mailto:support@empty.com") != std::string::npos);

    // Blade + Livewire combined component
    auto app = WebApp::create({.port = 0});
    app.blade().add_template("todo", R"BLADE(
<div>
  <h2>Todos ({{ total }})</h2>
  @foreach(items as it)
    <p>{{ loop.iteration }}. {{ it }}</p>
  @endforeach
</div>)BLADE");
    app.live<BladeTodoComponent, blade::BladeEngine>("/todos");

    http::HttpRequest r_get;
    r_get.method = "GET";
    r_get.path = "/todos";
    auto resp1 = app.dispatch(r_get);
    GF_CHECK(resp1.status == 200 && resp1.body.find("1. Integrate Blade") != std::string::npos);
    const std::string sid = resp1.headers.get_or("X-GF-Live-Session");

    http::HttpRequest r_act;
    r_act.method = "POST";
    r_act.path = "/__goforge/live/action";
    r_act.body = Json{{"session_id", sid}, {"action", "add"}, {"inputs", {{"title", "Ship PayForge"}}}}.dump();
    auto resp2 = app.dispatch(r_act);
    GF_CHECK(resp2.status == 200);
    auto j2 = Json::parse(resp2.body);
    GF_CHECK(j2["html"].get<std::string>().find("2. Ship PayForge") != std::string::npos);
    GF_CHECK(j2["toast"] == "Added: Ship PayForge");

    std::cout << "[PASS] Test 3: Laravel Blade (@extends/@section/@yield/@include/@if/@forelse) + Livewire BladeComponent\n";
}

int main() {
    std::cout << "=== goforge Stage 8: Livewire/Blazor + Blade Server-Driven UI Tests ===\n";
    test_01_html_builder_xss_escaping();
    test_02_live_ssr_actions_sessions_and_effects();
    test_03_blade_engine_directives_layouts_and_live_component();
    std::cout << "=== All Stage 8 Live + Blade UI tests passed! ===\n";
    return 0;
}

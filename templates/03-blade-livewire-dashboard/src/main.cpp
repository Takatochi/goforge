#include <vector>
#include "goforge/goforge.hpp"

using namespace goforge;

struct TodoItem {
    int id{0};
    std::string title;
    bool done{false};
};
GOFORGE_JSON_DTO(TodoItem, id, title, done)

class TodoStore {
    mutable gorun::Mutex mtx_;
    int next_id_{3};
    std::vector<TodoItem> items_{
        {1, "Explore Forge Templates templates in C++20", true},
        {2, "Edit views/dashboard.blade.html with live hot-reload", false}
    };
public:
    std::vector<TodoItem> list() const { std::lock_guard lk(mtx_); return items_; }
    void add(std::string title) {
        std::lock_guard lk(mtx_);
        items_.push_back(TodoItem{next_id_++, std::move(title), false});
    }
    void toggle(int id) {
        std::lock_guard lk(mtx_);
        for (auto& it : items_) if (it.id == id) it.done = !it.done;
    }
};

class DashboardPage final : public live::BladeComponent {
    TodoStore& store_;
    std::string draft_;
public:
    DashboardPage(blade::BladeEngine& blade, TodoStore& store)
        : BladeComponent(&blade), store_(store) {}

    std::string view_name() const override { return "dashboard"; }
    std::string page_title() const override { return "goforge Blade + Livewire Starter"; }
    std::uint32_t poll_interval_ms() const noexcept override { return 3000; }

    void on_event(const live::ActionEvent& ev) override {
        if (ev.name == "add") {
            auto title = ev.input_or("title");
            if (!title.empty()) {
                store_.add(title);
                draft_.clear();
                notify("Added: " + title);
            }
        } else if (ev.name == "toggle") {
            store_.toggle(std::stoi(ev.arg_or("id", "0")));
        }
    }

    Json view_data() const override {
        auto items = store_.list();
        int done_count = 0;
        for (const auto& it : items) if (it.done) ++done_count;
        return H{
            {"items", items},
            {"total", items.size()},
            {"done_count", done_count},
            {"draft", draft_}
        };
    }
};

int main() {
    auto app = WebApp::create({.host = "127.0.0.1", .port = 8080})
        .singleton<TodoStore>()
        .use_defaults();

    app.blade().set_views_dir("views", /*hot_reload=*/true);
    app.live<DashboardPage, blade::BladeEngine, TodoStore>("/");
    app.run();
}

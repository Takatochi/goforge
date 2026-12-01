#include "goforge/goforge.hpp"

using namespace goforge;
using namespace goforge::query;
using namespace goforge::data;

struct Task {
    std::int64_t id{0};
    std::string title;
    bool done{false};
    std::optional<std::string> notes;
};
GOFORGE_MODEL_TABLE(Task, "tasks", id, title, done, notes)

struct CreateTaskDto {
    std::string title;
    std::optional<std::string> notes;
    std::optional<std::string> validate() const {
        if (title.empty()) return "title is required";
        return std::nullopt;
    }
};
GOFORGE_JSON_DTO_DEFAULT(CreateTaskDto, title, notes)

struct TaskController {
    DbContext& db;
    explicit TaskController(DbContext& ctx) : db(ctx) {}

    ApiResponse create(Body<CreateTaskDto> dto) {
        Task t{0, dto->title, false, dto->notes};
        db.add(t);
        db.save_changes();
        return created(t);
    }

    Page<Task> list(Query<"q"> q, Query<"page", int> page) const {
        auto ds = db.set<Task>();
        if (q && !q->empty()) ds = ds.where(col(&Task::title).icontains(*q));
        return ds.order_by_desc(&Task::id).paginate(page.value_or(1), 20);
    }

    std::optional<Task> get(Path<"id", std::int64_t> id) const {
        return db.set<Task>().find(*id);
    }

    ApiResponse remove(Path<"id", std::int64_t> id) {
        return db.set<Task>().remove_now(*id) ? no_content() : not_found("task not found");
    }
};

int main() {
    auto app = WebApp::create({.host = "127.0.0.1", .port = 8080})
        .use_defaults()
        .provide([]() -> std::shared_ptr<IDbDriver> {
            return SqliteDriver::open("tasks.db");
        })
        .scoped<DbContext, std::shared_ptr<IDbDriver>, BlockingPool&>()
        .invoke([](std::shared_ptr<IDbDriver> drv, BlockingPool& pool, Lifecycle& lc) {
            lc.append({
                .name = "sqlite-schema",
                .on_start = [drv, &pool](gorun::Context) {
                    DbContext db(drv, pool);
                    db.ensure_created<Task>();
                }
            });
        });

    app.controller<TaskController, DbContext>("/api/v1/tasks")
       .post("", &TaskController::create)
       .get("", &TaskController::list)
       .get("/:id", &TaskController::get)
       .del("/:id", &TaskController::remove);

    app.run();
}

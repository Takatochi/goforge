#pragma once

#include <memory>
#include <string>
#include "goforge/goforge.hpp"

namespace svc {

struct AppSection {
    std::string environment{"development"};
    std::string host{"0.0.0.0"};
    std::uint16_t port{8080};
    std::string sqlite_path{":memory:"};
};

struct Order {
    std::int64_t id{0};
    std::string customer;
    std::int64_t amount_cents{0};
    std::string status{"created"};
};
GOFORGE_JSON_DTO_DEFAULT(Order, id, customer, amount_cents, status)

} // namespace svc

namespace goforge::query {
template <>
struct EntityMeta<svc::Order> {
    static constexpr bool registered = true;
    static constexpr std::string_view table_name = "orders";
    static constexpr auto fields() noexcept {
        return std::make_tuple(
            TypedField<svc::Order, decltype(svc::Order::id)>{"id", &svc::Order::id},
            TypedField<svc::Order, decltype(svc::Order::customer)>{"customer", &svc::Order::customer},
            TypedField<svc::Order, decltype(svc::Order::amount_cents)>{"amount_cents", &svc::Order::amount_cents},
            TypedField<svc::Order, decltype(svc::Order::status)>{"status", &svc::Order::status}
        );
    }
};
} // namespace goforge::query

namespace svc {

struct CreateOrderDto {
    std::string customer;
    std::int64_t amount_cents{0};
    std::optional<std::string> validate() const {
        if (customer.empty()) return "customer is required";
        if (amount_cents <= 0) return "amount_cents must be > 0";
        return std::nullopt;
    }
};
GOFORGE_JSON_DTO_DEFAULT(CreateOrderDto, customer, amount_cents)

// Narrow Repository Interface (DIP / ISP)
struct IOrderRepository {
    virtual ~IOrderRepository() = default;
    virtual Order create(const CreateOrderDto& dto) = 0;
    virtual goforge::query::Page<Order> list(std::size_t page, std::size_t size) = 0;
};

class SqliteOrderRepository final : public IOrderRepository {
    std::shared_ptr<goforge::data::IDbDriver> drv_;
    goforge::BlockingPool& pool_;
public:
    SqliteOrderRepository(std::shared_ptr<goforge::data::IDbDriver> drv, goforge::BlockingPool& pool)
        : drv_(std::move(drv)), pool_(pool) {}

    Order create(const CreateOrderDto& dto) override {
        goforge::data::DbContext db(drv_, pool_);
        Order o{0, dto.customer, dto.amount_cents, "created"};
        db.add(o);
        db.save_changes();
        return o;
    }

    goforge::query::Page<Order> list(std::size_t page, std::size_t size) override {
        goforge::data::DbContext db(drv_, pool_);
        return db.set<Order>().order_by_desc(&Order::id).paginate(page, size);
    }
};

struct OrderController {
    IOrderRepository& repo;
    explicit OrderController(IOrderRepository& r) : repo(r) {}

    goforge::ApiResponse create(goforge::Body<CreateOrderDto> dto) { return goforge::created(repo.create(*dto)); }
    goforge::query::Page<Order> list(goforge::Query<"page", int> page) const {
        return repo.list(page.value_or(1), 20);
    }
};

inline std::unique_ptr<goforge::App> build_app(const AppSection& cfg) {
    goforge::AppBuilder b;
    b.provide_instance(cfg)
     .provide_singleton<goforge::obs::StructuredLogger>()
     .provide_singleton<goforge::obs::MetricsRegistry>()
     .provide_singleton<goforge::obs::HealthRegistry>()
     .provide_as<goforge::data::IDbDriver>([](const AppSection& c) -> std::shared_ptr<goforge::data::IDbDriver> {
         return goforge::data::SqliteDriver::open(c.sqlite_path);
     })
     .provide_singleton_as<IOrderRepository, SqliteOrderRepository,
                           std::shared_ptr<goforge::data::IDbDriver>, goforge::BlockingPool&>()
     .provide_scoped<OrderController, IOrderRepository&>()
     .provide_singleton<goforge::web::Router>()
     .invoke([](std::shared_ptr<goforge::data::IDbDriver> drv, goforge::BlockingPool& pool, goforge::Lifecycle& lc) {
         lc.append({
             .name = "migrations",
             .on_start = [drv, &pool](gorun::Context) {
                 goforge::data::DbContext db(drv, pool);
                 db.ensure_created<Order>();
             }
         });
     })
     .invoke([](const AppSection& c, goforge::web::Router& r, goforge::obs::MetricsRegistry& m,
                goforge::obs::StructuredLogger& log, goforge::obs::HealthRegistry& h,
                goforge::ServiceProvider& sp, goforge::Lifecycle& lc) {
         r.use(m.middleware());
         r.use(goforge::web::middleware::recovery());
         r.use(log.access_log_middleware());
         h.mount(r, m);

         auto orders = r.group("/api/v1/orders");
         orders.post("", &OrderController::create);
         orders.get("", &OrderController::list);

         auto srv = std::make_shared<goforge::http::HttpServer>(
             goforge::http::HttpServerConfig{.host = c.host, .port = c.port},
             r.to_http_handler(&sp));
         srv->attach_lifecycle(lc, "http-server");
     });

    return b.build();
}

} // namespace svc

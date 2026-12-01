#include <cstdlib>
#include "service/app.hpp"

int main() {
    svc::AppSection cfg;
    if (const char* env = std::getenv("APP_ENV")) cfg.environment = env;
    if (const char* db  = std::getenv("SQLITE_PATH")) cfg.sqlite_path = db;
    if (const char* p   = std::getenv("APP_PORT")) cfg.port = static_cast<std::uint16_t>(std::stoi(p));

    auto app = svc::build_app(cfg);
    app->run_until_signal();
    return 0;
}

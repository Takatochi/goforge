#include "goforge/goforge.hpp"

using namespace goforge;

struct EchoDto {
    std::string message;
    std::optional<std::string> tag;

    std::optional<std::string> validate() const {
        if (message.empty()) return "message must not be empty";
        return std::nullopt;
    }
};
GOFORGE_JSON_DTO_DEFAULT(EchoDto, message, tag)

int main() {
    auto app = WebApp::create({.host = "127.0.0.1", .port = 8080})
        .use_defaults();

    app.get("/api/ping", []() {
        return H{{"status", "ok"}, {"framework", "goforge v0.5.1"}};
    });

    app.post("/api/echo", [](Body<EchoDto> dto) {
        return created(*dto);
    });

    app.run();
}

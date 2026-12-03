/**
 * @file forge_cli.cpp
 * @brief Official `forge` CLI for scaffolding goforge projects, validating layered configs,
 *        and inspecting the local toolchain.
 *
 * Commands:
 *   forge version
 *   forge list
 *   forge new <template> <target_dir> [--name=<project>] [--force]
 *   forge config check <path_to_json_or_env> [--prefix=APP_]
 *   forge doctor
 */

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "goforge/config.hpp"

namespace fs = std::filesystem;

namespace {

struct TemplateSpec {
    std::string_view alias;
    std::string_view folder;
    std::string_view summary;
};

constexpr TemplateSpec kTemplates[] = {
    {"minimal-api",     "01-minimal-api",               "30-line high-speed JSON API with DTO validation (no SQLite)"},
    {"sqlite-crud",     "02-rest-sqlite-crud",          "Full Forge Data SQLite 3 ORM CRUD API with search & pagination"},
    {"pulse-dashboard", "03-blade-livewire-dashboard",  "Forge Templates (.forge.html/.blade.html) + Forge Pulse dashboard"},
    {"clean-service",   "04-clean-architecture-service","Enterprise SOLID AppBuilder microservice + multi-stage Dockerfile"},
};

std::optional<fs::path> find_templates_root(const char* argv0) {
    std::vector<fs::path> candidates;
    std::error_code ec;
    candidates.push_back(fs::current_path(ec) / "templates");
    if (argv0 && *argv0) {
        fs::path exe_dir = fs::weakly_canonical(fs::path(argv0), ec).parent_path();
        if (!exe_dir.empty()) {
            candidates.push_back(exe_dir / "templates");
            candidates.push_back(exe_dir.parent_path() / "templates");
            candidates.push_back(exe_dir.parent_path().parent_path() / "templates");
        }
    }
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_directory(c, ec)) {
            return c;
        }
    }
    return std::nullopt;
}

const TemplateSpec* resolve_template(std::string_view key) {
    for (const auto& t : kTemplates) {
        if (key == t.alias || key == t.folder) return &t;
    }
    return nullptr;
}

void print_help() {
    std::cout
        << "forge — goforge v1.0.0 CLI (Single-Binary C++20/23 Web Framework)\n\n"
        << "Usage:\n"
        << "  forge version                                        Show goforge version\n"
        << "  forge list                                           List official starter templates\n"
        << "  forge new <template> <dir> [--name=<proj>] [--force] Scaffold a new project\n"
        << "  forge config check <file> [--prefix=APP_]            Validate JSON/.env config (redacted)\n"
        << "  forge doctor                                         Verify local goforge workspace\n"
        << "  forge help                                           Show this help message\n";
}

int cmd_list() {
    std::cout << "Available goforge starter templates:\n\n";
    for (const auto& t : kTemplates) {
        std::cout << "  " << t.alias;
        if (t.alias.size() < 18) std::cout << std::string(18 - t.alias.size(), ' ');
        std::cout << " (" << t.folder << ")\n"
                  << "      " << t.summary << "\n";
    }
    return 0;
}

int cmd_new(const char* argv0, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "Error: usage: forge new <template> <target_dir> [--name=<project>] [--force]\n";
        return 1;
    }
    const TemplateSpec* spec = resolve_template(args[0]);
    if (!spec) {
        std::cerr << "Error: unknown template '" << args[0] << "'. Run `forge list` to see available templates.\n";
        return 1;
    }
    fs::path target_dir(args[1]);
    std::string project_name = target_dir.filename().string();
    bool force = false;
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (args[i] == "--force") {
            force = true;
        } else if (args[i].rfind("--name=", 0) == 0) {
            project_name = args[i].substr(7);
        }
    }

    auto tpl_root = find_templates_root(argv0);
    if (!tpl_root) {
        std::cerr << "Error: could not locate goforge `templates/` directory.\n";
        return 1;
    }
    fs::path src_dir = *tpl_root / std::string(spec->folder);
    std::error_code ec;
    if (!fs::exists(src_dir, ec)) {
        std::cerr << "Error: template directory not found: " << src_dir.string() << "\n";
        return 1;
    }
    if (fs::exists(target_dir, ec) && !fs::is_empty(target_dir, ec) && !force) {
        std::cerr << "Error: target directory '" << target_dir.string()
                  << "' already exists and is not empty (pass --force to overwrite).\n";
        return 1;
    }

    fs::create_directories(target_dir, ec);
    if (ec) {
        std::cerr << "Error: cannot create directory '" << target_dir.string() << "': " << ec.message() << "\n";
        return 1;
    }

    std::size_t copied_files = 0;
    for (const auto& entry : fs::recursive_directory_iterator(src_dir, ec)) {
        fs::path rel = fs::relative(entry.path(), src_dir, ec);
        fs::path dst = target_dir / rel;
        if (entry.is_directory()) {
            fs::create_directories(dst, ec);
        } else if (entry.is_regular_file()) {
            fs::create_directories(dst.parent_path(), ec);
            fs::copy_file(entry.path(), dst, fs::copy_options::overwrite_existing, ec);
            if (!ec) ++copied_files;
        }
    }

    // Rename CMake project(...) name cleanly when --name= or directory basename is provided
    fs::path cmake_file = target_dir / "CMakeLists.txt";
    if (!project_name.empty() && fs::exists(cmake_file, ec)) {
        std::ifstream in(cmake_file, std::ios::binary);
        std::ostringstream buf;
        buf << in.rdbuf();
        std::string text = buf.str();
        std::string sanitized;
        for (char ch : project_name) {
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-') {
                sanitized.push_back(ch == '-' ? '_' : ch);
            }
        }
        if (!sanitized.empty()) {
            auto pos = text.find("project(");
            if (pos != std::string::npos) {
                auto name_start = pos + 8;
                auto name_end = text.find_first_of(" \t\r\n)", name_start);
                if (name_end != std::string::npos) {
                    text.replace(name_start, name_end - name_start, sanitized);
                    std::ofstream out(cmake_file, std::ios::binary | std::ios::trunc);
                    out << text;
                }
            }
        }
    }

    std::cout << "[forge] Created '" << project_name << "' from template '" << spec->alias
              << "' (" << copied_files << " files) at " << target_dir.string() << "\n"
              << "Next steps:\n"
              << "  cd " << target_dir.string() << "\n"
              << "  cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release\n"
              << "  cmake --build build --parallel\n";
    return 0;
}

int cmd_config_check(const std::vector<std::string>& args) {
    if (args.size() < 2 || args[0] != "check") {
        std::cerr << "Error: usage: forge config check <file.json|.env> [--prefix=APP_]\n";
        return 1;
    }
    fs::path file_path(args[1]);
    std::string env_prefix;
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (args[i].rfind("--prefix=", 0) == 0) {
            env_prefix = args[i].substr(9);
        }
    }
    try {
        auto b = goforge::Config::builder();
        std::string ext = file_path.extension().string();
        std::string fname = file_path.filename().string();
        if (ext == ".json") {
            b.add_json_file(file_path, /*optional=*/false);
        } else if (ext == ".env" || fname.rfind(".env", 0) == 0) {
            b.add_dotenv_file(file_path, /*optional=*/false);
        } else {
            b.add_json_file(file_path, /*optional=*/false);
        }
        if (!env_prefix.empty()) {
            b.add_env(env_prefix);
        }
        auto cfg = b.build();
        std::cout << "[forge config check] OK (" << file_path.string() << ")\n"
                  << cfg.dump_safe(2) << "\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[forge config check] FAILED: " << ex.what() << "\n";
        return 1;
    }
}

int cmd_doctor(const char* argv0) {
    std::error_code ec;
    auto tpl_root = find_templates_root(argv0);
    fs::path repo_root = tpl_root ? tpl_root->parent_path() : fs::current_path(ec);
    bool has_headers = fs::exists(repo_root / "include" / "goforge" / "goforge.hpp", ec);
    bool has_single = fs::exists(repo_root / "single_include" / "goforge" / "goforge.hpp", ec);

    std::cout << "goforge doctor (v1.0.0)\n"
              << "  C++ Standard  : " << __cplusplus << "\n"
              << "  Templates dir : " << (tpl_root ? tpl_root->string() : "NOT FOUND") << "\n"
              << "  Modular hdrs  : " << (has_headers ? "OK" : "NOT FOUND") << "\n"
              << "  Single header : " << (has_single ? "OK" : "NOT FOUND") << "\n";
    return (tpl_root && has_headers) ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_help();
        return 0;
    }

    std::string_view cmd(argv[1]);
    std::vector<std::string> rest;
    for (int i = 2; i < argc; ++i) rest.emplace_back(argv[i]);

    if (cmd == "version" || cmd == "--version" || cmd == "-v") {
        std::cout << "goforge v1.0.0 (C++20/23 Fiber-Native Web Framework)\n";
        return 0;
    }
    if (cmd == "help" || cmd == "--help" || cmd == "-h") {
        print_help();
        return 0;
    }
    if (cmd == "list") {
        return cmd_list();
    }
    if (cmd == "new") {
        return cmd_new(argv[0], rest);
    }
    if (cmd == "config") {
        return cmd_config_check(rest);
    }
    if (cmd == "doctor") {
        return cmd_doctor(argv[0]);
    }

    std::cerr << "Unknown command: '" << cmd << "'. Run `forge help` for usage.\n";
    return 1;
}

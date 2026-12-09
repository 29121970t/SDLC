#include "kinovector/demo.hpp"
#include "kinovector/in_memory_repository.hpp"

#ifdef KINOVECTOR_WITH_POSTGRES
#include "kinovector/postgres_repository.hpp"
#endif

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

std::string readFile(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open file: " + path);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

void usage() {
    std::cout
        << "КиноВектор, демонстрация основного функционала\n"
        << "Использование:\n"
        << "  kinovector_cli --demo\n"
        << "  kinovector_cli --db \"host=... port=... dbname=... user=...\" [--schema db/schema.sql]\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string mode = "demo";
    std::string dsn;
    std::string schemaPath;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--demo") {
            mode = "demo";
        } else if (arg == "--db" && i + 1 < argc) {
            mode = "postgres";
            dsn = argv[++i];
        } else if (arg == "--schema" && i + 1 < argc) {
            schemaPath = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            usage();
            return 0;
        } else {
            std::cerr << "Неизвестный аргумент: " << arg << "\n";
            usage();
            return 2;
        }
    }

    try {
        if (mode == "demo") {
            kino::InMemoryRepository repository;
            kino::runDemo(repository, std::cout);
            return 0;
        }

#ifdef KINOVECTOR_WITH_POSTGRES
        kino::PostgresRepository repository(dsn);
        if (!schemaPath.empty()) {
            repository.applySchema(readFile(schemaPath));
        }
        kino::runDemo(repository, std::cout);
        return 0;
#else
        std::cerr << "Сборка выполнена без libpq: режим PostgreSQL недоступен.\n";
        return 3;
#endif
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << "\n";
        return 1;
    }
}

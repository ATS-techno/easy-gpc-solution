// gpcpp_json_cli.cpp — JSON API runner: request file (or stdin) -> apiHandle() -> stdout.
// Used by the JS↔C++ cross-check, the database smoke test and scripted batch runs.
//   gpcpp_json_cli [--db <database file>] [request.json]
#include "gpcpp/gpcpp_api.h"

#ifndef __EMSCRIPTEN__
#include "gpcpp/gpcpp_db.h"
#endif

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    std::string requestFile;
    std::string dbPath;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--db" && i + 1 < argc) { dbPath = argv[++i]; continue; }
        if (requestFile.empty()) requestFile = arg;
    }

#ifndef __EMSCRIPTEN__
    if (!dbPath.empty()) {
        std::string err;
        if (!gpcpp::dbOpen(dbPath, err)) {
            std::cerr << "cannot open database: " << err << "\n";
            return 3;
        }
    }
#else
    (void)dbPath;
#endif

    std::string req;
    if (!requestFile.empty()) {
        std::ifstream f(requestFile, std::ios::binary);
        if (!f) { std::cerr << "cannot open " << requestFile << "\n"; return 2; }
        std::stringstream sb; sb << f.rdbuf();
        req = sb.str();
    } else {
        std::stringstream sb; sb << std::cin.rdbuf();
        req = sb.str();
    }

    std::cout << gpcpp::apiHandle(req) << "\n";
    return 0;
}

#include <iostream>
#include <fstream>
#include <string>
#include <filesystem>
#include <cstdlib>

namespace fs = std::filesystem;

void init() {
    std::ofstream file("vpm.json");
    file << "{\n  \"name\": \"" << fs::current_path().filename().string() 
         << "\",\n  \"version\": \"1.0.0\",\n  \"dependencies\": {}\n}\n";
    std::cout << "Initialized vpm.json\n";
}

void install(const std::string& pkg) {
    std::cout << "Installing " << pkg << "...\n";
    fs::create_directories("vpm_modules/" + pkg);
    std::cout << "Installed " << pkg << "\n";
}

void list() {
    if (fs::exists("vpm_modules")) {
        for (const auto& entry : fs::directory_iterator("vpm_modules"))
            std::cout << entry.path().filename().string() << "\n";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: vpm <command> [args]\n"
                  << "Commands:\n"
                  << "  init          - Initialize new project\n"
                  << "  install <pkg> - Install package\n"
                  << "  list          - List installed packages\n";
        return 1;
    }

    std::string cmd = argv[1];
    if (cmd == "init") init();
    else if (cmd == "install" && argc > 2) install(argv[2]);
    else if (cmd == "list") list();
    else std::cout << "Unknown command\n";

    return 0;
}

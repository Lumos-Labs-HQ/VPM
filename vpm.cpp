#include <iostream>
#include <fstream>
#include <string>
#include <filesystem>
#include <thread>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <chrono>
#include <regex>
#include <mutex>
#include <queue>

namespace fs = std::filesystem;
std::mutex mtx;
std::map<std::string, std::string> infoCache;

std::string exec(const std::string& cmd) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    char buffer[256];
    std::string result;
    while (fgets(buffer, sizeof(buffer), pipe)) result += buffer;
    pclose(pipe);
    return result;
}

void fetchPackageInfo(const std::string& pkg) {
    std::string cmd = "curl -s --max-time 3 https://registry.npmjs.org/" + pkg + "/latest 2>/dev/null";
    std::string info = exec(cmd);
    std::lock_guard<std::mutex> lock(mtx);
    infoCache[pkg] = info;
}

std::string getPackageInfo(const std::string& pkg) {
    std::lock_guard<std::mutex> lock(mtx);
    if (infoCache.count(pkg)) return infoCache[pkg];
    return "";
}

std::string getLatestVersion(const std::string& pkg) {
    std::string json = getPackageInfo(pkg);
    if (json.empty()) return "";
    
    size_t pos = json.find("\"version\":\"");
    if (pos == std::string::npos) return "";
    pos += 11;
    size_t end = json.find("\"", pos);
    return json.substr(pos, end - pos);
}

std::map<std::string, std::string> getDependencies(const std::string& pkg) {
    std::map<std::string, std::string> deps;
    std::string json = getPackageInfo(pkg);
    if (json.empty()) return deps;
    
    size_t depStart = json.find("\"dependencies\"");
    if (depStart == std::string::npos) return deps;
    
    size_t braceStart = json.find("{", depStart);
    size_t braceEnd = json.find("}", braceStart);
    if (braceEnd == std::string::npos) return deps;
    
    std::string depSection = json.substr(braceStart + 1, braceEnd - braceStart - 1);
    
    std::regex depRegex("\"([^\"]+)\"\\s*:\\s*\"([^\"]+)\"");
    auto begin = std::sregex_iterator(depSection.begin(), depSection.end(), depRegex);
    auto end = std::sregex_iterator();
    
    for (auto it = begin; it != end; ++it) {
        deps[(*it)[1]] = (*it)[2];
    }
    return deps;
}

void collectAllDeps(const std::string& pkg, std::set<std::string>& allDeps) {
    if (allDeps.count(pkg)) return;
    allDeps.insert(pkg);
    
    auto deps = getDependencies(pkg);
    for (const auto& [depPkg, depVer] : deps) {
        collectAllDeps(depPkg, allDeps);
    }
}

void downloadPackage(const std::string& pkg, const std::string& version) {
    std::string dest = "node_modules/" + pkg;
    if (fs::exists(dest)) return;
    
    std::string url = "https://registry.npmjs.org/" + pkg + "/-/" + pkg + "-" + version + ".tgz";
    std::string tmpFile = "/tmp/vpm_" + std::to_string(std::hash<std::string>{}(pkg + version)) + ".tgz";
    
    exec("curl -sL --max-time 10 " + url + " -o " + tmpFile + " 2>/dev/null");
    fs::create_directories(dest);
    exec("tar -xzf " + tmpFile + " -C " + dest + " --strip-components=1 2>/dev/null && rm -f " + tmpFile);
}

void runPostInstall(const std::string& pkg) {
    std::string pkgJsonPath = "node_modules/" + pkg + "/package.json";
    if (!fs::exists(pkgJsonPath)) return;
    
    std::ifstream file(pkgJsonPath);
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    
    size_t pos = content.find("\"postinstall\"");
    if (pos == std::string::npos) return;
    
    pos = content.find(":", pos) + 1;
    size_t start = content.find("\"", pos) + 1;
    size_t end = content.find("\"", start);
    std::string script = content.substr(start, end - start);
    
    static std::string runtime;
    if (runtime.empty()) {
        runtime = (system("which bun >/dev/null 2>&1") == 0) ? "bun" : "node";
    }
    
    if (!runtime.empty()) {
        system(("cd node_modules/" + pkg + " && " + script + " >/dev/null 2>&1").c_str());
    }
}

void installPackage(const std::string& pkg) {
    std::string version = getLatestVersion(pkg);
    if (version.empty()) return;
    
    if (fs::exists("node_modules/" + pkg)) return;
    
    downloadPackage(pkg, version);
    std::cout << "✓ " << pkg << "@" << version << "\n";
    runPostInstall(pkg);
}

void updatePackageJson(const std::string& pkg, const std::string& version) {
    std::ifstream inFile("package.json");
    std::string content;
    
    if (inFile.good()) {
        content = std::string((std::istreambuf_iterator<char>(inFile)), std::istreambuf_iterator<char>());
        inFile.close();
    } else {
        content = "{\n  \"name\": \"project\",\n  \"version\": \"1.0.0\",\n  \"dependencies\": {}\n}\n";
    }
    
    size_t pos = content.find("\"dependencies\"");
    if (pos != std::string::npos) {
        pos = content.find("{", pos) + 1;
        content.insert(pos, "\n    \"" + pkg + "\": \"^" + version + "\",");
    }
    
    std::ofstream outFile("package.json");
    outFile << content;
}

std::map<std::string, std::string> readPackageJson() {
    std::map<std::string, std::string> deps;
    std::ifstream file("package.json");
    if (!file.good()) return deps;
    
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    
    size_t depStart = content.find("\"dependencies\"");
    if (depStart == std::string::npos) return deps;
    
    size_t braceStart = content.find("{", depStart);
    size_t braceEnd = content.find("}", braceStart);
    std::string depSection = content.substr(braceStart + 1, braceEnd - braceStart - 1);
    
    std::regex depRegex("\"([^\"]+)\"\\s*:\\s*\"([^\"]+)\"");
    auto begin = std::sregex_iterator(depSection.begin(), depSection.end(), depRegex);
    auto end = std::sregex_iterator();
    
    for (auto it = begin; it != end; ++it) {
        deps[(*it)[1]] = (*it)[2];
    }
    return deps;
}

void install(const std::vector<std::string>& packages, bool isUpdate = false) {
    auto start = std::chrono::high_resolution_clock::now();
    
    fs::create_directories("node_modules");
    infoCache.clear();
    
    // Fetch all package info in parallel first
    std::vector<std::thread> fetchThreads;
    std::set<std::string> toFetch;
    
    for (const auto& pkg : packages) {
        toFetch.insert(pkg);
    }
    
    // Fetch initial packages
    for (const auto& pkg : toFetch) {
        fetchThreads.emplace_back(fetchPackageInfo, pkg);
    }
    for (auto& t : fetchThreads) t.join();
    
    // Collect all dependencies
    std::set<std::string> allDeps;
    for (const auto& pkg : packages) {
        collectAllDeps(pkg, allDeps);
    }
    
    // Fetch remaining package info
    fetchThreads.clear();
    for (const auto& pkg : allDeps) {
        if (!getPackageInfo(pkg).empty()) continue;
        fetchThreads.emplace_back(fetchPackageInfo, pkg);
    }
    for (auto& t : fetchThreads) t.join();
    
    // Check what needs to be installed
    std::vector<std::string> toInstall;
    for (const auto& pkg : allDeps) {
        if (!fs::exists("node_modules/" + pkg)) {
            toInstall.push_back(pkg);
        }
    }
    
    if (toInstall.empty()) {
        std::cout << "\n⚡ All packages already installed\n";
        return;
    }
    
    // Download all packages in parallel
    std::vector<std::thread> threads;
    for (const auto& pkg : toInstall) {
        threads.emplace_back(installPackage, pkg);
    }
    for (auto& t : threads) t.join();
    
    if (!isUpdate) {
        for (const auto& pkg : packages) {
            std::string ver = getLatestVersion(pkg);
            if (!ver.empty()) updatePackageJson(pkg, ver);
        }
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    std::cout << "\n⚡ " << toInstall.size() << " packages in " << ms << "ms\n";
}

void installFromPackageJson() {
    auto deps = readPackageJson();
    if (deps.empty()) {
        std::cout << "No dependencies in package.json\n";
        return;
    }
    
    std::vector<std::string> packages;
    for (const auto& [pkg, ver] : deps) packages.push_back(pkg);
    
    std::cout << "Installing dependencies...\n\n";
    install(packages, true);
}

void update() {
    auto deps = readPackageJson();
    if (deps.empty()) {
        std::cout << "No dependencies to update\n";
        return;
    }
    
    std::cout << "Updating dependencies...\n\n";
    
    // Remove all packages
    if (fs::exists("node_modules")) {
        fs::remove_all("node_modules");
    }
    
    std::vector<std::string> packages;
    for (const auto& [pkg, ver] : deps) packages.push_back(pkg);
    
    install(packages, true);
}

void list() {
    if (!fs::exists("node_modules")) return;
    for (const auto& entry : fs::directory_iterator("node_modules")) {
        if (entry.is_directory() && entry.path().filename().string()[0] != '.')
            std::cout << entry.path().filename().string() << "\n";
    }
}

void createVpmToml() {
    std::ofstream file("vpm.toml");
    file << "[package]\n"
         << "name = \"" << fs::current_path().filename().string() << "\"\n"
         << "version = \"1.0.0\"\n\n"
         << "[dependencies]\n";
    std::cout << "Created vpm.toml\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "vpm - ultra-fast package manager\n\n"
                  << "Usage:\n"
                  << "  vpm install [pkg...]  Install packages (or from package.json)\n"
                  << "  vpm i [pkg...]        Short alias\n"
                  << "  vpm update            Update all dependencies\n"
                  << "  vpm list              List installed packages\n"
                  << "  vpm init              Create vpm.toml\n";
        return 1;
    }

    std::string cmd = argv[1];
    
    if (cmd == "install" || cmd == "i") {
        if (argc == 2) {
            installFromPackageJson();
        } else {
            std::vector<std::string> packages;
            for (int i = 2; i < argc; i++) packages.push_back(argv[i]);
            install(packages);
        }
    } else if (cmd == "update") {
        update();
    } else if (cmd == "list") {
        list();
    } else if (cmd == "init") {
        createVpmToml();
    } else {
        std::cout << "Unknown command: " << cmd << "\n";
        return 1;
    }

    return 0;
}

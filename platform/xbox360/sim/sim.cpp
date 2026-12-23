// Headless check of the game logic: loads every campaign map the way LevelExplorer does, runs its enemies for a
// while and prints a hash of the game memory. PC and Xbox 360 builds must print the same lines.
#include "EnemyRuntime.h"
#include "ExplorerAssets.h"
#include "ExplorerEnemies.h"
#include "ExplorerPs1Memory.h"
#include "LevelLoading.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace trilogy::original;
namespace fs = std::filesystem;

static std::FILE* report = stdout;
static void line(const char* format, ...) {
    va_list args; va_start(args, format); std::vfprintf(report, format, args); va_end(args);
    std::fflush(report);
}
static unsigned long long hash(const std::vector<unsigned char>& bytes) {
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char c : bytes) { h ^= c; h *= 1099511628211ull; }
    return h;
}

static void runMap(const fs::path& root, const fs::path& level, std::vector<unsigned char>& memory) {
    PlayerControlMemory m{memory};
    initializePs1Memory(m, root);
    auto bytes = explorerRead(level);
    std::size_t payload = 0, length = 0;
    for (std::size_t p = 12; p + 8 <= bytes.size();) {
        std::size_t n = (unsigned(bytes[p+4])<<24)|(unsigned(bytes[p+5])<<16)|(unsigned(bytes[p+6])<<8)|bytes[p+7];
        if (p + 8 + n > bytes.size()) break;
        if (std::string(bytes.begin()+p, bytes.begin()+p+4) == "MAP0") { payload = p + 8; length = n; break; }
        p += 8 + n + (n & 1);
    }
    if (length < 36) throw std::runtime_error("no MAP0");
    std::copy_n(bytes.begin() + payload, length, memory.begin() + 0x100000);
    m.d(0xa0bc8 + 0xa4, 0x100000);
    PlayerControlService unresolved = [](PlayerControlMemory& mm, unsigned address, unsigned, unsigned b, unsigned) {
        if (address == 0x27b6c) { clearPathNodes(mm); floodPathNodes(mm, b); }
        return PlayerControlResult{};
    };
    initializeLevelLayout(m, 0xa0bc8, withLevelLoading(unresolved));
    resetLevelCollisionState(m, 0xa0bc8);
    unsigned long long loaded = hash(memory);

    auto enemies = std::make_unique<ExplorerEnemies>(m, root);
    enemies->initialize(1);
    unsigned originX = m.w(0xa0c34), originZ = m.w(0xa0c36);
    Vec3s player{static_cast<short>(m.w(0xa0c24)*512 - originX), 0, static_cast<short>(m.w(0xa0c26)*512 - originZ)};
    for (unsigned tick = 0; tick < 300; ++tick) {
        enemies->tick(player, 100);
        enemies->tickProjectiles();
        if (tick % 60 == 59) line("  %s tick %u state %016llx\n", level.stem().string().c_str(), tick + 1, hash(memory));
    }
    line("%s load %016llx end %016llx enemies %u health %u\n", level.stem().string().c_str(), loaded, hash(memory),
         unsigned(enemies->active().size()), unsigned(enemies->health()));
}

int runSimulation(const fs::path& root, std::FILE* out) {
    report = out;
    std::vector<fs::path> maps;
    for (auto& entry : fs::recursive_directory_iterator(root / "GameData/PS1/CD"))
        if (entry.is_regular_file() && entry.path().extension() == ".MAP") maps.push_back(entry.path());
    std::sort(maps.begin(), maps.end(), [](const fs::path& a, const fs::path& b) { return a.filename() < b.filename(); });
    std::vector<unsigned char> memory(0x800000);
    int failed = 0;
    for (auto& map : maps) {
        try { runMap(root, map, memory); }
        catch (const std::exception& error) { ++failed; line("%s FAILED %s\n", map.stem().string().c_str(), error.what()); }
    }
    line("maps %u failed %d\n", unsigned(maps.size()), failed);
    return failed;
}
#ifndef _XBOX_SIM
int main(int argc, char** argv) { return runSimulation(argc > 1 ? argv[1] : ".", stdout) ? 1 : 0; }
#endif

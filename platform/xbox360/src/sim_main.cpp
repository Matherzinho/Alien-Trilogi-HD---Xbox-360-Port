// Console entry of the headless logic check: runs sim.cpp and writes game:\sim-x360.txt.
#include <cstdio>
#include <exception>
#include <filesystem>
#include "xsdk/log.h"

int runSimulation(const std::filesystem::path& root, std::FILE* out);

int main() {
    std::FILE* out = std::fopen("game:\\sim-x360.txt", "w");
    if (!out) { xsdk_log_write("at360: cannot write game:\\sim-x360.txt"); return 1; }
    int failed = -1;
    try { failed = runSimulation("game:\\", out); }
    catch (const std::exception& error) { std::fprintf(out, "FATAL %s\n", error.what()); }
    std::fputs("done\n", out);
    std::fclose(out);
    xsdk_log_write("at360: simulation done, failed=%d", failed);
    return failed ? 1 : 0;
}

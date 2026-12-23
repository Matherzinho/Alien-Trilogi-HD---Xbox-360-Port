// PGO training build only (build.sh with PGO=gen): every so often writes the branch counters of all files into
// game:\pgo.bin as [name length, name, data length, data] records; pgo_split.py turns them back into .gcda files.
extern "C" {
#include <gcov.h>
}
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

extern const struct gcov_info* const __start_gcov_info[];
extern const struct gcov_info* const __stop_gcov_info[];
void plat_log(const char* text);

namespace {
struct Out { std::string name, data; FILE* file; };
void word(FILE* f, unsigned v) { std::fwrite(&v, 4, 1, f); }
void flush(Out& out) {
    if (out.name.empty()) return;
    word(out.file, out.name.size()); std::fwrite(out.name.data(), 1, out.name.size(), out.file);
    word(out.file, out.data.size()); std::fwrite(out.data.data(), 1, out.data.size(), out.file);
    out.name.clear(); out.data.clear();
}
}
void pgoDump() {
    Out out{{}, {}, std::fopen("game:\\pgo.bin", "wb")};
    if (!out.file) { plat_log("pgo: cannot write pgo.bin"); return; }
    for (auto info = __start_gcov_info; info != __stop_gcov_info; ++info) {
        __gcov_info_to_gcda(*info,
            [](const char* name, void* arg) { auto& o = *static_cast<Out*>(arg); flush(o); o.name = name; },
            [](const void* data, unsigned size, void* arg) { static_cast<Out*>(arg)->data.append(static_cast<const char*>(data), size); },
            [](unsigned size, void*) { return std::malloc(size); }, &out);
    }
    flush(out);
    std::fclose(out.file);
    plat_log("pgo: counters written");
}

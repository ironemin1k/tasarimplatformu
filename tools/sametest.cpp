// sametest - did a change of the core move anything on the cars that exist already?
// Prints one fingerprint per car (the 26 pages, the hand drawn cars, a row of random ones) and level of detail. Run it before
// and after a change and compare the two lists:   sametest valtorre.vkit [random cars] [most hand drawn cars] > once.txt
#include "../core/vehgen.h"
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string>
#include <vector>
using namespace vg;
int main(int argc, char** argv) {
    std::string err; auto kit = loadKitFile(argc > 1 ? argv[1] : "valtorre.vkit", &err); if (!kit) { std::printf("%s\n", err.c_str()); return 2; }
    const int more = argc > 2 ? std::atoi(argv[2]) : 6, hands = argc > 3 ? std::atoi(argv[3]) + 1 : handCount(); struct Job { std::string name; Spec s; }; std::vector<Job> job;
    for (int i = 1; i < pageCount(); ++i) { Spec s = factorySpec(*kit, 0); if (pageSpec(i, s)) job.push_back({"sayfa " + std::to_string(i), s}); }
    for (int i = 1; i < std::min(hands, handCount()); ++i) { Spec s; if (handSpec(i, s)) job.push_back({"elle " + std::to_string(i), s}); }
    for (int i = 0; i < more; ++i) job.push_back({"rastgele " + std::to_string(i), randomSpec(*kit, 991000u + uint32_t(i))});
    if (const char* only = std::getenv("SAME_ONLY")) { std::vector<Job> k; for (auto& j : job) if (j.name.find(only) == 0) k.push_back(j); job.swap(k); }
    std::vector<std::string> out(job.size()); std::vector<std::future<void>> f;
    for (int t = 0; t < 4; ++t) f.push_back(std::async(std::launch::async, [&, t] { for (size_t i = size_t(t); i < job.size(); i += 4) for (int lod = 0; lod < 3; ++lod) {
        GenOptions o; o.lod = lod; o.runtimeBody = true; const auto b = bakeVMesh(assemble(*kit, job[i].s, o)); uint64_t h = 1469598103934665603ull; for (uint8_t c : b) h = (h ^ c) * 1099511628211ull; char l[96]; std::snprintf(l, sizeof l, "%s LOD%d %016llx %zu\n", job[i].name.c_str(), lod, static_cast<unsigned long long>(h), b.size()); out[i] += l; } }));
    for (auto& q : f) q.get(); for (auto& l : out) std::fputs(l.c_str(), stdout); return 0;
}

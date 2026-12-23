// What threads that end leave behind, and whether every block survives crossing them. Two parts from one file: the DLL is the real DGMalloc.cpp (DGMALLOC_TEST: no exe checks, no install) with the
// DllMain order of the shipped one, the exe starts and ends threads. test\threadexit.bat [old]: old = without DGMALLOC_NO_RECLAIM_AFTER_EXIT and t_Ended, as deployed until now.
#ifdef TEST_DLL
#define DGMALLOC_TEST 1
#define DllMain ShippedDllMain
#include "../src/DGMalloc.cpp"
#undef DllMain
extern "C" __declspec(dllexport) void* TestAlloc(uint64_t n) { return DoMalloc(n, 0); }
extern "C" __declspec(dllexport) void TestFree(void* p) { DoFree(p, nullptr); }
extern "C" __declspec(dllexport) long TestFindings() { return g_FindingCount + g_CutCount + g_ForeignFrees; }
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) { if (reason == DLL_THREAD_DETACH) FlushThreadQuarantine(); return TRUE; }
#else
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
extern "C" __declspec(dllimport) void* TestAlloc(uint64_t);
extern "C" __declspec(dllimport) void TestFree(void*);
extern "C" __declspec(dllimport) long TestFindings();
static double g_Commit, g_Ram;
static void Memory() { PROCESS_MEMORY_COUNTERS_EX m{}; m.cb = sizeof(m); GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)); g_Commit = m.PrivateUsage / 1048576.0, g_Ram = m.WorkingSetSize / 1048576.0; }
struct Block { uint8_t* p; uint32_t n; uint8_t tag; };
static std::mutex g_Lock; static std::vector<Block> g_Shared; static std::atomic<long long> g_Bad{0}, g_Blocks{0};
static Block Make(std::mt19937& r) { const uint32_t n = r() % 100 < 90 ? 8 + r() % 900 : 1000 + r() % 60000; Block b{static_cast<uint8_t*>(TestAlloc(n)), n, uint8_t(r())}; memset(b.p, b.tag, n); ++g_Blocks; return b; }
static void Drop(const Block& b) { for (uint32_t i = 0; i < b.n; i += b.n > 900 ? 97 : 1) if (b.p[i] != b.tag) { ++g_Bad; break; } TestFree(b.p); }
struct Late { std::vector<Block> mine; ~Late() { for (const Block& b : mine) Drop(b); } };  // freed by the exe's thread_local destructors: after the DLL's own thread end
static thread_local Late t_Late;
static void Work(uint32_t seed)
{
    std::mt19937 r(seed); std::vector<Block> own;
    for (int i = 0; i < 3000; ++i)
    {
        if (own.size() < 200 || r() & 1) own.push_back(Make(r)); else { const size_t k = r() % own.size(); Drop(own[k]); own[k] = own.back(); own.pop_back(); }
        if (r() % 16 == 0) { std::lock_guard<std::mutex> l(g_Lock); if (!g_Shared.empty() && r() & 1) { const size_t k = r() % g_Shared.size(); own.push_back(g_Shared[k]); g_Shared[k] = g_Shared.back(); g_Shared.pop_back(); } else if (g_Shared.size() < 4000) g_Shared.push_back(own.back()), own.pop_back(); }
    }
    for (int i = 0; i < 20 && !own.empty(); ++i) t_Late.mine.push_back(own.back()), own.pop_back();
    for (const Block& b : own) Drop(b);
}
int main()
{
    for (int i = 0; i < 20; ++i) std::thread(Work, i).join();
    Memory(); const double c0 = g_Commit, m0 = g_Ram;
    for (int i = 0; i < 200; ++i) std::thread(Work, 1000 + i).join();
    Memory(); printf("200 threads one after the other: commit %+.1f MB, RAM %+.1f MB\n", g_Commit - c0, g_Ram - m0); const double c1 = g_Commit, m1 = g_Ram;
    for (int round = 0; round < 60; ++round) { std::vector<std::thread> t; for (int i = 0; i < 12; ++i) t.emplace_back(Work, 100000 + round * 12 + i); for (auto& x : t) x.join(); }
    Memory(); printf("60 rounds of 12 threads at once: commit %+.1f MB, RAM %+.1f MB\n", g_Commit - c1, g_Ram - m1);
    for (const Block& b : g_Shared) Drop(b);
    printf("%lld blocks, %lld with wrong content, %ld findings of the allocator\n", g_Blocks.load(), g_Bad.load(), TestFindings());
    return g_Bad || TestFindings();
}
#endif

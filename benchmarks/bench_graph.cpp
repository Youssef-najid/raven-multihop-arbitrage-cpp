// Benchmark for find_profitable_cycle (Bellman-Ford) on random dense graphs.
//
// Build in Release first:
//   cmake --build build --config Release --target arb_bench
//   .\build\Release\arb_bench.exe            (Windows)
//   ./build/arb_bench                        (Linux, single-config generators)
//
// Each size is measured kRepeats times; the median is reported.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

#include "arb/graph.hpp"

namespace {

constexpr int kRepeats = 5;

struct Lcg {
    std::uint64_t state;
    std::uint64_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return state >> 33;
    }
};

// Complete directed graph (n*(n-1) edges) with rates close to 1: many potential
// cycles, which is the most expensive case for Bellman-Ford.
arb::TokenGraph make_dense_graph(std::size_t n, std::uint64_t seed) {
    Lcg rng{seed};
    arb::TokenGraph g(n);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            if (i == j) continue;
            const double rate = 0.99 + 0.02 * static_cast<double>(rng.next() % 10000) / 10000.0;
            g.add_edge(i, j, rate);
        }
    }
    return g;
}

template <class F>
double median_ms(F&& f, int repeats) {
    std::vector<double> times;
    times.reserve(repeats);
    for (int r = 0; r < repeats; ++r) {
        const auto start = std::chrono::steady_clock::now();
        f();
        const auto end = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

}  // namespace

int main() {
    std::cout << "Bellman-Ford find_profitable_cycle (complete graph, median of " << kRepeats
              << " runs)\n";
    std::cout << std::setw(8) << "tokens" << " | " << std::setw(10) << "edges" << " | "
              << std::setw(8) << "cycle" << " | " << std::setw(14) << "median (ms)" << "\n";

    const std::size_t sizes[] = {10, 50, 100, 200};
    for (std::size_t n : sizes) {
        auto g = make_dense_graph(n, 42);
        bool found = false;
        const double ms = median_ms([&] { found = g.find_profitable_cycle().has_value(); }, kRepeats);
        std::cout << std::setw(8) << n << " | " << std::setw(10) << g.edge_count() << " | "
                  << std::setw(8) << (found ? "yes" : "no") << " | " << std::setw(14)
                  << std::fixed << std::setprecision(3) << ms << "\n";
    }
    return 0;
}

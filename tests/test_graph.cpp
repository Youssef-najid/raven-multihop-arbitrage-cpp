// Tests for TokenGraph: deterministic cases, edge cases, and randomized
// comparison against brute-force enumeration on small graphs.
//
// assert() is disabled in Release builds (NDEBUG), so the tests use CHECK,
// which is always active.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

#include "arb/graph.hpp"

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::cerr << __FILE__ << ":" << __LINE__ << " CHECK failed: " #cond "\n";     \
            std::exit(1);                                                                 \
        }                                                                                 \
    } while (0)

namespace {

struct RawEdge {
    std::size_t from;
    std::size_t to;
    double rate;
};

arb::TokenGraph build_graph(std::size_t n, const std::vector<RawEdge>& edges) {
    arb::TokenGraph g(n);
    for (const auto& e : edges) g.add_edge(e.from, e.to, e.rate);
    return g;
}

// Product of rates along a closed cycle, using the best parallel edge for each hop.
// Returns 0 if a hop of the cycle does not exist as an edge.
double cycle_gain(const std::vector<RawEdge>& edges, const std::vector<std::size_t>& cycle) {
    double gain = 1.0;
    for (std::size_t i = 0; i + 1 < cycle.size(); ++i) {
        double best = 0.0;
        for (const auto& e : edges) {
            if (e.from == cycle[i] && e.to == cycle[i + 1]) best = std::max(best, e.rate);
        }
        if (best == 0.0) return 0.0;
        gain *= best;
    }
    return gain;
}

// Checks that a returned cycle is valid: closed, all edges exist, gain > 1.
void check_profitable(const std::vector<RawEdge>& edges, const std::vector<std::size_t>& cycle) {
    CHECK(cycle.size() >= 2);
    CHECK(cycle.front() == cycle.back());
    CHECK(cycle_gain(edges, cycle) > 1.0);
}

// Reference: enumerates every simple cycle (self-loops included) and returns the
// best log(gain). Returns -infinity if no cycle exists.
double brute_force_best_log_gain(std::size_t n, const std::vector<std::vector<double>>& rate) {
    double best = -std::numeric_limits<double>::infinity();
    std::vector<bool> used(n, false);
    for (std::size_t s = 0; s < n; ++s) {
        // Each simple cycle is counted once: its smallest node is the start s.
        std::function<void(std::size_t, double)> dfs = [&](std::size_t cur, double log_sum) {
            for (std::size_t nxt = 0; nxt < n; ++nxt) {
                if (rate[cur][nxt] <= 0.0) continue;
                const double ls = log_sum + std::log(rate[cur][nxt]);
                if (nxt == s) {
                    best = std::max(best, ls);
                    continue;
                }
                if (nxt < s || used[nxt]) continue;
                used[nxt] = true;
                dfs(nxt, ls);
                used[nxt] = false;
            }
        };
        used[s] = true;
        dfs(s, 0.0);
        used[s] = false;
    }
    return best;
}

// ---------- Deterministic cases ----------

void test_no_arbitrage() {
    const std::vector<RawEdge> edges{{0, 1, 2.0}, {1, 2, 3.0}, {2, 0, 0.1}};  // product 0.6
    CHECK(!build_graph(3, edges).find_profitable_cycle().has_value());
}

void test_triangular_arbitrage() {
    const std::vector<RawEdge> edges{{0, 1, 2.0}, {1, 2, 3.0}, {2, 0, 0.5}};  // product 3
    auto cycle = build_graph(3, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

void test_break_even_is_not_arbitrage() {
    // Product exactly 1: no gain, so no cycle must be reported.
    const std::vector<RawEdge> two{{0, 1, 2.0}, {1, 0, 0.5}};
    CHECK(!build_graph(2, two).find_profitable_cycle().has_value());
    const std::vector<RawEdge> three{{0, 1, 2.0}, {1, 2, 3.0}, {2, 0, 1.0 / 6.0}};
    CHECK(!build_graph(3, three).find_profitable_cycle().has_value());
}

void test_two_token_cycle() {
    const std::vector<RawEdge> edges{{0, 1, 1.1}, {1, 0, 1.0}};
    auto cycle = build_graph(2, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

void test_self_loop_profitable() {
    const std::vector<RawEdge> edges{{0, 0, 1.01}};
    auto cycle = build_graph(1, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

void test_self_loop_not_profitable() {
    const std::vector<RawEdge> edges{{0, 0, 0.99}};
    CHECK(!build_graph(1, edges).find_profitable_cycle().has_value());
}

void test_profitable_cycle_in_second_component() {
    // Component 1 (0-1) has no gain; component 2 (2-3) does.
    const std::vector<RawEdge> edges{{0, 1, 2.0}, {1, 0, 0.5}, {2, 3, 2.0}, {3, 2, 0.6}};
    auto cycle = build_graph(4, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

void test_five_token_cycle() {
    const std::vector<RawEdge> edges{
        {0, 1, 1.1}, {1, 2, 1.1}, {2, 3, 1.1}, {3, 4, 1.1}, {4, 0, 0.8}};  // 1.4641 * 0.8 > 1
    auto cycle = build_graph(5, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

void test_parallel_edges() {
    // Two pools between the same tokens: the best rate (2.0) is enough to create a gain.
    const std::vector<RawEdge> edges{{0, 1, 0.5}, {0, 1, 2.0}, {1, 0, 0.6}};
    auto cycle = build_graph(2, edges).find_profitable_cycle();
    CHECK(cycle.has_value());
    check_profitable(edges, *cycle);
}

// ---------- Edge cases ----------

void test_empty_graph() {
    CHECK(!build_graph(0, {}).find_profitable_cycle().has_value());
}

void test_graph_without_edges() {
    CHECK(!build_graph(3, {}).find_profitable_cycle().has_value());
}

void test_single_token_single_node() {
    CHECK(!build_graph(1, {}).find_profitable_cycle().has_value());
}

void test_rejects_invalid_input() {
    arb::TokenGraph g(2);
    bool threw = false;
    try {
        g.add_edge(0, 5, 1.0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);

    threw = false;
    try {
        g.add_edge(0, 1, 0.0);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);

    threw = false;
    try {
        g.add_edge(0, 1, std::numeric_limits<double>::quiet_NaN());
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

// ---------- Randomized vs brute force ----------

void test_random_graphs_match_brute_force() {
    std::uint64_t state = 12345;
    auto rng = [&state]() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return state >> 33;
    };

    int profitable_cases = 0;
    int non_profitable_cases = 0;
    for (int trial = 0; trial < 300; ++trial) {
        const std::size_t n = 2 + rng() % 4;  // 2 to 5 tokens
        std::vector<std::vector<double>> rate(n, std::vector<double>(n, 0.0));
        std::vector<RawEdge> edges;
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                if (rng() % 3 == 0) continue;  // edge absent
                const double r = 0.8 + 0.4 * static_cast<double>(rng() % 1000) / 1000.0;  // [0.8, 1.2)
                rate[i][j] = r;
                edges.push_back({i, j, r});
            }
        }

        const double best = brute_force_best_log_gain(n, rate);
        if (std::fabs(best) < 1e-9) continue;  // product too close to 1: ambiguous in floating point

        auto cycle = build_graph(n, edges).find_profitable_cycle();
        if (best > 0.0) {
            CHECK(cycle.has_value());
            check_profitable(edges, *cycle);
            ++profitable_cases;
        } else {
            CHECK(!cycle.has_value());
            ++non_profitable_cases;
        }
    }
    // Ensure both branches were actually exercised.
    CHECK(profitable_cases > 0);
    CHECK(non_profitable_cases > 0);
}

}  // namespace

int main() {
    test_no_arbitrage();
    test_triangular_arbitrage();
    test_break_even_is_not_arbitrage();
    test_two_token_cycle();
    test_self_loop_profitable();
    test_self_loop_not_profitable();
    test_profitable_cycle_in_second_component();
    test_five_token_cycle();
    test_parallel_edges();
    test_empty_graph();
    test_graph_without_edges();
    test_single_token_single_node();
    test_rejects_invalid_input();
    test_random_graphs_match_brute_force();
    std::cout << "graph tests: OK (14 groups)\n";
    return 0;
}

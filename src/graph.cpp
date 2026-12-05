#include "arb/graph.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace arb {

namespace {
// Tolerance for floating-point distances: a relaxation must improve the distance
// by more than this. Prevents false cycles caused by rounding errors in log().
constexpr double kEps = 1e-12;
}  // namespace

TokenGraph::TokenGraph(std::size_t token_count) : n_(token_count) {}

void TokenGraph::add_edge(std::size_t from, std::size_t to, double rate) {
    if (from >= n_ || to >= n_) throw std::out_of_range("token index");
    if (!(rate > 0.0)) throw std::invalid_argument("rate must be > 0");  // also rejects NaN
    edges_.push_back(Edge{from, to, rate});
}

std::optional<std::vector<std::size_t>> TokenGraph::find_profitable_cycle() const {
    if (n_ == 0) return std::nullopt;

    // dist[i] = 0 for every node (equivalent to a virtual source linked to all nodes).
    // pred[i] = previous node on the best path found, used to rebuild the cycle.
    std::vector<double> dist(n_, 0.0);
    std::vector<std::optional<std::size_t>> pred(n_);

    // Without a negative cycle, at most n-1 relaxation rounds are needed.
    // If the n-th round still relaxes an edge, a negative cycle exists.
    std::optional<std::size_t> relaxed_node;
    for (std::size_t iter = 0; iter < n_; ++iter) {
        relaxed_node.reset();
        for (const Edge& e : edges_) {
            const double w = -std::log(e.rate);
            if (dist[e.from] + w < dist[e.to] - kEps) {
                dist[e.to] = dist[e.from] + w;
                pred[e.to] = e.from;
                relaxed_node = e.to;
            }
        }
        if (!relaxed_node) return std::nullopt;  // converged: no profitable trade loop
    }

    // A node relaxed in the last round is either on a cycle or reachable from one.
    // Walking back n predecessors guarantees we are inside the cycle.
    std::size_t v = *relaxed_node;
    for (std::size_t i = 0; i < n_; ++i) {
        if (!pred[v]) return std::nullopt;  // defensive: should not happen
        v = *pred[v];
    }

    // Walk backwards through pred: cycle = [v, pred(v), pred(pred(v)), ..., v].
    std::vector<std::size_t> cycle;
    std::size_t u = v;
    do {
        cycle.push_back(u);
        if (!pred[u]) return std::nullopt;  // defensive
        u = *pred[u];
    } while (u != v);
    cycle.push_back(v);

    // Reversing gives the trade order: cycle[i] -> cycle[i+1] is an edge.
    std::reverse(cycle.begin(), cycle.end());
    return cycle;
}

}  // namespace arb

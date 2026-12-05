#pragma once
#include <cstddef>
#include <optional>
#include <vector>

namespace arb {

// Directed edge: one unit of `from` can be exchanged for `rate` units of `to`.
// The rate already includes fees (e.g. 0.997 for a 0.3% fee).
struct Edge {
    std::size_t from;
    std::size_t to;
    double rate;  // must be > 0
};

// Directed token graph. Edge weights are w = -log(rate): a cycle whose rate
// product is > 1 (a gain) has a negative total weight.
class TokenGraph {
public:
    explicit TokenGraph(std::size_t token_count);

    // Throws std::out_of_range if an index is out of bounds, and
    // std::invalid_argument if rate <= 0 or NaN.
    void add_edge(std::size_t from, std::size_t to, double rate);

    // Finds a profitable cycle with Bellman-Ford (virtual source, initial distances 0).
    // Returns the cycle as a closed list [t0, t1, ..., tk, t0], where each trade
    // ti -> ti+1 is an edge of the graph. Returns std::nullopt when no profitable
    // cycle exists, including for an empty graph.
    std::optional<std::vector<std::size_t>> find_profitable_cycle() const;

    std::size_t token_count() const noexcept { return n_; }
    std::size_t edge_count() const noexcept { return edges_.size(); }

private:
    std::size_t n_;
    std::vector<Edge> edges_;
};

}  // namespace arb

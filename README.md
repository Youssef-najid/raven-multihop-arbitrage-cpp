# Raven Trading — Multi-Hop DeFi Arbitrage (C++20)

Finds **multi-hop arbitrage** opportunities on a token graph. A cycle of trades `A → B → C → … → A` is profitable when the product of its rates (fees included) is strictly greater than 1.

The solver runs **Bellman-Ford** on edge weights `w = -log(rate)`. A profitable cycle then becomes a **negative-weight cycle**, which Bellman-Ford detects.

## Requirements

| System | Tools |
|---|---|
| Windows | CMake 4.x and Visual Studio Build Tools with the "Desktop development with C++" workload (MSVC compiler) |
| Linux | CMake and a C++20 compiler (g++ or clang) |

Check the installation:

```
cmake --version
cl                 (Windows: from "Developer PowerShell for VS 2022")
g++ --version      (Linux)
```

## Build and test

### Windows (PowerShell, Visual Studio generator, the default)

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`--config Release` is required: Visual Studio is a multi-configuration generator. Without it, `ctest` cannot find `arb_tests.exe`.

### Linux

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### VS Code

The tasks `cmake: configure`, `cmake: build` and `ctest` are defined in `.vscode/tasks.json`. The CMake Tools extension also configures the project on open (`cmake.configureOnOpen`).

## Project structure

```
raven-multihop-arbitrage-cpp/
├── CMakeLists.txt             # targets: arb (library), arb_tests, arb_bench
├── include/arb/graph.hpp      # public API: Edge, TokenGraph
├── src/graph.cpp              # Bellman-Ford and cycle reconstruction
├── tests/test_graph.cpp       # tests (run by ctest)
├── benchmarks/bench_graph.cpp # benchmark (not run by ctest)
└── .vscode/                   # tasks, extensions, settings
```

## Model and algorithm

### Model

- A **token** is an index `0 … n-1`.
- An **edge** `from → to` with a `rate`: one unit of `from` yields `rate` units of `to` after fees. A pool with a 0.3% fee and a raw rate of 2.0 is written `rate = 2.0 * 0.997`.
- Parallel edges (several pools between the same two tokens) are supported.

### Bellman-Ford on -log(rate) weights

1. Each edge gets the weight `w = -log(rate)`.
2. Every node starts at distance 0 (equivalent to a virtual source linked to all nodes).
3. Edges are relaxed for at most `n` rounds:
   - if a round relaxes nothing, there is no profitable cycle and `nullopt` is returned;
   - if the `n`-th round still relaxes an edge, a negative cycle exists.
4. Walking back `n` predecessors puts us inside the cycle, which is then reconstructed.
5. The returned cycle is closed (`[t0, …, t0]`) and ordered in trade order: `cycle[i] → cycle[i+1]` is an edge of the graph.

### Why -log?

`log(a·b·c) = log a + log b + log c`. A product of rates above 1 becomes a sum of weights below 0. Bellman-Ford works on sums, so it can detect the gain directly.

### Complexity

- Time: **O(V · E)** in the worst case, with V tokens and E edges.
- Memory: **O(V + E)**.

### Floating-point tolerance

`kEps = 1e-12`: a relaxation must improve a distance by more than this threshold. Without it, rounding errors in `log` could create false cycles, for example on a rate product equal to 1.

## Tests

File: `tests/test_graph.cpp`, run with `ctest`. The tests use a `CHECK` macro instead of `assert()`, because `assert()` is disabled in Release (`NDEBUG`) and the tests would then verify nothing.

| Group | What is checked |
|---|---|
| `test_no_arbitrage` | Triangle with product 0.6: no cycle reported |
| `test_triangular_arbitrage` | Triangle with product 3: cycle found, valid, gain > 1 |
| `test_break_even_is_not_arbitrage` | Product exactly 1: no false positive |
| `test_two_token_cycle` | Two-token cycle |
| `test_self_loop_profitable` / `test_self_loop_not_profitable` | Self-loop with and without gain |
| `test_profitable_cycle_in_second_component` | Cycle detected in a component disconnected from the first |
| `test_five_token_cycle` | Five-token cycle |
| `test_parallel_edges` | Two pools between the same tokens: the best rate is used |
| `test_empty_graph` / `test_graph_without_edges` / `test_single_token_single_node` | Edge cases: no tokens, no edges, one token |
| `test_rejects_invalid_input` | Out-of-range index, zero rate, NaN rate |
| `test_random_graphs_match_brute_force` | 300 random graphs of 2 to 5 tokens, compared with exhaustive enumeration of simple cycles |

Every returned cycle is validated: it is closed, each of its edges exists in the graph, and its gain is strictly greater than 1.

## Benchmark

File: `benchmarks/bench_graph.cpp`. It is a separate target that `ctest` does not run.

```
cmake --build build --config Release --target arb_bench
.\build\Release\arb_bench.exe        (Windows)
./build/arb_bench                    (Linux)
```

It measures `find_profitable_cycle` on random complete graphs of 10, 50, 100 and 200 tokens. Rates are close to 1, which creates many potential cycles and makes this the most expensive case. Each size runs 5 times and the median is reported. The table also shows whether a cycle was found.

### Results

Measured with `arb_bench` (Release, median of 5 runs).

| Tokens | Edges | Cycle found | Median (ms) |
|---|---|---|---|
| 10 | 90 | yes | 0.018 |
| 50 | 2,450 | yes | 1.306 |
| 100 | 9,900 | yes | 12.315 |
| 200 | 39,800 | yes | 111.205 |

Machine: LAPTOP-HEEFIT1C — AMD Ryzen 7 6800HS (3.20 GHz), 32 GB RAM, Windows 11 Home 25H2, MSVC 19.44 (Visual Studio 2022 Build Tools), CMake 4.5.1.

## Design choices

- **Bellman-Ford**: handles negative weights and detects negative cycles, which is exactly what the `-log` model needs.
- **`-log(rate)` weights**: turn a product of rates into a sum.
- **Virtual source via initial distances of 0**: every token is a starting point, with no extra node.
- **Edge list (`std::vector<Edge>`)**: sequential scans and a compact layout.
- **`std::optional` for the result**: the absence of a cycle is explicit, with no exception.

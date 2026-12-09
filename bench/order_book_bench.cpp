// Throughput and latency benchmark for OrderBook::submit().
//
// Run with:  ./build/lob_bench --benchmark_counters_tabular=true
// This prints ops/sec directly, and with --benchmark_repetitions you can
// get min/median/max across runs. For true p50/p99 PER-CALL latency
// (not just average), see the manual loop further below.

#include <benchmark/benchmark.h>
#include <random>
#include <vector>
#include <algorithm>
#include <cstdio>

#include "order_book.hpp"

using namespace lob;

namespace {

// Pre-generate orders so order generation cost isn't counted inside the
// timed region - we want to measure submit(), not the RNG.
std::vector<Order> make_orders(std::size_t n, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> side_pick(0, 1);
    std::uniform_int_distribution<Price> price_pick(9950, 10050);
    std::uniform_int_distribution<Qty> qty_pick(1, 10);

    std::vector<Order> orders;
    orders.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        orders.push_back(Order{
            static_cast<OrderId>(i + 1),
            side_pick(rng) ? Side::Buy : Side::Sell,
            price_pick(rng),
            qty_pick(rng)
        });
    }
    return orders;
}

}  // namespace

// --- Google Benchmark: average throughput -----------------------------
static void BM_Submit(benchmark::State& state) {
    const std::size_t n = static_cast<std::size_t>(state.range(0));
    auto orders = make_orders(n, 42);

    for (auto _ : state) {
        state.PauseTiming();
        OrderBook book;  // fresh book each repetition
        state.ResumeTiming();

        for (const auto& o : orders) {
            benchmark::DoNotOptimize(book.submit(o));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}
BENCHMARK(BM_Submit)->Arg(10000)->Arg(100000)->Unit(benchmark::kMillisecond);

BENCHMARK_MAIN();

// --- Manual per-call latency histogram (p50 / p99 / p999) --------------
// Google Benchmark times a whole loop, which is great for throughput, but
// doesn't directly give you a percentile distribution of a single call.
// To get that, build a second binary (see bench/latency_main.cpp) that
// times each submit() individually with std::chrono and sorts the results.
// Per-call latency measurement for OrderBook::submit(), using
// std::chrono::steady_clock around each individual call, then computing
// p50 / p99 / p999 from the sorted sample. This is what gives you the
// "p50 = X ns, p99 = Y ns" numbers for your resume/README - Google
// Benchmark's default output gives you averages, not percentiles.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

#include "order_book.hpp"

using namespace lob;
using Clock = std::chrono::steady_clock;

namespace {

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

Price percentile(std::vector<long long>& sorted_ns, double p) {
    std::size_t idx = static_cast<std::size_t>(p * (sorted_ns.size() - 1));
    return static_cast<Price>(sorted_ns[idx]);
}

}  // namespace

int main() {
    constexpr std::size_t kN = 500000;
    auto orders = make_orders(kN, 42);

    OrderBook book;
    std::vector<long long> latencies_ns;
    latencies_ns.reserve(kN);

    // Warm up (first calls can be slower due to allocator/page-fault noise).
    for (std::size_t i = 0; i < 1000 && i < orders.size(); ++i) {
        (void)book.submit(orders[i]);
    }

    OrderBook fresh_book;  // measure on a clean book
    for (const auto& o : orders) {
        auto start = Clock::now();
        auto trades = fresh_book.submit(o);
        auto end = Clock::now();
        (void)trades;  // prevent unused-variable warning; not optimized away
                        // because submit() has observable side effects on fresh_book
        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    }

    std::sort(latencies_ns.begin(), latencies_ns.end());

    long long total = 0;
    for (auto v : latencies_ns) total += v;

    std::printf("submit() latency over %zu calls:\n", kN);
    std::printf("  mean : %.1f ns\n", static_cast<double>(total) / kN);
    std::printf("  p50  : %lld ns\n", static_cast<long long>(percentile(latencies_ns, 0.50)));
    std::printf("  p90  : %lld ns\n", static_cast<long long>(percentile(latencies_ns, 0.90)));
    std::printf("  p99  : %lld ns\n", static_cast<long long>(percentile(latencies_ns, 0.99)));
    std::printf("  p999 : %lld ns\n", static_cast<long long>(percentile(latencies_ns, 0.999)));
    std::printf("  max  : %lld ns\n", latencies_ns.back());

    return 0;
}
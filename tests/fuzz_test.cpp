// Reference-model (oracle) fuzz test.
//
// NaiveBook below is a deliberately simple, O(n)-per-operation order book:
// plain vectors, linear scans, no fancy data structures. It is slow but easy
// to convince yourself is correct just by reading it. We run the SAME random
// sequence of operations against both NaiveBook and the real lob::OrderBook
// and assert their observable results match at every step. Any divergence
// means a bug in the fast implementation.

#include <gtest/gtest.h>
#include <algorithm>
#include <cstdio>
#include <optional>
#include <random>
#include <vector>

#include "order_book.hpp"

using namespace lob;

namespace {

// --- Naive oracle implementation -------------------------------------------
class NaiveBook {
public:
    bool add(const Order& o) {
        if (o.qty == 0 || find(o.id).has_value()) return false;
        (o.side == Side::Buy ? bids_ : asks_).push_back(o);
        return true;
    }

    bool cancel(OrderId id) {
        for (auto* vec : {&bids_, &asks_}) {
            for (std::size_t i = 0; i < vec->size(); ++i) {
                if ((*vec)[i].id == id) {
                    vec->erase(vec->begin() + i);
                    return true;
                }
            }
        }
        return false;
    }

    std::optional<Price> best_bid() const { return best(bids_, true); }
    std::optional<Price> best_ask() const { return best(asks_, false); }

    Qty volume_at(Side side, Price price) const {
        const auto& vec = (side == Side::Buy) ? bids_ : asks_;
        Qty total = 0;
        for (const auto& o : vec) if (o.price == price) total += o.qty;
        return total;
    }

    std::size_t order_count() const { return bids_.size() + asks_.size(); }

    std::vector<Trade> submit(Order incoming) {
        std::vector<Trade> trades;
        if (incoming.qty == 0 || find(incoming.id).has_value()) return trades;

        while (incoming.qty > 0 && crosses(incoming.side, incoming.price)) {
            auto& opposite = (incoming.side == Side::Buy) ? asks_ : bids_;
            // earliest-inserted order at the best price (linear scan, stable
            // order since we only ever erase, never reorder).
            std::size_t best_idx = 0;
            for (std::size_t i = 1; i < opposite.size(); ++i) {
                bool better = (incoming.side == Side::Buy)
                    ? opposite[i].price < opposite[best_idx].price
                    : opposite[i].price > opposite[best_idx].price;
                if (better) best_idx = i;
            }
            Order& resting = opposite[best_idx];
            Qty filled = std::min(resting.qty, incoming.qty);
            trades.push_back(Trade{resting.id, incoming.id, resting.price, filled});
            resting.qty -= filled;
            incoming.qty -= filled;
            if (resting.qty == 0) opposite.erase(opposite.begin() + best_idx);
        }
        if (incoming.qty > 0) add(incoming);
        return trades;
    }

private:
    std::vector<Order> bids_, asks_;

    std::optional<std::size_t> find(OrderId id) const {
        for (const auto& o : bids_) if (o.id == id) return 0;
        for (const auto& o : asks_) if (o.id == id) return 0;
        return std::nullopt;
    }

    bool crosses(Side side, Price price) const {
        if (side == Side::Buy) {
            auto a = best_ask();
            return a.has_value() && *a <= price;
        }
        auto b = best_bid();
        return b.has_value() && *b >= price;
    }

    static std::optional<Price> best(const std::vector<Order>& vec, bool want_max) {
        if (vec.empty()) return std::nullopt;
        Price result = vec.front().price;
        for (const auto& o : vec)
            if (want_max ? o.price > result : o.price < result) result = o.price;
        return result;
    }
};

}  // namespace

TEST(Fuzz, RandomOperationsMatchReferenceModel) {
    constexpr int kIterations = 1000000;   // bump to ~1,000,000 for your resume run
    constexpr std::uint32_t kSeed = 42;  // fixed seed => reproducible failures
    constexpr Price kMinPrice = 9950, kMaxPrice = 10050;  // narrow => lots of crossing

    std::mt19937 rng(kSeed);
    std::uniform_int_distribution<int> op_pick(0, 9);       // 0-7 submit, 8-9 cancel
    std::uniform_int_distribution<int> side_pick(0, 1);
    std::uniform_int_distribution<Price> price_pick(kMinPrice, kMaxPrice);
    std::uniform_int_distribution<Qty> qty_pick(1, 10);

    OrderBook real;
    NaiveBook naive;
    std::vector<OrderId> live_ids;
    OrderId next_id = 1;

    for (int step = 0; step < kIterations; ++step) {
        int op = op_pick(rng);

        if (op <= 7 || live_ids.empty()) {
            Order o{next_id++, side_pick(rng) ? Side::Buy : Side::Sell,
                     price_pick(rng), qty_pick(rng)};
            auto real_trades = real.submit(o);
            auto naive_trades = naive.submit(o);

            ASSERT_EQ(real_trades.size(), naive_trades.size())
                << "mismatch at step " << step << " (seed " << kSeed << ")";
            for (std::size_t i = 0; i < real_trades.size(); ++i) {
                ASSERT_EQ(real_trades[i].resting_id, naive_trades[i].resting_id) << "step " << step;
                ASSERT_EQ(real_trades[i].incoming_id, naive_trades[i].incoming_id) << "step " << step;
                ASSERT_EQ(real_trades[i].price, naive_trades[i].price) << "step " << step;
                ASSERT_EQ(real_trades[i].qty, naive_trades[i].qty) << "step " << step;
            }
            live_ids.push_back(o.id);  // may or may not still be resting; cancel below handles "already gone"
        } else {
            std::uniform_int_distribution<std::size_t> idx_pick(0, live_ids.size() - 1);
            OrderId id = live_ids[idx_pick(rng)];
            ASSERT_EQ(real.cancel(id), naive.cancel(id)) << "step " << step << " id " << id;
        }

        ASSERT_EQ(real.order_count(), naive.order_count()) << "step " << step;
        ASSERT_EQ(real.best_bid(), naive.best_bid()) << "step " << step;
        ASSERT_EQ(real.best_ask(), naive.best_ask()) << "step " << step;
        for (Price p = kMinPrice; p <= kMaxPrice; ++p) {
            ASSERT_EQ(real.volume_at(Side::Buy, p), naive.volume_at(Side::Buy, p))
                << "step " << step << " price " << p;
            ASSERT_EQ(real.volume_at(Side::Sell, p), naive.volume_at(Side::Sell, p))
                << "step " << step << " price " << p;
        }
    }
}
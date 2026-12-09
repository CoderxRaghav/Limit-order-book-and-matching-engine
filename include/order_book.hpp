#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace lob {

using OrderId = std::uint64_t;
using Price   = std::int64_t;   // price in integer ticks (never float)
using Qty     = std::uint32_t;

enum class Side : std::uint8_t { Buy, Sell };

struct Order {
    OrderId id;
    Side    side;
    Price   price;
    Qty     qty;
};

// One match between an incoming order and a resting order.
struct Trade {
    OrderId resting_id;
    OrderId incoming_id;
    Price   price;   // always the RESTING order's price (standard convention)
    Qty     qty;
};

class OrderBook {
public:
    // Resting-only add: no matching. (Already implemented - do not change.)
    bool add(const Order& order);

    // Full submit: matches against the opposite side first (price-time
    // priority), then rests any unfilled remainder via add().
    // Returns the trades generated, in the order they happened.
    std::vector<Trade> submit(Order order);

    bool cancel(OrderId id);

    std::optional<Price> best_bid() const;
    std::optional<Price> best_ask() const;

    Qty volume_at(Side side, Price price) const;

    std::size_t order_count() const { return index_.size(); }

private:
    using Level = std::list<Order>;  // FIFO queue for one price level

    std::map<Price, Level, std::greater<Price>> bids_;  // best (highest) first
    std::map<Price, Level>                      asks_;  // best (lowest) first

    struct Locator {
        Side            side;
        Price           price;
        Level::iterator it;
    };
    std::unordered_map<OrderId, Locator> index_;

    // Returns true if `incoming` (at this price, on this side) can still
    // trade against the current best opposite-side price.
    bool crosses(Side incoming_side, Price incoming_price) const;
};

}  // namespace lob
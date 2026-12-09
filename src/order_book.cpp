#include "order_book.hpp"

#include <iterator>

namespace lob {

bool OrderBook::add(const Order& order) {
    if (order.qty == 0 || index_.find(order.id) != index_.end()) {
        return false;
    }

    if (order.side == Side::Buy) {
        Level& level = bids_[order.price];
        level.push_back(order);
        index_[order.id] = Locator{
            order.side,
            order.price,
            std::prev(level.end())
        };
    } else {
        Level& level = asks_[order.price];
        level.push_back(order);
        index_[order.id] = Locator{
            order.side,
            order.price,
            std::prev(level.end())
        };
    }

    return true;
}

bool OrderBook::cancel(OrderId id) {
    auto found = index_.find(id);
    if (found == index_.end()) {
        return false;
    }

    Locator& locator = found->second;
    if (locator.side == Side::Buy) {
        auto level = bids_.find(locator.price);
        level->second.erase(locator.it);
        if (level->second.empty()) {
            bids_.erase(level);
        }
    } else {
        auto level = asks_.find(locator.price);
        level->second.erase(locator.it);
        if (level->second.empty()) {
            asks_.erase(level);
        }
    }

    index_.erase(found);
    return true;
}

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

Qty OrderBook::volume_at(Side side, Price price) const {
    const Level* level = nullptr;
    if (side == Side::Buy) {
        auto found = bids_.find(price);
        if (found == bids_.end()) {
            return 0;
        }
        level = &found->second;
    } else {
        auto found = asks_.find(price);
        if (found == asks_.end()) {
            return 0;
        }
        level = &found->second;
    }

    Qty total = 0;
    for (const Order& order : *level) {
        total += order.qty;
    }
    return total;
}

bool OrderBook::crosses(Side incoming_side, Price incoming_price) const {
    if (incoming_side == Side::Buy) {
        return !asks_.empty() && asks_.begin()->first <= incoming_price;
    }
    return !bids_.empty() && bids_.begin()->first >= incoming_price;
}

std::vector<Trade> OrderBook::submit(Order incoming) {
    std::vector<Trade> trades;

    if (incoming.qty == 0 || index_.find(incoming.id) != index_.end()) {
        return trades;
    }

    while (incoming.qty > 0 && crosses(incoming.side, incoming.price)) {
        if (incoming.side == Side::Buy) {
            auto level = asks_.begin();
            auto resting = level->second.begin();

            const Qty filled = resting->qty < incoming.qty
                ? resting->qty
                : incoming.qty;
            trades.push_back(Trade{
                resting->id,
                incoming.id,
                resting->price,
                filled
            });

            resting->qty -= filled;
            incoming.qty -= filled;

            if (resting->qty == 0) {
                index_.erase(resting->id);
                level->second.erase(resting);
                if (level->second.empty()) {
                    asks_.erase(level);
                }
            }
        } else {
            auto level = bids_.begin();
            auto resting = level->second.begin();

            const Qty filled = resting->qty < incoming.qty
                ? resting->qty
                : incoming.qty;
            trades.push_back(Trade{
                resting->id,
                incoming.id,
                resting->price,
                filled
            });

            resting->qty -= filled;
            incoming.qty -= filled;

            if (resting->qty == 0) {
                index_.erase(resting->id);
                level->second.erase(resting);
                if (level->second.empty()) {
                    bids_.erase(level);
                }
            }
        }
    }

    if (incoming.qty > 0) {
        add(incoming);
    }

    return trades;
}

}  // namespace lob
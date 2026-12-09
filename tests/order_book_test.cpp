#include <gtest/gtest.h>
#include "order_book.hpp"

using namespace lob;

TEST(OrderBook, EmptyBookHasNoBestPrices) {
    OrderBook b;
    EXPECT_FALSE(b.best_bid().has_value());
    EXPECT_FALSE(b.best_ask().has_value());
    EXPECT_EQ(b.order_count(), 0u);
}

TEST(OrderBook, AddSingleBidAndAsk) {
    OrderBook b;
    EXPECT_TRUE(b.add({1, Side::Buy, 10000, 5}));
    EXPECT_TRUE(b.add({2, Side::Sell, 10100, 7}));
    EXPECT_EQ(b.best_bid().value(), 10000);
    EXPECT_EQ(b.best_ask().value(), 10100);
    EXPECT_EQ(b.order_count(), 2u);
}

TEST(OrderBook, BestBidIsHighestBestAskIsLowest) {
    OrderBook b;
    b.add({1, Side::Buy, 9900, 1});
    b.add({2, Side::Buy, 10000, 1});
    b.add({3, Side::Buy, 9950, 1});
    b.add({4, Side::Sell, 10200, 1});
    b.add({5, Side::Sell, 10100, 1});
    EXPECT_EQ(b.best_bid().value(), 10000);
    EXPECT_EQ(b.best_ask().value(), 10100);
}

TEST(OrderBook, SamePriceVolumesAdd) {
    OrderBook b;
    b.add({1, Side::Buy, 10000, 5});
    b.add({2, Side::Buy, 10000, 3});
    EXPECT_EQ(b.volume_at(Side::Buy, 10000), 8u);
    EXPECT_EQ(b.volume_at(Side::Buy, 9999), 0u);
}

TEST(OrderBook, RejectsDuplicateIdAndZeroQty) {
    OrderBook b;
    EXPECT_TRUE(b.add({1, Side::Buy, 10000, 5}));
    EXPECT_FALSE(b.add({1, Side::Sell, 10100, 5}));  // duplicate id
    EXPECT_FALSE(b.add({2, Side::Buy, 10000, 0}));   // zero qty
    EXPECT_EQ(b.order_count(), 1u);
}

TEST(OrderBook, CancelRemovesOrderAndVolume) {
    OrderBook b;
    b.add({1, Side::Buy, 10000, 5});
    b.add({2, Side::Buy, 10000, 3});
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.volume_at(Side::Buy, 10000), 3u);
    EXPECT_EQ(b.order_count(), 1u);
}

TEST(OrderBook, CancelLastOrderAtLevelRemovesLevel) {
    OrderBook b;
    b.add({1, Side::Buy, 10000, 5});
    b.add({2, Side::Buy, 9900, 5});
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.best_bid().value(), 9900);  // empty level must be gone
}

TEST(OrderBook, CancelUnknownIdReturnsFalse) {
    OrderBook b;
    EXPECT_FALSE(b.cancel(42));
    b.add({1, Side::Buy, 10000, 5});
    EXPECT_TRUE(b.cancel(1));
    EXPECT_FALSE(b.cancel(1));  // already cancelled
}
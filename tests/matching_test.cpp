#include<bits/stdc++.h>
#include <gtest/gtest.h>
#include "order_book.hpp"

using namespace lob;

TEST(Matching, NoCrossJustRests) {
    OrderBook b;
    b.add({1, Side::Sell, 10100, 5});
    auto trades = b.submit({2, Side::Buy, 10000, 5});  // price too low to cross
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(b.best_bid().value(), 10000);
}

TEST(Matching, ExactFullMatch) {
    OrderBook b;
    b.add({1, Side::Sell, 10000, 5});
    auto trades = b.submit({2, Side::Buy, 10000, 5});
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].resting_id, 1u);
    EXPECT_EQ(trades[0].incoming_id, 2u);
    EXPECT_EQ(trades[0].price, 10000);
    EXPECT_EQ(trades[0].qty, 5u);
    EXPECT_FALSE(b.best_ask().has_value());  // resting order fully consumed
    EXPECT_FALSE(b.best_bid().has_value());  // incoming fully filled, nothing rests
}

TEST(Matching, IncomingPartiallyFilledRestsRemainder) {
    OrderBook b;
    b.add({1, Side::Sell, 10000, 3});
    auto trades = b.submit({2, Side::Buy, 10000, 10});
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].qty, 3u);
    EXPECT_EQ(b.best_bid().value(), 10000);
    EXPECT_EQ(b.volume_at(Side::Buy, 10000), 7u);  // 10 - 3 rests
}

TEST(Matching, RestingPartiallyFilledKeepsQueuePosition) {
    OrderBook b;
    b.add({1, Side::Sell, 10000, 10});
    auto trades = b.submit({2, Side::Buy, 10000, 4});
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].qty, 4u);
    EXPECT_EQ(b.volume_at(Side::Sell, 10000), 6u);  // 10 - 4 remains resting
}

TEST(Matching, SweepsMultipleLevelsInPriceOrder) {
    OrderBook b;
    b.add({1, Side::Sell, 10000, 3});
    b.add({2, Side::Sell, 10050, 3});
    b.add({3, Side::Sell, 10100, 3});
    auto trades = b.submit({4, Side::Buy, 10100, 8});
    ASSERT_EQ(trades.size(), 3u);
    EXPECT_EQ(trades[0].price, 10000);  // cheapest first
    EXPECT_EQ(trades[1].price, 10050);
    EXPECT_EQ(trades[2].price, 10100);
    EXPECT_EQ(trades[2].qty, 2u);       // only 2 left of the last level's 3
    EXPECT_EQ(b.volume_at(Side::Sell, 10100), 1u);
}

TEST(Matching, RespectsTimePriorityAtSamePrice) {
    OrderBook b;
    b.add({1, Side::Sell, 10000, 2});  // arrived first
    b.add({2, Side::Sell, 10000, 2});  // arrived second
    auto trades = b.submit({3, Side::Buy, 10000, 3});
    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].resting_id, 1u);  // first-arrived fills first
    EXPECT_EQ(trades[0].qty, 2u);
    EXPECT_EQ(trades[1].resting_id, 2u);
    EXPECT_EQ(trades[1].qty, 1u);
}
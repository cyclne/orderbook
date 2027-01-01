#include <iostream>
#include <list>
#include <optional>
#include <string>
#include <random>
#include <sstream>
#include "order_book.hpp"
#include "naive_book.hpp"

#define CHECK(cond)                                                        \
do {                                                                   \
if (!(cond)) {                                                     \
std::cerr << "FAIL line " << __LINE__ << ": " #cond << "\n";   \
return false;                                                  \
}                                                                  \
} while (false)

bool runTests() {
    // 1. Empty book has no quotes.
    {
        OrderBook book;
        CHECK(!book.bestBid().has_value());
        CHECK(!book.bestAsk().has_value());
        CHECK(book.orderCount() == 0);
        CHECK(book.debugCheck());
    }

    // 2-4. Add both sides; best prices are the inside of the book.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.bestBid() == 100);
        CHECK(!book.bestAsk().has_value());

        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.bestAsk() == 105);

        CHECK(book.addLimit({3, Side::Buy, 99, 5}));
        CHECK(book.bestBid() == 100);  // 100 beats 99

        CHECK(book.addLimit({4, Side::Sell, 104, 6}));
        CHECK(book.bestAsk() == 104);  // 104 beats 105

        CHECK(book.debugCheck());
    }

    // 5a. Crossing buy limit fully fills at the resting price (price improvement).
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Sell, 105, 8}));
        CHECK(book.addLimit({2, Side::Buy, 107, 3}));
        CHECK(book.trades().size() == 1);
        CHECK((book.trades()[0] == Trade{1, 2, 1, 105, 3}));
        CHECK(book.bestAsk() == 105);
        CHECK(!book.bestBid().has_value());
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 5b. Partially filled incoming buy rests the remainder at its limit.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Sell, 104, 2}));
        CHECK(book.addLimit({2, Side::Buy, 105, 5}));
        CHECK(book.trades().size() == 1);
        CHECK((book.trades()[0] == Trade{1, 2, 1, 104, 2}));
        CHECK(!book.bestAsk().has_value());
        CHECK(book.bestBid() == 105);
        CHECK(book.frontOrder(Side::Buy, 105) == 2);
        CHECK(book.addLimit({3, Side::Sell, 105, 4}));  // only 3 left on bid 2
        CHECK(book.trades().size() == 2);
        CHECK((book.trades()[1] == Trade{2, 3, 2, 105, 3}));
        CHECK(book.bestAsk() == 105);
        CHECK(!book.bestBid().has_value());
        CHECK(book.frontOrder(Side::Sell, 105) == 3);
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 5c. FIFO at one price; partial resting order keeps its remaining quantity.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 5}));
        CHECK(book.addLimit({2, Side::Buy, 100, 4}));
        CHECK(book.addLimit({3, Side::Sell, 100, 6}));
        CHECK(book.trades().size() == 2);
        CHECK((book.trades()[0] == Trade{1, 3, 1, 100, 5}));
        CHECK((book.trades()[1] == Trade{2, 3, 2, 100, 1}));
        CHECK(book.orderCount() == 1);
        CHECK(book.frontOrder(Side::Buy, 100) == 2);
        CHECK(book.debugCheck());
        CHECK(book.cancel(2));  // cancels the 3 remaining
        CHECK(book.orderCount() == 0);
        CHECK(!book.bestBid().has_value());
        CHECK(book.debugCheck());
    }

    // 5d. Incoming order sweeps multiple levels.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Sell, 104, 2}));
        CHECK(book.addLimit({2, Side::Sell, 105, 3}));
        CHECK(book.addLimit({3, Side::Buy, 106, 4}));
        CHECK(book.trades().size() == 2);
        CHECK((book.trades()[0] == Trade{1, 3, 1, 104, 2}));
        CHECK((book.trades()[1] == Trade{2, 3, 2, 105, 2}));
        CHECK(book.bestAsk() == 105);
        CHECK(book.frontOrder(Side::Sell, 105) == 2);
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 5e. Crossing sell fills at the resting bid price, remainder rests at its limit.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 2}));
        CHECK(book.addLimit({2, Side::Sell, 99, 5}));
        CHECK(book.trades().size() == 1);
        CHECK((book.trades()[0] == Trade{1, 2, 1, 100, 2}));
        CHECK(!book.bestBid().has_value());
        CHECK(book.bestAsk() == 99);
        CHECK(book.frontOrder(Side::Sell, 99) == 2);
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }
    // 6. Duplicate id and zero quantity are rejected.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(!book.addLimit({1, Side::Sell, 105, 5}));  // duplicate id
        CHECK(!book.addLimit({2, Side::Buy, 99, 0}));    // zero quantity
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 7. FIFO within a price level.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Buy, 100, 5}));
        CHECK(book.frontOrder(Side::Buy, 100) == 1);

        CHECK(book.cancel(1));
        CHECK(book.frontOrder(Side::Buy, 100) == 2);
        CHECK(book.bestBid() == 100);
        CHECK(book.debugCheck());
    }

    // 8. Cancel the last order at a level: the level disappears.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Buy, 99, 5}));
        CHECK(book.cancel(1));
        CHECK(book.bestBid() == 99);
        CHECK(book.cancel(2));
        CHECK(!book.bestBid().has_value());
        CHECK(book.orderCount() == 0);
        CHECK(book.debugCheck());
    }

    // 9. Cancel missing id changes nothing.
    {
        OrderBook book;
        book.addLimit({1, Side::Buy, 100, 10});
        CHECK(!book.cancel(999));
        CHECK(book.orderCount() == 1);
        CHECK(book.bestBid() == 100);
        CHECK(book.debugCheck());
    }

    // 10. Cancel the middle of three orders preserves FIFO.
    {
        OrderBook book;
        book.addLimit({1, Side::Buy, 100, 1});
        book.addLimit({2, Side::Buy, 100, 2});
        book.addLimit({3, Side::Buy, 100, 3});
        CHECK(book.frontOrder(Side::Buy, 100) == 1);
        CHECK(book.cancel(2));
        CHECK(book.frontOrder(Side::Buy, 100) == 1);
        CHECK(book.cancel(1));
        CHECK(book.frontOrder(Side::Buy, 100) == 3);
        CHECK(book.bestBid() == 100);
        CHECK(book.debugCheck());
    }

    // 11a. Market order on an empty book is accepted but does nothing.
    {
        OrderBook book;
        CHECK(book.addMarket(1, Side::Buy, 10));
        CHECK(book.trades().empty());
        CHECK(book.orderCount() == 0);
        CHECK(!book.bestBid().has_value());
        CHECK(!book.bestAsk().has_value());
        CHECK(book.debugCheck());
    }

    // 11b. Market buy trades at the resting ask price and never rests.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.addMarket(3, Side::Buy, 5));
        CHECK(book.trades().size() == 1);
        CHECK((book.trades()[0] == Trade{1, 3, 2, 105, 5}));
        CHECK(book.bestAsk() == 105);
        CHECK(book.frontOrder(Side::Sell, 105) == 2);
        CHECK(book.orderCount() == 2);  // resting bid 1 and remaining ask 2
        CHECK(book.debugCheck());
    }

    // 11c. Market buy walks two ask levels: trace order id 7.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.addLimit({3, Side::Buy, 99, 5}));
        CHECK(book.addLimit({4, Side::Sell, 104, 6}));
        CHECK(book.addLimit({5, Side::Buy, 104, 4}));
        CHECK(book.addLimit({6, Side::Sell, 100, 3}));
        CHECK(book.cancel(3));
        CHECK(book.addMarket(7, Side::Buy, 9));
        CHECK(book.trades().size() == 4);
        CHECK((book.trades()[2] == Trade{3, 7, 4, 104, 2}));
        CHECK((book.trades()[3] == Trade{4, 7, 2, 105, 7}));
        CHECK(book.bestBid() == 100);
        CHECK(book.bestAsk() == 105);
        CHECK(!book.frontOrder(Side::Sell, 104).has_value());
        CHECK(book.frontOrder(Side::Sell, 105) == 2);
        CHECK(book.orderCount() == 2);  // bid 1 and remaining ask 2
        CHECK(book.debugCheck());
    }

    // 11d. Market buy bigger than the ask side sweeps it all and cancels the rest.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Sell, 104, 2}));
        CHECK(book.addLimit({2, Side::Sell, 105, 2}));
        CHECK(book.addMarket(3, Side::Buy, 10));
        CHECK(book.trades().size() == 2);
        CHECK((book.trades()[0] == Trade{1, 3, 1, 104, 2}));
        CHECK((book.trades()[1] == Trade{2, 3, 2, 105, 2}));
        CHECK(!book.bestAsk().has_value());
        CHECK(book.orderCount() == 0);
        CHECK(book.debugCheck());
    }

    // 11e. Market sell walks the bid side and never rests.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 2}));
        CHECK(book.addLimit({2, Side::Buy, 99, 5}));
        CHECK(book.addMarket(3, Side::Sell, 4));
        CHECK(book.trades().size() == 2);
        CHECK((book.trades()[0] == Trade{1, 3, 1, 100, 2}));
        CHECK((book.trades()[1] == Trade{2, 3, 2, 99, 2}));
        CHECK(book.bestBid() == 99);
        CHECK(book.frontOrder(Side::Buy, 99) == 2);
        CHECK(!book.bestAsk().has_value());
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 11f. Invalid market orders are rejected: zero quantity, duplicate resting id.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(!book.addMarket(2, Side::Buy, 0));
        CHECK(!book.addMarket(1, Side::Sell, 5));
        CHECK(book.trades().empty());
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 12a. Replace an unknown ID
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(!book.replace(2, 101, 12));
        CHECK(book.trades().empty());
        CHECK(book.orderCount() == 1);
        CHECK(book.frontOrder(Side::Buy, 100) == 1);
        CHECK(book.debugCheck());
    }

    // 12b. Replace with zero quantity
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(!book.replace(1, 101, 0));
        CHECK(book.trades().empty());
        CHECK(book.orderCount() == 1);
        CHECK(book.bestBid() == 100);
        CHECK(book.frontOrder(Side::Buy, 100) == 1);
        CHECK(book.debugCheck());
    }

    // 12c. Replace loses time priority even at the same price with smaller quantity
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Buy, 100, 5}));
        CHECK(book.replace(1, 100, 4));
        CHECK(book.frontOrder(Side::Buy, 100) == 2);
        CHECK(book.addLimit({3, Side::Sell, 100, 3}));
        CHECK(book.trades().size() == 1);
        CHECK(book.trades()[0].incomingOrderId == 3 && book.trades()[0].restingOrderId == 2 && book.trades()[0].price == 100 && book.trades()[0].quantity == 3);
        CHECK(book.frontOrder(Side::Buy, 100) == 2);
        CHECK(book.debugCheck());
    }

    // 12d. Replace moves the order to a new price and removes the old level.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.replace(1, 101, 10));
        CHECK(book.trades().empty());
        CHECK(book.bestBid() == 101);
        CHECK(book.bestAsk() == 105);
        CHECK(book.frontOrder(Side::Buy, 100) == std::nullopt);
        CHECK(book.frontOrder(Side::Buy, 101) == 1);
        CHECK(book.orderCount() == 2);
        CHECK(book.debugCheck());
    }

    // 12e. Crossing replace fully fills and does not rest.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.replace(1, 105, 4));
        CHECK(book.trades().size() == 1);
        CHECK(book.trades()[0].incomingOrderId == 1 && book.trades()[0].restingOrderId == 2 && book.trades()[0].price == 105 && book.trades()[0].quantity == 4);
        CHECK(book.bestBid() == std::nullopt);
        CHECK(book.bestAsk() == 105);
        CHECK(book.frontOrder(Side::Sell, 105) == 2);
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    // 12f. Crossing replace with a remainder at the new price.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 105, 8}));
        CHECK(book.replace(1, 106, 10));
        CHECK(book.trades().size() == 1);
        CHECK(book.trades()[0].incomingOrderId == 1 && book.trades()[0].restingOrderId == 2 && book.trades()[0].price == 105 && book.trades()[0].quantity == 8);
        CHECK(book.bestBid() == 106);
        CHECK(book.bestAsk() == std::nullopt);
        CHECK(book.frontOrder(Side::Buy, 106) == 1);
        CHECK(book.orderCount() == 1);
        CHECK(book.addLimit({3, Side::Sell, 106, 2}));
        CHECK(book.trades().size() == 2);
        CHECK(book.trades()[1].incomingOrderId == 3 && book.trades()[1].restingOrderId == 1 && book.trades()[1].price == 106 && book.trades()[1].quantity == 2);
        CHECK(book.bestBid() == std::nullopt);
        CHECK(book.bestAsk() == std::nullopt);
        CHECK(book.orderCount() == 0);
        CHECK(book.debugCheck());
    }

    // 12.g Replacing a partially filled order restarts it as a fresh order.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(book.addLimit({2, Side::Sell, 100, 3}));
        CHECK(book.trades().size() == 1);
        CHECK(book.trades()[0].incomingOrderId == 2 && book.trades()[0].restingOrderId == 1 && book.trades()[0].price == 100 && book.trades()[0].quantity == 3);
        CHECK(book.bestBid() == 100);
        CHECK(book.replace(1, 100, 8));
        CHECK(book.trades().size() == 1);
        CHECK(book.orderCount() == 1);
        CHECK(book.frontOrder(Side::Sell, 100) == std::nullopt);
        CHECK(book.bestBid() == 100);
        CHECK(book.addLimit({3, Side::Sell, 100, 8}));
        CHECK(book.bestBid() == std::nullopt);
        CHECK(book.orderCount() == 0);
        CHECK(book.trades().size() == 2);
        CHECK(book.debugCheck());
    }

    // 12h. Replace a resting ask: sell-side crossing replace fills against the bid.
    {
        OrderBook book;
        CHECK(book.addLimit({2, Side::Buy, 100, 10}));
        CHECK(book.addLimit({1, Side::Sell, 105, 8}));
        CHECK(book.replace(1, 100, 4));
        CHECK(book.trades().size() == 1);
        CHECK((book.trades()[0] == Trade{1, 1, 2, 100, 4}));
        CHECK(book.bestBid() == 100);
        CHECK(!book.bestAsk().has_value());
        CHECK(book.frontOrder(Side::Buy, 100) == 2);
        CHECK(book.orderCount() == 1);
        CHECK(book.debugCheck());
    }

    return true;
}

void demo() {
    OrderBook book;
    (void)book.addLimit({1, Side::Buy, 100, 10});
    (void)book.addLimit({2, Side::Sell, 105, 8});
    (void)book.addLimit({3, Side::Buy, 99, 5});
    (void)book.addLimit({4, Side::Sell, 104, 6});

    // Crossing limits now match immediately.
    std::cout << "add buy 104 x4: " << (book.addLimit({5, Side::Buy, 104, 4}) ? "accepted" : "rejected") << "\n";
    std::cout << "add sell 100 x3: " << (book.addLimit({6, Side::Sell, 100, 3}) ? "accepted" : "rejected") << "\n";

    (void)book.cancel(3);
    (void)book.addLimit({7, Side::Buy, 100, 5});
    (void)book.cancel(1);

    std::cout << "best bid: " << (book.bestBid() ? std::to_string(*book.bestBid()) : "-") << "\n";
    std::cout << "best ask: " << (book.bestAsk() ? std::to_string(*book.bestAsk()) : "-") << "\n";
    book.print(std::cout);
}

bool sameState(const OrderBook& real, const NaiveBook& naive) {
    if (real.trades() != naive.trades()) return false;

    std::ostringstream r;
    std::ostringstream n;
    real.print(r);
    naive.print(n);
    return r.str() == n.str();
}

bool sameAdd(OrderBook& real, NaiveBook& naive, const Order& o) {
    const bool a = real.addLimit(o);
    const bool b = naive.addLimit(o);
    return a == b && sameState(real, naive);
}

bool sameMarket(OrderBook& real, NaiveBook& naive, OrderId id, Side side, Quantity qty) {
    const bool a = real.addMarket(id, side, qty);
    const bool b = naive.addMarket(id, side, qty);
    return a == b && sameState(real, naive);
}

bool runNaiveChecks() {
    OrderBook real;
    NaiveBook naive;

    const Order orders[] = {
        {1, Side::Buy, 100, 10},
        {2, Side::Sell, 105, 8},
        {3, Side::Buy, 99, 5},
        {4, Side::Sell, 104, 6},
        {5, Side::Buy, 104, 4},   // / crosses ask 104: matches 4
        {6, Side::Sell, 100, 3},  // crosses bid 100: matches 3
    };
    for (const Order& o : orders) {
        CHECK(sameAdd(real, naive, o));
        CHECK(real.debugCheck());
    }

    CHECK(real.cancel(3) == naive.cancel(3));
    CHECK(real.debugCheck());
    CHECK(sameState(real, naive));

    // Order id 7 is a market buy for 9: takes 2 @104, then 7 @105.
    CHECK(sameMarket(real, naive, 7, Side::Buy, 9));
    CHECK(real.debugCheck());

    const Order tail[] = {
        {8, Side::Sell, 100, 8},  // trades 7 vs bid 1; remaining 1 rests
        {9, Side::Buy, 105, 1},   // trades 1 vs resting ask at 100
    };
    for (const Order& o : tail) {
        CHECK(sameAdd(real, naive, o));
        CHECK(real.debugCheck());
    }

    CHECK(!real.bestBid().has_value());
    CHECK(real.bestAsk() == 105);
    CHECK(real.orderCount() == 1);
    CHECK(real.trades().size() == 6);
    CHECK((real.trades()[2] == Trade{3, 7, 4, 104, 2}));
    CHECK((real.trades()[3] == Trade{4, 7, 2, 105, 7}));
    CHECK(!real.frontOrder(Side::Sell, 104).has_value());
    CHECK(real.frontOrder(Side::Sell, 105) == 2);
    CHECK(real.debugCheck());
    return true;
}

bool runDifferentialTest() {
    const unsigned seed = 42;
    const int steps = 1000;
    std::mt19937 rng(seed);

    OrderBook real;
    NaiveBook naive;

    for (int step = 0; step < steps; ++step) {
        const unsigned op = rng() % 100;

        if (op < 40) {  // limit order
            const OrderId id = static_cast<OrderId>(1 + rng() % 60);
            const Side side = (rng() % 2 == 0) ? Side::Buy : Side::Sell;
            const Price price = static_cast<Price>(95 + rng() % 16);
            const Quantity qty = static_cast<Quantity>(rng() % 11);
            const Order o{id, side, price, qty};

            const bool a = real.addLimit(o);
            const bool b = naive.addLimit(o);
            if (a != b) {
                std::cerr << "limit result mismatch seed=" << seed
                          << " step=" << step << " id=" << id
                          << " side=" << (side == Side::Buy ? "Buy" : "Sell")
                          << " price=" << price << " qty=" << qty
                          << " real=" << a << " naive=" << b << "\n";
                return false;
            }
        } else if (op < 60) {  // market order
            const OrderId id = static_cast<OrderId>(1 + rng() % 60);
            const Side side = (rng() % 2 == 0) ? Side::Buy : Side::Sell;
            const Quantity qty = static_cast<Quantity>(rng() % 11);

            const bool a = real.addMarket(id, side, qty);
            const bool b = naive.addMarket(id, side, qty);
            if (a != b) {
                std::cerr << "market result mismatch seed=" << seed
                          << " step=" << step << " id=" << id
                          << " side=" << (side == Side::Buy ? "Buy" : "Sell")
                          << " qty=" << qty
                          << " real=" << a << " naive=" << b << "\n";
                return false;
            }
        } else if (op < 80) {  // replace
            const OrderId id = static_cast<OrderId>(1 + rng() % 60);
            const Price price = static_cast<Price>(95 + rng() % 16);
            const Quantity qty = static_cast<Quantity>(rng() % 11);

            const bool a = real.replace(id, price, qty);
            const bool b = naive.replace(id, price, qty);
            if (a != b) {
                std::cerr << "replace result mismatch seed=" << seed
                          << " step=" << step << " id=" << id
                          << " price=" << price << " qty=" << qty
                          << " real=" << a << " naive=" << b << "\n";
                return false;
            }
        } else {  // cancel
            const OrderId id = static_cast<OrderId>(1 + rng() % 80);
            const bool a = real.cancel(id);
            const bool b = naive.cancel(id);
            if (a != b) {
                std::cerr << "cancel result mismatch seed=" << seed
                          << " step=" << step << " id=" << id
                          << " real=" << a << " naive=" << b << "\n";
                return false;
            }
        }

        if (!real.debugCheck()) {
            std::cerr << "invariant failure seed=" << seed
                      << " step=" << step << "\n";
            return false;
        }

        if (!sameState(real, naive)) {
            std::cerr << "state mismatch seed=" << seed
                      << " step=" << step << "\n";
            return false;
        }
    }

    if (real.trades().empty()) {
        std::cerr << "differential test executed no trades\n";
        return false;
    }
    std::cout << "differential test passed: " << steps
              << " ops, " << real.trades().size()
              << " trades, seed " << seed << "\n";

    return true;
}

int main() {
    if (!runTests() || !runNaiveChecks() || !runDifferentialTest()) return 1;
    std::cout << "all tests passed\n\n";
    demo();
}
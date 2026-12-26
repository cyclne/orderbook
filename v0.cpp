#include <iostream>
#include <list>
#include <optional>
#include <string>
#include <random>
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

    // 5. Crossing limit orders are rejected in v0.
    {
        OrderBook book;
        book.addLimit({1, Side::Buy, 100, 10});
        book.addLimit({2, Side::Sell, 105, 8});
        CHECK(!book.addLimit({3, Side::Buy, 105, 1}));   // would cross
        CHECK(!book.addLimit({4, Side::Sell, 100, 1}));  // would cross
        CHECK(book.orderCount() == 2);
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

    return true;
}

void demo() {
    OrderBook book;
    (void)book.addLimit({1, Side::Buy, 100, 10});
    (void)book.addLimit({2, Side::Sell, 105, 8});
    (void)book.addLimit({3, Side::Buy, 99, 5});
    (void)book.addLimit({4, Side::Sell, 104, 6});

    // v0 rejects these because matching is not implemented yet.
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
    if (real.orderCount() != naive.orderCount()) return false;
    if (real.bestBid() != naive.bestBid()) return false;
    if (real.bestAsk() != naive.bestAsk()) return false;
    for (Price p = 95; p <= 110; ++p) {
        for (Side s : {Side::Buy, Side::Sell}) {
            if (real.frontOrder(s, p) != naive.frontOrder(s, p)) return false;
        }
    }
    return true;
}

bool sameAdd(OrderBook& real, NaiveBook& naive, const Order& o) {
    const bool a = real.addLimit(o);
    const bool b = naive.addLimit(o);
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
        {5, Side::Buy, 104, 4},   // crosses ask 104: rejected in v0
        {6, Side::Sell, 100, 3},  // crosses bid 100: rejected in v0
    };
    for (const Order& o : orders) {
        CHECK(sameAdd(real, naive, o));
        CHECK(real.debugCheck());
    }

    CHECK(real.cancel(3) == naive.cancel(3));
    CHECK(real.debugCheck());
    CHECK(sameState(real, naive));

    // Order id 7 is a market order: v0 has no market orders; skip until module 3.
    const Order tail[] = {
        {8, Side::Sell, 100, 8},  // crosses bid 100: rejected
        {9, Side::Buy, 105, 1},   // crosses ask 104: rejected
    };
    for (const Order& o : tail) {
        CHECK(sameAdd(real, naive, o));
        CHECK(real.debugCheck());
    }

    CHECK(real.bestBid() == 100);
    CHECK(real.bestAsk() == 104);
    CHECK(real.orderCount() == 3);
    return true;
}

bool runDifferentialTest() {
    const unsigned seed = 42;
    const int steps = 1000;
    std::mt19937 rng(seed);

    OrderBook real;
    NaiveBook naive;

    for (int step = 0; step < steps; ++step) {
        const bool isAdd = (rng() % 100) < 60;

        if (isAdd) {
            const OrderId id = static_cast<OrderId>(1 + rng() % 200);
            const Side side = (rng() % 2 == 0) ? Side::Buy : Side::Sell;
            const Price price = static_cast<Price>(95 + rng() % 16);
            const Quantity qty = static_cast<Quantity>(rng() % 11);
            const Order o{id, side, price, qty};

            const bool a = real.addLimit(o);
            const bool b = naive.addLimit(o);
            if (a != b) {
                std::cerr << "add result mismatch seed=" << seed
                          << " step=" << step << " id=" << id
                          << " side=" << (side == Side::Buy ? "Buy" : "Sell")
                          << " price=" << price << " qty=" << qty
                          << " real=" << a << " naive=" << b << "\n";
                return false;
            }
        } else {
            const OrderId id = static_cast<OrderId>(1 + rng() % 220);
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

    std::cout << "differential test passed: " << steps
              << " ops, seed " << seed << "\n";
    return true;
}

int main() {
    if (!runTests() || !runNaiveChecks() || !runDifferentialTest()) return 1;
    std::cout << "all tests passed\n\n";
    demo();
}
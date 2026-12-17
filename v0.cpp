#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include "order_book.hpp"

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
    }

    // 5. Crossing limit orders are rejected in v0.
    {
        OrderBook book;
        book.addLimit({1, Side::Buy, 100, 10});
        book.addLimit({2, Side::Sell, 105, 8});
        CHECK(!book.addLimit({3, Side::Buy, 105, 1}));   // would cross
        CHECK(!book.addLimit({4, Side::Sell, 100, 1}));  // would cross
        CHECK(book.orderCount() == 2);
    }
    // 6. Duplicate id and zero quantity are rejected.
    {
        OrderBook book;
        CHECK(book.addLimit({1, Side::Buy, 100, 10}));
        CHECK(!book.addLimit({1, Side::Sell, 105, 5}));  // duplicate id
        CHECK(!book.addLimit({2, Side::Buy, 99, 0}));    // zero quantity
        CHECK(book.orderCount() == 1);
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
    }

    // 9. Cancel missing id changes nothing.
    {
        OrderBook book;
        book.addLimit({1, Side::Buy, 100, 10});
        CHECK(!book.cancel(999));
        CHECK(book.orderCount() == 1);
        CHECK(book.bestBid() == 100);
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



int main() {
    if (!runTests()) return 1;
    std::cout << "all tests passed\n\n";
    demo();
}
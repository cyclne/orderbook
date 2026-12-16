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

using OrderId = std::uint64_t;
using Price = std::int64_t;
using Quantity = std::uint64_t;

enum class Side {
    Buy, Sell
};

struct Order {
    OrderId id{};
    Side side{};
    Price price{};
    Quantity quantity{};
};

struct PriceLevel {
    Quantity totalQuantity{};
    std::list<Order> orders{};
};

struct OrderLocation {
    Price price{};
    Side side{};
    std::list<Order>::iterator it{};
};

class OrderBook {
private:
    std::map<Price, PriceLevel, std::greater<>> bids_;
    std::map<Price, PriceLevel, std::less<>> asks_;
    std::unordered_map<OrderId, OrderLocation> lookup_;

public:

    std::optional<Price> bestBid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }
    std::optional<Price> bestAsk() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }
    std::size_t orderCount() const {
        return lookup_.size();
    }
    std::optional<OrderId> frontOrder(Side side, Price price) const {
        if (side == Side::Buy) {
            auto it = bids_.find(price);
            if (it == bids_.end() || it->second.orders.empty()) return std::nullopt;
            return it->second.orders.front().id;
        }
        auto it = asks_.find(price);
        if (it == asks_.end() || it->second.orders.empty()) return std::nullopt;
        return it->second.orders.front().id;
    }

    void print(std::ostream& out) const {
        out << "ASKS (best first)\n";
        for (const auto& [price, level] : asks_) {
            out << "  " << price << " x " << level.totalQuantity << "  [";
            for (const auto& o : level.orders) out << " #" << o.id << ":" << o.quantity;
            out << " ]\n";
        }
        out << "BIDS (best first)\n";
        for (const auto& [price, level] : bids_) {
            out << "  " << price << " x " << level.totalQuantity << "  [";
            for (const auto& o : level.orders) out << " #" << o.id << ":" << o.quantity;
            out << " ]\n";
        }
    }



    bool addLimit(const Order& order) {
        auto [id, side, price, quantity] = order;
        if (quantity == 0) return false;
        if (lookup_.count(id) != 0) return false;
        if (side == Side::Buy && !asks_.empty() and price >= asks_.begin()->first) return false;
        if (side == Side::Sell && !bids_.empty() and price <= bids_.begin()->first) return false;

        auto it = std::list<Order>::iterator{};
        if (side == Side::Buy) {
            bids_[price].orders.push_back(order);
            bids_[price].totalQuantity += quantity;
            it = std::prev(bids_[price].orders.end());
        }
        else {
            asks_[price].orders.push_back(order);
            asks_[price].totalQuantity += quantity;
            it = std::prev(asks_[price].orders.end());
        }
        OrderLocation orderLocation;
        orderLocation.it = it;
        orderLocation.price = price;
        orderLocation.side = side;
        lookup_[id] = orderLocation;
        return true;

    }

    bool cancel(const OrderId& orderId) {
        const auto found = lookup_.find(orderId);
        if (found == lookup_.end()) return false;
        OrderLocation loc = found->second;
        if (loc.side == Side::Buy) {
            const auto it = bids_.find(loc.price);
            assert(it != bids_.end());
            auto& level = it->second;
            level.totalQuantity -= loc.it->quantity;
            level.orders.erase(loc.it);
            if (level.orders.empty()) bids_.erase(loc.price);
        } else {
            const auto it = asks_.find(loc.price);
            assert(it != asks_.end());
            auto& level = it->second;
            level.totalQuantity -= loc.it->quantity;
            level.orders.erase(loc.it);
            if (level.orders.empty()) asks_.erase(loc.price);
        }
        lookup_.erase(found);
        return true;
    }


};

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
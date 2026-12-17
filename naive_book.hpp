#include <iostream>
#include <optional>
#include <limits>
#include <vector>
#include "order_book.hpp"

#ifndef ORDER_BOOK_NAIVE_BOOK_HPP
#define ORDER_BOOK_NAIVE_BOOK_HPP

class NaiveBook {
public:
    bool addLimit(const Order& order) {
        if (order.quantity == 0) return false;
        for (const Order o : orders_) if (o.id == order.id) return false;
        if (order.side == Side::Buy and bestAsk() != std::nullopt and bestAsk() <= order.price) return false;
        if (order.side == Side::Sell and bestBid() != std::nullopt and bestBid() >= order.price) return false;
        orders_.push_back(order);
        return true;
    }
    bool cancel(OrderId id) {
        for (int i = 0; i < orders_.size(); ++i) {
            if (orders_[i].id == id) {
                orders_.erase(orders_.begin() + i);
                return true;
            }
        }
        return false;
    }
    std::optional<Price> bestBid() const {
        Price mx = 0;
        for (const Order o : orders_) if (o.side == Side::Buy && o.price > mx) mx = o.price;
        if (mx == 0) return std::nullopt;
        return mx;
    }
    std::optional<Price> bestAsk() const {
        Price mn = std::numeric_limits<Price>::max();
        for (const Order o : orders_) if (o.side == Side::Sell && o.price < mn) mn = o.price;
        if (mn == std::numeric_limits<Price>::max()) return std::nullopt;
        return mn;
    }
    std::optional<OrderId> frontOrder(Side side, Price price) const {
        if (orders.empty()) return std::nullopt;
        return orders_.front().id;
    };
    std::size_t orderCount() const {
        return orders_.size();
    };
private:
    std::vector<Order> orders_;   // insertion order = time priority
};

#endif //ORDER_BOOK_NAIVE_BOOK_HPP
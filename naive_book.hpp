#include <iostream>
#include <optional>
#include <limits>
#include <vector>


#ifndef ORDER_BOOK_NAIVE_BOOK_HPP
#define ORDER_BOOK_NAIVE_BOOK_HPP

#include "order_book.hpp"

class NaiveBook {
public:
    bool addLimit(const Order& order) {
        if (order.quantity == 0) return false;
        for (const Order& o : orders_) if (o.id == order.id) return false;
        auto ask = bestAsk();
        auto bid = bestBid();
        if (order.side == Side::Buy and ask.has_value() and *ask <= order.price) return false;
        if (order.side == Side::Sell and bid.has_value() and *bid >= order.price) return false;
        orders_.push_back(order);
        return true;
    }
    bool cancel(OrderId id) {
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].id == id) {
                orders_.erase(orders_.begin() + i);
                return true;
            }
        }
        return false;
    }
    std::optional<Price> bestBid() const {
        std::optional<Price> best;
        for (const Order& o : orders_) if (o.side == Side::Buy && (!best.has_value() || o.price > *best)) best = o.price;
        return best;
    }
    std::optional<Price> bestAsk() const {
        std::optional<Price> best;
        for (const Order& o : orders_) if (o.side == Side::Sell && (!best.has_value() || o.price < *best)) best = o.price;
        return best;
    }
    std::optional<OrderId> frontOrder(Side side, Price price) const {
        if (orders_.empty()) return std::nullopt;
        for (const Order& o : orders_) {
            if (o.side == side && o.price == price) return o.id;
        }
        return std::nullopt;
    }
    std::size_t orderCount() const {
        return orders_.size();
    }
private:
    std::vector<Order> orders_;   // insertion order = time priority
};

#endif //ORDER_BOOK_NAIVE_BOOK_HPP
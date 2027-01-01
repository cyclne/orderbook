#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <iostream>
#include <optional>
#include <vector>
#include "order_book.hpp"

class NaiveBook {
public:
    bool addLimit(const Order& order) {
        if (order.filled > order.quantity || order.remaining() == 0) return false;
        for (const Order& o : orders_) if (o.id == order.id) return false;

        Quantity remaining = order.remaining();

        while (remaining > 0) {
            const std::optional<Price> best =
                (order.side == Side::Buy) ? bestAsk() : bestBid();
            if (!best.has_value()) break;
            if (order.side == Side::Buy && order.price < *best) break;
            if (order.side == Side::Sell && order.price > *best) break;

            // Oldest resting order at the best opposite price.
            std::size_t idx = orders_.size();
            for (std::size_t i = 0; i < orders_.size(); ++i) {
                if (orders_[i].side != order.side && orders_[i].price == *best) {
                    idx = i;
                    break;
                }
            }
            if (idx == orders_.size()) break;

            const Quantity qty = std::min(remaining, orders_[idx].remaining());
            trades_.push_back({nextTradeId_++, order.id, orders_[idx].id,
                               orders_[idx].price, qty});
            remaining -= qty;
            orders_[idx].filled += qty;

            if (orders_[idx].remaining() == 0) {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(idx));
            }
        }

        if (remaining > 0) {
            Order resting = order;
            resting.filled = resting.quantity - remaining;
            orders_.push_back(resting);
        }
        return true;
    }

    bool addMarket(OrderId id, Side side, Quantity quantity) {
        if (quantity == 0) return false;
        for (const Order& o : orders_) if (o.id == id) return false;

        Quantity remaining = quantity;
        while (remaining > 0) {
            const std::optional<Price> best =
                (side == Side::Buy) ? bestAsk() : bestBid();
            if (!best.has_value()) break;

            // Oldest resting order at the best opposite price.
            std::size_t idx = orders_.size();
            for (std::size_t i = 0; i < orders_.size(); ++i) {
                if (orders_[i].side != side && orders_[i].price == *best) {
                    idx = i;
                    break;
                }
            }
            if (idx == orders_.size()) break;

            const Quantity qty = std::min(remaining, orders_[idx].remaining());
            trades_.push_back({nextTradeId_++, id, orders_[idx].id,
                               orders_[idx].price, qty});
            remaining -= qty;
            orders_[idx].filled += qty;
            if (orders_[idx].remaining() == 0) {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(idx));
            }
        }
        return true;
    }

    bool replace(OrderId id, Price newPrice, Quantity newQuantity) {
        if (newQuantity == 0) return false;
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].id == id) {
                const Side side = orders_[i].side;
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(i));
                return addLimit({id, side, newPrice, newQuantity});
            }
        }
        return false;
    }

    bool cancel(OrderId id) {
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].id == id) {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    std::optional<Price> bestBid() const {
        std::optional<Price> best;
        for (const Order& o : orders_) {
            if (o.side == Side::Buy && (!best.has_value() || o.price > *best)) best = o.price;
        }
        return best;
    }

    std::optional<Price> bestAsk() const {
        std::optional<Price> best;
        for (const Order& o : orders_) {
            if (o.side == Side::Sell && (!best.has_value() || o.price < *best)) best = o.price;
        }
        return best;
    }

    std::optional<OrderId> frontOrder(Side side, Price price) const {
        for (const Order& o : orders_) {
            if (o.side == side && o.price == price) return o.id;
        }
        return std::nullopt;
    }

    std::size_t orderCount() const { return orders_.size(); }
    const std::vector<Trade>& trades() const { return trades_; }

    void print(std::ostream& out) const {
        out << "ASKS (best first)\n";
        printSide(out, Side::Sell);
        out << "BIDS (best first)\n";
        printSide(out, Side::Buy);
    }

private:
    void printSide(std::ostream& out, Side side) const {
        std::vector<Price> prices;
        for (const Order& o : orders_) {
            if (o.side == side) prices.push_back(o.price);
        }
        if (side == Side::Sell) {
            std::sort(prices.begin(), prices.end());
        } else {
            std::sort(prices.begin(), prices.end(), std::greater<>());
        }
        prices.erase(std::unique(prices.begin(), prices.end()), prices.end());

        for (Price price : prices) {
            Quantity total = 0;
            for (const Order& o : orders_) {
                if (o.side == side && o.price == price) total += o.remaining();
            }
            out << "  " << price << " x " << total << "  [";
            for (const Order& o : orders_) {
                if (o.side == side && o.price == price) {
                    out << " #" << o.id << ":" << o.remaining();
                }
            }
            out << " ]\n";
        }
    }

    std::vector<Order> orders_;   // insertion order = time priority
    std::vector<Trade> trades_;
    TradeId nextTradeId_{1};
};
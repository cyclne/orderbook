#pragma once
#include <cassert>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <cstdint>
#include <cstddef>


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

    bool debugCheck() const {
        if (!bids_.empty() && !asks_.empty() &&
            !(bids_.begin()->first < asks_.begin()->first)) return false;

        std::size_t resting = 0;
        for (const auto& [price, level] : bids_) {
            if (level.orders.empty()) return false;
            Quantity sum = 0;
            for (const auto& o : level.orders) {
                if (o.quantity == 0) return false;
                if (o.side != Side::Buy || o.price != price) return false;
                auto it = lookup_.find(o.id);
                if (it == lookup_.end()) return false;
                if (it->second.side != Side::Buy || it->second.price != price) return false;
                if (it->second.it->id != o.id) return false;
                sum += o.quantity;
            }
            if (sum != level.totalQuantity) return false;
            resting += level.orders.size();
        }
        for (const auto& [price, level] : asks_) {
            if (level.orders.empty()) return false;
            Quantity sum = 0;
            for (const auto& o : level.orders) {
                if (o.quantity == 0) return false;
                if (o.side != Side::Sell || o.price != price) return false;
                auto it = lookup_.find(o.id);
                if (it == lookup_.end()) return false;
                if (it->second.side != Side::Sell || it->second.price != price) return false;
                if (it->second.it->id != o.id) return false;
                sum += o.quantity;
            }
            if (sum != level.totalQuantity) return false;
            resting += level.orders.size();
        }
        return resting == lookup_.size();
    }


};

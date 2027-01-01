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
#include <vector>
#include <algorithm>


using OrderId = std::uint64_t;
using Price = std::int64_t;
using Quantity = std::uint64_t;
using TradeId = std::uint64_t;

enum class Side {
    Buy, Sell
};

struct Order {
    OrderId id{};
    Side side{};
    Price price{};
    Quantity quantity{};
    Quantity filled{};
    Quantity remaining() const {
        return quantity - filled;
    }
};

struct Trade {
    TradeId id{};
    OrderId incomingOrderId{};
    OrderId restingOrderId{};
    Price price{};
    Quantity quantity{};
};

inline bool operator==(const Trade& a, const Trade& b) {
    return a.id == b.id &&
           a.incomingOrderId == b.incomingOrderId &&
           a.restingOrderId == b.restingOrderId &&
           a.price == b.price &&
           a.quantity == b.quantity;
}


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
    std::vector<Trade> trades_;
    TradeId nextTradeId_{1};


public:

    const std::vector<Trade>& trades() const { return trades_; }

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
            for (const auto& o : level.orders) out << " #" << o.id << ":" << o.remaining();
            out << " ]\n";
        }
        out << "BIDS (best first)\n";
        for (const auto& [price, level] : bids_) {
            out << "  " << price << " x " << level.totalQuantity << "  [";
            for (const auto& o : level.orders) out << " #" << o.id << ":" << o.remaining();
            out << " ]\n";
        }
    }



    bool addLimit(const Order& order) {
        auto [id, side, price, quantity, filled] = order;
        if (filled > quantity || order.remaining() == 0) return false;
        if (lookup_.count(id) != 0) return false;

        Quantity incomingRemaining = order.remaining();

        while (incomingRemaining > 0) {
            if ((order.side == Side::Buy && asks_.empty()) || (order.side == Side::Sell && bids_.empty())) break;  // no one to sell and from no one buy
            if ((order.side == Side::Buy && order.price < asks_.begin()->first) || (order.side == Side::Sell && order.price > bids_.begin()->first)) break; // no crossing
            PriceLevel& opposite = order.side == Side::Buy ? asks_.begin()->second : bids_.begin()->second;  // map<Price, PriceLevel>
            auto restingOrder = opposite.orders.begin();  // for whom to sell or from whom to buy
            Quantity qty = std::min(incomingRemaining, restingOrder->remaining());
            Trade trade;
            trade.id = nextTradeId_++;
            trade.incomingOrderId = order.id;
            trade.restingOrderId = restingOrder->id;
            trade.quantity = qty;
            trade.price = restingOrder->price;  // seller price for buyer or buyer offer to seller
            trades_.push_back(trade);
            incomingRemaining -= qty;
            restingOrder->filled += qty;
            opposite.totalQuantity -= qty;
            if (restingOrder->remaining() == 0) {
                lookup_.erase(restingOrder->id);
                opposite.orders.erase(restingOrder);
            }
            if (opposite.orders.empty()) {
                order.side == Side::Buy ? asks_.erase(trade.price) : bids_.erase(trade.price);
            }
        }
        if (incomingRemaining > 0) {
            auto it = std::list<Order>::iterator{};
            Order resting = order;
            resting.filled = resting.quantity - incomingRemaining;
            if (side == Side::Buy) {
                bids_[price].orders.push_back(resting);
                bids_[price].totalQuantity += incomingRemaining;
                it = std::prev(bids_[price].orders.end());
            }
            else {
                asks_[price].orders.push_back(resting);
                asks_[price].totalQuantity += incomingRemaining;
                it = std::prev(asks_[price].orders.end());
            }
            OrderLocation orderLocation;
            orderLocation.it = it;
            orderLocation.price = price;
            orderLocation.side = side;
            lookup_[id] = orderLocation;
        }
        return true;

    }

    bool addMarket(OrderId id, Side side, Quantity quantity) {
        if (quantity == 0 || lookup_.count(id) != 0) return false;
        Quantity incomingRemaining = quantity;
        while (incomingRemaining > 0) {
            if ((side == Side::Buy && asks_.empty()) || (side == Side::Sell && bids_.empty())) break;  // no one to sell and from no one buy
            PriceLevel& opposite = side == Side::Buy ? asks_.begin()->second : bids_.begin()->second;  // map<Price, PriceLevel>
            auto restingOrder = opposite.orders.begin();  // for whom to sell or from whom to buy
            Quantity qty = std::min(incomingRemaining, restingOrder->remaining());
            Trade trade;
            trade.id = nextTradeId_++;
            trade.incomingOrderId = id;
            trade.restingOrderId = restingOrder->id;
            trade.quantity = qty;
            trade.price = restingOrder->price;  // seller price for buyer or buyer offer to seller
            trades_.push_back(trade);
            incomingRemaining -= qty;
            restingOrder->filled += qty;
            opposite.totalQuantity -= qty;
            if (restingOrder->remaining() == 0) {
                lookup_.erase(restingOrder->id);
                opposite.orders.erase(restingOrder);
            }
            if (opposite.orders.empty()) {
                side == Side::Buy ? asks_.erase(trade.price) : bids_.erase(trade.price);
            }
        }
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
            level.totalQuantity -= loc.it->remaining();
            level.orders.erase(loc.it);
            if (level.orders.empty()) bids_.erase(loc.price);
        } else {
            const auto it = asks_.find(loc.price);
            assert(it != asks_.end());
            auto& level = it->second;
            level.totalQuantity -= loc.it->remaining();
            level.orders.erase(loc.it);
            if (level.orders.empty()) asks_.erase(loc.price);
        }
        lookup_.erase(found);
        return true;
    }

    bool replace(OrderId id, Price newPrice, Quantity newQuantity) {
        if (newQuantity == 0 || lookup_.count(id) == 0) return false;
        Side side = lookup_.find(id)->second.side;
        if (!cancel(id)) return false;
        if (addLimit({id, side, newPrice, newQuantity, 0})) return true;
        return false;
    }

    bool debugCheck() const {
        if (!bids_.empty() && !asks_.empty() &&
            !(bids_.begin()->first < asks_.begin()->first)) return false;

        std::size_t resting = 0;
        for (const auto& [price, level] : bids_) {
            if (level.orders.empty()) return false;
            Quantity sum = 0;
            for (const auto& o : level.orders) {
                if (o.filled > o.quantity || o.remaining() == 0) return false;
                if (o.side != Side::Buy || o.price != price) return false;
                auto it = lookup_.find(o.id);
                if (it == lookup_.end()) return false;
                if (it->second.side != Side::Buy || it->second.price != price) return false;
                if (it->second.it->id != o.id) return false;
                sum += o.remaining();
            }
            if (sum != level.totalQuantity) return false;
            resting += level.orders.size();
        }
        for (const auto& [price, level] : asks_) {
            if (level.orders.empty()) return false;
            Quantity sum = 0;
            for (const auto& o : level.orders) {
                if (o.filled > o.quantity || o.remaining() == 0) return false;
                if (o.side != Side::Sell || o.price != price) return false;
                auto it = lookup_.find(o.id);
                if (it == lookup_.end()) return false;
                if (it->second.side != Side::Sell || it->second.price != price) return false;
                if (it->second.it->id != o.id) return false;
                sum += o.remaining();
            }
            if (sum != level.totalQuantity) return false;
            resting += level.orders.size();
        }
        return resting == lookup_.size();
    }


};

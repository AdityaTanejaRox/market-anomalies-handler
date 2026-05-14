#include "order_book.hpp"

namespace feed::anomalies_handler
{
    void OrderBook::upsert_level(Side side, int64_t price_ticks, uint64_t qty, uint32_t order_count)
    {
        if(qty == 0)
        {
            erase_level(side, price_ticks);
            return;
        }

        PriceLevel level{price_ticks, qty, order_count};

        if(side == Side::Bid)
        {
            auto it = bids_.find(price_ticks);
            if(it != bids_.end())
            {
                it->second.qty = qty;
                it->second.order_count = order_count;
            }
            else
            {
                bids_[price_ticks] = level;
            }
        }
        else
        {
            auto it = asks_.find(price_ticks);
            if(it != asks_.end())
            {
                it->second.qty = qty;
                it->second.order_count = order_count;
            }
            else
            {
                asks_[price_ticks] = level;
            }
        }
    }

    void OrderBook::erase_level(Side side, int64_t price_ticks)
    {
        if(side == Side::Bid)
        {
            bids_.erase(price_ticks);
        }
        else
        {
            asks_.erase(price_ticks);
        }
    }

    void OrderBook::clear()
    {
        bids_.clear();
        asks_.clear();
    }

    std::optional<PriceLevel> OrderBook::best_bid() const
    {
        if(bids_.empty()) return std::nullopt;
        return bids_.begin()->second;
    }

    std::optional<PriceLevel> OrderBook::best_ask() const
    {
        if(asks_.empty()) return std::nullopt;
        return asks_.begin()->second;
    }

    std::optional<TopOfBook> OrderBook::top_of_book() const
    {
        auto bid = best_bid();
        auto ask = best_ask();

        if(!bid.has_value() || !ask.has_value()) return std::nullopt;

        return TopOfBook
        {
            .best_bid_ticks = bid->price_ticks,
            .best_bid_qty   = bid->qty,
            .best_ask_ticks = ask->price_ticks,
            .best_ask_qty   = ask->qty
        };
    }

    void OrderBook::apply_snapshot(const std::vector<SnapshotLevel>& levels) 
    {
        clear();

        for (const auto& level : levels) 
        {
            upsert_level(level.side, level.price_ticks, level.qty, level.order_count);
        }
    }
};
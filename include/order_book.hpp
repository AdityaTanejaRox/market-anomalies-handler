#pragma once

#include "types.hpp"

#include <map>
#include <vector>
#include <optional>

namespace feed::anomalies_handler 
{
    struct PriceLevel
    {
        int64_t price_ticks{0};
        uint64_t qty{0};
        uint32_t order_count{0};
    };

    struct SnapshotLevel 
    {
        Side side{Side::Bid};
        int64_t price_ticks{0};
        uint64_t qty{0};
        uint32_t order_count{0};
    };

    class OrderBook
    {
        public:
            void upsert_level(Side side, int64_t price_ticks, uint64_t qty, uint32_t order_count);
            void erase_level(Side side, int64_t price_ticks);

            std::optional<PriceLevel> best_bid() const;
            std::optional<PriceLevel> best_ask() const;
            std::optional<TopOfBook> top_of_book() const;

            void apply_snapshot(const std::vector<SnapshotLevel>& levels);

            void clear();

        private:
            // bids sorted descending via std::greater
            std::map<int64_t, PriceLevel, std::greater<int64_t>> bids_;

            // asks sorted ascending via std::less
            std::map<int64_t, PriceLevel, std::less<int64_t>> asks_;
    };
};
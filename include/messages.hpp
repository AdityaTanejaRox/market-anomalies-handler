#pragma once

#include "types.hpp"
#include "order_book.hpp"
#include <vector>
#include <cstdint>
#include <variant>

namespace feed::anomalies_handler
{
    struct BookLevelUpdate 
    {
        InstrumentId instrument_id{0};
        Side side{Side::Bid};
        int64_t price_ticks{0};
        uint64_t qty{0};
        uint32_t order_count{0};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
    };

    struct BookReset 
    {
        InstrumentId instrument_id{0};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
    };

    struct SnapshotMessage 
    {
            InstrumentId instrument_id{0};
            std::vector<SnapshotLevel> levels;
            uint64_t snapshot_seqno{0};
            uint64_t event_nanos{0};
    };

    struct PhaseUpdate 
    {
        InstrumentId instrument_id{0};
        uint32_t exchange_phase_code{0};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
    };

    struct HaltUpdate 
    {
        InstrumentId instrument_id{0};
        bool halted{false};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
    };

    struct AuctionUpdate 
    {
        InstrumentId instrument_id{0};
        bool active{false};
        int64_t indicative_price_ticks{0};
        int64_t uncross_price_ticks{0};
        int64_t reference_price_ticks{0};
        int64_t imbalance_qty{0};
        uint64_t paired_qty{0};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
    };

    using Message = std::variant<
        BookLevelUpdate,
        BookReset,
        SnapshotMessage,
        PhaseUpdate,
        HaltUpdate,
        AuctionUpdate
    >;

    inline uint64_t message_seqno(const Message& msg)
    {
        return std::visit(
            [](const auto& concrete)->uint64_t
            {
                using T = std::decay_t<decltype(concrete)>;

                if constexpr(std::is_same_v<T, SnapshotMessage>)
                {
                    return concrete.snapshot_seqno;
                }
                else
                {
                    return concrete.seqno;
                }
            },
            msg
        );
    }

    inline InstrumentId message_instrument_id(const Message& msg) 
    {
        return std::visit([](const auto& concrete) -> InstrumentId 
        {
            return concrete.instrument_id;
        }, msg);
    }
};
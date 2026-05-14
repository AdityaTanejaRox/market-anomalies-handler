#pragma once

#include "types.hpp"

#include <cstdint>

namespace feed::anomalies_handler
{
    enum class RawEventType : uint8_t 
    {
        BookUpdate,
        BookReset,
        Snapshot,
        PhaseUpdate,
        HaltUpdate,
        AuctionUpdate,
        GapDetected,
        SnapshotRequested,
        SnapshotApplied
    };

    struct RawMarketEvent 
    {
        InstrumentId instrument_id{0};
        RawEventType type{RawEventType::BookUpdate};
        uint64_t seqno{0};
        uint64_t event_nanos{0};
        uint32_t flags{0};
    };
};
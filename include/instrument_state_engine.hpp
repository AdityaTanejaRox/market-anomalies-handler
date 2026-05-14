#pragma once

#include "anomaly_event.hpp"
#include "messages.hpp"
#include "order_book.hpp"
#include "publisher.hpp"
#include "recovery.hpp"
#include "types.hpp"
#include "venue_policy.hpp"

#include <optional>

namespace feed::anomalies_handler
{

    struct InstrumentState 
    {
        InstrumentId instrument_id{0};

        OrderBook book;

        TradingPhase raw_phase{TradingPhase::Unknown};
        TradingPhase normalized_phase{TradingPhase::Unknown};

        QuoteUsability quote_usability{QuoteUsability::None};

        AuctionInfo auction;

        uint32_t anomaly_flags{0};

        bool halted{false};

        uint64_t last_seqno{0};
        uint64_t last_update_nanos{0};

        RecoveryController recovery;

        std::optional<TopOfBook> last_valid_continuous_bbo;
        std::optional<TopOfBook> current_raw_bbo;
        std::optional<TopOfBook> current_executable_bbo;
    };

    class InstrumentStateEngine 
    {
        public:
            explicit InstrumentStateEngine(const VenuePolicy& venue_policy);

            NormalizedMarketView on_message(const Message& msg);

            RingBuffer<RawMarketEvent, 256>& raw_publisher();
            RingBuffer<NormalizedMarketView, 256>& normalized_publisher();

        private:
            void apply(const BookLevelUpdate& msg);
            void apply(const BookReset& msg);
            void apply(const SnapshotMessage& msg);
            void apply(const PhaseUpdate& msg);
            void apply(const HaltUpdate& msg);
            void apply(const AuctionUpdate& msg);

            void observe_incremental_or_enter_recovery(uint64_t seqno, uint64_t event_nanos);
            void request_snapshot(uint64_t seqno, uint64_t event_nanos);

            void derive_state();
            NormalizedMarketView build_view() const;

            void publish_raw(RawEventType type, uint64_t seqno, uint64_t event_nanos);
            void publish_normalized(const NormalizedMarketView& view);

            void set_flag(MarketAnomaly anomaly, bool enabled);

        private:
            const VenuePolicy& venue_policy_;
            InstrumentState state_;

            RingBuffer<RawMarketEvent, 256> raw_events_;
            RingBuffer<NormalizedMarketView, 256> normalized_events_;
    };

} // namespace fh9
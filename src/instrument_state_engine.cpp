#include "instrument_state_engine.hpp"

#include <variant>

namespace feed::anomalies_handler 
{

    InstrumentStateEngine::InstrumentStateEngine(const VenuePolicy& venue_policy)
        : venue_policy_(venue_policy) {}

    RingBuffer<RawMarketEvent, 256>& InstrumentStateEngine::raw_publisher() 
    {
        return raw_events_;
    }

    RingBuffer<NormalizedMarketView, 256>& InstrumentStateEngine::normalized_publisher() 
    {
        return normalized_events_;
    }

    void InstrumentStateEngine::set_flag(MarketAnomaly anomaly, bool enabled) 
    {
        if (enabled) 
        {
            state_.anomaly_flags |= to_flag(anomaly);
        } 
        else 
        {
            state_.anomaly_flags &= ~to_flag(anomaly);
        }
    }

    void InstrumentStateEngine::publish_raw(
        RawEventType type,
        uint64_t seqno,
        uint64_t event_nanos
    ) {
        raw_events_.push(RawMarketEvent{
            .instrument_id = state_.instrument_id,
            .type = type,
            .seqno = seqno,
            .event_nanos = event_nanos,
            .flags = state_.anomaly_flags
        });
    }

    void InstrumentStateEngine::publish_normalized(const NormalizedMarketView& view) 
    {
        normalized_events_.push(view);
    }

    void InstrumentStateEngine::observe_incremental_or_enter_recovery(
        uint64_t seqno,
        uint64_t event_nanos
    ) {
        const bool in_sequence = state_.recovery.observe_incremental_seqno(seqno);

        state_.last_seqno = seqno;
        state_.last_update_nanos = event_nanos;

        if (!in_sequence) 
        {
            set_flag(MarketAnomaly::SequenceGap, true);
            set_flag(MarketAnomaly::RecoveryMode, true);
            request_snapshot(seqno, event_nanos);
        }
    }

    void InstrumentStateEngine::request_snapshot(uint64_t seqno, uint64_t event_nanos) 
    {
        state_.recovery.mark_snapshot_requested();
        set_flag(MarketAnomaly::SnapshotRequested, true);
        publish_raw(RawEventType::SnapshotRequested, seqno, event_nanos);
    }

    void InstrumentStateEngine::apply(const BookLevelUpdate& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        observe_incremental_or_enter_recovery(msg.seqno, msg.event_nanos);

        if (!state_.recovery.needs_snapshot) 
        {
            state_.book.upsert_level(msg.side, msg.price_ticks, msg.qty, msg.order_count);
        }

        publish_raw(RawEventType::BookUpdate, msg.seqno, msg.event_nanos);
    }

    void InstrumentStateEngine::apply(const BookReset& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        observe_incremental_or_enter_recovery(msg.seqno, msg.event_nanos);

        state_.book.clear();
        state_.current_raw_bbo.reset();
        state_.current_executable_bbo.reset();

        publish_raw(RawEventType::BookReset, msg.seqno, msg.event_nanos);
    }

    void InstrumentStateEngine::apply(const SnapshotMessage& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        state_.book.apply_snapshot(msg.levels);

        state_.recovery.mark_snapshot_applied(msg.snapshot_seqno);
        state_.last_seqno = msg.snapshot_seqno;
        state_.last_update_nanos = msg.event_nanos;

        set_flag(MarketAnomaly::SequenceGap, false);
        set_flag(MarketAnomaly::RecoveryMode, false);
        set_flag(MarketAnomaly::SnapshotRequested, false);
        set_flag(MarketAnomaly::SnapshotApplied, true);

        publish_raw(RawEventType::SnapshotApplied, msg.snapshot_seqno, msg.event_nanos);

        state_.recovery.mark_recovered();
    }

    void InstrumentStateEngine::apply(const PhaseUpdate& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        observe_incremental_or_enter_recovery(msg.seqno, msg.event_nanos);
        state_.raw_phase = venue_policy_.normalize_phase_from_exchange_code(msg.exchange_phase_code);

        publish_raw(RawEventType::PhaseUpdate, msg.seqno, msg.event_nanos);
    }

    void InstrumentStateEngine::apply(const HaltUpdate& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        observe_incremental_or_enter_recovery(msg.seqno, msg.event_nanos);

        state_.halted = msg.halted;

        if (msg.halted) 
        {
            state_.raw_phase = TradingPhase::Halted;
        }

        publish_raw(RawEventType::HaltUpdate, msg.seqno, msg.event_nanos);
    }

    void InstrumentStateEngine::apply(const AuctionUpdate& msg) 
    {
        if (state_.instrument_id == 0) 
        {
            state_.instrument_id = msg.instrument_id;
        }

        observe_incremental_or_enter_recovery(msg.seqno, msg.event_nanos);

        state_.auction.active = msg.active;
        state_.auction.indicative_price_ticks = msg.indicative_price_ticks;
        state_.auction.uncross_price_ticks = msg.uncross_price_ticks;
        state_.auction.reference_price_ticks = msg.reference_price_ticks;
        state_.auction.imbalance_qty = msg.imbalance_qty;
        state_.auction.paired_qty = msg.paired_qty;

        if (msg.active && state_.raw_phase == TradingPhase::ContinuousTrading) 
        {
            state_.raw_phase = TradingPhase::AuctionCall;
        }

        publish_raw(RawEventType::AuctionUpdate, msg.seqno, msg.event_nanos);
    }

    void InstrumentStateEngine::derive_state() 
    {
        state_.current_raw_bbo = state_.book.top_of_book();

        set_flag(MarketAnomaly::LockedBook, false);
        set_flag(MarketAnomaly::CrossedBook, false);
        set_flag(MarketAnomaly::HaltButQuotesFlow, false);
        set_flag(MarketAnomaly::InvalidAuctionData, false);
        set_flag(MarketAnomaly::QuotesWithoutState, false);
        set_flag(MarketAnomaly::SnapshotApplied, false);

        if (state_.recovery.recovering()) 
        {
            set_flag(MarketAnomaly::RecoveryMode, true);
        }

        const bool has_bbo = state_.current_raw_bbo.has_value();
        bool locked = false;
        bool crossed = false;

        if (has_bbo) 
        {
            const TopOfBook& tob = *state_.current_raw_bbo;

            locked = tob.best_bid_ticks == tob.best_ask_ticks;
            crossed = tob.best_bid_ticks > tob.best_ask_ticks;

            if (locked) 
            {
                set_flag(MarketAnomaly::LockedBook, true);
            }

            if (crossed) 
            {
                set_flag(MarketAnomaly::CrossedBook, true);
            }
        }

        if (state_.halted && has_bbo) 
        {
            set_flag(MarketAnomaly::HaltButQuotesFlow, true);
        }

        if (state_.auction.active) 
        {
            const bool has_no_auction_price =
                state_.auction.indicative_price_ticks == 0 &&
                state_.auction.uncross_price_ticks == 0 &&
                state_.auction.reference_price_ticks == 0;

            if (has_no_auction_price) 
            {
                set_flag(MarketAnomaly::InvalidAuctionData, true);
            }
        }

        if (state_.raw_phase == TradingPhase::Unknown && has_bbo) 
        {
            set_flag(MarketAnomaly::QuotesWithoutState, true);
        }

        state_.normalized_phase = state_.raw_phase;

        state_.quote_usability = venue_policy_.derive_quote_usability(
            state_.normalized_phase,
            state_.halted,
            state_.auction.active,
            crossed,
            locked
        );

        const bool locked_allowed =
            venue_policy_.allow_locked_book_in_phase(state_.normalized_phase);

        const bool crossed_allowed =
            venue_policy_.allow_crossed_book_in_phase(state_.normalized_phase);

        if (state_.recovery.recovering() || state_.recovery.needs_snapshot) 
        {
            state_.current_executable_bbo.reset();
            return;
        }

        if ((locked && !locked_allowed) || (crossed && !crossed_allowed)) 
        {
            state_.current_executable_bbo.reset();
            return;
        }

        if (state_.quote_usability == QuoteUsability::FirmExecutable && has_bbo) 
        {
            state_.current_executable_bbo = state_.current_raw_bbo;
            state_.last_valid_continuous_bbo = state_.current_raw_bbo;
        } 
        else 
        {
            state_.current_executable_bbo.reset();
        }
    }

    NormalizedMarketView InstrumentStateEngine::build_view() const 
    {
        NormalizedMarketView view;

        view.instrument_id = state_.instrument_id;
        view.phase = state_.normalized_phase;
        view.quote_usability = state_.quote_usability;
        view.anomaly_flags = state_.anomaly_flags;
        view.is_executable = state_.current_executable_bbo.has_value();
        view.is_recovering = state_.recovery.recovering() || state_.recovery.needs_snapshot;
        view.exchange_seqno = state_.last_seqno;
        view.event_nanos = state_.last_update_nanos;

        if (state_.current_executable_bbo) 
        {
            view.best_bid_ticks = state_.current_executable_bbo->best_bid_ticks;
            view.best_bid_qty = state_.current_executable_bbo->best_bid_qty;
            view.best_ask_ticks = state_.current_executable_bbo->best_ask_ticks;
            view.best_ask_qty = state_.current_executable_bbo->best_ask_qty;
        }

        if (state_.auction.active) 
        {
            view.indicative_auction_price_ticks = state_.auction.indicative_price_ticks;
            view.auction_imbalance_qty = state_.auction.imbalance_qty;
        }

        return view;
    }

    NormalizedMarketView InstrumentStateEngine::on_message(const Message& msg) 
    {
        std::visit([this](const auto& concrete_msg) 
        {
            apply(concrete_msg);
        }, msg);

        derive_state();

        const auto view = build_view();
        publish_normalized(view);

        return view;
    }

} 
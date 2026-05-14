#pragma once
#include <cstdint>
#include <memory>
#include <string_view>
#include "types.hpp"

namespace feed::anomalies_handler
{
    class VenuePolicy 
    {
        public:
            virtual ~VenuePolicy() = default;

            virtual const char* venue_name() const = 0;

            virtual TradingPhase normalize_phase_from_exchange_code(uint32_t code) const = 0;

            virtual bool allow_locked_book_in_phase(TradingPhase phase) const = 0;
            virtual bool allow_crossed_book_in_phase(TradingPhase phase) const = 0;
            virtual bool quotes_executable_in_phase(TradingPhase phase) const = 0;

            virtual QuoteUsability derive_quote_usability(
                TradingPhase phase,
                bool halted,
                bool auction_active,
                bool crossed,
                bool locked) const = 0;
    };

    class EquitiesVenuePolicy final : public VenuePolicy 
    {
        public:
            const char* venue_name() const override;

            TradingPhase normalize_phase_from_exchange_code(uint32_t code) const override;

            bool allow_locked_book_in_phase(TradingPhase phase) const override;
            bool allow_crossed_book_in_phase(TradingPhase phase) const override;
            bool quotes_executable_in_phase(TradingPhase phase) const override;

            QuoteUsability derive_quote_usability(
                TradingPhase phase,
                bool halted,
                bool auction_active,
                bool crossed,
                bool locked
            ) const override;
    };

    class CryptoVenuePolicy final : public VenuePolicy 
    {
        public:
            const char* venue_name() const override;

            TradingPhase normalize_phase_from_exchange_code(uint32_t code) const override;

            bool allow_locked_book_in_phase(TradingPhase phase) const override;
            bool allow_crossed_book_in_phase(TradingPhase phase) const override;
            bool quotes_executable_in_phase(TradingPhase phase) const override;

            QuoteUsability derive_quote_usability(
                TradingPhase phase,
                bool halted,
                bool auction_active,
                bool crossed,
                bool locked
            ) const override;
    };

    std::unique_ptr<VenuePolicy> make_venue_policy(std::string_view venue_name);
};
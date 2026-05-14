#include "venue_policy.hpp"

#include <stdexcept>
#include <string>

namespace feed::anomalies_handler
{

    const char* EquitiesVenuePolicy::venue_name() const 
    {
        return "equities";
    }

    TradingPhase EquitiesVenuePolicy::normalize_phase_from_exchange_code(uint32_t code) const 
    {
        switch (code) {
            case 0: return TradingPhase::PreOpen;
            case 1: return TradingPhase::OpeningAuction;
            case 2: return TradingPhase::ContinuousTrading;
            case 3: return TradingPhase::VolatilityAuction;
            case 4: return TradingPhase::ClosingAuction;
            case 5: return TradingPhase::Halted;
            case 6: return TradingPhase::Closed;
            default: return TradingPhase::Unknown;
        }
    }

    bool EquitiesVenuePolicy::allow_locked_book_in_phase(TradingPhase phase) const 
    {
        switch (phase) 
        {
            case TradingPhase::OpeningAuction:
            case TradingPhase::AuctionCall:
            case TradingPhase::VolatilityAuction:
            case TradingPhase::ClosingAuction:
                return true;
            default:
                return false;
        }
    }

    bool EquitiesVenuePolicy::allow_crossed_book_in_phase(TradingPhase phase) const 
    {
        switch (phase) {
            case TradingPhase::OpeningAuction:
            case TradingPhase::AuctionCall:
            case TradingPhase::VolatilityAuction:
            case TradingPhase::ClosingAuction:
                return true;
            default:
                return false;
        }
    }

    bool EquitiesVenuePolicy::quotes_executable_in_phase(TradingPhase phase) const 
    {
        return phase == TradingPhase::ContinuousTrading;
    }

    QuoteUsability EquitiesVenuePolicy::derive_quote_usability(
        TradingPhase phase,
        bool halted,
        bool auction_active,
        bool crossed,
        bool locked
    ) const 
    {
        if (halted) 
        {
            return QuoteUsability::FirmNonExecutable;
        }

        if (auction_active) 
        {
            return QuoteUsability::IndicativeOnly;
        }

        if (phase != TradingPhase::ContinuousTrading) 
        {
            return QuoteUsability::FirmNonExecutable;
        }

        if (crossed || locked) 
        {
            return QuoteUsability::None;
        }

        return QuoteUsability::FirmExecutable;
    }

    const char* CryptoVenuePolicy::venue_name() const 
    {
        return "crypto";
    }

    TradingPhase CryptoVenuePolicy::normalize_phase_from_exchange_code(uint32_t code) const 
    {
        switch (code) {
            case 0: return TradingPhase::Unknown;
            case 1: return TradingPhase::ContinuousTrading;
            case 2: return TradingPhase::Paused;
            case 3: return TradingPhase::Halted;
            default: return TradingPhase::Unknown;
        }
    }

    bool CryptoVenuePolicy::allow_locked_book_in_phase(TradingPhase phase) const 
    {
        return phase == TradingPhase::ContinuousTrading;
    }

    bool CryptoVenuePolicy::allow_crossed_book_in_phase(TradingPhase) const 
    {
        return false;
    }

    bool CryptoVenuePolicy::quotes_executable_in_phase(TradingPhase phase) const 
    {
        return phase == TradingPhase::ContinuousTrading;
    }

    QuoteUsability CryptoVenuePolicy::derive_quote_usability(
        TradingPhase phase,
        bool halted,
        bool auction_active,
        bool crossed,
        bool locked
    ) const 
    {
        if (halted) 
        {
            return QuoteUsability::None;
        }

        if (auction_active) 
        {
            return QuoteUsability::IndicativeOnly;
        }

        if (phase != TradingPhase::ContinuousTrading) 
        {
            return QuoteUsability::FirmNonExecutable;
        }

        if (crossed) 
        {
            return QuoteUsability::None;
        }

        if (locked) 
        {
            return QuoteUsability::FirmNonExecutable;
        }

        return QuoteUsability::FirmExecutable;
    }

    std::unique_ptr<VenuePolicy> make_venue_policy(std::string_view venue_name) 
    {
        if (venue_name == "equities") 
        {
            return std::make_unique<EquitiesVenuePolicy>();
        }

        if (venue_name == "crypto") 
        {
            return std::make_unique<CryptoVenuePolicy>();
        }

        throw std::invalid_argument("unknown venue policy: " + std::string(venue_name));
    }
} 
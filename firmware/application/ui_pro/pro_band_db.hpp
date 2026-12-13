#pragma once

#include <array>
#include <cstdint>
#include <cstdio>

namespace ui::pro {

using FrequencyHz = int64_t;

enum class RegionId : uint8_t { RU_EU = 0, US_FCC = 1 };

enum class AntennaType : uint8_t {
    Telescopic = 0,
    Whip433    = 1,
    Stub1090   = 2,
    Dual24_58  = 3,
};

enum class TxZone : uint8_t { Green = 0, Yellow = 1, Red = 2 };

struct ProState {
    bool expert_mode{ false };
    RegionId region{ RegionId::RU_EU };
    AntennaType active_antenna{ AntennaType::Telescopic };
};

inline ProState& state() {
    static ProState s{};
    return s;
}

inline const char* antenna_name(AntennaType t) {
    switch (t) {
        case AntennaType::Telescopic: return "Telescope 10-70cm";
        case AntennaType::Whip433:    return "Whip 433MHz";
        case AntennaType::Stub1090:   return "Stub 1090MHz";
        case AntennaType::Dual24_58:  return "WiFi 2.4/5.8G";
    }
    return "Telescope";
}

inline const char* region_name(RegionId r) {
    return (r == RegionId::US_FCC) ? "US / FCC" : "RU / EU";
}

inline const char* tx_zone_label(TxZone z) {
    switch (z) {
        case TxZone::Green:  return "FREE ISM";
        case TxZone::Yellow: return "CAUTION";
        case TxZone::Red:    return "RESTRICTED";
    }
    return "CAUTION";
}

// Quarter-wave monopole length in millimeters: L_mm = 71250 / f_MHz
inline uint32_t quarter_wave_mm(FrequencyHz f) {
    if (f < 1'000'000) return 0;
    return static_cast<uint32_t>(71'250'000'000ULL / static_cast<uint64_t>(f));
}

inline void format_antenna_hint(FrequencyHz f, char* out, size_t sz) {
    const uint32_t mm = quarter_wave_mm(f);
    if (mm == 0)        std::snprintf(out, sz, "ANT --");
    else if (mm < 100)  std::snprintf(out, sz, "ANT %lu.%lucm", mm / 10, mm % 10);
    else if (mm < 1000) std::snprintf(out, sz, "ANT ~%lucm", (mm + 5) / 10);
    else                std::snprintf(out, sz, "ANT >1m");
}

inline void format_antenna_advice(FrequencyHz f, AntennaType ant, char* out, size_t sz) {
    const uint32_t mm = quarter_wave_mm(f);
    const uint32_t cm = (mm + 5) / 10;
    if (f >= 2'000'000'000) {
        if (ant == AntennaType::Dual24_58)
            std::snprintf(out, sz, "OK: 2.4/5.8G antenna active");
        else
            std::snprintf(out, sz, "Use 2.4/5.8G (~%lu.%lucm)", mm / 10, mm % 10);
        return;
    }
    if (ant == AntennaType::Telescopic) {
        const uint32_t c = (cm < 10) ? 10 : ((cm > 70) ? 70 : cm);
        std::snprintf(out, sz, "Extend telescope ~%lucm", c);
        return;
    }
    std::snprintf(out, sz, "Ideal length: ~%lu.%lucm", mm / 10, mm % 10);
}

}  // namespace ui::pro

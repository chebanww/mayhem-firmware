#pragma once

#include "file.hpp"
#include "pro_theme.hpp"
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
    bool loaded{ false };
};

inline ProState& state() {
    static ProState s{};
    return s;
}

struct ProConfigDisk {
    uint32_t magic;
    uint8_t version;
    uint8_t theme_id;
    uint8_t expert_mode;
    uint8_t region;
    uint8_t active_antenna;
    uint8_t reserved[3];
};

inline void load_state_from_sd() {
    auto& s = state();
    if (s.loaded) return;
    s.loaded = true;

    File f;
    auto err = f.open(u"SETTINGS/pro_ui.cfg", true, false);
    if (err.is_valid()) return;

    ProConfigDisk cfg{};
    auto res = f.read(&cfg, sizeof(cfg));
    if (res.is_ok() && res.value() == sizeof(cfg) && cfg.magic == 0x50524F31u && cfg.version == 1) {
        active_theme_id = (cfg.theme_id == 1) ? ThemeId::StreetLight : ThemeId::NightRadar;
        s.expert_mode = (cfg.expert_mode != 0);
        s.region = (cfg.region == 1) ? RegionId::US_FCC : RegionId::RU_EU;
        s.active_antenna = static_cast<AntennaType>(cfg.active_antenna % 4);
    }
}

inline void save_state_to_sd() {
    ensure_directory(u"SETTINGS");
    File f;
    auto err = f.create(u"SETTINGS/pro_ui.cfg");
    if (err.is_valid()) return;

    const auto& s = state();
    ProConfigDisk cfg{};
    cfg.magic = 0x50524F31u;
    cfg.version = 1;
    cfg.theme_id = static_cast<uint8_t>(active_theme_id);
    cfg.expert_mode = s.expert_mode ? 1 : 0;
    cfg.region = static_cast<uint8_t>(s.region);
    cfg.active_antenna = static_cast<uint8_t>(s.active_antenna);
    f.write(&cfg, sizeof(cfg));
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

inline const char* identify_fpv_channel(FrequencyHz f) {
    static constexpr int64_t kFreqs[5][8] = {
        {5865000000LL, 5845000000LL, 5825000000LL, 5805000000LL, 5785000000LL, 5765000000LL, 5745000000LL, 5725000000LL},
        {5733000000LL, 5752000000LL, 5771000000LL, 5790000000LL, 5809000000LL, 5828000000LL, 5847000000LL, 5866000000LL},
        {5705000000LL, 5685000000LL, 5665000000LL, 5645000000LL, 5885000000LL, 5905000000LL, 5925000000LL, 5945000000LL},
        {5740000000LL, 5760000000LL, 5780000000LL, 5800000000LL, 5820000000LL, 5840000000LL, 5860000000LL, 5880000000LL},
        {5658000000LL, 5695000000LL, 5732000000LL, 5769000000LL, 5806000000LL, 5843000000LL, 5880000000LL, 5917000000LL},
    };
    static constexpr const char* kNames[5][8] = {
        {"FPV A1", "FPV A2", "FPV A3", "FPV A4", "FPV A5", "FPV A6", "FPV A7", "FPV A8"},
        {"FPV B1", "FPV B2", "FPV B3", "FPV B4", "FPV B5", "FPV B6", "FPV B7", "FPV B8"},
        {"FPV E1", "FPV E2", "FPV E3", "FPV E4", "FPV E5", "FPV E6", "FPV E7", "FPV E8"},
        {"FPV F1", "FPV F2", "FPV F3", "FPV F4", "FPV F5", "FPV F6", "FPV F7", "FPV F8"},
        {"FPV R1", "FPV R2", "FPV R3", "FPV R4", "FPV R5", "FPV R6", "FPV R7", "FPV R8"},
    };
    int64_t best_diff = 5'000'000LL;
    const char* best = "5.8G FPV Video";
    for (int b = 0; b < 5; ++b) {
        for (int c = 0; c < 8; ++c) {
            const int64_t diff = (f > kFreqs[b][c]) ? (f - kFreqs[b][c]) : (kFreqs[b][c] - f);
            if (diff < best_diff) {
                best_diff = diff;
                best = kNames[b][c];
            }
        }
    }
    return best;
}

inline const char* identify_signal_hint(FrequencyHz f) {
    if (f >= 87'500'000 && f <= 108'000'000)      return "FM Radio (WFM)";
    if (f >= 118'000'000 && f <= 137'000'000)     return "Airband (AM)";
    if (f >  137'000'000 && f <= 138'000'000)     return "NOAA Sat (APT)";
    if (f >= 144'000'000 && f <= 146'000'000)     return "2m Ham (NFM)";
    if (f >= 156'000'000 && f <= 162'500'000)     return "Marine / AIS";
    if (f >= 314'500'000 && f <= 315'500'000)     return "315 Remote OOK";
    if (f >= 433'050'000 && f <= 434'790'000)     return "433 ISM / LPD";
    if (f >= 446'000'000 && f <= 446'200'000)     return "PMR446 (NFM)";
    if (f >= 868'000'000 && f <= 870'000'000)     return "868 ISM / LoRa";
    if (f >= 902'000'000 && f <= 928'000'000)     return "915 ISM / LoRa";
    if (f >= 1'088'000'000 && f <= 1'092'000'000) return "ADS-B Aircraft";
    if (f >= 1'573'000'000 && f <= 1'578'000'000) return "GPS L1 (1575)";
    if (f >= 2'400'000'000 && f <= 2'485'000'000) return "2.4G WiFi/BLE";
    if (f >= 5'640'000'000 && f <= 5'950'000'000) return identify_fpv_channel(f);
    return "RF Signal";
}

}  // namespace ui::pro

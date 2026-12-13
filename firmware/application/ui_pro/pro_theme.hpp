#pragma once

#include "ui.hpp"
#include <array>
#include <cstdint>

namespace ui::pro {

enum class ThemeId : uint8_t { NightRadar = 0, StreetLight = 1 };

struct ProPalette {
    Color bg;
    Color card;
    Color card_focus;
    Color border;
    Color text_main;
    Color text_muted;
    Color accent_rx;
    Color accent_ok;
    Color accent_warn;
    Color accent_tx;
};

constexpr ProPalette kNightRadarPalette = {
    Color(14, 19, 27),    // #0E131B
    Color(24, 33, 47),    // #18212F
    Color(32, 46, 66),    // #202E42
    Color(40, 53, 72),    // #283548
    Color(236, 242, 248), // #ECF2F8
    Color(138, 155, 178), // #8A9BB2
    Color(45, 212, 191),  // #2DD4BF
    Color(74, 222, 128),  // #4ADE80
    Color(251, 191, 36),  // #FBBF24
    Color(248, 113, 113), // #F87171
};

constexpr ProPalette kStreetLightPalette = {
    Color(243, 246, 250), // #F3F6FA
    Color(255, 255, 255), // #FFFFFF
    Color(224, 242, 254), // #E0F2FE
    Color(196, 208, 224), // #C4D0E0
    Color(15, 23, 42),    // #0F172A
    Color(71, 85, 105),   // #475569
    Color(13, 148, 136),  // #0D9488
    Color(22, 163, 74),   // #16A34A
    Color(217, 119, 6),   // #D97706
    Color(220, 38, 38),   // #DC2626
};

inline ThemeId active_theme_id = ThemeId::NightRadar;

inline const ProPalette& palette() {
    return (active_theme_id == ThemeId::StreetLight) ? kStreetLightPalette : kNightRadarPalette;
}

inline void toggle_theme() {
    active_theme_id = (active_theme_id == ThemeId::NightRadar)
                          ? ThemeId::StreetLight
                          : ThemeId::NightRadar;
}

constexpr Color lerp_color(uint8_t r0, uint8_t g0, uint8_t b0,
                           uint8_t r1, uint8_t g1, uint8_t b1,
                           uint32_t t, uint32_t span) {
    return Color(
        static_cast<uint8_t>(r0 + ((static_cast<int32_t>(r1) - r0) * static_cast<int32_t>(t)) / static_cast<int32_t>(span)),
        static_cast<uint8_t>(g0 + ((static_cast<int32_t>(g1) - g0) * static_cast<int32_t>(t)) / static_cast<int32_t>(span)),
        static_cast<uint8_t>(b0 + ((static_cast<int32_t>(b1) - b0) * static_cast<int32_t>(t)) / static_cast<int32_t>(span))
    );
}

constexpr std::array<Color, 256> build_radar_waterfall_lut() {
    std::array<Color, 256> lut{};
    for (uint32_t i = 0; i < 256; ++i) {
        if (i < 64)       lut[i] = lerp_color(14, 19, 27, 18, 43, 74, i, 64);
        else if (i < 144) lut[i] = lerp_color(18, 43, 74, 28, 181, 224, i - 64, 80);
        else if (i < 216) lut[i] = lerp_color(28, 181, 224, 110, 242, 197, i - 144, 72);
        else              lut[i] = lerp_color(110, 242, 197, 255, 246, 229, i - 216, 40);
    }
    return lut;
}

constexpr auto kRadarWaterfallLUT = build_radar_waterfall_lut();

}  // namespace ui::pro

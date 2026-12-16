#include "pro_launcher.hpp"
#include "ui_settings.hpp"
#include "ui_external_items_menu_loader.hpp"
#include "portapack.hpp"
#include "baseband_api.hpp"
#include "radio.hpp"
#include "analog_audio_app.hpp"
#include "capture_app.hpp"
#include "freqman.hpp"
#include "ui_freqman.hpp"
#include "freqman_db.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ui::pro {

namespace {

bool launch_by_id(NavigationView& nav, const char* id_or_ext) {
    if (id_or_ext == nullptr) return false;

    for (const auto& app : NavigationView::appList) {
        if (app.id != nullptr && std::strcmp(app.id, id_or_ext) == 0 && app.viewFactory != nullptr) {
            nav.push_view(app.viewFactory->produce(nav));
            return true;
        }
    }

    if (ExternalItemsMenuLoader::run_external_app(nav, id_or_ext)) {
        return true;
    }

    nav.display_modal("Not found", std::string("App missing on SD:\n") + id_or_ext);
    return false;
}

struct RxEntry {
    const char* title;
    const char* sub;
    const char* badge;
    const char* app_id;
    uint8_t category;
    bool expert_only;
    FrequencyHz hint_freq;
};

struct TxEntry {
    const char* title;
    const char* sub;
    const char* badge;
    const char* app_id;
    uint8_t category;
    bool expert_only;
    FrequencyHz hint_freq;
    TxZone zone;
};

constexpr const char* kRxTabs[] = { "Top", "Spec", "Voice", "Sens", "Net" };
constexpr const char* kTxTabs[] = { "Remotes", "Voice", "Beacons", "Expert" };

constexpr std::array<RxEntry, 22> kRxCatalog = {{
    // Tab 0: Top
    { "Smart Scan",    "Auto-peak & BG subtract", "PRO",  "@smart_scan",  0, false,   433'920'000 },
    { "Looking Glass", "Wide spectrum & peaks",   "SPEC", "lookingglass", 0, false,   433'920'000 },
    { "Audio Listen",  "FM, PMR, LPD, Aviation",  "RX",   "audio",        0, false,   100'000'000 },
    { "Planes ADS-B",  "1090MHz live aircraft",   "1090", "adsbrx",       0, false, 1'090'000'000 },
    { "All RX & SD",   "Full Mayhem RX grid",     "ALL",  "@all_rx",      0, false,   433'920'000 },
    // Tab 1: Spectrum
    { "Smart Scan",    "BG cal + 1-tap listen",   "PRO",  "@smart_scan",  1, false,   433'920'000 },
    { "Looking Glass", "Wide waterfall analyzer", "SPEC", "lookingglass", 1, false,   433'920'000 },
    { "Search Peak",   "Auto-find nearby signal", "FIND", "search",       1, false,   433'920'000 },
    { "Recon Scanner", "Frequency list scanner",  "SCAN", "recon",        1, false,   446'006'250 },
    { "Capture IQ",    "Record raw signal to SD", "REC",  "capture",      1, false,   433'920'000 },
    // Tab 2: Voice
    { "Audio (FM/AM)", "FM, Aviation, LPD/PMR",   "WFM",  "audio",        2, false,   100'000'000 },
    { "Walkie / PMR",  "446 MHz NFM channels",    "NFM",  "audio",        2, false,   446'006'250 },
    { "Analog TV",     "Video receiver (Pro)",    "TV",   "analogtv",     2, false,   470'000'000 },
    { "All Voice/RX",  "Open stock RX menu",      "ALL",  "@all_rx",      2, false,   145'000'000 },
    // Tab 3: Sensors
    { "Planes ADS-B",  "Altitude, speed, ICAO",   "1090", "adsbrx",       3, false, 1'090'000'000 },
    { "Ships AIS",     "162MHz marine vessels",   "162",  "aisrx",        3, false,   161'975'000 },
    { "Weather 433",   "Outdoor thermo sensors",  "433",  "weather",      3, false,   433'920'000 },
    { "SubGhzD",       "Keyfobs & car sensors",   "SUB",  "subghzd",      3, false,   433'920'000 },
    { "ProtoView",     "Auto-decode Sub-GHz",     "DEC",  "protoview",    3, true,    433'920'000 },
    // Tab 4: Net / Data
    { "Pagers POCSAG", "Text pager decoder",      "TXT",  "pocsag",       4, false,   152'000'000 },
    { "BLE Scanner",   "Bluetooth LE devices",    "BLE",  "blerx",        4, false, 2'440'000'000 },
    { "APRS Packet",   "144.8 MHz ham beacons",   "APRS", "aprsrx",       4, false,   144'800'000 },
}};

constexpr std::array<TxEntry, 14> kTxCatalog = {{
    // Tab 0: Remotes
    { "Replay Capture", "Send saved IQ from SD",   "SD",   "replay",     0, false,   433'920'000, TxZone::Green  },
    { "Flipper TX",     "Send .sub keyfob files",  "SUB",  "flippertx",  0, false,   433'920'000, TxZone::Green  },
    { "OOK Encoders",   "Standard 433/315 codes",  "OOK",  "ooktx",      0, false,   433'920'000, TxZone::Green  },
    { "All TX & SD",    "Full Mayhem TX grid",     "ALL",  "@all_tx",    0, false,   433'920'000, TxZone::Yellow },
    // Tab 1: Voice / FM
    { "Mic TX (Walkie)","Voice PTT transmission",  "PTT",  "microphone", 1, false,   446'006'250, TxZone::Green  },
    { "Soundboard",     "Play .WAV clips on air",  "WAV",  "soundboard", 1, false,   446'006'250, TxZone::Green  },
    { "FM RDS Text",    "FM radio station label",  "RDS",  "rdstx",      1, false,    88'500'000, TxZone::Yellow },
    { "All Voice TX",   "Open stock TX menu",      "ALL",  "@all_tx",    1, false,   446'006'250, TxZone::Yellow },
    // Tab 2: Beacons
    { "Morse Beacon",   "Safe CW learning TX",     "CW",   "morse_tx",   2, false,   433'920'000, TxZone::Green  },
    { "SSTV Picture",   "Send image over radio",   "IMG",  "sstvtx",     2, false,   433'920'000, TxZone::Green  },
    { "TouchTunes",     "433 MHz jukebox codes",   "433",  "touchtune",  2, false,   433'920'000, TxZone::Green  },
    // Tab 3: Expert TX
    { "BLE TX",         "2.4GHz BLE transmitter",  "EXP",  "bletx",      3, true,  2'440'000'000, TxZone::Yellow },
    { "SigGen",         "RF tone/sweep generator", "LAB",  "siggen",     3, true,    433'920'000, TxZone::Yellow },
    { "All Expert TX",  "Stock TX + SD .ppma",     "ALL",  "@all_tx",    3, true,    433'920'000, TxZone::Red    },
}};

struct AntPreset {
    const char* name;
    FrequencyHz freq_hz;
};

constexpr std::array<AntPreset, 8> kAntPresets = {{
    { "FM Radio (100 MHz)",    100'000'000 },
    { "Aviation (125 MHz)",    125'000'000 },
    { "Marine AIS (162 MHz)",  162'000'000 },
    { "Remotes (433.92 MHz)",  433'920'000 },
    { "PMR Walkie (446 MHz)",  446'050'000 },
    { "ISM Europe (868 MHz)",  868'300'000 },
    { "Planes ADS-B (1090)", 1'090'000'000 },
    { "WiFi / BLE (2.4 GHz)",2'440'000'000 },
}};

struct ScanBand {
    const char* name;
    uint64_t start;
    uint64_t span;
};

constexpr std::array<ScanBand, 9> kScanBands = {{
    { "433 ISM",  430'000'000ULL,  10'000'000ULL },
    { "5.8G FPV",5'725'000'000ULL,150'000'000ULL },
    { "PMR/LPD",  433'000'000ULL,  14'000'000ULL },
    { "868 ISM",  863'000'000ULL,   8'000'000ULL },
    { "FM Radio",  88'000'000ULL,  20'000'000ULL },
    { "Airband",  118'000'000ULL,  19'000'000ULL },
    { "2m Ham",   144'000'000ULL,   4'000'000ULL },
    { "ADS-B",  1'085'000'000ULL,  10'000'000ULL },
    { "2.4G ISM",2'400'000'000ULL, 80'000'000ULL },
}};

}  // namespace

// ============================================================================
// ProLauncherView (240x288 home screen)
// ============================================================================

ProLauncherView::ProLauncherView(NavigationView& nav)
    : nav_(nav),
      card_rx_({ 8, 26, 108, 56 }, "Receive", "All RX+Icons", AccentKind::Rx),
      card_tx_({ 124, 26, 108, 56 }, "Transmit", "All TX+Icons", AccentKind::Warn),
      card_scan_({ 8, 88, 108, 56 }, "Smart Scan", "Spec+0..MAX", AccentKind::Ok),
      card_tools_({ 124, 88, 108, 56 }, "Tools", "Ant & Games", AccentKind::Rx),
      card_system_({ 8, 150, 224, 40 }, "System & Theme", "Night/Day, Settings", AccentKind::Muted),
      card_mode_({ 8, 196, 224, 40 }, "Mode: Novice", "Safe TX Guard active", AccentKind::Ok),
      footer_(272, "Wheel/Arrows: Move | OK: Open") {
    load_state_from_sd();

    add_children({
        &card_rx_,
        &card_tx_,
        &card_scan_,
        &card_tools_,
        &card_system_,
        &card_mode_,
        &footer_,
    });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    card_rx_.on_encoder_cb     = enc;
    card_tx_.on_encoder_cb     = enc;
    card_scan_.on_encoder_cb   = enc;
    card_tools_.on_encoder_cb  = enc;
    card_system_.on_encoder_cb = enc;
    card_mode_.on_encoder_cb   = enc;

    card_rx_.on_select     = [this]() { nav_.push<ReceiversMenuView>(); };
    card_tx_.on_select     = [this]() { nav_.push<TransmittersMenuView>(); };
    card_scan_.on_select   = [this]() { nav_.push<ProSmartScanView>(); };
    card_tools_.on_select  = [this]() { nav_.push<ProToolsView>(); };
    card_system_.on_select = [this]() { nav_.push<ProSystemView>(); };
    card_mode_.on_select   = [this]() {
        state().expert_mode = !state().expert_mode;
        save_state_to_sd();
        refresh_labels();
    };

    refresh_labels();
}

void ProLauncherView::refresh_labels() {
    const bool exp = state().expert_mode;
    card_mode_.set_title(exp ? "Mode: EXPERT" : "Mode: Novice");
    card_mode_.set_subtitle(exp ? "All TX & tools unlocked" : "Safe TX Guard active");
    card_mode_.set_accent(exp ? AccentKind::Warn : AccentKind::Ok);
    set_dirty();
}

void ProLauncherView::focus() {
    refresh_labels();
    card_rx_.focus();
}

bool ProLauncherView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = { &card_rx_, &card_tx_, &card_scan_, &card_tools_, &card_system_, &card_mode_ };
    return cycle_focus_encoder(items, 6, delta);
}

void ProLauncherView::paint(Painter& p) {
    const auto& pal = palette();
    const Rect sr = screen_rect();
    const Coord y0 = sr.top();
    p.fill_rectangle(sr, pal.bg);

    p.fill_rectangle({ 0, y0, 240, 22 }, pal.card);
    draw_hline(p, 0, static_cast<Coord>(y0 + 21), 240, pal.accent_rx);
    p.draw_string({ 10, static_cast<Coord>(y0 + 3) }, { font::fixed_8x16, pal.card, pal.text_main }, "PRO LAUNCHER");
    p.draw_string({ 192, static_cast<Coord>(y0 + 7) }, { font::fixed_5x8, pal.card, pal.accent_rx },
                  state().expert_mode ? "EXPERT" : "NOVICE");

    char ant_line[40]{};
    std::snprintf(ant_line, sizeof(ant_line), "Kit: %s", antenna_name(state().active_antenna));
    p.draw_string({ 10, static_cast<Coord>(y0 + 242) }, { font::fixed_5x8, pal.bg, pal.text_muted }, ant_line);
    p.draw_string({ 10, static_cast<Coord>(y0 + 256) }, { font::fixed_5x8, pal.bg, pal.accent_rx },
                  "HackRF Pro 4MB | Saved on SD");
}

// ============================================================================
// ProRxMenuView (240x304)
// ============================================================================

ProRxMenuView::ProRxMenuView(NavigationView& nav)
    : nav_(nav),
      header_("Receive (RX)", 433'920'000, AccentKind::Rx),
      tabs_({ 6, 24, 228, 22 }, kRxTabs, 5, AccentKind::Rx),
      rows_{{
          ProCard({ 6,  52, 228, 44 }, "", "", AccentKind::Rx),
          ProCard({ 6, 100, 228, 44 }, "", "", AccentKind::Rx),
          ProCard({ 6, 148, 228, 44 }, "", "", AccentKind::Rx),
          ProCard({ 6, 196, 228, 44 }, "", "", AccentKind::Rx),
          ProCard({ 6, 244, 228, 44 }, "", "", AccentKind::Rx),
      }},
      footer_(288, "Wheel: Move | Push: Open | < Back"),
      category_(0) {
    add_children({ &header_, &tabs_, &footer_ });
    for (auto& r : rows_) add_child(&r);

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb = enc;
    tabs_.on_encoder_edge = enc;
    for (auto& r : rows_) r.on_encoder_cb = enc;

    header_.on_back = [this]() { nav_.pop(); };
    tabs_.on_change = [this](size_t idx) {
        category_ = idx;
        rebuild_list();
    };
    tabs_.on_select = [this]() {
        if (!rows_[0].hidden()) rows_[0].focus();
    };
    rebuild_list();
}

void ProRxMenuView::focus() {
    rebuild_list();
    if (!rows_[0].hidden()) rows_[0].focus();
    else tabs_.focus();
}

void ProRxMenuView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
}

bool ProRxMenuView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left && !tabs_.has_focus()) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProRxMenuView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &tabs_, &rows_[0], &rows_[1], &rows_[2], &rows_[3], &rows_[4]
    };
    return cycle_focus_encoder(items, 7, delta);
}

void ProRxMenuView::rebuild_list() {
    const bool exp = state().expert_mode;
    size_t row = 0;
    for (const auto& e : kRxCatalog) {
        if (e.category == category_ && (exp || !e.expert_only) && row < kVisibleRows) {
            rows_[row].hidden(false);
            rows_[row].set_title(e.title);
            rows_[row].set_subtitle(e.sub);
            rows_[row].set_badge(e.badge);
            const char* id = e.app_id;
            const FrequencyHz f = e.hint_freq;
            rows_[row].on_select = [this, id, f]() {
                header_.set_frequency(f);
                if (std::strcmp(id, "@smart_scan") == 0) {
                    nav_.push<ProSmartScanView>();
                } else if (std::strcmp(id, "@all_rx") == 0) {
                    nav_.push<ReceiversMenuView>();
                } else {
                    if (std::strcmp(id, "audio") == 0 && f > 0) {
                        portapack::receiver_model.set_target_frequency(f);
                        portapack::receiver_model.set_modulation(
                            (f >= 87'000'000 && f <= 108'000'000)
                                ? ReceiverModel::Mode::WidebandFMAudio
                                : ReceiverModel::Mode::NarrowbandFMAudio);
                    }
                    launch_by_id(nav_, id);
                }
            };
            ++row;
        }
    }
    for (; row < kVisibleRows; ++row) {
        rows_[row].hidden(true);
        rows_[row].on_select = nullptr;
    }
    set_dirty();
}

// ============================================================================
// ProTxMenuView (240x304)
// ============================================================================

ProTxMenuView::ProTxMenuView(NavigationView& nav)
    : nav_(nav),
      header_("Transmit (TX)", 433'920'000, AccentKind::Warn),
      tabs_({ 6, 24, 228, 22 }, kTxTabs, 4, AccentKind::Warn),
      rows_{{
          ProCard({ 6,  52, 228, 44 }, "", "", AccentKind::Warn),
          ProCard({ 6, 100, 228, 44 }, "", "", AccentKind::Warn),
          ProCard({ 6, 148, 228, 44 }, "", "", AccentKind::Warn),
          ProCard({ 6, 196, 228, 44 }, "", "", AccentKind::Warn),
          ProCard({ 6, 244, 228, 44 }, "", "", AccentKind::Warn),
      }},
      footer_(288, "TX Guard ON | Check antenna first"),
      category_(0) {
    add_children({ &header_, &tabs_, &footer_ });
    for (auto& r : rows_) add_child(&r);

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb = enc;
    tabs_.on_encoder_edge = enc;
    for (auto& r : rows_) r.on_encoder_cb = enc;

    header_.on_back = [this]() { nav_.pop(); };
    tabs_.on_change = [this](size_t idx) {
        category_ = idx;
        rebuild_list();
    };
    tabs_.on_select = [this]() {
        if (!rows_[0].hidden()) rows_[0].focus();
    };
    rebuild_list();
}

void ProTxMenuView::focus() {
    rebuild_list();
    if (!rows_[0].hidden()) rows_[0].focus();
    else tabs_.focus();
}

void ProTxMenuView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
}

bool ProTxMenuView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left && !tabs_.has_focus()) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProTxMenuView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &tabs_, &rows_[0], &rows_[1], &rows_[2], &rows_[3], &rows_[4]
    };
    return cycle_focus_encoder(items, 7, delta);
}

void ProTxMenuView::rebuild_list() {
    const bool exp = state().expert_mode;
    footer_.set_text(exp ? "EXPERT TX | Verify antenna first!" : "TX Guard ON | Check antenna first");
    size_t row = 0;
    for (const auto& e : kTxCatalog) {
        if (e.category == category_ && (exp || !e.expert_only) && row < kVisibleRows) {
            rows_[row].hidden(false);
            rows_[row].set_title(e.title);
            rows_[row].set_subtitle(e.sub);
            rows_[row].set_badge(e.badge);
            rows_[row].set_accent(e.zone == TxZone::Red ? AccentKind::Tx : AccentKind::Warn);

            const char* name = e.title;
            const char* id = e.app_id;
            const FrequencyHz f = e.hint_freq;
            const TxZone z = e.zone;
            rows_[row].on_select = [this, name, id, f, z]() {
                header_.set_frequency(f);
                if (state().expert_mode) {
                    if (std::strcmp(id, "@all_tx") == 0) nav_.push<TransmittersMenuView>();
                    else launch_by_id(nav_, id);
                } else {
                    nav_.push<ProTxPrepView>(name, id, f, z);
                }
            };
            ++row;
        }
    }
    if (row == 0) {
        rows_[0].hidden(false);
        rows_[0].set_title("Expert TX Locked");
        rows_[0].set_subtitle("Push to unlock Expert mode");
        rows_[0].set_badge("LOCK");
        rows_[0].set_accent(AccentKind::Muted);
        rows_[0].on_select = [this]() {
            state().expert_mode = true;
            save_state_to_sd();
            rebuild_list();
            rows_[0].focus();
        };
        row = 1;
    }
    for (; row < kVisibleRows; ++row) {
        rows_[row].hidden(true);
        rows_[row].on_select = nullptr;
    }
    set_dirty();
}

// ============================================================================
// ProTxPrepView (240x304)
// ============================================================================

ProTxPrepView::ProTxPrepView(NavigationView& nav,
                             const char* app_name,
                             const char* app_id,
                             FrequencyHz default_freq,
                             TxZone zone)
    : nav_(nav),
      app_name_(app_name),
      app_id_(app_id),
      freq_hz_(default_freq),
      zone_(zone),
      header_("TX Guard", default_freq, zone == TxZone::Red ? AccentKind::Tx : AccentKind::Warn),
      btn_launch_({ 8, 186, 224, 44 }, "Antenna OK -> Open", "Start with low power first", AccentKind::Ok),
      btn_cancel_({ 8, 236, 224, 42 }, "< Cancel", "Return to TX menu", AccentKind::Muted),
      footer_(288, "Never TX without antenna attached!") {
    add_children({ &header_, &btn_launch_, &btn_cancel_, &footer_ });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb     = enc;
    btn_launch_.on_encoder_cb = enc;
    btn_cancel_.on_encoder_cb = enc;

    header_.on_back = [this]() { nav_.pop(); };
    btn_cancel_.on_select = [this]() { nav_.pop(); };
    btn_launch_.on_select = [this]() {
        if (zone_ == TxZone::Red && !state().expert_mode) {
            footer_.set_text("Blocked in Novice! Switch to Expert.");
            return;
        }
        if (std::strcmp(app_id_, "@all_tx") == 0) {
            nav_.push<TransmittersMenuView>();
        } else {
            launch_by_id(nav_, app_id_);
        }
    };
}

void ProTxPrepView::focus() {
    btn_launch_.focus();
}

bool ProTxPrepView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProTxPrepView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = { &header_, &btn_launch_, &btn_cancel_ };
    return cycle_focus_encoder(items, 3, delta);
}

void ProTxPrepView::paint(Painter& p) {
    const auto& pal = palette();
    const Rect sr = screen_rect();
    const Coord y0 = sr.top();
    p.fill_rectangle(sr, pal.bg);

    const Color zcol = (zone_ == TxZone::Green) ? pal.accent_ok
                     : (zone_ == TxZone::Red ? pal.accent_tx : pal.accent_warn);
    draw_rounded_card(p, { 8, static_cast<Coord>(y0 + 28), 224, 148 }, pal.card, zcol);

    p.draw_string({ 16, static_cast<Coord>(y0 + 36) }, { font::fixed_8x16, pal.card, pal.text_main }, app_name_);

    char zone_buf[36]{};
    std::snprintf(zone_buf, sizeof(zone_buf), "Band status: %s", tx_zone_label(zone_));
    p.draw_string({ 16, static_cast<Coord>(y0 + 60) }, { font::fixed_5x8, pal.card, zcol }, zone_buf);

    char ant_adv[40]{};
    format_antenna_advice(freq_hz_, state().active_antenna, ant_adv, sizeof(ant_adv));
    p.draw_string({ 16, static_cast<Coord>(y0 + 80) }, { font::fixed_5x8, pal.card, pal.accent_rx }, ant_adv);

    p.draw_string({ 16, static_cast<Coord>(y0 + 104) }, { font::fixed_5x8, pal.card, pal.text_muted },
                  "1. Verify SMA antenna is tight");
    p.draw_string({ 16, static_cast<Coord>(y0 + 120) }, { font::fixed_5x8, pal.card, pal.text_muted },
                  "2. Start with AMP OFF, low TX VGA");
    p.draw_string({ 16, static_cast<Coord>(y0 + 136) }, { font::fixed_5x8, pal.card, pal.text_muted },
                  "3. Check local ISM/PMR frequency");
}

// ============================================================================
// ProToolsView (240x304) — Antennas, Games, Utilities, Transceivers, Files
// ============================================================================

ProToolsView::ProToolsView(NavigationView& nav)
    : nav_(nav),
      header_("Tools & Games", 0, AccentKind::Ok),
      card_antenna_({ 8,  28, 224, 46 }, "Antenna Guide", "10-70cm telescope scale", AccentKind::Ok),
      card_games_({ 8,  80, 224, 46 }, "Games (All)", "Snake, Tetris, Doom, SD", AccentKind::Rx),
      card_utils_({ 8, 132, 224, 46 }, "Utilities (All)", "Flash, FreqMan, Debug", AccentKind::Warn),
      card_trx_({ 8, 184, 224, 46 }, "Transceivers", "Mic, Chat, Morse Radio", AccentKind::Rx),
      card_files_({ 8, 236, 224, 46 }, "File Manager", "Browse microSD card", AccentKind::Muted),
      footer_(288, "Wheel: Move | Push: Open | < Back") {
    add_children({ &header_, &card_antenna_, &card_games_, &card_utils_, &card_trx_, &card_files_, &footer_ });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb       = enc;
    card_antenna_.on_encoder_cb = enc;
    card_games_.on_encoder_cb   = enc;
    card_utils_.on_encoder_cb   = enc;
    card_trx_.on_encoder_cb     = enc;
    card_files_.on_encoder_cb   = enc;

    header_.on_back         = [this]() { nav_.pop(); };
    card_antenna_.on_select = [this]() { nav_.push<ProAntennaView>(); };
    card_games_.on_select   = [this]() { nav_.push<GamesMenuView>(); };
    card_utils_.on_select   = [this]() { nav_.push<UtilitiesMenuView>(); };
    card_trx_.on_select     = [this]() { nav_.push<TransceiversMenuView>(); };
    card_files_.on_select   = [this]() { launch_by_id(nav_, "filemanager"); };
}

void ProToolsView::focus() {
    card_antenna_.focus();
}

void ProToolsView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
}

bool ProToolsView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProToolsView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &card_antenna_, &card_games_, &card_utils_, &card_trx_, &card_files_
    };
    return cycle_focus_encoder(items, 6, delta);
}

// ============================================================================
// ProAntennaView (240x304)
// ============================================================================

ProAntennaView::ProAntennaView(NavigationView& nav)
    : nav_(nav),
      header_("Antenna Guide", kAntPresets[3].freq_hz, AccentKind::Ok),
      card_kit_({ 8, 234, 224, 46 }, "My Antenna", antenna_name(state().active_antenna), AccentKind::Ok),
      footer_(288, "Wheel: Freq | Push: Kit | < Back"),
      preset_idx_(3) {
    add_children({ &header_, &card_kit_, &footer_ });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb   = enc;
    card_kit_.on_encoder_cb = enc;

    header_.on_back = [this]() { nav_.pop(); };
    card_kit_.on_select = [this]() {
        auto& a = state().active_antenna;
        a = static_cast<AntennaType>((static_cast<uint8_t>(a) + 1) % 4);
        save_state_to_sd();
        card_kit_.set_subtitle(antenna_name(a));
        set_dirty();
    };
}

void ProAntennaView::focus() {
    card_kit_.focus();
}

bool ProAntennaView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProAntennaView::on_encoder(const EncoderEvent delta) {
    if (delta > 0) preset_idx_ = (preset_idx_ + 1) % kAntPresets.size();
    else if (delta < 0) preset_idx_ = (preset_idx_ + kAntPresets.size() - 1) % kAntPresets.size();
    header_.set_frequency(kAntPresets[preset_idx_].freq_hz);
    set_dirty();
    return true;
}

void ProAntennaView::paint(Painter& p) {
    const auto& pal = palette();
    const Rect sr = screen_rect();
    const Coord y0 = sr.top();
    p.fill_rectangle(sr, pal.bg);

    const auto& pr = kAntPresets[preset_idx_];
    const uint32_t mm = quarter_wave_mm(pr.freq_hz);

    draw_rounded_card(p, { 8, static_cast<Coord>(y0 + 26), 224, 68 }, pal.card, pal.accent_rx);
    p.draw_string({ 16, static_cast<Coord>(y0 + 34) }, { font::fixed_5x8, pal.card, pal.text_muted }, pr.name);

    char len_str[28]{};
    std::snprintf(len_str, sizeof(len_str), "Ideal: %lu.%lu cm", mm / 10, mm % 10);
    p.draw_string({ 16, static_cast<Coord>(y0 + 48) }, { font::fixed_8x16, pal.card, pal.accent_rx }, len_str);

    char advice[40]{};
    format_antenna_advice(pr.freq_hz, state().active_antenna, advice, sizeof(advice));
    p.draw_string({ 16, static_cast<Coord>(y0 + 74) }, { font::fixed_5x8, pal.card, pal.accent_warn }, advice);

    draw_rounded_card(p, { 8, static_cast<Coord>(y0 + 102), 224, 122 }, pal.card, pal.border);
    p.draw_string({ 16, static_cast<Coord>(y0 + 112) }, { font::fixed_5x8, pal.card, pal.text_muted },
                  "Telescope scale (10..70 cm)");

    p.fill_rectangle({ 20, static_cast<Coord>(y0 + 154), 16, 22 }, pal.accent_warn);
    p.fill_rectangle({ 36, static_cast<Coord>(y0 + 159), 10, 12 }, pal.border);

    const uint32_t clamped = (mm > 700) ? 700 : ((mm < 30) ? 30 : mm);
    const Dim rod = static_cast<Dim>((clamped * 168) / 700);
    p.fill_rectangle({ 46, static_cast<Coord>(y0 + 162), 168, 6 }, pal.bg);
    p.fill_rectangle({ 46, static_cast<Coord>(y0 + 161), rod, 8 }, pal.accent_rx);
    p.fill_rectangle({ static_cast<Coord>(46 + rod - 2), static_cast<Coord>(y0 + 159), 5, 12 }, pal.text_main);

    p.draw_string({ 46, static_cast<Coord>(y0 + 186) },  { font::fixed_5x8, pal.card, pal.text_muted }, "0cm");
    p.draw_string({ 96, static_cast<Coord>(y0 + 186) },  { font::fixed_5x8, pal.card, pal.text_muted }, "25cm");
    p.draw_string({ 148, static_cast<Coord>(y0 + 186) }, { font::fixed_5x8, pal.card, pal.text_muted }, "50cm");
    p.draw_string({ 196, static_cast<Coord>(y0 + 186) }, { font::fixed_5x8, pal.card, pal.text_muted }, "70cm");
}

// ============================================================================
// ProSystemView (240x304)
// ============================================================================

ProSystemView::ProSystemView(NavigationView& nav)
    : nav_(nav),
      header_("System", 0, AccentKind::Muted),
      card_theme_({ 8, 28, 224, 46 }, "Theme", "", AccentKind::Rx),
      card_mode_({ 8, 80, 224, 46 }, "User Mode", "", AccentKind::Ok),
      card_region_({ 8, 132, 224, 46 }, "TX Region", "", AccentKind::Warn),
      card_classic_({ 8, 184, 224, 46 }, "Classic Mayhem", "Open stock home menu", AccentKind::Muted),
      card_settings_({ 8, 236, 224, 46 }, "Mayhem Settings", "Display, audio, SD", AccentKind::Muted),
      footer_(288, "Wheel: Move | Push: Toggle | < Back") {
    add_children({ &header_, &card_theme_, &card_mode_, &card_region_, &card_classic_, &card_settings_, &footer_ });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb        = enc;
    card_theme_.on_encoder_cb    = enc;
    card_mode_.on_encoder_cb     = enc;
    card_region_.on_encoder_cb   = enc;
    card_classic_.on_encoder_cb  = enc;
    card_settings_.on_encoder_cb = enc;

    header_.on_back = [this]() { nav_.pop(); };
    card_theme_.on_select = [this]() {
        toggle_theme();
        save_state_to_sd();
        refresh_labels();
    };
    card_mode_.on_select = [this]() {
        state().expert_mode = !state().expert_mode;
        save_state_to_sd();
        refresh_labels();
    };
    card_region_.on_select = [this]() {
        state().region = (state().region == RegionId::RU_EU) ? RegionId::US_FCC : RegionId::RU_EU;
        save_state_to_sd();
        refresh_labels();
    };
    card_classic_.on_select = [this]() { nav_.push<SystemMenuView>(); };
    card_settings_.on_select = [this]() { nav_.push<SettingsMenuView>(); };

    refresh_labels();
}

void ProSystemView::focus() {
    refresh_labels();
    card_theme_.focus();
}

void ProSystemView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
}

bool ProSystemView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        nav_.pop();
        return true;
    }
    return false;
}

bool ProSystemView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &card_theme_, &card_mode_, &card_region_, &card_classic_, &card_settings_
    };
    return cycle_focus_encoder(items, 6, delta);
}

void ProSystemView::refresh_labels() {
    card_theme_.set_subtitle(active_theme_id == ThemeId::NightRadar ? "Night Radar (Dark)" : "Street (Daylight)");
    card_mode_.set_subtitle(state().expert_mode ? "Expert (All apps unlocked)" : "Novice (TX Guard ON)");
    card_region_.set_subtitle(region_name(state().region));
    set_dirty();
}

// ============================================================================
// ProSpectrumPlot, ProPeakActionView & ProSmartScanView (240x304)
// ============================================================================

void ProSpectrumPlot::paint(Painter& p) {
    const auto& pal = palette();
    const Rect r = screen_rect();
    const Coord x0 = r.left();
    const Coord y0 = r.top();

    if (!frame_drawn_) {
        draw_rounded_card(p, r, pal.card, pal.border);
        draw_hline(p, static_cast<Coord>(x0 + 1), static_cast<Coord>(y0 + 57), 222, pal.border);
        draw_hline(p, static_cast<Coord>(x0 + 1), static_cast<Coord>(y0 + 99), 222, pal.border);
        p.fill_rectangle({ static_cast<Coord>(x0 + 1), static_cast<Coord>(y0 + 58), 222, 40 }, pal.bg);
        prev_h_.fill(0);
        prev_hold_h_.fill(0);
        prev_peak_bar_ = 0xFFFF;
        wf_row_ = 0;
        frame_drawn_ = true;
    }

    const Coord plot_top = static_cast<Coord>(y0 + 2);
    const uint8_t plot_h = 54;
    for (size_t i = 0; i < kBars; ++i) {
        const uint8_t h = static_cast<uint8_t>(std::clamp((static_cast<int>(bars_[i]) * plot_h) / 255, 0, static_cast<int>(plot_h)));
        const uint8_t hh = static_cast<uint8_t>(std::clamp((static_cast<int>(hold_[i]) * plot_h) / 255, 0, static_cast<int>(plot_h)));
        const uint8_t old_h = prev_h_[i];
        const uint8_t old_hh = prev_hold_h_[i];
        const bool is_peak = (i == peak_bar_);
        const bool was_peak = (i == prev_peak_bar_);
        const Coord col_x = static_cast<Coord>(x0 + 1 + i * 2);

        if (old_hh > 0 && old_hh != hh && old_hh > h) {
            p.fill_rectangle({ col_x, static_cast<Coord>(plot_top + plot_h - old_hh), 2, 1 }, pal.card);
        }

        if (is_peak != was_peak) {
            if (h < plot_h) {
                p.fill_rectangle({ col_x, plot_top, 2, static_cast<Dim>(plot_h - h) }, pal.card);
            }
            if (h > 0) {
                p.fill_rectangle({ col_x, static_cast<Coord>(plot_top + plot_h - h), 2, h },
                                 is_peak ? pal.accent_warn : pal.accent_rx);
            }
        } else if (h > old_h) {
            p.fill_rectangle({ col_x, static_cast<Coord>(plot_top + plot_h - h), 2, static_cast<Dim>(h - old_h) },
                             is_peak ? pal.accent_warn : pal.accent_rx);
        } else if (h < old_h) {
            p.fill_rectangle({ col_x, static_cast<Coord>(plot_top + plot_h - old_h), 2, static_cast<Dim>(old_h - h) },
                             pal.card);
        }

        if (hh > 0) {
            p.fill_rectangle({ col_x, static_cast<Coord>(plot_top + plot_h - hh), 2, 1 },
                             is_peak ? pal.accent_warn : pal.text_main);
        }

        prev_h_[i] = h;
        prev_hold_h_[i] = hh;
    }
    prev_peak_bar_ = peak_bar_;

    if (has_new_row_) {
        const Coord wy = static_cast<Coord>(y0 + 58 + wf_row_ * 2);
        for (size_t i = 0; i < 55; ++i) {
            const uint8_t v = std::max(bars_[i * 2], bars_[i * 2 + 1]);
            p.fill_rectangle({ static_cast<Coord>(x0 + 2 + i * 4), wy, 4, 2 }, kRadarWaterfallLUT[v]);
        }
        wf_row_ = static_cast<uint8_t>((wf_row_ + 1) % kWfRows);
        draw_hline(p, static_cast<Coord>(x0 + 2), static_cast<Coord>(y0 + 58 + wf_row_ * 2), 220, pal.accent_warn);
        has_new_row_ = false;
    }

    const uint32_t mhz = static_cast<uint32_t>(peak_freq_ / 1'000'000);
    const uint32_t khz = static_cast<uint32_t>((peak_freq_ % 1'000'000) / 1'000);
    char raw_freq[24]{};
    char pad_freq[24]{};
    std::snprintf(raw_freq, sizeof(raw_freq), "%lu.%03lu MHz", mhz, khz);
    std::snprintf(pad_freq, sizeof(pad_freq), "%-18s", raw_freq);
    p.draw_string({ static_cast<Coord>(x0 + 8), static_cast<Coord>(y0 + 102) },
                  { font::fixed_8x16, pal.card, pal.text_main }, pad_freq);

    const char* badge = clipping_ ? "CLIP!" : (paused_ ? "HOLD " : (bg_valid_ ? "BG-ON" : "LIVE "));
    const Color bcol = clipping_ ? pal.accent_tx : (paused_ ? pal.accent_warn : (bg_valid_ ? pal.accent_ok : pal.accent_rx));
    p.draw_string({ static_cast<Coord>(x0 + 188), static_cast<Coord>(y0 + 106) },
                  { font::fixed_5x8, pal.card, bcol }, badge);

    char raw_info[44]{};
    char pad_info[44]{};
    std::snprintf(raw_info, sizeof(raw_info), "%s +%ddB",
                  identify_signal_hint(peak_freq_),
                  static_cast<int>(peak_db_));
    std::snprintf(pad_info, sizeof(pad_info), "%-38s", raw_info);
    p.draw_string({ static_cast<Coord>(x0 + 8), static_cast<Coord>(y0 + 121) },
                  { font::fixed_5x8, pal.card, pal.accent_warn }, pad_info);
}

// ============================================================================
// ProPeakActionView — Burst Hit Log + Listen / Capture / Decode / Save
// ============================================================================

ProPeakActionView::ProPeakActionView(NavigationView& nav,
                                     const std::array<ScanHit, kMaxHits>& hits,
                                     size_t hit_count,
                                     FrequencyHz fallback_freq,
                                     size_t return_band_idx)
    : nav_(nav),
      hits_(hits),
      hit_count_(hit_count),
      selected_hit_(0),
      return_band_idx_(return_band_idx),
      header_("Peak Action", fallback_freq, AccentKind::Ok),
      card_hit_({ 8, 26, 224, 46 }, "", "", AccentKind::Warn),
      card_listen_({ 8, 78, 224, 46 }, "Listen (Audio)", "Auto WFM / NFM / AM", AccentKind::Ok),
      card_capture_({ 8, 130, 224, 46 }, "Capture IQ", "Record raw signal to SD", AccentKind::Rx),
      card_decode_({ 8, 182, 224, 46 }, "Decode Signal", "SubGhzD / ADS-B / FPV", AccentKind::Rx),
      card_save_({ 8, 234, 224, 46 }, "Save Bookmark", "Append to QUICK_HITS.TXT", AccentKind::Muted),
      footer_(288, "Wheel: Move | OK: Run | < Back") {
    if (hit_count_ == 0) {
        hits_[0] = { fallback_freq, 0 };
        hit_count_ = 1;
    }

    add_children({ &header_, &card_hit_, &card_listen_, &card_capture_, &card_decode_, &card_save_, &footer_ });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb       = enc;
    card_hit_.on_encoder_cb     = enc;
    card_listen_.on_encoder_cb  = enc;
    card_capture_.on_encoder_cb = enc;
    card_decode_.on_encoder_cb  = enc;
    card_save_.on_encoder_cb    = enc;

    header_.on_back = [this]() {
        NavigationView& nav = nav_;
        const size_t bidx = return_band_idx_;
        nav.replace<ProSmartScanView>(bidx);
    };

    card_hit_.on_select = [this]() {
        if (hit_count_ > 1) {
            selected_hit_ = (selected_hit_ + 1) % hit_count_;
            refresh_hit_ui();
        }
    };

    card_listen_.on_select = [this]() {
        NavigationView& nav = nav_;
        const FrequencyHz f = active_freq();
        if (f >= 5'000'000'000) {
            nav.pop();
            portapack::receiver_model.set_target_frequency(f);
            if (!ExternalItemsMenuLoader::run_external_app(nav, "analogtv")) {
                nav.display_modal("FPV TV", "analogtv.ppma missing on SD");
            }
            return;
        }
        portapack::receiver_model.set_target_frequency(f);
        auto settings = portapack::receiver_model.settings();
        settings.frequency_app_override = f;
        if (f >= 87'500'000 && f <= 108'000'000) {
            settings.mode = ReceiverModel::Mode::WidebandFMAudio;
            settings.frequency_step = 100'000;
        } else if (f >= 118'000'000 && f <= 137'000'000) {
            settings.mode = ReceiverModel::Mode::AMAudio;
            settings.frequency_step = 25'000;
        } else {
            settings.mode = ReceiverModel::Mode::NarrowbandFMAudio;
            settings.frequency_step = 25'000;
        }
        nav.replace<AnalogAudioView>(settings);
    };

    card_capture_.on_select = [this]() {
        NavigationView& nav = nav_;
        const FrequencyHz f = active_freq();
        portapack::receiver_model.set_target_frequency(f);
        auto settings = portapack::receiver_model.settings();
        settings.frequency_app_override = f;
        nav.replace<CaptureAppView>(settings);
    };

    card_decode_.on_select = [this]() {
        NavigationView& nav = nav_;
        const FrequencyHz f = active_freq();
        const char* app_id = "subghzd";
        if (f >= 5'000'000'000) app_id = "fpv_detect";
        else if (f >= 1'085'000'000 && f <= 1'095'000'000) app_id = "adsbrx";
        else if (f >= 2'400'000'000 && f <= 2'485'000'000) app_id = "blerx";
        portapack::receiver_model.set_target_frequency(f);
        nav.pop();
        launch_by_id(nav, app_id);
    };

    card_save_.on_select = [this]() {
        save_to_quick_hits();
    };

    refresh_hit_ui();
}

FrequencyHz ProPeakActionView::active_freq() const {
    return hits_[selected_hit_].freq;
}

void ProPeakActionView::refresh_hit_ui() {
    const auto& h = hits_[selected_hit_];
    header_.set_frequency(h.freq);

    const uint32_t mhz = static_cast<uint32_t>(h.freq / 1'000'000);
    const uint32_t khz = static_cast<uint32_t>((h.freq % 1'000'000) / 1'000);
    std::snprintf(hit_title_, sizeof(hit_title_), "%lu.%03lu MHz", mhz, khz);
    std::snprintf(hit_sub_, sizeof(hit_sub_), "%s | +%ddB (%u/%u)",
                  identify_signal_hint(h.freq),
                  static_cast<int>(h.delta_db),
                  static_cast<unsigned>(selected_hit_ + 1),
                  static_cast<unsigned>(hit_count_));

    card_hit_.set_title(hit_title_);
    card_hit_.set_subtitle(hit_sub_);
    card_hit_.set_badge(hit_count_ > 1 ? "NEXT" : "PEAK");

    if (h.freq >= 5'000'000'000) {
        card_listen_.set_title("Open FPV TV");
        card_listen_.set_subtitle("5.8G Analog Video RX");
        card_decode_.set_title("FPV Detect");
        card_decode_.set_subtitle("Lock & verify 5.8G drone");
    } else if (h.freq >= 1'085'000'000 && h.freq <= 1'095'000'000) {
        card_listen_.set_title("Listen (Audio)");
        card_listen_.set_subtitle("NFM / AM demodulator");
        card_decode_.set_title("Planes ADS-B");
        card_decode_.set_subtitle("1090 MHz aircraft map");
    } else {
        card_listen_.set_title("Listen (Audio)");
        card_listen_.set_subtitle("Auto WFM / NFM / AM");
        card_decode_.set_title("Decode SubGhzD");
        card_decode_.set_subtitle("Keyfobs, OOK, sensors");
    }

    card_save_.set_subtitle("Append to QUICK_HITS.TXT");
    card_save_.set_accent(AccentKind::Muted);
    set_dirty();
}

void ProPeakActionView::save_to_quick_hits() {
    const FrequencyHz f = active_freq();
    FreqmanDB freq_db;
    if (!freq_db.open(get_freqman_path("QUICK_HITS"), true)) {
        card_save_.set_subtitle("SD write error!");
        card_save_.set_accent(AccentKind::Tx);
        return;
    }

    freqman_entry entry{};
    entry.frequency_a = f;
    entry.frequency_b = 0;
    entry.type = freqman_type::Single;
    entry.modulation = freqman_invalid_index;
    entry.bandwidth = freqman_invalid_index;
    entry.step = freqman_invalid_index;
    entry.description = identify_signal_hint(f);

    if (freq_db.find_entry(entry) == freq_db.end()) {
        freq_db.append_entry(entry);
        card_save_.set_subtitle("Saved to QUICK_HITS!");
    } else {
        card_save_.set_subtitle("Already in QUICK_HITS");
    }
    card_save_.set_accent(AccentKind::Ok);
}

void ProPeakActionView::focus() {
    card_listen_.focus();
}

void ProPeakActionView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
}

bool ProPeakActionView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        NavigationView& nav = nav_;
        const size_t bidx = return_band_idx_;
        nav.replace<ProSmartScanView>(bidx);
        return true;
    }
    return false;
}

bool ProPeakActionView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &card_hit_, &card_listen_, &card_capture_, &card_decode_, &card_save_
    };
    return cycle_focus_encoder(items, 6, delta);
}

// ============================================================================
// ProSmartScanView (240x304)
// ============================================================================

ProSmartScanView::ProSmartScanView(NavigationView& nav, size_t initial_band_idx)
    : nav_(nav),
      header_("Smart Scan", 433'920'000, AccentKind::Rx),
      plot_(),
      btn_band_({ 8,   159, 72, 28 }, "Band",   "433 ISM", AccentKind::Rx),
      btn_bg_({ 84,   159, 72, 28 }, "BG Cal",  "Noise 0", AccentKind::Warn),
      btn_action_({ 160, 159, 72, 28 }, "Action", "Menu >",  AccentKind::Ok),
      bar_lna_({ 8, 191, 224, 28 }, "LNA Gain", 0, 40, 8, 32, "dB", AccentKind::Rx),
      bar_vga_({ 8, 223, 224, 28 }, "VGA Gain", 0, 62, 2, 32, "dB", AccentKind::Rx),
      btn_amp_({ 8,   255, 72, 28 }, "AMP",    "OFF",     AccentKind::Muted),
      btn_auto_({ 84,  255, 72, 28 }, "Auto",   "Gain",    AccentKind::Rx),
      btn_hold_({ 160, 255, 72, 28 }, "Hold",   "LIVE",    AccentKind::Warn),
      footer_(288, "Up/Dn: Bar | Wheel: 0..MAX | < Back"),
      band_idx_(initial_band_idx % kScanBands.size()) {
    add_children({
        &header_, &plot_,
        &btn_band_, &btn_bg_, &btn_action_,
        &bar_lna_, &bar_vga_,
        &btn_amp_, &btn_auto_, &btn_hold_,
        &footer_,
    });

    auto enc = [this](EncoderEvent d) { return on_encoder(d); };
    header_.on_encoder_cb     = enc;
    btn_band_.on_encoder_cb   = enc;
    btn_bg_.on_encoder_cb     = enc;
    btn_action_.on_encoder_cb = enc;
    btn_amp_.on_encoder_cb    = enc;
    btn_auto_.on_encoder_cb   = enc;
    btn_hold_.on_encoder_cb   = enc;

    header_.on_back = [this]() { nav_.pop(); };

    btn_band_.on_select = [this]() {
        band_idx_ = (band_idx_ + 1) % kScanBands.size();
        bg_valid_ = false;
        bg_capture_req_ = false;
        paused_ = false;
        btn_bg_.set_subtitle("Noise 0");
        btn_hold_.set_subtitle("LIVE");
        start_band();
    };

    btn_bg_.on_select = [this]() {
        if (bg_valid_) {
            bg_valid_ = false;
            btn_bg_.set_subtitle("Noise 0");
        } else {
            bg_capture_req_ = true;
            btn_bg_.set_subtitle("Cal...");
        }
        hold_pwr_.fill(0);
    };

    btn_action_.on_select = [this]() {
        auto hits_copy = hits_;
        const size_t count_copy = hit_count_;
        const FrequencyHz pf = peak_freq_;
        const size_t bidx = band_idx_;
        NavigationView& nav = nav_;
        nav.replace<ProPeakActionView>(hits_copy, count_copy, pf, bidx);
    };

    bar_lna_.on_change = [this](int32_t) { apply_rf_gain(); };
    bar_lna_.on_select = [this]() { bar_vga_.focus(); };

    bar_vga_.on_change = [this](int32_t) { apply_rf_gain(); };
    bar_vga_.on_select = [this]() { btn_amp_.focus(); };

    btn_amp_.on_select = [this]() {
        amp_on_ = !amp_on_;
        apply_rf_gain();
    };

    btn_auto_.on_select = [this]() {
        run_auto_gain();
    };

    btn_hold_.on_select = [this]() {
        paused_ = !paused_;
        if (paused_) {
            btn_hold_.set_subtitle("PAUSED");
            btn_hold_.set_accent(AccentKind::Ok);
        } else {
            hold_pwr_.fill(0);
            btn_hold_.set_subtitle("LIVE");
            btn_hold_.set_accent(AccentKind::Warn);
        }
        plot_.update_data(disp_pwr_, hold_pwr_, peak_bar_, peak_freq_, peak_delta_db_, bg_valid_, clipping_, paused_);
    };

    baseband::run_image(portapack::spi_flash::image_tag_wideband_spectrum);
    radio::set_fast_retune(true);
    portapack::receiver_model.set_squelch_level(0);
    apply_rf_gain();
    portapack::receiver_model.enable();
    start_band();
}

ProSmartScanView::~ProSmartScanView() {
    sweep_.stop();
    radio::set_fast_retune(false);
    portapack::receiver_model.set_sampling_rate(3'072'000);
    portapack::receiver_model.disable();
    baseband::shutdown();
}

void ProSmartScanView::apply_rf_gain() {
    portapack::receiver_model.set_lna(static_cast<int8_t>(bar_lna_.value()));
    portapack::receiver_model.set_vga(static_cast<int8_t>(bar_vga_.value()));
    portapack::receiver_model.set_rf_amp(amp_on_);
    btn_amp_.set_subtitle(amp_on_ ? "+14 dB" : "OFF");
    btn_amp_.set_accent(amp_on_ ? AccentKind::Warn : AccentKind::Muted);
}

void ProSmartScanView::run_auto_gain() {
    if (last_raw_max_ >= 242) {
        if (amp_on_) {
            amp_on_ = false;
        } else if (bar_vga_.value() >= 8) {
            bar_vga_.set_value(bar_vga_.value() - 8, false);
        } else if (bar_lna_.value() >= 8) {
            bar_lna_.set_value(bar_lna_.value() - 8, false);
        }
        apply_rf_gain();
        hold_pwr_.fill(0);
        btn_auto_.set_subtitle("Cut dB");
        btn_auto_.set_accent(AccentKind::Warn);
    } else if (last_raw_max_ < 95) {
        if (bar_lna_.value() < 32) {
            bar_lna_.set_value(bar_lna_.value() + 8, false);
        } else if (bar_vga_.value() < 44) {
            bar_vga_.set_value(bar_vga_.value() + 6, false);
        }
        apply_rf_gain();
        btn_auto_.set_subtitle("Boost");
        btn_auto_.set_accent(AccentKind::Ok);
    } else {
        btn_auto_.set_subtitle("OK");
        btn_auto_.set_accent(AccentKind::Ok);
    }
}

void ProSmartScanView::record_hit(FrequencyHz freq, int16_t delta_db) {
    for (size_t i = 0; i < hit_count_; ++i) {
        const FrequencyHz diff = (hits_[i].freq > freq) ? (hits_[i].freq - freq) : (freq - hits_[i].freq);
        if (diff <= 150'000) {
            if (delta_db > hits_[i].delta_db) {
                hits_[i].delta_db = delta_db;
                hits_[i].freq = freq;
            }
            return;
        }
    }
    const size_t shift = std::min(hit_count_, kMaxHits - 1);
    for (size_t i = shift; i > 0; --i) {
        hits_[i] = hits_[i - 1];
    }
    hits_[0] = { freq, delta_db };
    if (hit_count_ < kMaxHits) ++hit_count_;
}

void ProSmartScanView::focus() {
    btn_action_.focus();
}

bool ProSmartScanView::on_key(const KeyEvent key) {
    if (key == KeyEvent::Left) {
        nav_.pop();
        return true;
    }
    if (key == KeyEvent::Up || key == KeyEvent::Down) {
        Widget* const items[] = {
            &header_, &btn_band_, &btn_bg_, &btn_action_, &bar_lna_, &bar_vga_, &btn_amp_, &btn_auto_, &btn_hold_
        };
        return cycle_focus_encoder(items, 9, key == KeyEvent::Down ? 1 : -1);
    }
    return false;
}

bool ProSmartScanView::on_encoder(const EncoderEvent delta) {
    Widget* const items[] = {
        &header_, &btn_band_, &btn_bg_, &btn_action_, &bar_lna_, &bar_vga_, &btn_amp_, &btn_auto_, &btn_hold_
    };
    return cycle_focus_encoder(items, 9, delta);
}

void ProSmartScanView::start_band() {
    const auto& b = kScanBands[band_idx_];
    btn_band_.set_subtitle(b.name);
    peak_freq_ = static_cast<FrequencyHz>(b.start + b.span / 2);
    portapack::receiver_model.set_target_frequency(peak_freq_);
    header_.set_frequency(peak_freq_);
    disp_pwr_.fill(0);
    hold_pwr_.fill(0);
    hit_count_ = 0;
    plot_.reset_frame();

    spec_an::Sweep::Params params{};
    params.start = b.start;
    params.span = b.span;
    params.points = static_cast<uint16_t>(kBars);
    params.continuous = true;
    params.frame_paced = true;
    sweep_.start(params);
}

void ProSmartScanView::on_slice(const SpecAnSliceMessage& message) {
    const int16_t* pts = sweep_.accept(message);
    if (pts == nullptr) return;
    if (paused_) return;

    int best_val = -1000;
    uint16_t best_i = 0;
    uint8_t raw_max = 0;

    for (size_t i = 0; i < kBars; ++i) {
        const uint8_t p = sweep_.power(pts[i]);
        cur_pwr_[i] = p;
        if (p > raw_max) raw_max = p;
        const int val = bg_valid_ ? std::max(0, static_cast<int>(p) - static_cast<int>(bg_pwr_[i])) : static_cast<int>(p);
        const uint8_t uval = static_cast<uint8_t>(std::clamp(val, 0, 255));
        disp_pwr_[i] = uval;
        if (uval > hold_pwr_[i]) hold_pwr_[i] = uval;
        if (val > best_val) {
            best_val = val;
            best_i = static_cast<uint16_t>(i);
        }
    }

    if (bg_capture_req_ && sweep_.sweep_complete()) {
        bg_pwr_ = cur_pwr_;
        bg_valid_ = true;
        bg_capture_req_ = false;
        hold_pwr_.fill(0);
        btn_bg_.set_subtitle("BG ON");
    }

    if (sweep_.sweep_complete()) {
        last_raw_max_ = raw_max;
        clipping_ = (raw_max >= 246);
        peak_bar_ = best_i;
        peak_freq_ = static_cast<FrequencyHz>(sweep_.point_freq(best_i));
        peak_delta_db_ = static_cast<int16_t>(best_val / 5);

        if (peak_delta_db_ >= (bg_valid_ ? 8 : 22)) {
            record_hit(peak_freq_, peak_delta_db_);
        }

        const systime_t now = chTimeNow();
        if (now - last_draw_ >= 120) {
            last_draw_ = now;
            header_.set_frequency(peak_freq_);
            if (clipping_) {
                btn_auto_.set_subtitle("CLIP!");
                btn_auto_.set_accent(AccentKind::Tx);
            } else if (hit_count_ > 0) {
                btn_action_.set_subtitle("Hits >");
            }
            plot_.update_data(disp_pwr_, hold_pwr_, peak_bar_, peak_freq_, peak_delta_db_, bg_valid_, clipping_, paused_);
        }
    }
}

void ProSmartScanView::paint(Painter& p) {
    p.fill_rectangle(screen_rect(), palette().bg);
    plot_.reset_frame();
}

}  // namespace ui::pro

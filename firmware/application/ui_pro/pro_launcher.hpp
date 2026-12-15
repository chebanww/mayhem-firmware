#pragma once

#include "ui_navigation.hpp"
#include "pro_widgets.hpp"
#include "radio_state.hpp"
#include "spec_an_sweep.hpp"
#include "event_m0.hpp"
#include <array>

namespace ui::pro {

class ProLauncherView : public View {
public:
    explicit ProLauncherView(NavigationView& nav);
    ProLauncherView(const ProLauncherView&) = delete;
    ProLauncherView& operator=(const ProLauncherView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "PortaPack Pro"; }

private:
    NavigationView& nav_;
    ProCard card_rx_;
    ProCard card_tx_;
    ProCard card_scan_;
    ProCard card_tools_;
    ProCard card_system_;
    ProCard card_mode_;
    ProFooterHint footer_;

    void refresh_labels();
};

class ProRxMenuView : public View {
public:
    explicit ProRxMenuView(NavigationView& nav);
    ProRxMenuView(const ProRxMenuView&) = delete;
    ProRxMenuView& operator=(const ProRxMenuView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "Receive (RX)"; }

private:
    static constexpr size_t kVisibleRows = 5;
    NavigationView& nav_;
    ProSubBar header_;
    ProTabBar tabs_;
    std::array<ProCard, kVisibleRows> rows_;
    ProFooterHint footer_;
    size_t category_;

    void rebuild_list();
};

class ProTxMenuView : public View {
public:
    explicit ProTxMenuView(NavigationView& nav);
    ProTxMenuView(const ProTxMenuView&) = delete;
    ProTxMenuView& operator=(const ProTxMenuView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "Transmit (TX)"; }

private:
    static constexpr size_t kVisibleRows = 5;
    NavigationView& nav_;
    ProSubBar header_;
    ProTabBar tabs_;
    std::array<ProCard, kVisibleRows> rows_;
    ProFooterHint footer_;
    size_t category_;

    void rebuild_list();
};

class ProTxPrepView : public View {
public:
    ProTxPrepView(NavigationView& nav,
                  const char* app_name,
                  const char* app_id,
                  FrequencyHz default_freq,
                  TxZone zone);
    ProTxPrepView(const ProTxPrepView&) = delete;
    ProTxPrepView& operator=(const ProTxPrepView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "TX Guard"; }

private:
    NavigationView& nav_;
    const char* app_name_;
    const char* app_id_;
    FrequencyHz freq_hz_;
    TxZone zone_;
    ProSubBar header_;
    ProCard btn_launch_;
    ProCard btn_cancel_;
    ProFooterHint footer_;
};

class ProToolsView : public View {
public:
    explicit ProToolsView(NavigationView& nav);
    ProToolsView(const ProToolsView&) = delete;
    ProToolsView& operator=(const ProToolsView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "Tools & Games"; }

private:
    NavigationView& nav_;
    ProSubBar header_;
    ProCard card_antenna_;
    ProCard card_games_;
    ProCard card_utils_;
    ProCard card_trx_;
    ProCard card_files_;
    ProFooterHint footer_;
};

class ProAntennaView : public View {
public:
    explicit ProAntennaView(NavigationView& nav);
    ProAntennaView(const ProAntennaView&) = delete;
    ProAntennaView& operator=(const ProAntennaView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "Antenna Guide"; }

private:
    NavigationView& nav_;
    ProSubBar header_;
    ProCard card_kit_;
    ProFooterHint footer_;
    size_t preset_idx_;
};

class ProSystemView : public View {
public:
    explicit ProSystemView(NavigationView& nav);
    ProSystemView(const ProSystemView&) = delete;
    ProSystemView& operator=(const ProSystemView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "System"; }

private:
    NavigationView& nav_;
    ProSubBar header_;
    ProCard card_theme_;
    ProCard card_mode_;
    ProCard card_region_;
    ProCard card_classic_;
    ProCard card_settings_;
    ProFooterHint footer_;

    void refresh_labels();
};

// Flicker-free spectrum + rolling color waterfall + peak telemetry
class ProSpectrumPlot : public Widget {
public:
    static constexpr size_t kBars = 111;
    static constexpr size_t kWfRows = 20;

    ProSpectrumPlot() : Widget({ 8, 22, 224, 134 }) {}
    ProSpectrumPlot(const ProSpectrumPlot&) = delete;
    ProSpectrumPlot& operator=(const ProSpectrumPlot&) = delete;

    void update_data(const std::array<uint8_t, kBars>& bars,
                     uint16_t peak_bar,
                     FrequencyHz peak_freq,
                     int16_t peak_db,
                     bool bg_valid,
                     const char* band_name) {
        bars_ = bars;
        peak_bar_ = peak_bar;
        peak_freq_ = peak_freq;
        peak_db_ = peak_db;
        bg_valid_ = bg_valid;
        band_name_ = band_name;
        has_new_row_ = true;
        set_dirty();
    }

    void reset_frame() {
        frame_drawn_ = false;
        prev_h_.fill(0);
        prev_peak_bar_ = 0xFFFF;
        wf_row_ = 0;
        has_new_row_ = false;
        set_dirty();
    }

    void paint(Painter& p) override;

private:
    std::array<uint8_t, kBars> bars_{};
    std::array<uint8_t, kBars> prev_h_{};
    uint16_t peak_bar_{ 55 };
    uint16_t prev_peak_bar_{ 0xFFFF };
    FrequencyHz peak_freq_{ 433'920'000 };
    int16_t peak_db_{ 0 };
    bool bg_valid_{ false };
    const char* band_name_{ "433 ISM" };
    bool frame_drawn_{ false };
    bool has_new_row_{ false };
    uint8_t wf_row_{ 0 };
};

// Smart Spectrum Scanner with waterfall, BG subtraction & 0..MAX LNA/VGA bars
class ProSmartScanView : public View {
public:
    explicit ProSmartScanView(NavigationView& nav);
    ~ProSmartScanView();
    ProSmartScanView(const ProSmartScanView&) = delete;
    ProSmartScanView& operator=(const ProSmartScanView&) = delete;

    void focus() override;
    void paint(Painter& painter) override;
    bool on_key(const KeyEvent key) override;
    bool on_encoder(const EncoderEvent delta) override;
    std::string title() const override { return "Smart Scan"; }

private:
    static constexpr size_t kBars = ProSpectrumPlot::kBars;
    NavigationView& nav_;
    RxRadioState radio_state_{ ReceiverModel::Mode::SpectrumAnalysis };
    spec_an::Sweep sweep_{};

    ProSubBar header_;
    ProSpectrumPlot plot_;
    ProCard btn_band_;
    ProCard btn_bg_;
    ProCard btn_listen_;
    ProRangeBar bar_lna_;
    ProRangeBar bar_vga_;
    ProCard btn_amp_;
    ProFooterHint footer_;

    size_t band_idx_{ 0 };
    bool amp_on_{ false };
    bool bg_valid_{ false };
    bool bg_capture_req_{ false };
    std::array<uint8_t, kBars> cur_pwr_{};
    std::array<uint8_t, kBars> bg_pwr_{};
    std::array<uint8_t, kBars> disp_pwr_{};
    FrequencyHz peak_freq_{ 433'920'000 };
    int16_t peak_delta_db_{ 0 };
    uint16_t peak_bar_{ 55 };
    systime_t last_draw_{ 0 };

    void start_band();
    void apply_rf_gain();
    void on_slice(const SpecAnSliceMessage& message);

    MessageHandlerRegistration msg_captured_{
        Message::ID::SpecAnCaptured,
        [this](const Message* const p) {
            this->sweep_.on_captured(*reinterpret_cast<const SpecAnCapturedMessage*>(p));
        }
    };

    MessageHandlerRegistration msg_slice_{
        Message::ID::SpecAnSlice,
        [this](const Message* const p) {
            this->on_slice(*reinterpret_cast<const SpecAnSliceMessage*>(p));
        }
    };

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->sweep_.on_frame();
        }
    };
};

}  // namespace ui::pro

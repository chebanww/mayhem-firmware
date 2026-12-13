#pragma once

#include "ui_navigation.hpp"
#include "pro_widgets.hpp"
#include <array>

namespace ui::pro {

// Home launcher sized strictly for 240x288 (between SystemStatusView and InformationView)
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
    ProCard card_antenna_;
    ProCard card_system_;
    ProCard card_mode_;
    ProFooterHint footer_;

    void refresh_labels();
};

// Categorized RX menu (launches real internal apps & SD .ppma apps)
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

// Categorized TX menu with Novice TX Guard prep screen before real TX launch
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

// TX Guard checklist shown before opening a transmitter app in Novice mode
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

// Interactive Antenna Advisor with visual 10..70cm telescopic scale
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

// System & Settings screen (Theme, Novice/Expert, Region, Classic Mayhem fallback)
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

}  // namespace ui::pro

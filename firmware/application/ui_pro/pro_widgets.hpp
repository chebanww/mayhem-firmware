#pragma once

#include "ui_widget.hpp"
#include "ui_painter.hpp"
#include "ui_font_fixed_5x8.hpp"
#include "ui_font_fixed_8x16.hpp"
#include "pro_theme.hpp"
#include "pro_band_db.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string_view>

namespace ui::pro {

inline void draw_hline(Painter& p, Coord x, Coord y, Dim w, Color c) {
    if (w > 0) p.fill_rectangle({ x, y, w, 1 }, c);
}

inline void draw_vline(Painter& p, Coord x, Coord y, Dim h, Color c) {
    if (h > 0) p.fill_rectangle({ x, y, 1, h }, c);
}

inline void draw_rounded_card(Painter& p, Rect r, Color fill, Color border) {
    if (r.width() < 4 || r.height() < 4) return;
    const Coord x = r.left();
    const Coord y = r.top();
    const Dim w = r.width();
    const Dim h = r.height();
    p.fill_rectangle({ static_cast<Coord>(x + 1), static_cast<Coord>(y + 1),
                       static_cast<Dim>(w - 2), static_cast<Dim>(h - 2) }, fill);
    draw_hline(p, static_cast<Coord>(x + 1), y, static_cast<Dim>(w - 2), border);
    draw_hline(p, static_cast<Coord>(x + 1), static_cast<Coord>(y + h - 1), static_cast<Dim>(w - 2), border);
    draw_vline(p, x, static_cast<Coord>(y + 1), static_cast<Dim>(h - 2), border);
    draw_vline(p, static_cast<Coord>(x + w - 1), static_cast<Coord>(y + 1), static_cast<Dim>(h - 2), border);
}

inline bool cycle_focus_encoder(Widget* const* items, size_t count, EncoderEvent delta) {
    if (delta == 0 || count == 0) return false;
    int cur = -1;
    for (size_t i = 0; i < count; ++i) {
        if (items[i] != nullptr && !items[i]->hidden() && items[i]->has_focus()) {
            cur = static_cast<int>(i);
            break;
        }
    }
    const int step = (delta > 0) ? 1 : -1;
    if (cur < 0) {
        for (size_t i = 0; i < count; ++i) {
            if (items[i] != nullptr && !items[i]->hidden()) {
                items[i]->focus();
                return true;
            }
        }
        return false;
    }
    int idx = cur;
    for (size_t tries = 0; tries < count; ++tries) {
        idx = (idx + step + static_cast<int>(count)) % static_cast<int>(count);
        if (items[idx] != nullptr && !items[idx]->hidden()) {
            items[idx]->focus();
            return true;
        }
    }
    return false;
}

enum class AccentKind : uint8_t { Rx = 0, Ok = 1, Warn = 2, Tx = 3, Muted = 4 };

inline Color accent_color(AccentKind kind) {
    const auto& pal = palette();
    switch (kind) {
        case AccentKind::Rx:    return pal.accent_rx;
        case AccentKind::Ok:    return pal.accent_ok;
        case AccentKind::Warn:  return pal.accent_warn;
        case AccentKind::Tx:    return pal.accent_tx;
        case AccentKind::Muted: return pal.text_muted;
    }
    return pal.accent_rx;
}

class ProSubBar : public Widget {
public:
    std::function<void()> on_back{};
    std::function<bool(EncoderEvent)> on_encoder_cb{};

    ProSubBar(std::string_view label, FrequencyHz freq_hz = 0, AccentKind accent = AccentKind::Rx)
        : Widget({ 0, 0, 240, 20 }),
          label_(label),
          freq_hz_(freq_hz),
          accent_(accent) {
        set_focusable(true);
    }

    ProSubBar(const ProSubBar&) = delete;
    ProSubBar& operator=(const ProSubBar&) = delete;

    void set_frequency(FrequencyHz f) {
        if (freq_hz_ != f) {
            freq_hz_ = f;
            set_dirty();
        }
    }

    void paint(Painter& p) override {
        const auto& pal = palette();
        const Rect r = screen_rect();
        const Color acc = accent_color(accent_);
        p.fill_rectangle(r, pal.card);
        draw_hline(p, r.left(), static_cast<Coord>(r.bottom() - 1), r.width(), acc);

        const Color bbg = has_focus() ? acc : pal.bg;
        const Color bfg = has_focus() ? pal.bg : pal.text_main;
        p.fill_rectangle({ static_cast<Coord>(r.left() + 4), static_cast<Coord>(r.top() + 2), 42, 15 }, bbg);
        p.draw_string({ static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 5) },
                      { font::fixed_5x8, bbg, bfg }, "< Back");

        p.draw_string({ static_cast<Coord>(r.left() + 52), static_cast<Coord>(r.top() + 5) },
                      { font::fixed_5x8, pal.card, pal.text_main }, label_);

        if (freq_hz_ > 0) {
            char right[16]{};
            format_antenna_hint(freq_hz_, right, sizeof(right));
            const Coord rx = static_cast<Coord>(r.right() - static_cast<int>(std::strlen(right) * 5) - 6);
            p.draw_string({ rx, static_cast<Coord>(r.top() + 5) },
                          { font::fixed_5x8, pal.card, acc }, right);
        }
    }

    bool on_key(const KeyEvent key) override {
        if (key == KeyEvent::Select && on_back) {
            on_back();
            return true;
        }
        return false;
    }

    bool on_encoder(const EncoderEvent delta) override {
        if (on_encoder_cb) return on_encoder_cb(delta);
        return false;
    }

    bool on_touch(const TouchEvent event) override {
        if (event.type == TouchEvent::Type::Start) {
            if (event.point.x() <= 58) {
                focus();
                set_dirty();
                return true;
            }
            return false;
        }
        if (event.type == TouchEvent::Type::End && event.point.x() <= 58 && on_back) {
            on_back();
            return true;
        }
        return false;
    }

private:
    std::string_view label_;
    FrequencyHz freq_hz_;
    AccentKind accent_;
};

class ProCard : public Widget {
public:
    std::function<void()> on_select{};
    std::function<bool(EncoderEvent)> on_encoder_cb{};

    ProCard(Rect r, std::string_view title, std::string_view sub, AccentKind accent = AccentKind::Rx)
        : Widget(r),
          title_(title),
          sub_(sub),
          badge_{},
          accent_(accent) {
        set_focusable(true);
    }

    ProCard(const ProCard&) = delete;
    ProCard& operator=(const ProCard&) = delete;

    void set_title(std::string_view t)    { title_ = t; set_dirty(); }
    void set_subtitle(std::string_view s) { sub_ = s; set_dirty(); }
    void set_badge(std::string_view b)    { badge_ = b; set_dirty(); }
    void set_accent(AccentKind k)         { accent_ = k; set_dirty(); }

    void paint(Painter& p) override {
        const auto& pal = palette();
        const Rect r = screen_rect();
        const Color acc = accent_color(accent_);
        const bool foc = has_focus();
        const Color bg = foc ? pal.card_focus : pal.card;

        draw_rounded_card(p, r, bg, foc ? acc : pal.border);
        if (r.height() >= 18) {
            p.fill_rectangle({ static_cast<Coord>(r.left() + 3), static_cast<Coord>(r.top() + 5),
                               3, static_cast<Dim>(r.height() - 10) }, acc);
        }

        if (!sub_.empty() && r.height() < 34) {
            p.draw_string({ static_cast<Coord>(r.left() + 10), static_cast<Coord>(r.top() + 5) },
                          { font::fixed_5x8, bg, pal.text_main }, title_);
            p.draw_string({ static_cast<Coord>(r.left() + 10), static_cast<Coord>(r.top() + 16) },
                          { font::fixed_5x8, bg, acc }, sub_);
        } else {
            const Coord ty = static_cast<Coord>(
                sub_.empty() ? (r.top() + (r.height() - 16) / 2) : (r.top() + 5));
            p.draw_string({ static_cast<Coord>(r.left() + 11), ty },
                          { font::fixed_8x16, bg, pal.text_main }, title_);

            if (!sub_.empty() && r.height() >= 34) {
                p.draw_string({ static_cast<Coord>(r.left() + 11), static_cast<Coord>(r.top() + 24) },
                              { font::fixed_5x8, bg, pal.text_muted }, sub_);
            }
        }

        if (!badge_.empty()) {
            const Coord bx = static_cast<Coord>(r.right() - static_cast<int>(badge_.size() * 5) - 7);
            p.draw_string({ bx, static_cast<Coord>(r.top() + 8) },
                          { font::fixed_5x8, bg, acc }, badge_);
        }
    }

    bool on_key(const KeyEvent key) override {
        if (key == KeyEvent::Select && on_select) {
            on_select();
            return true;
        }
        return false;
    }

    bool on_encoder(const EncoderEvent delta) override {
        if (on_encoder_cb) return on_encoder_cb(delta);
        return false;
    }

    bool on_touch(const TouchEvent event) override {
        if (event.type == TouchEvent::Type::Start) {
            focus();
            set_dirty();
            return true;
        }
        if (event.type == TouchEvent::Type::End && on_select) {
            on_select();
            return true;
        }
        return false;
    }

private:
    std::string_view title_;
    std::string_view sub_;
    std::string_view badge_;
    AccentKind accent_;
};

class ProTabBar : public Widget {
public:
    static constexpr size_t kMaxTabs = 5;
    std::function<void(size_t)> on_change{};
    std::function<void()> on_select{};
    std::function<bool(EncoderEvent)> on_encoder_edge{};

    ProTabBar(Rect r, const char* const* labels, size_t count, AccentKind accent = AccentKind::Rx)
        : Widget(r),
          labels_{},
          count_(std::min(count, kMaxTabs)),
          active_(0),
          accent_(accent) {
        for (size_t i = 0; i < count_; ++i) labels_[i] = labels[i];
        set_focusable(true);
    }

    ProTabBar(const ProTabBar&) = delete;
    ProTabBar& operator=(const ProTabBar&) = delete;

    void set_active(size_t idx) {
        if (idx < count_ && idx != active_) {
            active_ = idx;
            set_dirty();
            if (on_change) on_change(active_);
        }
    }

    void paint(Painter& p) override {
        const auto& pal = palette();
        const Rect r = screen_rect();
        const Color acc = accent_color(accent_);
        p.fill_rectangle(r, pal.bg);
        if (count_ == 0) return;

        const int tw = r.width() / static_cast<int>(count_);
        for (size_t i = 0; i < count_; ++i) {
            const Rect tr = {
                static_cast<Coord>(r.left() + static_cast<int>(i) * tw + 1),
                static_cast<Coord>(r.top() + 1),
                static_cast<Dim>(tw - 2),
                static_cast<Dim>(r.height() - 2)
            };
            const bool act = (i == active_);
            const Color bg = act ? (has_focus() ? acc : pal.card_focus) : pal.card;
            const Color fg = (act && has_focus()) ? pal.bg : (act ? acc : pal.text_muted);
            draw_rounded_card(p, tr, bg, act ? acc : pal.border);

            const int len = static_cast<int>(std::strlen(labels_[i]));
            const Coord tx = static_cast<Coord>(tr.left() + (tr.width() - len * 5) / 2);
            const Coord ty = static_cast<Coord>(tr.top() + (tr.height() - 8) / 2);
            p.draw_string({ tx, ty }, { font::fixed_5x8, bg, fg }, labels_[i]);
        }
    }

    bool on_key(const KeyEvent key) override {
        if (key == KeyEvent::Left && active_ > 0) { set_active(active_ - 1); return true; }
        if (key == KeyEvent::Right && active_ + 1 < count_) { set_active(active_ + 1); return true; }
        if (key == KeyEvent::Select && on_select) { on_select(); return true; }
        return false;
    }

    bool on_encoder(const EncoderEvent delta) override {
        if (delta > 0 && active_ + 1 < count_) { set_active(active_ + 1); return true; }
        if (delta < 0 && active_ > 0) { set_active(active_ - 1); return true; }
        if (on_encoder_edge) return on_encoder_edge(delta);
        return false;
    }

    bool on_touch(const TouchEvent event) override {
        if (count_ == 0) return false;
        if (event.type == TouchEvent::Type::Start) {
            focus();
            const int tw = std::max(1, screen_rect().width() / static_cast<int>(count_));
            const int idx = std::clamp((event.point.x() - screen_rect().left()) / tw,
                                       0, static_cast<int>(count_ - 1));
            set_active(static_cast<size_t>(idx));
            set_dirty();
            return true;
        }
        if (event.type == TouchEvent::Type::End) {
            return true;
        }
        return false;
    }

private:
    const char* labels_[kMaxTabs];
    size_t count_;
    size_t active_;
    AccentKind accent_;
};

class ProFooterHint : public Widget {
public:
    ProFooterHint(Coord y_pos, std::string_view text)
        : Widget({ 0, y_pos, 240, 16 }),
          text_(text) {
    }

    void set_text(std::string_view text) {
        text_ = text;
        set_dirty();
    }

    void paint(Painter& p) override {
        const auto& pal = palette();
        const Rect r = screen_rect();
        p.fill_rectangle(r, pal.card);
        draw_hline(p, r.left(), r.top(), r.width(), pal.border);
        p.draw_string({ static_cast<Coord>(r.left() + 6), static_cast<Coord>(r.top() + 4) },
                      { font::fixed_5x8, pal.card, pal.text_muted }, text_);
    }

private:
    std::string_view text_;
};

class ProRangeBar : public Widget {
public:
    std::function<void(int32_t)> on_change{};
    std::function<void()> on_select{};

    ProRangeBar(Rect r,
                std::string_view label,
                int32_t min_val,
                int32_t max_val,
                int32_t step,
                int32_t initial_val,
                std::string_view unit,
                AccentKind accent = AccentKind::Rx)
        : Widget(r),
          label_(label),
          unit_(unit),
          min_(min_val),
          max_(max_val),
          step_(step > 0 ? step : 1),
          value_(std::clamp(initial_val, min_val, max_val)),
          accent_(accent) {
        set_focusable(true);
    }

    ProRangeBar(const ProRangeBar&) = delete;
    ProRangeBar& operator=(const ProRangeBar&) = delete;

    int32_t value() const { return value_; }

    void set_value(int32_t v, bool notify = true) {
        const int32_t clamped = std::clamp(v, min_, max_);
        if (clamped != value_) {
            value_ = clamped;
            set_dirty();
            if (notify && on_change) on_change(value_);
        }
    }

    void paint(Painter& p) override {
        const auto& pal = palette();
        const Rect r = screen_rect();
        const Color acc = accent_color(accent_);
        const bool foc = has_focus();
        const Color bg = foc ? pal.card_focus : pal.card;

        draw_rounded_card(p, r, bg, foc ? acc : pal.border);
        if (foc && r.height() >= 10) {
            p.fill_rectangle({ static_cast<Coord>(r.left() + 2), static_cast<Coord>(r.top() + 3),
                               3, static_cast<Dim>(r.height() - 6) }, acc);
        }

        char left_buf[24]{};
        std::snprintf(left_buf, sizeof(left_buf), "%s%.*s",
                      foc ? "> " : "",
                      static_cast<int>(std::min<size_t>(label_.size(), 18)),
                      label_.data());
        p.draw_string({ static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 3) },
                      { font::fixed_5x8, bg, foc ? pal.text_main : pal.text_muted }, left_buf);

        char val_buf[24]{};
        std::snprintf(val_buf, sizeof(val_buf), "%ld/%ld %.*s",
                      static_cast<long>(value_),
                      static_cast<long>(max_),
                      static_cast<int>(std::min<size_t>(unit_.size(), 6)),
                      unit_.data());
        const int vlen = static_cast<int>(std::strlen(val_buf));
        p.draw_string({ static_cast<Coord>(r.right() - vlen * 5 - 8), static_cast<Coord>(r.top() + 3) },
                      { font::fixed_5x8, bg, acc }, val_buf);

        const Coord tx = static_cast<Coord>(r.left() + 8);
        const Coord ty = static_cast<Coord>(r.top() + 14);
        const Dim tw = static_cast<Dim>(std::max<int>(8, r.width() - 16));
        const Dim th = 9;
        draw_rounded_card(p, { tx, ty, tw, th }, pal.bg, pal.border);

        const int32_t span = std::max<int32_t>(1, max_ - min_);
        const int inner_w = std::max<int>(0, static_cast<int>(tw) - 2);
        const int fill_w = static_cast<int>((static_cast<int64_t>(value_ - min_) * inner_w) / span);
        if (fill_w > 0) {
            p.fill_rectangle({ static_cast<Coord>(tx + 1), static_cast<Coord>(ty + 1),
                               static_cast<Dim>(fill_w), static_cast<Dim>(th - 2) }, acc);
        }
        if (foc) {
            const Coord knob_x = static_cast<Coord>(tx + 1 + std::clamp(fill_w - 1, 0, std::max(0, inner_w - 2)));
            p.fill_rectangle({ knob_x, static_cast<Coord>(ty + 1), 2, static_cast<Dim>(th - 2) }, pal.text_main);
        }
    }

    bool on_encoder(const EncoderEvent delta) override {
        if (delta == 0) return false;
        set_value(value_ + static_cast<int32_t>(delta) * step_, true);
        return true;
    }

    bool on_key(const KeyEvent key) override {
        if (key == KeyEvent::Select && on_select) {
            on_select();
            return true;
        }
        if (key == KeyEvent::Right) {
            set_value(value_ + step_, true);
            return true;
        }
        return false;
    }

    bool on_touch(const TouchEvent event) override {
        if (event.type == TouchEvent::Type::Start || event.type == TouchEvent::Type::Move) {
            focus();
            const Rect r = screen_rect();
            const int tx = r.left() + 8;
            const int tw = std::max<int>(1, r.width() - 16);
            const int rel = std::clamp(event.point.x() - tx, 0, tw);
            const int32_t span = max_ - min_;
            int32_t raw = min_ + static_cast<int32_t>((static_cast<int64_t>(span) * rel + tw / 2) / tw);
            if (step_ > 1) {
                raw = min_ + ((raw - min_ + step_ / 2) / step_) * step_;
            }
            set_value(raw, true);
            return true;
        }
        return event.type == TouchEvent::Type::End;
    }

private:
    std::string_view label_;
    std::string_view unit_;
    int32_t min_;
    int32_t max_;
    int32_t step_;
    int32_t value_;
    AccentKind accent_;
};

}  // namespace ui::pro

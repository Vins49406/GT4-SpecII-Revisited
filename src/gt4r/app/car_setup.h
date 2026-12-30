#pragma once

// Ours: the player's set-up of the car he has chosen (suspension, brakes, engine, a Hypercar's ERS), opened from the race's
// own menus and kept per car. Writes sim::rules::player_tune, which the next run's cars are made with.

#include "app/ui.h"
#include "gt4r/sim/player_tune.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace gt4r {

class CarSetup {
public:
    CarSetup() = default;
    CarSetup(const CarSetup&) = delete;
    CarSetup& operator=(const CarSetup&) = delete;
    ~CarSetup() { sim::rules::player_tune = {}; } // (no other race takes it)

    // Whether the set-up may be changed now (the race's menus are up, for a race that takes one).
    bool shown = false;

    bool open() const { return shown && open_; }
    // The menus under it take no input: it is open, or was closed by the touch still on the screen.
    bool holds_input() const { return open() || (closed_at_ != 0 && SDL_GetTicks() - closed_at_ < 350); }

    // The car's own values, as kept.
    template <class Config> void load(const Config& c, const std::string& car, const std::string& name) {
        car_ = car;
        hypercar_ = is_hypercar(car + " " + name);
        sim::rules::player_tune = {};
        if (hypercar_) sim::rules::player_tune[sim::rules::kErs] = 1; // (on until he turns it off)
        const std::string s = c.get("car_setup", car).value_or("");
        const char* p = s.c_str();
        for (int& v : sim::rules::player_tune) {
            if (!*p) break;
            char* end = nullptr;
            v = int(std::clamp(std::strtol(p, &end, 10), -2l, 4l));
            p = *end == ',' ? end + 1 : end;
        }
        if (!hypercar_) sim::rules::player_tune[sim::rules::kErs] = 0;
    }
    // Le Mans Hypercars and LMDh cars, by what their names say.
    static bool is_hypercar(std::string s) {
        for (char& c : s) c = c == '_' || c == '-' ? ' ' : char(std::tolower(static_cast<unsigned char>(c)));
        for (const char* word : {"hypercar", "lmdh", "lmh ", "porsche 963", "499p", "gr010", "v series.r", "m hybrid v8", "a424", "valkyrie", "peugeot 9x8", "sc63", "tipo 6"})
            if (s.find(word) != std::string::npos) return true;
        return false;
    }
    template <class Config> void save(Config& c) const {
        std::string s;
        for (const int v : sim::rules::player_tune) s += std::to_string(v) + ",";
        c.set("car_setup", car_, s);
    }

    enum class Press { None, Changed, Closed };
    // A finger or the mouse down.
    Press event(const SDL_Event& e) {
        float x = 0, y = 0;
        if (e.type == SDL_EVENT_FINGER_DOWN && e.tfinger.touchID != SDL_MOUSE_TOUCHID) x = e.tfinger.x, y = e.tfinger.y;
        else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which != SDL_TOUCH_MOUSEID) x = e.button.x, y = e.button.y;
        else return Press::None;
        if (!shown) return Press::None;
        if (!open_) {
            if (x >= button_x_ && x < button_x_ + 64 && y >= kButtonY && y < kButtonY + 26) open_ = true;
            return Press::None;
        }
        if (y >= kFootY && y < kFootY + 30) {
            if (x >= left_ + 40 && x < left_ + 200) {
                sim::rules::player_tune = {};
                if (hypercar_) sim::rules::player_tune[sim::rules::kErs] = 1;
                return Press::Changed;
            }
            if (x >= left_ + 300 && x < left_ + 460) {
                open_ = false, closed_at_ = SDL_GetTicks();
                return Press::Closed;
            }
            return Press::None;
        }
        const int column = x < left_ + 250 ? 0 : 1, row = int((y - kTop) / 30);
        const float at = x - (left_ + 250.0f * float(column));
        const int i = column * kColumn + row;
        if (y < kTop || row >= kColumn || i >= kRows) return Press::None;
        const int by = at >= 0 && at < 40 ? -1 : at >= 200 && at < 240 ? 1 : 0;
        if (!by) return Press::None;
        const Row& r = rows()[i];
        if (r.id == sim::rules::kErs && !hypercar_) return Press::None;
        int& v = sim::rules::player_tune[size_t(r.id)];
        v = std::clamp(v + by, r.low, r.high);
        return Press::Changed;
    }

    void draw(gt3r::Ui& ui) {
        if (!shown) return;
        const gt3r::Color dark{0, 0, 0, 180}, lit{200, 30, 30, 230}, white{255, 255, 255, 240};
        const auto box = [&](float x, float y, float w, float h, const char* label, gt3r::Color c) {
            ui.fill_round(x, y, w, h, 5, c);
            ui.text_center_in(x, w, y + h / 2 - 4, label, white);
        };
        button_x_ = ui.width() - 74;
        left_ = (ui.width() - 490) / 2;
        if (!open_) return box(button_x_, kButtonY, 64, 26, "SETUP", lit);
        ui.fill(0, 0, ui.width(), 480, gt3r::Color{0, 0, 0, 215});
        ui.text_center(26, "SETELAN MOBIL", white);
        for (int i = 0; i < kRows; ++i) {
            const Row& r = rows()[i];
            if (r.id == sim::rules::kErs && !hypercar_) continue;
            const float x = left_ + 250.0f * float(i / kColumn), y = kTop + 30.0f * float(i % kColumn);
            const int v = sim::rules::player_tune[size_t(r.id)];
            char text[64];
            if (r.words) std::snprintf(text, sizeof text, "%s: %s", r.name, r.words[v - r.low]);
            else std::snprintf(text, sizeof text, "%s: %+d", r.name, v);
            box(x, y, 40, 26, "-", dark);
            ui.text_center_in(x + 40, 160, y + 9, text, white);
            box(x + 200, y, 40, 26, "+", dark);
        }
        box(left_ + 40, kFootY, 160, 30, "STANDAR", dark);
        box(left_ + 300, kFootY, 160, 30, "SIMPAN", lit);
    }

private:
    struct Row {
        const char* name;
        int id, low, high;
        const char* const* words; // (none: a step from the car's own)
    };
    static constexpr int kRows = 18, kColumn = 9;
    static constexpr float kTop = 56, kFootY = 340, kButtonY = 8;
    static const Row* rows() {
        namespace r = sim::rules;
        static constexpr const char* kPads[] = {"Street", "Sport", "Race"};
        static constexpr const char* kMap[] = {"Hemat", "Standar", "Power"};
        static constexpr const char* kPedal[] = {"Halus", "Standar", "Tajam"};
        static constexpr const char* kFuel[] = {"Bawaan", "25%", "50%", "75%", "100%"};
        static constexpr const char* kAbs[] = {"Rendah", "Standar", "Tinggi"};
        static constexpr const char* kOnOff[] = {"Off", "On"};
        static const Row kList[kRows] = {
            {"Per depan", r::kSpringF, -2, 2, nullptr}, {"Per belakang", r::kSpringR, -2, 2, nullptr},
            {"Tinggi mobil", r::kRide, -2, 2, nullptr}, {"Redaman tekan", r::kBumpDamp, -2, 2, nullptr},
            {"Redaman balik", r::kRebound, -2, 2, nullptr}, {"ARB depan", r::kArbF, -2, 2, nullptr},
            {"ARB belakang", r::kArbR, -2, 2, nullptr}, {"Bump stop", r::kBumpStop, -2, 2, nullptr},
            {"Caster", r::kCaster, -2, 2, nullptr},
            {"ERS Hypercar", r::kErs, 0, 1, kOnOff}, {"Tekanan rem", r::kBrakePressure, -2, 2, nullptr},
            {"Kampas", r::kBrakePads, -1, 1, kPads}, {"Pendingin rem", r::kBrakeCooling, -2, 2, nullptr},
            {"Engine map", r::kEngineMap, -1, 1, kMap}, {"Throttle", r::kThrottle, -1, 1, kPedal},
            {"Bensin", r::kFuelLoad, 0, 4, kFuel}, {"Rasio setir", r::kSteering, -2, 2, nullptr},
            {"Level ABS", r::kAbsLevel, -1, 1, kAbs},
        };
        return kList;
    }
    std::string car_;
    bool open_ = false, hypercar_ = false;
    float left_ = 0, button_x_ = -100;
    Uint64 closed_at_ = 0;
};

} // namespace gt4r

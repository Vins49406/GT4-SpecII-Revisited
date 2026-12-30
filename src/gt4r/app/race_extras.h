#pragma once

// The race's own buttons on the screen: ABS on / off, the driving view's adjustment, a clean picture, a hybrid's boost;
// and a click when the player's car changes gear. Ours.

#include "app/ui.h"
#include "render/math3d.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace gt4r {

class RaceExtras {
public:
    // The view's adjustment: the lens (a factor), the eye moved (metres: right, up, forward), the look turned down (degrees).
    struct Pov {
        float fov = 1, side = 0, up = 0, forward = 0, pitch = 0;
    };
    enum class Press { None, Abs, Saved };

    Pov pov[2]; // [0] a chase view, [1] a place on the car
    float g_side = 0, g_long = 0; // the car's acceleration (g): to the right, forward
    bool clean = false, panel = false, boost = false;
    bool high = false, flash = false; // the lamps: high beam; the pass flash, while held
    int signal = 0;                   // the turn indicators: -1 left, 1 right
    bool editing = false;             // the buttons are being dragged to other places

    template <class Config> void load(const Config& c) {
        for (int b = 0; b < 2; ++b)
            for (int i = 0; i < kRows; ++i) {
                const std::string s = c.get("pov", key(b, i)).value_or("");
                if (!s.empty()) field(pov[b], i) = std::clamp(float(std::atof(s.c_str())), kLow[i], kHigh[i]);
            }
        moved_.clear();
        for (const int id : kMovable) {
            const std::string s = c.get("race_buttons", "b" + std::to_string(id)).value_or("");
            float x = 0, y = 0;
            if (std::sscanf(s.c_str(), "%f,%f", &x, &y) == 2) moved_[id] = {std::clamp(x, 0.0f, 1.0f), std::clamp(y, 0.0f, 1.0f)};
        }
    }
    template <class Config> void save(Config& c) const {
        for (int b = 0; b < 2; ++b)
            for (int i = 0; i < kRows; ++i) {
                char v[24];
                std::snprintf(v, sizeof v, "%.3f", double(field(const_cast<Pov&>(pov[b]), i)));
                c.set("pov", key(b, i), v);
            }
        for (const int id : kMovable) {
            const auto it = moved_.find(id);
            char v[32] = "";
            if (it != moved_.end()) std::snprintf(v, sizeof v, "%.4f,%.4f", double(it->second.x), double(it->second.y));
            c.set("race_buttons", "b" + std::to_string(id), v);
        }
    }

    static void apply(const Pov& p, gt3r::render::Vec3& eye, gt3r::render::Mat4& view, float& fov) {
        const gt3r::render::Vec3 right{view.at(0, 0), view.at(0, 1), view.at(0, 2)}, up{view.at(1, 0), view.at(1, 1), view.at(1, 2)},
            back{view.at(2, 0), view.at(2, 1), view.at(2, 2)};
        eye = eye + right * p.side + up * p.up - back * p.forward;
        view = gt3r::render::rotate_x(p.pitch * 0.0174533f) * gt3r::render::translate({-p.side, -p.up, p.forward}) * view;
        fov = std::clamp(fov * p.fov, 0.3f, 2.6f);
    }

    // Whether a finger at (x, y) is on one of these (`live`: the player drives).
    bool hit(float x, float y, bool live) const { return live && (editing || find(x, y) >= 0); }

    // A finger or the mouse down / up. `board`: the view adjusted is a place on the car.
    Press event(const SDL_Event& e, bool live, bool board) {
        if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
            if (e.tfinger.fingerID == boost_finger_) boost = false;
            if (e.tfinger.fingerID == flash_finger_) flash = false;
            return drop();
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.which != SDL_TOUCH_MOUSEID) {
            boost = flash = false;
            return drop();
        }
        if (drag_ >= 0 && e.type == SDL_EVENT_FINGER_MOTION) return drag(e.tfinger.x, e.tfinger.y);
        if (drag_ >= 0 && e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which != SDL_TOUCH_MOUSEID) return drag(e.motion.x, e.motion.y);
        float x = 0, y = 0;
        SDL_FingerID finger = 0;
        if (e.type == SDL_EVENT_FINGER_DOWN && e.tfinger.touchID != SDL_MOUSE_TOUCHID) x = e.tfinger.x, y = e.tfinger.y, finger = e.tfinger.fingerID;
        else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which != SDL_TOUCH_MOUSEID) x = e.button.x, y = e.button.y;
        else return Press::None;
        if (!live) return Press::None;
        const int id = find(x, y);
        if (id < 0) return Press::None;
        if (editing) {
            if (id == kDone) editing = false;
            else if (id == kDefaults) moved_.clear();
            else {
                for (const Box& b : boxes_)
                    if (b.id == id) grab_x_ = x - b.x, grab_y_ = y - b.y, drag_w_ = b.w;
                drag_ = id;
                return Press::None;
            }
            return Press::Saved;
        }
        if (id == kLamp) high = !high;
        if (id == kFlash) flash = true, flash_finger_ = finger;
        if (id == kLeft) signal = signal == -1 ? 0 : -1;
        if (id == kRight) signal = signal == 1 ? 0 : 1;
        if (id == kEdit) editing = true, panel = false, boost = flash = false;
        if (id == kLamp || id == kFlash || id == kLeft || id == kRight || id == kEdit) return Press::None;
        if (id == kAbs) return Press::Abs;
        if (id == kPov) panel = !panel;
        else if (id == kClean) clean = !clean, panel = false;
        else if (id == kBoost) boost = true, boost_finger_ = finger;
        else if (id == kClose) {
            panel = false;
            return Press::Saved;
        } else if (id == kReset) {
            pov[board] = {};
            return Press::Saved;
        } else {
            const int row = (id - kStep) / 2;
            float& v = field(pov[board], row);
            v = std::clamp(v + ((id - kStep) % 2 ? kBy[row] : -kBy[row]), kLow[row], kHigh[row]);
            return Press::Saved;
        }
        return Press::None;
    }

    // The car's velocity this frame and its axes: the acceleration on it.
    void motion(const gt3r::render::Vec3& velocity, const gt3r::render::Vec3& right, const gt3r::render::Vec3& forward) {
        const Uint64 now = SDL_GetTicks();
        const Uint64 ms = now - at_;
        if (at_ != 0 && ms < 50) return;
        if (at_ != 0 && ms < 500) {
            const float k = 1000.0f / (float(ms) * 9.81f);
            const float ax = (velocity.x - was_.x) * k, ay = (velocity.y - was_.y) * k, az = (velocity.z - was_.z) * k;
            const float side = ax * right.x + ay * right.y + az * right.z, ahead = ax * forward.x + ay * forward.y + az * forward.z;
            g_side += (std::clamp(side, -4.0f, 4.0f) - g_side) * 0.35f;
            g_long += (std::clamp(ahead, -4.0f, 4.0f) - g_long) * 0.35f;
        } else g_side = g_long = 0;
        at_ = now, was_ = velocity;
    }

    // The G-force meter: the dot is pushed as the driver is.
    void draw_g(gt3r::Ui& ui) const {
        const float x = ui.width() - 50, y = 240;
        ui.fill_round(x, y, 44, 44, 22, gt3r::Color{0, 0, 0, 150});
        ui.fill(x + 6, y + 22, 32, 1, gt3r::Color{255, 255, 255, 60});
        ui.fill(x + 22, y + 6, 1, 32, gt3r::Color{255, 255, 255, 60});
        const float dx = std::clamp(-g_side / 2, -1.0f, 1.0f) * 17, dy = std::clamp(g_long / 2, -1.0f, 1.0f) * 17;
        ui.fill_round(x + 19 + dx, y + 19 + dy, 6, 6, 3, gt3r::Color{255, 70, 50, 255});
        char v[16];
        std::snprintf(v, sizeof v, "%.1fG", double(std::sqrt(g_side * g_side + g_long * g_long)));
        ui.text_center_in(x, 44, y + 47, v, gt3r::Color{255, 255, 255, 235});
    }

    // Lays the buttons out for this frame and draws them.
    void draw(gt3r::Ui& ui, bool live, bool abs_on, bool hybrid, bool ers, float store, bool board) {
        boxes_.clear();
        screen_w_ = ui.width();
        if (!live) {
            boost = panel = flash = editing = false;
            drag_ = -1;
            return;
        }
        if (!hybrid) boost = false;
        const float x = ui.width() - 50;
        const gt3r::Color dark{0, 0, 0, 150}, lit{200, 30, 30, 210}, white{255, 255, 255, 235};
        const auto button = [&](int id, float bx, float by, float w, const char* label, bool on) {
            if (const auto it = moved_.find(id); it != moved_.end())
                bx = std::clamp(it->second.x * ui.width(), 0.0f, ui.width() - w), by = it->second.y * 480.0f;
            boxes_.push_back({id, bx, by, w, 24});
            ui.fill_round(bx, by, w, 24, 5, on ? lit : editing ? gt3r::Color{40, 90, 200, 220} : dark);
            ui.text_center_in(bx, w, by + 8, label, white);
        };
        if (clean && !editing) {
            const auto it = moved_.find(kClean);
            const float cx = it != moved_.end() ? it->second.x * ui.width() : x, cy = it != moved_.end() ? it->second.y * 480.0f : 176;
            boxes_.push_back({kClean, cx, cy, 44, 24}); // (unseen: a tap where it was brings the display back)
            return;
        }
        button(kAbs, x, 116, 44, abs_on ? "ABS" : "ABS OFF", !abs_on);
        button(kPov, x, 146, 44, "POV", panel);
        button(kClean, x, 176, 44, "CINE", false);
        button(kLamp, 8, 116, 52, high ? "JAUH" : "DEKAT", high);
        button(kFlash, 8, 146, 52, "FLASH", flash);
        const bool blink = (SDL_GetTicks() / 350) % 2 == 0;
        button(kLeft, 8, 176, 52, "< SEIN", signal == -1 && blink);
        button(kRight, 64, 176, 52, "SEIN >", signal == 1 && blink);
        if (hybrid || editing) {
            button(kBoost, x, 206, 44, ers ? "ERS" : "BOOST", boost);
            float bx = x, by = 232;
            if (const auto it = moved_.find(kBoost); it != moved_.end()) bx = it->second.x * ui.width(), by = it->second.y * 480.0f + 26;
            ui.fill(bx, by, 44, 4, dark);
            ui.fill(bx, by, 44 * std::clamp(store, 0.0f, 1.0f), 4, gt3r::Color{60, 220, 120, 230});
        }
        if (editing) {
            const float left = (ui.width() - 210) / 2;
            ui.text_center(196, "GESER TOMBOL KE TEMPAT BARU", white);
            button(kDefaults, left, 212, 100, "STANDAR", false);
            button(kDone, left + 110, 212, 100, "SELESAI", true);
            return;
        }
        if (!panel) return;
        const float left = (ui.width() - 210) / 2;
        static constexpr const char* kNames[kRows] = {"FOV", "Kiri / kanan", "Turun / naik", "Mundur / maju", "Tunduk"};
        ui.fill_round(left - 6, 54, 222, 218, 8, gt3r::Color{0, 0, 0, 170});
        for (int i = 0; i < kRows; ++i) {
            const float y = 60 + 30.0f * i;
            char v[48];
            std::snprintf(v, sizeof v, "%s %.2f", kNames[i], double(field(pov[board], i)));
            button(kStep + 2 * i, left, y, 34, "-", false);
            ui.text_center_in(left + 34, 142, y + 8, v, white);
            button(kStep + 2 * i + 1, left + 176, y, 34, "+", false);
        }
        button(kReset, left, 212, 100, "RESET", false);
        button(kClose, left + 110, 212, 100, "SIMPAN", false);
        button(kEdit, left, 242, 210, "PINDAH TOMBOL", false);
    }

private:
    static constexpr int kRows = 5, kAbs = 0, kPov = 1, kClean = 2, kBoost = 3, kReset = 4, kClose = 5, kStep = 40;
    static constexpr int kLamp = 6, kFlash = 7, kLeft = 8, kRight = 9, kEdit = 30, kDone = 31, kDefaults = 32;
    static constexpr int kMovable[] = {kAbs, kPov, kClean, kBoost, kLamp, kFlash, kLeft, kRight};
    static constexpr float kLow[kRows] = {0.6f, -0.8f, -0.5f, -2.0f, -20}, kHigh[kRows] = {1.6f, 0.8f, 1.0f, 2.0f, 20},
                           kBy[kRows] = {0.05f, 0.05f, 0.05f, 0.1f, 1};
    static float& field(Pov& p, int i) { return i == 0 ? p.fov : i == 1 ? p.side : i == 2 ? p.up : i == 3 ? p.forward : p.pitch; }
    static std::string key(int board, int i) {
        static constexpr const char* kKeys[kRows] = {"fov", "side", "up", "forward", "pitch"};
        return std::string(board ? "car_" : "chase_") + kKeys[i];
    }
    struct Box {
        int id;
        float x, y, w, h;
    };
    int find(float x, float y) const {
        for (const Box& b : boxes_)
            if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.id;
        return -1;
    }
    Press drag(float x, float y) {
        if (screen_w_ > 0)
            moved_[drag_] = {std::clamp(x - grab_x_, 0.0f, screen_w_ - drag_w_) / screen_w_, std::clamp(y - grab_y_, 0.0f, 454.0f) / 480.0f};
        return Press::None;
    }
    Press drop() {
        if (drag_ < 0) return Press::None;
        drag_ = -1;
        return Press::Saved;
    }
    std::vector<Box> boxes_;
    std::map<int, SDL_FPoint> moved_; // a button's place as fractions of the screen; absent: the usual one
    int drag_ = -1;
    float grab_x_ = 0, grab_y_ = 0, drag_w_ = 44, screen_w_ = 0;
    SDL_FingerID flash_finger_ = 0;
    SDL_FingerID boost_finger_ = 0;
    Uint64 at_ = 0;
    gt3r::render::Vec3 was_{};
};

} // namespace gt4r

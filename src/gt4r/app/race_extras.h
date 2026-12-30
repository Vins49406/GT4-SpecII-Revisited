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

    ~RaceExtras() {
        if (stream_) SDL_DestroyAudioStream(stream_);
    }

    template <class Config> void load(const Config& c) {
        for (int b = 0; b < 2; ++b)
            for (int i = 0; i < kRows; ++i) {
                const std::string s = c.get("pov", key(b, i)).value_or("");
                if (!s.empty()) field(pov[b], i) = std::clamp(float(std::atof(s.c_str())), kLow[i], kHigh[i]);
            }
    }
    template <class Config> void save(Config& c) const {
        for (int b = 0; b < 2; ++b)
            for (int i = 0; i < kRows; ++i) {
                char v[24];
                std::snprintf(v, sizeof v, "%.3f", double(field(const_cast<Pov&>(pov[b]), i)));
                c.set("pov", key(b, i), v);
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
    bool hit(float x, float y, bool live) const { return live && find(x, y) >= 0; }

    // A finger or the mouse down / up. `board`: the view adjusted is a place on the car.
    Press event(const SDL_Event& e, bool live, bool board) {
        if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
            if (e.tfinger.fingerID == boost_finger_) boost = false;
            return Press::None;
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.which != SDL_TOUCH_MOUSEID) boost = false;
        float x = 0, y = 0;
        SDL_FingerID finger = 0;
        if (e.type == SDL_EVENT_FINGER_DOWN && e.tfinger.touchID != SDL_MOUSE_TOUCHID) x = e.tfinger.x, y = e.tfinger.y, finger = e.tfinger.fingerID;
        else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which != SDL_TOUCH_MOUSEID) x = e.button.x, y = e.button.y;
        else return Press::None;
        if (!live) return Press::None;
        const int id = find(x, y);
        if (id < 0) return Press::None;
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
    void draw(gt3r::Ui& ui, bool live, bool abs_on, bool hybrid, float store, bool board) {
        boxes_.clear();
        if (!live) {
            boost = panel = false;
            return;
        }
        if (!hybrid) boost = false;
        const float x = ui.width() - 50;
        const gt3r::Color dark{0, 0, 0, 150}, lit{200, 30, 30, 210}, white{255, 255, 255, 235};
        const auto button = [&](int id, float bx, float by, float w, const char* label, bool on) {
            boxes_.push_back({id, bx, by, w, 24});
            ui.fill_round(bx, by, w, 24, 5, on ? lit : dark);
            ui.text_center_in(bx, w, by + 8, label, white);
        };
        if (clean) {
            boxes_.push_back({kClean, x, 176, 44, 24}); // (unseen: a tap where it was brings the display back)
            return;
        }
        button(kAbs, x, 116, 44, abs_on ? "ABS" : "ABS OFF", !abs_on);
        button(kPov, x, 146, 44, "POV", panel);
        button(kClean, x, 176, 44, "CINE", false);
        if (hybrid) {
            button(kBoost, x, 206, 44, "BOOST", boost);
            ui.fill(x, 232, 44, 4, dark);
            ui.fill(x, 232, 44 * std::clamp(store, 0.0f, 1.0f), 4, gt3r::Color{60, 220, 120, 230});
        }
        if (!panel) return;
        const float left = (ui.width() - 210) / 2;
        static constexpr const char* kNames[kRows] = {"FOV", "Kiri / kanan", "Turun / naik", "Mundur / maju", "Tunduk"};
        ui.fill_round(left - 6, 54, 222, 188, 8, gt3r::Color{0, 0, 0, 170});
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
    }

    // The player's gear this frame (-1 reverse, 0 neutral): a click as another is taken.
    // The car's own gear changes (.wav files; an empty or unreadable one leaves the knock).
    void shift_files(const std::string& up, const std::string& down) {
        if (up == shift_path_[0] && down == shift_path_[1]) return;
        shift_path_[0] = up, shift_path_[1] = down;
        for (size_t i = 0; i < 2; ++i) shift_[i] = load_wav(shift_path_[i].empty() ? shift_path_[1 - i] : shift_path_[i]);
    }

    void gear(int g, float volume) {
        if (g == 0) return;
        const int was = gear_;
        gear_ = g;
        if (was == 0 || was == g || volume <= 0) return;
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
        if (!stream_) {
            stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (!stream_) return;
            SDL_ResumeAudioStreamDevice(stream_);
        }
        if (const std::vector<float>& own = shift_[g > was ? 0 : 1]; !own.empty()) {
            std::vector<float> out = own;
            for (float& v : out) v *= std::min(volume, 1.0f);
            SDL_ClearAudioStream(stream_);
            SDL_PutAudioStreamData(stream_, out.data(), int(out.size() * sizeof(float)));
            return;
        }
        // A lever's knock: a short hiss over a low thump, the downshift's lower.
        std::array<float, 4800> pcm{};
        const float pitch = g > was ? 190.0f : 130.0f;
        u32 seed = 0x1234567;
        for (size_t i = 0; i < pcm.size(); ++i) {
            const float t = float(i) / 48000.0f;
            seed = seed * 1664525u + 1013904223u;
            const float noise = float(seed >> 16) / 32768.0f - 1.0f;
            pcm[i] = volume * (0.35f * noise * std::exp(-t * 220) + 0.55f * std::sin(6.2831853f * pitch * t) * std::exp(-t * 55));
        }
        SDL_ClearAudioStream(stream_);
        SDL_PutAudioStreamData(stream_, pcm.data(), int(sizeof pcm));
    }
    void forget_gear() { gear_ = 0; }

private:
    static constexpr int kRows = 5, kAbs = 0, kPov = 1, kClean = 2, kBoost = 3, kReset = 4, kClose = 5, kStep = 10;
    static constexpr float kLow[kRows] = {0.6f, -0.8f, -0.5f, -2.0f, -20}, kHigh[kRows] = {1.6f, 0.8f, 1.0f, 2.0f, 20},
                           kBy[kRows] = {0.05f, 0.05f, 0.05f, 0.1f, 1};
    // A .wav as the stream plays it (mono, 48 kHz floats), at most 3 s of it.
    static std::vector<float> load_wav(const std::string& path) {
        std::vector<float> out;
        SDL_AudioSpec from{};
        Uint8* data = nullptr;
        Uint32 size = 0;
        if (path.empty() || !SDL_LoadWAV(path.c_str(), &from, &data, &size)) return out;
        const SDL_AudioSpec to{SDL_AUDIO_F32, 1, 48000};
        Uint8* made = nullptr;
        int length = 0;
        if (SDL_ConvertAudioSamples(&from, data, int(size), &to, &made, &length)) {
            const float* f = reinterpret_cast<const float*>(made);
            out.assign(f, f + std::min<size_t>(size_t(length) / sizeof(float), 3 * 48000));
            SDL_free(made);
        }
        SDL_free(data);
        return out;
    }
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
    std::vector<Box> boxes_;
    SDL_FingerID boost_finger_ = 0;
    SDL_AudioStream* stream_ = nullptr;
    int gear_ = 0;
    std::string shift_path_[2];
    std::vector<float> shift_[2];
    Uint64 at_ = 0;
    gt3r::render::Vec3 was_{};
};

} // namespace gt4r

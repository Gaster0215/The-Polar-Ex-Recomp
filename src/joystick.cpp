// Adds what the engine's gamepad support leaves out:
//   * the left analog stick moves the character on standard gamepads
//     (their buttons and D-pad are already handled by the engine);
//   * generic joysticks and arcade sticks that SDL has no gamepad mapping
//     for, using the first two axes, the first hat and numbered buttons.
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include "joystick.h"

namespace {

enum Key { kA, kB, kSelect, kStart, kRight, kLeft, kUp, kDown, kR, kL };
constexpr int kDeadzone = 12000;  // out of 32767

struct Device {
    SDL_JoystickID id;
    SDL_GameController* pad;  // null for a generic joystick
    SDL_Joystick* stick;
    std::uint32_t last_buttons;
};
std::vector<Device> g_devices;

// Button numbers for generic joysticks, -1 = unbound. Editable in joystick.ini.
int g_button[10] = {0, 1, 6, 7, -1, -1, -1, -1, 5, 4};

void load_config() {
    std::FILE* f = std::fopen("joystick.ini", "r");
    if (!f) return;
    static const struct { const char* name; int key; } names[] = {
        {"a", kA}, {"b", kB}, {"select", kSelect}, {"start", kStart}, {"r", kR}, {"l", kL}};
    char line[128], name[32];
    int number;
    while (std::fgets(line, sizeof line, f)) {
        if (std::sscanf(line, " %31[a-z] = %d", name, &number) != 2) continue;
        for (const auto& n : names)
            if (!std::strcmp(n.name, name)) g_button[n.key] = number;
    }
    std::fclose(f);
}

// Opens newly plugged devices and drops unplugged ones.
void refresh() {
    for (std::size_t i = 0; i < g_devices.size();) {
        if (SDL_JoystickGetAttached(g_devices[i].stick)) { ++i; continue; }
        if (g_devices[i].pad) SDL_GameControllerClose(g_devices[i].pad);
        else SDL_JoystickClose(g_devices[i].stick);
        g_devices.erase(g_devices.begin() + i);
    }
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        bool known = false;
        for (const auto& d : g_devices) known |= d.id == id;
        if (known) continue;
        Device d{id, nullptr, nullptr, 0};
        if (SDL_IsGameController(i)) {
            d.pad = SDL_GameControllerOpen(i);
            if (d.pad) d.stick = SDL_GameControllerGetJoystick(d.pad);
        } else {
            d.stick = SDL_JoystickOpen(i);
        }
        if (!d.stick) continue;
        std::fprintf(stderr, "joystick: %s (%s)\n", SDL_JoystickName(d.stick),
                     d.pad ? "gamepad" : "generic");
        g_devices.push_back(d);
    }
}

void axes(int x, int y, unsigned& held) {
    if (x > kDeadzone) held |= 1u << kRight;
    if (x < -kDeadzone) held |= 1u << kLeft;
    if (y > kDeadzone) held |= 1u << kDown;
    if (y < -kDeadzone) held |= 1u << kUp;
}

}  // namespace

std::uint16_t polar_joystick_keys() {
    if (!SDL_WasInit(SDL_INIT_JOYSTICK)) return 0x3FF;
    static bool configured = false;
    if (!configured) { load_config(); configured = true; }
    refresh();

    unsigned held = 0;
    for (auto& d : g_devices) {
        if (d.pad) {
            axes(SDL_GameControllerGetAxis(d.pad, SDL_CONTROLLER_AXIS_LEFTX),
                 SDL_GameControllerGetAxis(d.pad, SDL_CONTROLLER_AXIS_LEFTY), held);
            continue;
        }
        if (SDL_JoystickNumAxes(d.stick) >= 2)
            axes(SDL_JoystickGetAxis(d.stick, 0), SDL_JoystickGetAxis(d.stick, 1), held);
        if (SDL_JoystickNumHats(d.stick) >= 1) {
            const Uint8 hat = SDL_JoystickGetHat(d.stick, 0);
            if (hat & SDL_HAT_RIGHT) held |= 1u << kRight;
            if (hat & SDL_HAT_LEFT) held |= 1u << kLeft;
            if (hat & SDL_HAT_UP) held |= 1u << kUp;
            if (hat & SDL_HAT_DOWN) held |= 1u << kDown;
        }
        std::uint32_t buttons = 0;
        for (int b = 0; b < SDL_JoystickNumButtons(d.stick) && b < 32; ++b)
            if (SDL_JoystickGetButton(d.stick, b)) buttons |= 1u << b;
        // Print presses so the numbers for joystick.ini can be found.
        for (int b = 0; b < 32; ++b)
            if ((buttons & ~d.last_buttons) >> b & 1)
                std::fprintf(stderr, "joystick: button %d\n", b);
        d.last_buttons = buttons;
        for (int key = 0; key < 10; ++key)
            if (g_button[key] >= 0 && g_button[key] < 32 && (buttons >> g_button[key] & 1))
                held |= 1u << key;
    }
    // Opposite directions at once would confuse the game.
    if ((held >> kLeft & 1) && (held >> kRight & 1)) held &= ~((1u << kLeft) | (1u << kRight));
    if ((held >> kUp & 1) && (held >> kDown & 1)) held &= ~((1u << kUp) | (1u << kDown));
    return static_cast<std::uint16_t>(0x3FF & ~held);
}

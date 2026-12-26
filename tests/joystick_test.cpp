#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include "joystick.h"
static int fails;
static void expect(const char* what, unsigned held) {
    SDL_JoystickUpdate();
    const unsigned got = 0x3FF & ~polar_joystick_keys();
    std::printf("%-28s %s (got %03x want %03x)\n", what, got == held ? "ok" : "FAIL", got, held);
    fails += got != held;
}
int main() {
    if (SDL_Init(SDL_INIT_GAMECONTROLLER)) { std::puts(SDL_GetError()); return 2; }
    expect("nothing connected", 0);
    int g = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 2, 12, 1);
    SDL_Joystick* j = SDL_JoystickOpen(g);
    expect("generic idle", 0);
    SDL_JoystickSetVirtualAxis(j, 0, 30000); expect("generic stick right", 1 << 4);
    SDL_JoystickSetVirtualAxis(j, 0, 5000); expect("inside deadzone", 0);
    SDL_JoystickSetVirtualAxis(j, 1, -30000); expect("generic stick up", 1 << 6);
    SDL_JoystickSetVirtualAxis(j, 1, 0);
    SDL_JoystickSetVirtualHat(j, 0, SDL_HAT_LEFTDOWN); expect("generic hat", (1 << 5) | (1 << 7));
    SDL_JoystickSetVirtualHat(j, 0, 0);
    SDL_JoystickSetVirtualButton(j, 0, 1); expect("button 0 = A", 1);
    SDL_JoystickSetVirtualButton(j, 0, 0);
    SDL_JoystickSetVirtualButton(j, 7, 1); expect("button 7 = Start", 1 << 3);
    SDL_JoystickSetVirtualButton(j, 7, 0);
    for (int i = 0; i < SDL_NumJoysticks(); ++i) SDL_JoystickDetachVirtual(i);
    expect("unplugged", 0);
    int p = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 15, 0);
    std::printf("virtual pad recognised: %d\n", SDL_IsGameController(p));
    SDL_Joystick* q = SDL_JoystickOpen(p);
    SDL_JoystickSetVirtualAxis(q, 0, -30000); expect("gamepad left stick", 1 << 5);
    SDL_Quit();
    return fails != 0;
}

#include "runtime.h"
#include "joystick.h"
#include "widescreen.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {
namespace fs = std::filesystem;

// Folder holding the executable, so the game can be started from anywhere.
fs::path exe_dir(const char* argv0) {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n && n < MAX_PATH) return fs::path(buf).parent_path();
#endif
    return fs::absolute(argv0).parent_path();
}

bool has(int argc, char** argv, const char* flag) {
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], flag)) return true;
    return false;
}
}  // namespace

int main(int argc, char** argv) {
    gbarecomp::RunOptions opts;
    opts.builtin_game_name = "The Polar Express";
    opts.builtin_rom_sha1 = "a2f940ae658d2527f78a901a2ef5a66929397579";
    opts.max_view_width = 284;
    opts.extended_view_frame = polar_widescreen_frame;
    opts.input_frame = [](const gbarecomp::TouchFrameInfo*) { return polar_joystick_keys(); };

    // Relative names (ROM, BIOS, save) resolve next to the executable.
    std::error_code ec;
    fs::current_path(exe_dir(argv[0]), ec);

    std::vector<std::string> args(argv, argv + argc);
    auto add = [&](const char* flag, const char* value) {
        if (has(argc, argv, flag)) return;
        args.emplace_back(flag);
        if (value) args.emplace_back(value);
    };
    add("--bios", "bios.bin");
    add("--bios-sha1", "756f7e25a6204d224b3cd5212f4db60c85d05889");
    if (fs::exists("PolarExpress.gba", ec)) add("--rom", "PolarExpress.gba");
    add("--view-width", "284");
    add("--scale", "4");

    std::vector<char*> av;
    for (auto& a : args) av.push_back(a.data());
    av.push_back(nullptr);
    return gbarecomp::run_game(static_cast<int>(args.size()), av.data(), opts);
}

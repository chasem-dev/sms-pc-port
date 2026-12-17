// The settings menu's saving (platform/misc/port_settings.cpp) on its own, with a few made-up options:
// started without SMS Launcher, a change is written into settings.txt in place of the line for its
// variable (by its settings.txt name or its SMS_* one, later lines for it dropped), or added at the end,
// with the rest of the file as it was; started by the launcher, settings.txt is left alone and the
// launcher's file gets the change.
#include "port_settings.h"
#include "port_character.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

namespace {

std::string g_path;  // the settings.txt port_settings_file_path gives
std::string g_log;

// An option with fixed value names, its value in a table by option.
int g_values[8];
template <int Slot, int N>
struct Option {
    static const char* const* names;
    static int count() { return N; }
    static const char* name(int i) { return names[i]; }
    static int get() { return g_values[Slot]; }
    static int set(int v) {
        g_values[Slot] = v;
        return 1;
    }
};
const char* const kResolution[] = {"Auto", "Native", "2x", "3x"};
const char* const kMsaa[] = {"Off", "2x", "4x"};
const char* const kOffOn[] = {"Off", "On"};
const char* const kBrightness[] = {"90", "100", "110"};
const char* const kRumble[] = {"Off", "50", "100"};
template <> const char* const* Option<0, 4>::names = kResolution;
template <> const char* const* Option<1, 3>::names = kMsaa;
template <> const char* const* Option<2, 2>::names = kOffOn;
template <> const char* const* Option<3, 2>::names = kOffOn;
template <> const char* const* Option<4, 3>::names = kBrightness;
template <> const char* const* Option<5, 3>::names = kRumble;
template <> const char* const* Option<6, 2>::names = kOffOn;

#define ROW(id, page, slot, n) \
    {id, page, slot, id, "", 0, nullptr, Option<slot, n>::count, Option<slot, n>::name, Option<slot, n>::get, Option<slot, n>::set}
const PortSetting kOptions[] = {
    ROW("resolution", PORT_SETTINGS_PAGE_GRAPHICS, 0, 4),     ROW("msaa", PORT_SETTINGS_PAGE_GRAPHICS, 1, 3),
    ROW("invertCameraX", PORT_SETTINGS_PAGE_GAMEPLAY, 2, 2),  ROW("hudEdges", PORT_SETTINGS_PAGE_DISPLAY, 3, 2),
    ROW("brightness", PORT_SETTINGS_PAGE_DISPLAY, 4, 3),      ROW("rumbleStrength", PORT_SETTINGS_PAGE_CONTROLS, 5, 3),
    ROW("mpCollision", PORT_SETTINGS_PAGE_GAMEPLAY, 6, 2),
};
const PortSetting* option(const char* id) {
    for (const PortSetting& s : kOptions)
        if (!strcmp(s.id, id)) return &s;
    return nullptr;
}

const struct {
    const char* name;
    const char* env;
} kNames[] = {
    {"resolution", "SMS_GX_SCALE"}, {"msaa", "SMS_MSAA"}, {"fxaa", "SMS_FXAA"}, {"camera_invert_x", "SMS_CAMERA_INVERT_X"},
    {"widescreen_hud", "SMS_WIDESCREEN_HUD"}, {"brightness", "SMS_GAMMA"}, {"rumble", "SMS_RUMBLE"},
    {"rumble_strength", "SMS_RUMBLE_STRENGTH"},
};

std::string readFile(const std::string& path) {
    std::string text;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char buffer[4096];
        size_t n;
        while ((n = fread(buffer, 1, sizeof buffer, f)) > 0) text.append(buffer, n);
        fclose(f);
    }
    return text;
}

void writeFile(const std::string& path, const std::string& text) {
    FILE* f = fopen(path.c_str(), "wb");
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
}

int g_failures;

void expect(const char* what, const std::string& got, const std::string& want) {
    if (got == want) return;
    g_failures++;
    fprintf(stderr, "FAIL %s\n--- got\n%s--- want\n%s---\n", what, got.c_str(), want.c_str());
}

void set(const char* id, const char* value) {
    const PortSetting* s = option(id);
    int i = 0;
    while (strcmp(s->valueName(i), value)) i++;
    if (!port_settings_set(s, i)) {
        g_failures++;
        fprintf(stderr, "FAIL setting %s to %s\n", id, value);
    }
}

}  // namespace

// What port_settings.cpp needs from the rest of the port.
extern "C" {
void port_log(const char* fmt, ...) {
    char line[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    g_log += line;
}
const char* port_settings_file_path(void) { return g_path.c_str(); }
int port_settings_file_key(int index, const char** name, const char** env) {
    if (index < 0 || index >= int(sizeof kNames / sizeof kNames[0])) return 0;
    *name = kNames[index].name;
    *env = kNames[index].env;
    return 1;
}
const char* port_character_id(int) { return "mario"; }
const PortSetting* gx_port_settings(int* count) {
    *count = int(sizeof kOptions / sizeof kOptions[0]);
    return kOptions;
}
#define NONE(f) \
    const PortSetting* f(int* count) { \
        *count = 0; \
        return nullptr; \
    }
NONE(gx_port_settings_extra)
NONE(port_pad_settings)
NONE(port_audio_settings)
NONE(port_runtime_settings)
NONE(port_hud_settings)
NONE(mp_port_settings)
NONE(port_character_settings)
NONE(port_card_settings)
NONE(autosave_port_settings)
}

int main() {
    char dir[] = "sms_port_settings_test.XXXXXX";
    if (!mkdtemp(dir)) return 1;
    const std::string base = std::string(dir) + "/";
    unsetenv("SMS_SETTINGS_SAVE");

    // Lines replaced by either name, a later duplicate dropped, comments and other lines kept.
    g_path = base + "settings.txt";
    writeFile(g_path,
              "# my settings\n"
              "resolution = 2   # sharper\n"
              "SMS_MSAA=4\n"
              "fxaa = on\n"
              "camera_invert_x = off\n"
              "msaa = 8\n"
              "unknown_thing = 3\n");
    set("resolution", "Auto");
    set("msaa", "2x");
    set("invertCameraX", "On");
    expect("replaced in place",
           readFile(g_path),
           "# my settings\n"
           "resolution = auto\n"
           "msaa = 2\n"
           "fxaa = on\n"
           "camera_invert_x = on\n"
           "unknown_thing = 3\n");

    // Added at the end, as SMS Launcher would set them (no newline at the end of the file).
    writeFile(g_path, "fxaa = on");
    set("hudEdges", "On");
    set("brightness", "110");
    set("rumbleStrength", "Off");
    expect("appended", readFile(g_path),
           "fxaa = on\n"
           "widescreen_hud = edges\n"
           "brightness = 1.10\n"
           "rumble = off\n"
           "rumble_strength = 0\n");
    set("rumbleStrength", "50");
    expect("replaced again", readFile(g_path),
           "fxaa = on\n"
           "widescreen_hud = edges\n"
           "brightness = 1.10\n"
           "rumble = on\n"
           "rumble_strength = 100\n");

    // Windows line ends stay Windows line ends.
    writeFile(g_path, "msaa = 4\r\n# note\r\n");
    set("msaa", "Off");
    set("resolution", "3x");
    expect("CRLF", readFile(g_path), "msaa = 0\r\n# note\r\nresolution = 3\r\n");

    // No settings.txt line: not saved, and said so.
    const std::string before = readFile(g_path);
    g_log.clear();
    set("mpCollision", "On");
    expect("no line: file", readFile(g_path), before);
    expect("no line: log", g_log, "[settings] mpCollision has no settings.txt line; not saved\n");

    // No settings.txt yet: made.
    g_path = base + "new.txt";
    set("invertCameraX", "Off");
    expect("made", readFile(g_path), "camera_invert_x = off\n");

    // Started by the launcher: its file, and settings.txt left as it was.
    g_path = base + "settings.txt";
    const std::string kept = readFile(g_path);
    const std::string json = base + "launcher.json";
    setenv("SMS_SETTINGS_SAVE", json.c_str(), 1);
    set("invertCameraX", "On");
    expect("launcher: settings.txt", readFile(g_path), kept);
    expect("launcher: its file", readFile(json), "{\n  \"settings\": {\n    \"invertCameraX\": true\n  }\n}\n");
    g_log.clear();
    set("resolution", "Auto");  // the launcher has no word for Auto
    expect("launcher: Auto", g_log, "[settings] resolution: \"Auto\" is not one of the launcher's values; not saved\n");

    unlink((base + "settings.txt").c_str());
    unlink((base + "new.txt").c_str());
    unlink(json.c_str());
    rmdir(dir);
    if (g_failures) return 1;
    printf("port_settings: all passed\n");
    return 0;
}

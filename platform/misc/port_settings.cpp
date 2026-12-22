// The settings menu's view of the options (port_settings.h): every module's table
// joined into the launcher's pages, the launcher's graphics presets on top, and
// what the menu changed saved: for the launcher to keep (SMS_SETTINGS_SAVE), else
// in settings.txt.
#include "port_settings.h"
#include "port_character.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

extern "C" void port_log(const char* fmt, ...);

namespace {

const char* const kPageNames[PORT_SETTINGS_PAGE_COUNT] = {"Graphics", "Display", "Gameplay", "Controls", "HUD"};

// ------------------------------------------------------------------ presets
// The launcher's Low, Medium, High and Ultra (sms-launcher src/presets.js): the settings each
// sets, by the launcher's id and the text of the value. Custom is what is shown when the
// settings are no longer one of them.
struct PresetValue {
    const char* id;
    const char* value;
};
struct Preset {
    const char* name;
    PresetValue values[7];
};
const Preset kPresets[] = {
    {"Low", {{"resolution", "Native"}, {"msaa", "Off"}, {"fxaa", "Off"}, {"anisotropic", "Off"}, {"sharpen", "Off"},
             {"presentFilter", "Bilinear"}, {"heatHaze", "Off"}}},
    {"Medium", {{"resolution", "2x"}, {"msaa", "Off"}, {"fxaa", "On"}, {"anisotropic", "4x"}, {"sharpen", "Off"},
                {"presentFilter", "Bilinear"}, {"heatHaze", "On"}}},
    {"High", {{"resolution", "3x"}, {"msaa", "4x"}, {"fxaa", "On"}, {"anisotropic", "8x"}, {"sharpen", "Off"},
              {"presentFilter", "Bilinear"}, {"heatHaze", "On"}}},
    {"Ultra", {{"resolution", "4x"}, {"msaa", "8x"}, {"fxaa", "On"}, {"anisotropic", "16x"}, {"sharpen", "Off"},
               {"presentFilter", "Bilinear"}, {"heatHaze", "On"}}},
};
const int kPresetCount = int(sizeof kPresets / sizeof kPresets[0]);
const int kCustom = kPresetCount;  // the value after the presets

std::vector<const PortSetting*> s_all;  // every module's options, with the preset's, in page order
bool s_built;

const PortSetting* findById(const char* id) {
    for (const PortSetting* s : s_all)
        if (s->id && !strcmp(s->id, id)) return s;
    return nullptr;
}

// The value of `s` whose text is `text`, or -1.
int valueNamed(const PortSetting* s, const char* text) {
    for (int i = 0, n = s->count(); i < n; i++)
        if (!strcmp(s->valueName(i), text)) return i;
    return -1;
}

// The value a preset gives `s`: 16x anisotropy or 8x MSAA on a machine that tops out lower is its highest.
int presetIndex(const PortSetting* s, const PresetValue& v) {
    const int i = valueNamed(s, v.value);
    if (i < 0 && (!strcmp(v.id, "anisotropic") || !strcmp(v.id, "msaa"))) return s->count() - 1;
    return i;
}

bool presetApplies(const Preset& p) {
    for (const PresetValue& v : p.values) {
        const PortSetting* s = findById(v.id);
        if (!s) continue;  // not on this machine (no anisotropic filtering, say): not a difference
        if (s->available && !s->available()) continue;
        if (presetIndex(s, v) != s->get()) return false;
    }
    return true;
}

// The preset's values with the upscaler first: leaving FSR 1 or NIS gives the resolution back (it is not
// offered while one is on).
std::vector<PresetValue> presetOrder(const Preset& p) {
    std::vector<PresetValue> out(std::begin(p.values), std::end(p.values));
    std::stable_partition(out.begin(), out.end(), [](const PresetValue& v) { return !strcmp(v.id, "presentFilter"); });
    return out;
}

int presetAvailable() { return 1; }
int presetCount() { return kPresetCount + 1; }
const char* presetName(int value) { return value >= 0 && value < kPresetCount ? kPresets[value].name : "Custom"; }
int presetGet() {
    for (int i = 0; i < kPresetCount; i++)
        if (presetApplies(kPresets[i])) return i;
    return kCustom;
}
// Applies every setting the preset sets; one that cannot be applied (a resolution that does not fit,
// a driver without 16x) leaves the rest as they were set: the menu shows Custom then.
int presetSet(int value) {
    if (value < 0 || value >= kPresetCount) return 1;  // Custom changes nothing
    int ok = 1;
    for (const PresetValue& v : presetOrder(kPresets[value])) {
        const PortSetting* s = findById(v.id);
        if (!s || (s->available && !s->available())) continue;
        const int i = presetIndex(s, v);
        if (i < 0) continue;
        if (i != s->get() && !s->set(i)) ok = 0;
    }
    return ok;
}

const PortSetting kPreset = {
    "graphicsPreset", PORT_SETTINGS_PAGE_GRAPHICS, 5, "Graphics Preset",
    "Sets resolution, smoothing and filtering together. Custom is your own mix.", 0, presetAvailable, presetCount,
    presetName, presetGet, presetSet};

void build() {
    if (s_built) return;
    s_built = true;
    auto add = [&](const PortSetting* table, int count) {
        for (int i = 0; i < count; i++) s_all.push_back(&table[i]);
    };
    int n = 0;
    const PortSetting* t;
    t = gx_port_settings(&n);
    add(t, n);
    t = gx_port_settings_extra(&n);
    add(t, n);
    t = port_pad_settings(&n);
    add(t, n);
    t = port_audio_settings(&n);
    add(t, n);
    t = port_runtime_settings(&n);
    add(t, n);
    t = port_hud_settings(&n);
    add(t, n);
    t = mp_port_settings(&n);
    add(t, n);
    t = port_character_settings(&n);
    add(t, n);
    s_all.push_back(&kPreset);
    // by page, then by order; a stable sort keeps a module's table order for ties
    std::stable_sort(s_all.begin(), s_all.end(), [](const PortSetting* a, const PortSetting* b) {
        return a->page != b->page ? a->page < b->page : a->order < b->order;
    });
}

// The index-th option of the page that is available now.
const PortSetting* nth(int page, int index) {
    int seen = 0;
    for (const PortSetting* s : s_all) {
        if (s->page != page || (s->available && !s->available())) continue;
        if (seen++ == index) return s;
    }
    return nullptr;
}

// ------------------------------------------------------------------ saving for the launcher
// SMS Launcher names a file in SMS_SETTINGS_SAVE; each change the menu makes is written there, with the
// others made before it, as JSON in the launcher's own values ({"settings": {"msaa": 4, ...}}), and the
// launcher makes them its settings when the game closes (sms-launcher src/game-settings.js). What the
// value is in the launcher's terms comes from the text the menu shows: the names below are the menu's.
// A value the launcher has no word for (a resolution FSR made, a width settings.txt gave) is not saved.
struct Word {
    const char* text;
    const char* value;  // JSON
};
struct Words {
    const char* id;
    Word words[7];
};
const Words kWords[] = {
    {"graphicsPreset", {{"Low", "\"low\""}, {"Medium", "\"medium\""}, {"High", "\"high\""}, {"Ultra", "\"ultra\""}, {"Custom", "\"custom\""}}},
    {"presentFilter", {{"Bilinear", "\"bilinear\""}, {"Sharp", "\"sharp\""}, {"Nearest", "\"nearest\""}, {"FSR 1", "\"fsr\""}, {"NIS", "\"nis\""}}},
    {"fsrMode", {{"Native", "\"native\""}, {"Quality", "\"quality\""}, {"Balanced", "\"balanced\""}, {"Performance", "\"performance\""},
                 {"Ultra Performance", "\"ultraperformance\""}}},
    {"textureLoading", {{"Per Stage", "\"stage\""}, {"All At Once", "\"all\""}, {"While Playing", "\"play\""}}},
    {"fullscreenMode", {{"Borderless", "\"desktop\""}, {"Exclusive", "\"exclusive\""}}},
    {"widescreen", {{"Original (4 by 3)", "\"off\""}, {"16 by 10", "\"16:10\""}, {"16 by 9", "\"16:9\""}, {"21 by 9", "\"21:9\""}}},
    {"aspect", {{"Keep", "\"keep\""}, {"Stretch", "\"stretch\""}, {"Whole Multiples", "\"integer\""}}},
    {"colorSpace", {{"Off", "\"off\""}, {"NTSC-M", "\"ntsc-m\""}, {"NTSC-J", "\"ntsc-j\""}, {"PAL", "\"pal\""}}},
    {"gameGamma", {{"Off", "\"off\""}, {"2.2", "\"2.2\""}, {"2.35", "\"2.35\""}, {"2.5", "\"2.5\""}, {"2.8", "\"2.8\""}}},
    {"displayGamma", {{"sRGB", "\"srgb\""}, {"2.2", "\"2.2\""}, {"2.4", "\"2.4\""}}},
    {"vsync", {{"Off", "\"off\""}, {"On", "\"on\""}, {"Adaptive", "\"adaptive\""}}},
    {"buttonPrompts", {{"GameCube", "\"gamecube\""}, {"Auto", "\"auto\""}, {"Xbox", "\"xbox\""}, {"PlayStation", "\"playstation\""},
                       {"Steam Deck", "\"steamdeck\""}, {"Nintendo", "\"nintendo\""}, {"Keyboard", "\"keyboard\""}}},
    {"promptPad", {{"Match", "\"match\""}, {"GameCube", "\"gamecube\""}, {"Xbox", "\"xbox\""}, {"PlayStation", "\"playstation\""},
                   {"Steam Deck", "\"steamdeck\""}, {"Nintendo", "\"nintendo\""}}},
};
// Off and On, as false and true.
const char* const kSwitches[] = {"mpCollision", "fxaa", "heatHaze", "specialShines", "textures", "shaderWarmup", "fullscreen", "hudEdges", "overlay", "hdr",
                                 "hdrCalibration", "skipMovies", "invertCameraX", "invertCameraY", "freeCamera", "mouseCamera",
                                 "closeCameraMouse", "cstickOrbit", "rawMouse", "invertFluddAimY", "preciseTimer"};
// Whole numbers, as shown; Off is 0.
const char* const kNumbers[] = {"sharpen", "brightness", "frameRate", "hdrPaperWhite", "hdrPeak", "hdrContrast", "hdrSaturation",
                                "hdrHighlights", "volume", "musicVolume", "sfxVolume", "cameraSpeed", "mouseSensitivity",
                                "softTrigger", "stickDeadzone", "rumbleStrength", "fluddTrigger"};
// 2x and so on as the number; Native is 1 and Off 0.
const char* const kTimes[] = {"resolution", "msaa", "anisotropic"};

bool listed(const char* const* ids, size_t n, const char* id) {
    for (size_t i = 0; i < n; i++)
        if (!strcmp(ids[i], id)) return true;
    return false;
}

bool wholeNumber(const char* text, int* out) {
    char* end = nullptr;
    const long v = strtol(text, &end, 10);
    if (end == text || *end) return false;
    *out = int(v);
    return true;
}

// The launcher's value (JSON) for the value of `s` at `index` that shows `text`; empty when it has none.
std::string launcherValue(const PortSetting* s, int index, const char* text) {
    const char* id = s->id;
    char out[64];
    int n = 0;
    for (const Words& w : kWords) {
        if (strcmp(w.id, id)) continue;
        for (const Word& word : w.words)
            if (word.text && !strcmp(word.text, text)) return word.value;
        return "";
    }
    if (listed(kSwitches, sizeof kSwitches / sizeof *kSwitches, id))
        return !strcmp(text, "On") ? "true" : !strcmp(text, "Off") ? "false" : "";
    if (listed(kNumbers, sizeof kNumbers / sizeof *kNumbers, id)) {
        if (!strcmp(text, "Off")) return "0";
        if (!wholeNumber(text, &n)) return "";
        snprintf(out, sizeof out, "%d", n);
        return out;
    }
    if (listed(kTimes, sizeof kTimes / sizeof *kTimes, id)) {
        if (!strcmp(text, "Native")) return "1";
        if (!strcmp(text, "Off")) return "0";
        const size_t len = strlen(text);
        if (len < 2 || text[len - 1] != 'x') return "";
        std::string number(text, len - 1);
        if (!wholeNumber(number.c_str(), &n)) return "";
        snprintf(out, sizeof out, "%d", n);
        return out;
    }
    if (!strcmp(id, "exclusiveResolution")) {  // Desktop, or "2560 x 1440"
        int w = 0, h = 0;
        if (!strcmp(text, "Desktop")) return "\"desktop\"";
        if (sscanf(text, "%d x %d", &w, &h) != 2) return "";
        snprintf(out, sizeof out, "\"%dx%d\"", w, h);
        return out;
    }
    if (!strcmp(id, "display")) {  // Monitor 1 is the primary one
        if (index == 0) return "\"primary\"";
        snprintf(out, sizeof out, "\"monitor%d\"", index + 1);
        return out;
    }
    return "";
}

std::vector<std::pair<std::string, std::string>> s_saved;  // id, the launcher's value; in the order first changed

bool forLauncher() {
    const char* path = getenv("SMS_SETTINGS_SAVE");
    return path && *path;
}

void recordForFile(const PortSetting* s, int index, const char* text);

void record(const PortSetting* s, int index, const char* text) {
    if (!s->id) return;
    if (!forLauncher()) {
        recordForFile(s, index, text);
        return;
    }
    const std::string value = launcherValue(s, index, text);
    if (value.empty()) {
        port_log("[settings] %s: \"%s\" is not one of the launcher's values; not saved\n", s->id, text);
        return;
    }
    for (auto& saved : s_saved)
        if (saved.first == s->id) {
            saved.second = value;
            return;
        }
    s_saved.emplace_back(s->id, value);
}

// The file is written whole and then put in place, so the launcher never reads half of it.
FILE* openFile(const std::string& path, const char* mode = "wb") {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring wide(size_t(n > 0 ? n : 1), L'\0');
    if (n <= 0 || !MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wide[0], n)) return nullptr;
    const std::wstring wideMode(mode, mode + strlen(mode));
    return _wfopen(wide.c_str(), wideMode.c_str());
#else
    return fopen(path.c_str(), mode);
#endif
}

bool replaceFile(const std::string& from, const std::string& to) {
#ifdef _WIN32
    const auto wide = [](const std::string& s) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
        std::wstring out(size_t(n > 0 ? n : 1), L'\0');
        if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], n);
        return out;
    };
    return MoveFileExW(wide(from).c_str(), wide(to).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(from.c_str(), to.c_str()) == 0;
#endif
}

// Writes `text` to `path` whole, through `path`.tmp.
bool writeWhole(const std::string& path, const std::string& text) {
    const std::string temporary = path + ".tmp";
    FILE* f = openFile(temporary);
    bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) ok = fclose(f) == 0 && ok;
    return ok && replaceFile(temporary, path);
}

// ------------------------------------------------------------------ saving to settings.txt
// Started without the launcher, each change is written into the settings.txt the game read at start (or
// would have: port_settings_file_path), as the lines settings.txt would need to start the game with it.
// The values are the launcher's (launcherValue) put as SMS Launcher puts them in the environment
// (sms-launcher src/port.js buildEnvironment), so a menu change and the launcher's setting give the
// same line. A line's value "" means the variable's lines go (an exclusive size of Desktop).
std::vector<std::pair<std::string, std::string>> s_lines;  // SMS_* variable, value: what this change writes

void fileLine(const char* env, const std::string& value) {
    for (auto& line : s_lines)
        if (line.first == env) {
            line.second = value;
            return;
        }
    s_lines.emplace_back(env, value);
}

// The options whose launcher value is settings.txt's as it is: strings without their quotes, true and
// false as on and off.
struct FileKey {
    const char* id;
    const char* env;
};
const FileKey kFileKeys[] = {
    {"resolution", "SMS_GX_SCALE"}, {"msaa", "SMS_MSAA"}, {"fxaa", "SMS_FXAA"}, {"anisotropic", "SMS_ANISO"},
    {"sharpen", "SMS_SHARPEN"}, {"presentFilter", "SMS_PRESENT_FILTER"}, {"fsrMode", "SMS_FSR_MODE"},
    {"textures", "SMS_TEXTURE_PACKS"}, {"shaderWarmup", "SMS_GX_SHADER_WARMUP"}, {"heatHaze", "SMS_HEAT_HAZE"},
    {"widescreen", "SMS_WIDESCREEN"}, {"aspect", "SMS_ASPECT"}, {"colorSpace", "SMS_COLOR_SPACE"},
    {"gameGamma", "SMS_GAME_GAMMA"}, {"displayGamma", "SMS_DISPLAY_GAMMA"}, {"frameRate", "SMS_FRAME_RATE"},
    {"preciseTimer", "SMS_PRECISE_TIMER"}, {"vsync", "SMS_VSYNC"}, {"overlay", "SMS_OVERLAY"}, {"hdr", "SMS_HDR"},
    {"hdrPaperWhite", "SMS_HDR_PAPER_WHITE"}, {"hdrPeak", "SMS_HDR_PEAK"}, {"hdrContrast", "SMS_HDR_CONTRAST"},
    {"hdrSaturation", "SMS_HDR_SATURATION"}, {"hdrHighlights", "SMS_HDR_HIGHLIGHTS"},
    {"buttonPrompts", "SMS_BUTTON_PROMPTS"}, {"promptPad", "SMS_BUTTON_PROMPT_PAD"}, {"skipMovies", "SMS_SKIP_MOVIES"},
    {"volume", "SMS_VOLUME"}, {"musicVolume", "SMS_MUSIC_VOLUME"}, {"sfxVolume", "SMS_SFX_VOLUME"},
    {"softTrigger", "SMS_SOFT_TRIGGER"}, {"stickDeadzone", "SMS_STICK_DEADZONE"}, {"fluddTrigger", "SMS_FLUDD_TRIGGER"},
    {"invertCameraX", "SMS_CAMERA_INVERT_X"}, {"invertCameraY", "SMS_CAMERA_INVERT_Y"},
    {"invertFluddAimY", "SMS_FLUDD_AIM_INVERT_Y"}, {"freeCamera", "SMS_FREE_CAMERA"}, {"cstickOrbit", "SMS_CSTICK_ORBIT"},
    {"cameraSpeed", "SMS_CAMERA_SPEED"}, {"mouseCamera", "SMS_MOUSE_CAMERA"}, {"closeCameraMouse", "SMS_CLOSE_CAMERA_MOUSE"},
    {"mouseSensitivity", "SMS_MOUSE_SENSITIVITY"}, {"rawMouse", "SMS_MOUSE_RAW"},
};
// Off and On, which the launcher does not save: as off and on.
const FileKey kFileSwitches[] = {
    {"autoSave", "SMS_AUTO_SAVE"}, {"cardPrompts", "SMS_CARD_PROMPTS"}, {"instantSaves", "SMS_INSTANT_SAVES"},
};
// Options settings.txt has no line for: the preset's own settings are saved one by one, and the others
// are only the launcher's.
const char* const kNoLine[] = {"graphicsPreset", "mpCollision", "hdrCalibration"};

// The option `id`'s value now, as its text; "" when it is not on this machine.
std::string shownNow(const char* id) {
    const PortSetting* s = findById(id);
    if (!s || (s->available && !s->available())) return "";
    return s->valueName(s->get());
}

// What settings.txt's fullscreen is with the type in force: exclusive, or on (borderless).
const char* fullscreenOn(bool exclusive) { return exclusive ? "exclusive" : "on"; }

void recordForFile(const PortSetting* s, int index, const char* text) {
    const char* id = s->id;
    if (listed(kNoLine, sizeof kNoLine / sizeof *kNoLine, id)) {
        port_log("[settings] %s has no settings.txt line; not saved\n", id);
        return;
    }
    char out[64];
    int n = 0;
    for (const FileKey& k : kFileSwitches)
        if (!strcmp(k.id, id)) {
            if (strcmp(text, "On") && strcmp(text, "Off")) break;
            fileLine(k.env, !strcmp(text, "On") ? "on" : "off");
            return;
        }
    if (!strcmp(id, "resolution") && !strcmp(text, "Auto")) {  // the scale follows the window
        fileLine("SMS_GX_SCALE", "auto");
        return;
    }
    if (!strcmp(id, "character")) {
        const char* character = port_character_id(index);
        if (character && *character) fileLine("SMS_CHARACTER", character);
        else port_log("[settings] character: \"%s\" has no id; not saved\n", text);
        return;
    }
    if (!strcmp(id, "display")) {  // 0 is the primary monitor
        snprintf(out, sizeof out, "%d", index);
        fileLine("SMS_DISPLAY", out);
        return;
    }
    if (!strcmp(id, "fullscreen")) {  // on goes to the type in force
        fileLine("SMS_FULLSCREEN", !strcmp(text, "On") ? fullscreenOn(shownNow("fullscreenMode") == "Exclusive") : "off");
        return;
    }
    const std::string value = launcherValue(s, index, text);
    if (value.empty()) {
        port_log("[settings] %s: \"%s\" is not one of settings.txt's values; not saved\n", id, text);
        return;
    }
    const std::string word = value[0] == '"' ? value.substr(1, value.size() - 2) : value;
    if (!strcmp(id, "brightness")) {  // percent; settings.txt's is the gamma, 1.00 unchanged
        snprintf(out, sizeof out, "%.2f", atoi(word.c_str()) / 100.0);
        fileLine("SMS_GAMMA", out);
    } else if (!strcmp(id, "rumbleStrength")) {  // the launcher's 50 is the console's, the game's 100; 0 is off
        n = atoi(word.c_str());
        snprintf(out, sizeof out, "%d", n * 2);
        fileLine("SMS_RUMBLE", n ? "on" : "off");
        fileLine("SMS_RUMBLE_STRENGTH", out);
    } else if (!strcmp(id, "hudEdges")) {
        fileLine("SMS_WIDESCREEN_HUD", word == "true" ? "edges" : "centre");
    } else if (!strcmp(id, "textureLoading")) {  // per stage, all at once, while playing
        fileLine("SMS_TEXTURE_PACK_PRELOAD", word == "all" ? "all" : word == "play" ? "0" : "1");
    } else if (!strcmp(id, "exclusiveResolution")) {  // desktop: no size
        fileLine("SMS_FULLSCREEN_MODE", word == "desktop" ? "" : word);
    } else if (!strcmp(id, "fullscreenMode")) {  // and a fullscreen that is on goes to it
        fileLine("SMS_FULLSCREEN_TYPE", word);
        if (shownNow("fullscreen") == "On") fileLine("SMS_FULLSCREEN", fullscreenOn(word == "exclusive"));
    } else {
        for (const FileKey& k : kFileKeys)
            if (!strcmp(k.id, id)) {
                fileLine(k.env, word == "true" ? "on" : word == "false" ? "off" : word);
                return;
            }
        port_log("[settings] %s has no settings.txt line; not saved\n", id);
    }
}

// The variable a settings.txt line sets (its SMS_* name, or the one its name stands for); "" for a
// comment, a blank line or a name that is neither. As platform/port_runtime.cpp load_settings reads it.
std::string lineVariable(const std::string& line) {
    size_t p = line.find_first_not_of(" \t");
    if (p == std::string::npos || line[p] == '#' || line[p] == '\r' || line[p] == '\n') return "";
    const size_t eq = line.find('=', p);
    if (eq == std::string::npos) return "";
    size_t end = eq;
    while (end > p && (line[end - 1] == ' ' || line[end - 1] == '\t')) end--;
    const std::string key = line.substr(p, end - p);
    if (key.compare(0, 4, "SMS_") == 0) return key;
    const char *name, *env;
    for (int i = 0; port_settings_file_key(i, &name, &env); i++)
        if (key == name) return env;
    return "";
}

// settings.txt's name for a variable: its own where it has one, else the variable's.
std::string lineName(const std::string& env) {
    const char *name, *env2;
    for (int i = 0; port_settings_file_key(i, &name, &env2); i++)
        if (env == env2) return name;
    return env;
}

// `text` with the lines in s_lines: each in place of the first line for its variable, the others for it
// gone, or added at the end; every other line as it was.
std::string rewrite(const std::string& text) {
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<bool> placed(s_lines.size());
    std::string out;
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end + 1;
        const std::string line = text.substr(start, end - start);
        start = end;
        const std::string env = lineVariable(line);
        size_t i = 0;
        while (i < s_lines.size() && s_lines[i].first != env) i++;
        if (env.empty() || i == s_lines.size()) {
            out += line;
            continue;
        }
        if (placed[i]) continue;
        placed[i] = true;
        if (!s_lines[i].second.empty()) out += lineName(env) + " = " + s_lines[i].second + eol;
    }
    for (size_t i = 0; i < s_lines.size(); i++) {
        if (placed[i] || s_lines[i].second.empty()) continue;
        if (!out.empty() && out[out.size() - 1] != '\n') out += eol;
        out += lineName(s_lines[i].first) + " = " + s_lines[i].second + eol;
    }
    return out;
}

void saveToFile() {
    if (s_lines.empty()) return;
    const std::string path = port_settings_file_path();
    std::string text;
    bool ok = !path.empty();
    errno = 0;
    if (FILE* f = ok ? openFile(path, "rb") : nullptr) {
        char buffer[4096];
        size_t n;
        while ((n = fread(buffer, 1, sizeof buffer, f)) > 0) text.append(buffer, n);
        ok = !ferror(f);
        fclose(f);
    } else if (errno != ENOENT) {
        ok = false;  // there but unreadable: not replaced by the new lines alone
    }
    ok = ok && writeWhole(path, rewrite(text));
    s_lines.clear();
    static bool told;
    if (!ok && !told) {
        told = true;
        port_log("[settings] could not save the menu's changes to %s\n", path.empty() ? "settings.txt" : path.c_str());
    }
}

void save() {
    if (!forLauncher()) {
        saveToFile();
        return;
    }
    const char* path = getenv("SMS_SETTINGS_SAVE");
    if (s_saved.empty()) return;
    std::string text = "{\n  \"settings\": {";
    for (size_t i = 0; i < s_saved.size(); i++)
        text += (i ? ",\n    \"" : "\n    \"") + s_saved[i].first + "\": " + s_saved[i].second;
    text += "\n  }\n}\n";
    const bool ok = writeWhole(path, text);
    static bool told;
    if (!ok && !told) {
        told = true;
        port_log("[settings] could not save the menu's changes for the launcher to %s\n", path);
    }
}

}  // namespace

extern "C" {

const char* port_settings_page_name(int page) { return page >= 0 && page < PORT_SETTINGS_PAGE_COUNT ? kPageNames[page] : ""; }

int port_settings_count(int page) {
    build();
    int n = 0;
    for (const PortSetting* s : s_all)
        if (s->page == page && (!s->available || s->available())) n++;
    return n;
}

int port_settings_page_available(int page) { return port_settings_count(page) > 0; }

const PortSetting* port_settings_option(int page, int index) {
    build();
    return nth(page, index);
}

int port_settings_set(const PortSetting* s, int value) {
    if (!s || value < 0 || value >= s->count()) return 0;
    const std::string text = s->valueName(value);  // before set: a list can be made again by it
    if (!s->set(value)) return 0;
    if (s == &kPreset && value < kPresetCount) {  // the preset, and every setting it set as each is now
        for (const PresetValue& v : kPresets[value].values) {
            const PortSetting* changed = findById(v.id);
            if (!changed || (changed->available && !changed->available())) continue;
            const int now = changed->get();
            const std::string shown = changed->valueName(now);
            record(changed, now, shown.c_str());
        }
    }
    record(s, value, text.c_str());
    save();
    return 1;
}

}  // extern "C"

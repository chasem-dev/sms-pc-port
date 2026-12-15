// The memory card's options (port_card_options.h). The card is a host folder, so its questions and
// waits are the game's own; these say whether the game keeps them.
#include "port_card_options.h"
#include "port_settings.h"

#include <cstdlib>
#include <cstring>

namespace port::card {
namespace {

// Retail's behaviour unless settings.txt, the environment or the menu says otherwise.
inline constexpr bool kDefaultPrompts = true;
inline constexpr bool kDefaultInstant = false;

class Options {
public:
    bool prompts() {
        load();
        return m_prompts;
    }
    bool instant() {
        load();
        return m_instant;
    }
    void setPrompts(bool on) {
        load();
        m_prompts = on;
    }
    void setInstant(bool on) {
        load();
        m_instant = on;
    }

private:
    // After port_init, which puts settings.txt into the environment.
    void load() {
        if (m_loaded) {
            return;
        }
        m_loaded = true;
        m_prompts = flag("SMS_CARD_PROMPTS", kDefaultPrompts);
        m_instant = flag("SMS_INSTANT_SAVES", kDefaultInstant);
    }
    static bool flag(const char* name, bool fallback) {
        const char* v = std::getenv(name);
        if (!v || !*v) {
            return fallback;
        }
        return std::strcmp(v, "0") != 0 && std::strcmp(v, "off") != 0;
    }

    bool m_loaded = false;
    bool m_prompts = kDefaultPrompts;
    bool m_instant = kDefaultInstant;
};

Options g_options;

int offOnCount() {
    return 2;
}
const char* offOnName(int i) {
    return i ? "On" : "Off";
}
int promptsGet() {
    return g_options.prompts() ? 1 : 0;
}
int promptsSet(int v) {
    g_options.setPrompts(v != 0);
    return 1;
}
int instantGet() {
    return g_options.instant() ? 1 : 0;
}
int instantSet(int v) {
    g_options.setInstant(v != 0);
    return 1;
}

const PortSetting kCardSettings[] = {
    {"cardPrompts", PORT_SETTINGS_PAGE_GAMEPLAY, 24, "Memory Card Prompts",
     "Asks before making the save file. Off makes it without asking.", 0, nullptr, offOnCount, offOnName,
     promptsGet, promptsSet},
    {"instantSaves", PORT_SETTINGS_PAGE_GAMEPLAY, 26, "Instant Saves",
     "Saved shows as soon as the save is written, without the game's wait.", 0, nullptr, offOnCount,
     offOnName, instantGet, instantSet},
};

} // namespace
} // namespace port::card

extern "C" int port_card_prompts(void) {
    return port::card::g_options.prompts() ? 1 : 0;
}

extern "C" int port_instant_saves(void) {
    return port::card::g_options.instant() ? 1 : 0;
}

extern "C" const PortSetting* port_card_settings(int* count) {
    *count = static_cast<int>(sizeof port::card::kCardSettings / sizeof port::card::kCardSettings[0]);
    return port::card::kCardSettings;
}

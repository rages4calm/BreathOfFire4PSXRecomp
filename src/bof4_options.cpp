/* The option table, bof4.ini, and the first settings.toml. */
#include "bof4_options.h"
#include "bof4_where.h"
#include "bof4_ap.h"
#include "bof4_rando.h"
#include "bof4_voice.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include "host_data_dir.h"
#include "psx_player_file.h"
#include "psx_sdl.h"
#include "bof4_options.inc"

volatile unsigned bof4_options_generation = 1;

namespace {
std::mutex g_mutex;
bool g_read = false, g_shut = false;            /* shut: bof4.ini is there but does not open, so nothing is written over it */
std::map<std::string, std::string> g_values;    /* only what is not the default */
std::map<std::string, std::string> g_unknown;   /* keys of a newer version: kept */

const char kIntro[] = "# Breath of Fire IV: the game's own settings. The launcher and the in-game settings (Esc) change these.\n";

std::filesystem::path in_folder(const char *name) { return std::filesystem::u8path(std::string(bof4_folder()) + name); }

std::string trimmed(const std::string &s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

int index_of(const Bof4Option &o, const char *value) {
    for (int i = 0; i < o.count; ++i)
        if (!std::strcmp(o.values[i], value)) return i;
    return -1;
}

bool fits(const Bof4Option &o, const std::string &value) {
    if (o.count) return index_of(o, value.c_str()) >= 0;
    return value.size() <= 64 && value.find_first_of("\r\n") == std::string::npos;
}

using Names = std::vector<std::pair<std::string, std::string>>;             /* the value and the words for it */

/* What was found on this computer comes after the option's own choices. */
void add_choices(Bof4Option &o, Names more) {
    struct Kept { Names names; std::vector<const char *> values, labels; };
    static std::deque<Kept> all;                       /* the option points into it */
    Kept &kept = all.emplace_back();
    kept.names = std::move(more);
    kept.values.assign(o.values, o.values + o.count);
    kept.labels.assign(o.labels, o.labels + o.count);
    for (const auto &[value, label] : kept.names) { kept.values.push_back(value.c_str()); kept.labels.push_back(label.c_str()); }
    o.values = kept.values.data();
    o.labels = kept.labels.data();
    o.count = (int)kept.values.size();
}

/* Packs: each folder in `folder` is one more choice, called what the folder is called. */
void find_packs(Bof4Option &o) {
    Names found;
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(in_folder(o.folder), error))
        if (entry.is_directory(error)) {
            const auto letters = entry.path().filename().u8string();
            const std::string name(letters.begin(), letters.end());
            if (index_of(o, name.c_str()) < 0 && name[0] != '.') found.emplace_back(name, name);
        }
    std::sort(found.begin(), found.end());
    add_choices(o, std::move(found));
}

/* False when another program holds bof4.ini. */
bool take_file() {
    std::string text, line, section;
    if (psx::read_player_file(in_folder("bof4.ini"), text) == psx::PlayerFile::Unreadable) return false;
    std::istringstream in(text);
    while (std::getline(in, line)) {
        line = trimmed(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') { section = trimmed(line.substr(1, line.find(']') - 1)); continue; }
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string id = section + "." + trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
        const Bof4Option *o = bof4_option_find(id.c_str());
        if (!o || !o->own) g_unknown[id] = value;
        else if (fits(*o, value)) g_values[id] = value;
    }
    return true;
}

void read_locked() {
    if (g_read) return;
    g_read = true;
    for (auto &o : kOptions) if (o.folder) find_packs(o); else if (o.voices) add_choices(o, bof4_voices());
    g_shut = !take_file();
    if (g_shut) std::fprintf(stderr, "bof4: bof4.ini cannot be opened\n");
}

bool write_locked() {
    if (g_shut) {                       /* free by now? Then what it says counts, but for what was changed since */
        const auto changed = g_values;
        if (!take_file()) return false;
        g_shut = false;
        for (const auto &[id, value] : changed) g_values[id] = value;
    }
    std::map<std::string, std::string> all = g_unknown;
    for (const auto &o : kOptions)
        if (o.own) { const auto it = g_values.find(o.id); all[o.id] = it == g_values.end() ? o.def : it->second; }
    std::ostringstream out;
    out << kIntro;
    std::string section;
    for (const auto &[id, value] : all) {
        const auto dot = id.find('.');
        if (id.substr(0, dot) != section) { section = id.substr(0, dot); out << "\n[" << section << "]\n"; }
        out << id.substr(dot + 1) << " = " << value << "\n";
    }
    return psx::write_player_file(in_folder("bof4.ini"), out.str());
}

/* Where the player's files are: the folder named with --data-dir or by the launcher that started the game, else beside the
 * program (the toolkit's docs/DATA_FOLDER.md). The toolkit settles this at the start of main(); the first settings are
 * written before that, so it is settled here with the same function, which main() then finds done. */
std::string player_folder() {
    namespace fs = std::filesystem;
#if defined(PSX_SDL3)
    const char *base = SDL_GetBasePath();
    const std::string beside = base ? base : "";
#else
    char *base = SDL_GetBasePath();
    const std::string beside = base ? base : "";
    SDL_free(base);
#endif
    fs::path asked;
#ifdef _WIN32
    for (int i = 1; i + 1 < __argc; ++i)
        if (__wargv ? !std::wcscmp(__wargv[i], L"--data-dir") : __argv && !std::strcmp(__argv[i], "--data-dir"))
            asked = fs::u8path(beside) / (__wargv ? fs::path(__wargv[i + 1]) : fs::path(__argv[i + 1]));
#else
#if defined(__ANDROID__)
    if (const char *folder = std::getenv("BOF4_DATA_DIR")) asked = folder;       /* FolderFirst.java, before the game is loaded */
#endif
    std::ifstream line("/proc/self/cmdline", std::ios::binary);
    for (std::string word; std::getline(line, word, '\0');)
        if (word == "--data-dir" && std::getline(line, word, '\0')) asked = fs::u8path(beside) / word;
#endif
    if (bof4_started_with("--version")) {       /* before anything is written or opened */
        std::puts("Breath of Fire IV Recomp " BOF4_VERSION);
        std::fflush(stdout);
        std::_Exit(0);
    }
    if (!psx_host_data_dir_settle(asked)) return beside;
    const fs::path data = psx_host_data_dir();
    const auto text = (data / "").u8string();
    return data.empty() ? beside : std::string(text.begin(), text.end());
}

/* Started by the launcher or by a double click, what the game writes about itself goes nowhere, and a player with a problem
 * has nothing to send. Then it goes to logs/game.log; the run before stays as game-previous.log. */
void keep_log() {
#if !defined(__ANDROID__)               /* there the toolkit hands it to the system's log */
    bool wanted = std::getenv("BOF4_LOG") != nullptr;
#ifdef _WIN32
    const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    wanted |= !err || err == INVALID_HANDLE_VALUE || GetFileType(err) == FILE_TYPE_UNKNOWN;
#endif
    if (!wanted) return;
    namespace fs = std::filesystem;
    std::error_code ignored;
    const fs::path logs = fs::u8path(bof4_folder()) / "logs", now = logs / "game.log";
    fs::create_directories(logs, ignored);
    fs::rename(now, logs / "game-previous.log", ignored);
    fs::remove(now, ignored);           /* a run that is still open keeps its name on Windows */
#ifdef _WIN32
    /* Both write at the end of the one file, so neither runs over the other's lines. */
    if (!_wfreopen(now.c_str(), L"a", stderr)) return;
    if (_wfreopen(now.c_str(), L"a", stdout)) std::setvbuf(stdout, nullptr, _IONBF, 0);
#else
    if (!std::freopen(now.c_str(), "a", stderr)) return;
    if (std::freopen(now.c_str(), "a", stdout)) std::setvbuf(stdout, nullptr, _IONBF, 0);
#endif
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    std::fprintf(stderr, "Breath of Fire IV Recomp " BOF4_VERSION "\n");
#endif
}

/* The toolkit starts with a sharper picture than the PlayStation when nothing is saved. The rule here is that
 * the game starts as it was, so the first start writes our defaults. A file that is there is left alone. */
struct FirstSettings {
    FirstSettings() {
        bof4_other_disc();
        keep_log();
        std::error_code ignored;
        /* The launcher's guided setup for a controller SDL does not know. SDL reads the file as it starts, so it is named here. */
        if (std::filesystem::exists(in_folder("controller-mappings.txt"), ignored))
            SDL_SetHint("SDL_GAMECONTROLLERCONFIG_FILE", (std::string(bof4_folder()) + "controller-mappings.txt").c_str());
        for (const char *name : {"pictures", "music"}) std::filesystem::create_directories(in_folder(name), ignored);    /* where packs go, there to be found */
        std::string text;
        if (psx::read_player_file(in_folder("settings.toml"), text) == psx::PlayerFile::Unreadable || !text.empty()) return;
        std::map<std::string, std::string> sections;
        for (const auto &o : kOptions) {
            if (o.own || !*o.def || o.stick) continue;      /* the dead zone: game.toml says it until the player chooses */
            const std::string id = o.id, value = o.bare ? o.def : "\"" + std::string(o.def) + "\"";
            const auto dot = id.find('.');
            sections[id.substr(0, dot)] += id.substr(dot + 1) + " = " + value + "\n";
        }
        text = "settings_format = 2\n\n";     /* without it the toolkit takes the start-up option for an old leftover */
        for (const auto &[name, body] : sections) text += "[" + name + "]\n" + body + "\n";
        psx::write_player_file(in_folder("settings.toml"), text);
    }
} g_first_settings;

/* What the launcher put over the disc: the package named hack.* that is on. Read once, like the toolkit does. Its description
 * says what it is and then the options it brings itself: "hack game.buttons". */
struct Hack {
    std::string name, own;
    int kind = 0;                       /* 0 none, 1 translation or unknown, 2 hack */
};
const Hack &hack() {
    static const Hack found = [] {
        const std::string mods = std::string(bof4_folder()) + "mods/";
        const auto quoted = [](const std::string &line) {
            const auto a = line.find('"'), b = line.rfind('"');
            return a == std::string::npos || a == b ? std::string() : line.substr(a + 1, b - a - 1);
        };
        Hack h;
        std::string line, id, on;
        for (std::ifstream in(std::filesystem::u8path(mods + "state.toml")); std::getline(in, line);) {
            line = trimmed(line);
            if (line.rfind("[[", 0) == 0) id.clear();
            else if (line.rfind("package_id", 0) == 0) id = quoted(line);
            else if (line.rfind("enabled", 0) == 0 && line.find("true") != std::string::npos && id.rfind("hack.", 0) == 0) on = id;
        }
        if (on.empty() || on.find('/') != std::string::npos) return h;
        std::ifstream in(std::filesystem::u8path(mods + "installed/" + on + "/1.0.0/manifest.toml"));
        while (std::getline(in, line) && line.rfind("[[", 0) != 0) {
            if (line.rfind("name", 0) == 0) h.name = quoted(line);
            if (line.rfind("description", 0) == 0) { h.own = " " + quoted(line) + " "; h.kind = h.own.rfind(" hack ", 0) == 0 ? 2 : 1; }
        }
        return h;
    }();
    return found;
}
}  // namespace

extern "C" {
int bof4_started_with(const char *word) {
#ifdef _WIN32
    for (int i = 1; i < __argc; ++i)
        if (__wargv ? std::filesystem::path(__wargv[i]) == word : !std::strcmp(__argv[i], word)) return 1;
#else
    std::ifstream line("/proc/self/cmdline", std::ios::binary);
    for (std::string each; std::getline(line, each, '\0');)
        if (each == word) return 1;
#endif
    return 0;
}

const char *bof4_folder(void) {
    static const std::string folder = player_folder();
    return folder.c_str();
}

int bof4_option_count(void) { return (int)(sizeof kOptions / sizeof *kOptions); }
const Bof4Option *bof4_option(int i) { return i >= 0 && i < bof4_option_count() ? &kOptions[i] : nullptr; }
const Bof4Option *bof4_option_find(const char *id) {
    for (const auto &o : kOptions)
        if (!std::strcmp(o.id, id)) return &o;
    return nullptr;
}
const char *bof4_hack_name(void) { return bof4_ap_on() ? "Archipelago" : bof4_rando_on() && !hack().kind ? "the randomizer" : hack().name.c_str(); }
int bof4_hack_blocks(const Bof4Option *o) {
    if (o->not_in & kGame) return 1;
    const Hack &h = hack();
    if ((bof4_rando_on() || bof4_ap_on()) && !std::strcmp(o->id, "retroachievements.enabled")) return 1;
    if (bof4_ap_on() && !std::strcmp(o->id, "randomizer.enabled")) return 1;
    return h.kind && (h.own.find(std::string(" ") + o->id + " ") != std::string::npos || o->clash == 2 || (o->clash == 1 && h.kind == 2) || (o->clash == 3 && h.kind == 1));
}
const char *bof4_option_blocked(const Bof4Option *o) {
    return o->not_in & kGame && !std::strcmp(o->def, "true") ? "false" : o->def;
}
int bof4_page_count(void) { return (int)(sizeof kPages / sizeof *kPages); }
const char *bof4_page_label(int page) { return kPages[page][0]; }
const char *bof4_page_about(int page) { return kPages[page][1]; }

const char *bof4_option_get(const char *id) {
    const Bof4Option *o = bof4_option_find(id);
    if (!o) return "";
    std::lock_guard<std::mutex> lock(g_mutex);
    read_locked();
    const auto it = g_values.find(id);
    if (!o->count && it != g_values.end()) {                /* free text: a copy, because the menu may change it */
        static thread_local std::string text;
        return (text = it->second).c_str();
    }
    return it == g_values.end() ? o->def : o->values[index_of(*o, it->second.c_str())];
}

int bof4_option_index(const char *id) {
    const Bof4Option *o = bof4_option_find(id);
    return o ? index_of(*o, bof4_hack_blocks(o) ? bof4_option_blocked(o) : bof4_option_get(id)) : 0;
}

int bof4_option_set(const char *id, const char *value) {
    const Bof4Option *o = bof4_option_find(id);
    if (!o || !o->own || !fits(*o, value)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    read_locked();
    g_values[id] = value;
    bof4_options_generation = bof4_options_generation + 1;
    if (write_locked()) return 1;
    std::fprintf(stderr, "bof4: could not write bof4.ini\n");
    return 2;
}

const char *bof4_note_get(const char *id) {
    static thread_local std::string text;
    std::lock_guard<std::mutex> lock(g_mutex);
    read_locked();
    const auto it = g_unknown.find(id);
    return (text = it == g_unknown.end() ? "" : it->second).c_str();
}
int bof4_note_set(const char *id, const char *value) {
    std::lock_guard<std::mutex> lock(g_mutex);
    read_locked();
    if (const auto it = g_unknown.find(id); it == g_unknown.end() ? !*value : it->second == value) return 1;
    const bool open = !g_shut || write_locked();        /* first what the file says, then this */
    if (*value) g_unknown[id] = value; else g_unknown.erase(id);
    if (open && write_locked()) return 1;
    std::fprintf(stderr, "bof4: could not write bof4.ini\n");
    return 2;
}
}

/* After everything above is ready, and before main() reads settings.toml. */
static struct Start { Start() { bof4_rando_start(); } } s_start;

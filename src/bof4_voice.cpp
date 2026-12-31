/* Text read aloud, and captions. Both off by default. From our Breath of Fire III port; what is read is the difference.
 *
 * The text of a page is known before its first letter is written, so a page is read once, at its start: the reader walks the
 * text the way the game's printer does (8014C884), names and numbers included, up to the end of the page. Battle messages and
 * level-ups are not such texts; they are drawn whole by 80140B2C every frame, and are read when they appear.
 * Nothing in the game is changed.
 *
 * The voice lives in a thread of its own. A new page cuts off the one before, and the game never waits.
 * Windows keeps its voices in two places: the old ones under Speech, those added in the Windows settings under
 * Speech_OneCore. A voice takes either when it is given the full path, so both are offered.
 *
 * Tests: BOF4_VOICE_WAV=<file> speaks into a file. Without a sound card (SDL_AUDIODRIVER=dummy) nothing is ever heard. */
#include "bof4_where.h"
#include "bof4_voice.h"
#include "bof4_options.h"
#include "cpu_state.h"
#include "mod_plugins.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sapi.h>
#elif defined(__ANDROID__)
#include <SDL3/SDL_system.h>
#include <cmath>
#include <jni.h>
#elif defined(__linux__)
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
constexpr uint32_t kBox = us(0x8011DECC), kWindow = us(0x8011DE24);   /* the box that is written now; where it stands: +0xA is its height on the picture */
enum { STATE = 0, PART = 1, PAGE = 0x0C, LETTERS = 0x1D };    /* 0: letters are written, 2: it closes, once PART is over 0; where this page begins; how many letters are there */
constexpr uint32_t kNames = us(0x8011A94C), kRecord = 0x98, kNameLength = 9, kParty = us(0x8011AD88);  /* who is in the party; the first leads */
constexpr uint32_t kVariables = us(0x8011A64C);                   /* sixteen of 32 letters */
constexpr uint32_t kThings = us(0x80021800);                      /* the names of things: for each kind where its list is */
constexpr uint32_t kMode = us(0x80114850), kPart = us(0x8011DED4);     /* what goes on; of a battle: 7 is the screen after it */
enum { BATTLE = 5 };

struct Watch {
    const char *id;
    unsigned seen = ~0u;
    int value = 0;
    int now() {
        if (seen != bof4_options_generation) { seen = bof4_options_generation; value = bof4_option_index(id); }
        return value;
    }
};
Watch s_read{"voice.read"}, s_captions{"voice.captions"};

/* What was read, for the tests. */
std::mutex s_said_lock;
std::vector<std::string> s_said;

/* ------------------------------------------------------------------ letters */

struct Page { std::string text; uint32_t end = 0; };       /* where it ended */

/* The font is ASCII but for a few signs of its own. */
void add(std::string &out, uint8_t c) {
    switch (c) {
    case '_': out += " zenny"; return;
    case '$': c = '.'; break;
    case '*': c = 'x'; break;
    case 0x7F: c = '"'; break;
    case '^': case '`': case '{': case '|': case '}': case '~': return;           /* a wave, an arrow, brackets */
    }
    if (c < ' ' || c > '~' || c == ' ' && (out.empty() || out.back() == ' ')) return;
    out += (char)c;
}

/* (id): 8014C0DC. The high bits say which list. */
uint32_t text_at(uint32_t id) {
    const uint32_t list = (id & 0xFFFF) >> 13, n = id & 0xFFF;
    uint32_t base = us(0x80010000);
    if (list == 2) base = us(0x80017000);
    else if (list == 4) base = us(0x801DB000);
    else if (list) base += psx_mod_read_word(base + 4 * ((list - 1) / 2));
    return base + psx_mod_read_half(base + 2 * n);
}

/* One page of a text. A piece put into it (a name, a number, a thing) is never deeper than one, as in the game. */
Page page_at(uint32_t at, int most = 0x7FFFFFFF) {
    Page page;
    std::string &out = page.text;
    uint32_t back = 0;
    int left = 0, letters = 0;
    bool asks = false;
    for (int guard = 0; guard < 2000 && letters < most; ++guard) {
        if (back && left-- == 0) { at = back; back = 0; }
        const uint8_t c = psx_mod_read_byte(at++);
        const auto into = [&](uint32_t where, int length) { if (!back) { back = at; at = where; left = length; } };
        switch (c) {
        case 0x00:
            if (back) { at = back; back = 0; continue; }
            page.end = at - 1;
            return page;
        case 0x01: if (asks) out += ", "; else add(out, ' '); continue;
        case 0x02: case 0x18: page.end = at - 1; return page;               /* a button; the rest is said in another box */
        case 0x03: into(kNames + psx_mod_read_byte(kParty) * kRecord, kNameLength); continue;
        case 0x04: { const uint32_t who = psx_mod_read_byte(at++); into(kNames + who * kRecord, kNameLength); continue; }
        case 0x07: { const uint32_t n = psx_mod_read_byte(at++) & 15; into(kVariables + n * 32, 32); continue; }
        case 0x09: {
            const uint32_t n = psx_mod_read_byte(at), list = kThings + psx_mod_read_word(kThings + 4 * psx_mod_read_byte(at + 1));
            at += 2;
            into(list + psx_mod_read_half(list + 2 * n), 13);
            continue;
        }
        case 0x05: case 0x0A: case 0x0C: case 0x0F: case 0x10: case 0x16: case 0x1C: ++at; continue;   /* colour, sound, box, movement, pace, pause, camera */
        case 0x17: at += 2; continue;                   /* who says it */
        case 0x14: at += 3; out += '\n'; asks = true; continue;       /* a question: its answers follow */
        case 0x19: at = text_at(psx_mod_read_byte(at) | psx_mod_read_byte(at + 1) << 8); continue;
        case 0x1A: {                                    /* only if this one is in that place of the party */
            const uint8_t who = psx_mod_read_byte(at++);
            if (who != 0xFF && psx_mod_read_byte(kParty + (who >> 4)) != who) at += 3;
            continue;
        }
        case 0x15: {                                    /* a button */
            const uint8_t n = psx_mod_read_byte(at++);
            if (n < 4) out += bof4_button_name(n);
            ++letters;
            continue;
        }
        case 0x12: case 0x13: ++at; ++letters; continue;
        default: if (c >= 0x1B) { add(out, c); ++letters; } continue;
        }
    }
    return page;
}

void tidy(std::string &s) { while (!s.empty() && (s.back() == ' ' || s.back() == '\n')) s.pop_back(); }

/* ------------------------------------------------------------------ the voice */

struct Settings { std::string voice; int rate = 0, volume = 100; };
std::mutex s_lock;
std::condition_variable s_wake;
std::deque<std::string> s_queue;
Settings s_settings;
bool s_changed = false, s_quit = false;
std::atomic<int> s_talking{0};                            /* over 0 while a text is being read. Windows says when that is over; elsewhere these are the steps it takes, about */
std::thread s_thread;

#ifdef _WIN32
std::wstring wide(const std::string &s) {
    std::wstring out((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), (int)out.size());
    return out;
}
const char *const kPlaces[] = {"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens", "SOFTWARE\\Microsoft\\Speech_OneCore\\Voices\\Tokens"};

/* Taken from sapi.h; the library that would hold them is not part of every toolchain. */
constexpr CLSID kSpVoice = {0x96749377, 0x3391, 0x11D2, {0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96}};
constexpr CLSID kSpObjectToken = {0xEF411752, 0x3736, 0x4CB4, {0x9C, 0x8C, 0x8E, 0xF4, 0xCC, 0xB5, 0x8E, 0xFE}};
constexpr CLSID kSpStream = {0x715D9C59, 0x4442, 0x11D2, {0x96, 0x05, 0x00, 0xC0, 0x4F, 0x8E, 0xE6, 0x28}};
constexpr IID kISpVoice = {0x6C44DF74, 0x72B9, 0x4992, {0xA1, 0xEC, 0xEF, 0x99, 0x6E, 0x04, 0x22, 0xD4}};
constexpr IID kISpObjectToken = {0x14056589, 0xE16C, 0x11D2, {0xBB, 0x90, 0x00, 0xC0, 0x4F, 0x8E, 0xE6, 0xC0}};
constexpr IID kISpStream = {0x12E3CCA9, 0x7518, 0x44C5, {0xA5, 0xE7, 0xBA, 0x5A, 0x79, 0xCB, 0x92, 0x9E}};
constexpr GUID kWave = {0xC31ADBAE, 0x527F, 0x4FF5, {0xA2, 0x30, 0xF6, 0x2B, 0xB6, 0x1F, 0xF7, 0x0C}};

void use(ISpVoice *voice, const Settings &s) {
    voice->SetRate(s.rate);
    voice->SetVolume((USHORT)s.volume);
    voice->SetVoice(nullptr);
    for (const char *place : kPlaces) {
        HKEY key;
        const std::string path = std::string(place) + "\\" + s.voice;
        if (s.voice.empty() || RegOpenKeyExW(HKEY_LOCAL_MACHINE, wide(path).c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS) continue;
        RegCloseKey(key);
        ISpObjectToken *token = nullptr;
        if (FAILED(CoCreateInstance(kSpObjectToken, nullptr, CLSCTX_ALL, kISpObjectToken, (void **)&token))) return;
        if (SUCCEEDED(token->SetId(nullptr, wide("HKEY_LOCAL_MACHINE\\" + path).c_str(), FALSE))) voice->SetVoice(token);
        token->Release();
        return;
    }
}

void speaker() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const char *driver = std::getenv("SDL_AUDIODRIVER"), *file = std::getenv("BOF4_VOICE_WAV");
    const bool quiet = driver && !std::strcmp(driver, "dummy");
    ISpVoice *voice = nullptr;
    ISpStream *stream = nullptr;
    if (file || !quiet) {
        if (FAILED(CoCreateInstance(kSpVoice, nullptr, CLSCTX_ALL, kISpVoice, (void **)&voice))) {
            voice = nullptr;
            std::fprintf(stderr, "bof4: Windows has no voice to read with\n");
        }
    }
    if (voice && file) {
        WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
        if (SUCCEEDED(CoCreateInstance(kSpStream, nullptr, CLSCTX_ALL, kISpStream, (void **)&stream)) &&
            SUCCEEDED(stream->BindToFile(wide(file).c_str(), SPFM_CREATE_ALWAYS, &kWave, &format, 0)))
            voice->SetOutput(stream, TRUE);
        else { voice->Release(); voice = nullptr; std::fprintf(stderr, "bof4: %s cannot be written\n", file); }       /* never aloud in a test */
    }
    const auto called = [] { return s_quit || !s_queue.empty(); };
    std::unique_lock<std::mutex> lock(s_lock);
    for (;;) {
        while (voice && s_talking && !s_wake.wait_for(lock, std::chrono::milliseconds(50), called))
            if (voice->WaitUntilDone(0) == S_OK) s_talking = 0;
        s_wake.wait(lock, called);
        if (s_quit) break;
        const std::string text = std::move(s_queue.front());
        s_queue.pop_front();
        if (!voice) s_talking = 0;
        const bool changed = s_changed;
        const Settings settings = s_settings;
        s_changed = false;
        lock.unlock();
        if (voice) {
            if (changed) use(voice, settings);
            voice->Speak(wide(text).c_str(), SPF_IS_NOT_XML | (file ? SPF_DEFAULT : SPF_ASYNC | SPF_PURGEBEFORESPEAK), nullptr);
        }
        lock.lock();
    }
    lock.unlock();
    if (voice) {
        if (!file) voice->Speak(L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
        voice->Release();
    }
    if (stream) { stream->Close(); stream->Release(); }
    CoUninitialize();
}

#elif defined(__ANDROID__)
/* The phone's own voice, through GameActivity.speak(text, rate, volume); an empty text stops it. */
void speaker() {
    const auto tell = [](const std::string &text, const Settings &s) {
        JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
        jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
        if (!env || !activity) return;
        jclass type = env->GetObjectClass(activity);
        if (jmethodID speak = env->GetMethodID(type, "speak", "(Ljava/lang/String;FF)V")) {
            jstring words = env->NewStringUTF(text.c_str());
            env->CallVoidMethod(activity, speak, words, (jfloat)std::pow(2.0, s.rate / 5.0), (jfloat)(s.volume / 100.0));
            env->DeleteLocalRef(words);
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->DeleteLocalRef(type);
        env->DeleteLocalRef(activity);
    };
    std::unique_lock<std::mutex> lock(s_lock);
    for (;;) {
        s_wake.wait(lock, [] { return s_quit || !s_queue.empty(); });
        if (s_quit) break;
        const std::string text = std::move(s_queue.front());
        s_queue.pop_front();
        const Settings settings = s_settings;
        lock.unlock();
        tell(text, settings);
        lock.lock();
    }
}
#elif defined(__linux__)
/* The desktop's own reader (speech-dispatcher), through its spd-say command. It takes the text and speaks by itself; without
 * it nothing is read and the captions still work. */
void speaker() {
    const char *driver = std::getenv("SDL_AUDIODRIVER");
    const bool quiet = driver && !std::strcmp(driver, "dummy");
    bool there = !quiet, spoke = false;
    const auto tell = [&](const std::string &text, const Settings &s) {
        const std::string rate = std::to_string(s.rate * 10), volume = std::to_string(s.volume * 2 - 100);
        const char *argv[] = {"sh", "-c", "command -v spd-say >/dev/null || exit 7; spd-say -C; [ -z \"$1\" ] || exec spd-say -r \"$2\" -i \"$3\" -- \"$1\"",
                              "sh", text.c_str(), rate.c_str(), volume.c_str(), nullptr};
        pid_t child;
        int result = 0;
        if (posix_spawnp(&child, "sh", nullptr, nullptr, const_cast<char *const *>(argv), environ)) return false;
        waitpid(child, &result, 0);
        return !(WIFEXITED(result) && WEXITSTATUS(result) == 7);
    };
    std::unique_lock<std::mutex> lock(s_lock);
    for (;;) {
        s_wake.wait(lock, [] { return s_quit || !s_queue.empty(); });
        if (s_quit) break;
        const std::string text = std::move(s_queue.front());
        s_queue.pop_front();
        const Settings settings = s_settings;
        lock.unlock();
        if (there) {
            spoke = there = tell(text, settings);
            if (!there) std::fprintf(stderr, "bof4: no spd-say (speech-dispatcher) to read with\n");
        }
        if (!there) s_talking = 0;
        lock.lock();
    }
    lock.unlock();
    if (spoke) tell("", {});
}
#else
void speaker() {}
#endif

void speak(const std::string &text) {
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_quit) return;
    if (!s_thread.joinable()) s_thread = std::thread(speaker);
    if (!std::getenv("BOF4_VOICE_WAV")) s_queue.clear();
    s_queue.push_back(text);
    static constexpr int kSteps[] = {30, 22, 16, 12};     /* tenths of a step for a letter: about 14 letters a second at normal speed */
    s_talking = text.empty() ? 0 : 15 + (int)text.size() * kSteps[bof4_option_index("voice.speed") & 3] / 10;
    s_wake.notify_one();
}

/* ------------------------------------------------------------------ what is shown and said */

std::mutex s_caption_lock;
std::string s_caption;
unsigned s_caption_number = 0;
std::atomic<bool> s_low{false};                           /* the box is in the upper half: the caption goes below */
int s_caption_left = 0;                                   /* steps it stays at least, -1: until its box closes */


void say(const std::string &text, bool stays, bool low, bool caption = true) {
    if (text.empty()) return;
    if (s_read.now()) {
        std::string spoken;
        for (const char c : text) {
            if (c == '\n') spoken += !spoken.empty() && std::isalnum((unsigned char)spoken.back()) ? ". " : " ";
            else spoken += c;
        }
        speak(spoken);
    }
    {
        std::lock_guard<std::mutex> lock(s_said_lock);
        if (s_said.size() < 4000) s_said.push_back(text);
    }
    if (!caption) return;
    s_low = low;
    std::lock_guard<std::mutex> lock(s_caption_lock);
    s_caption = s_captions.now() ? text : "";
    s_caption_left = stays ? -1 : 120 + 4 * (int)text.size();
    ++s_caption_number;
}

bool wanted() { return s_read.now() || s_captions.now(); }

uint32_t s_page = 0;                                      /* the page being written, which was read */

/* Lines drawn whole. They are drawn anew for every picture; one that was there long enough to stop growing is read,
 * and forgotten when it was gone for a while. */
struct Line {
    int x, y;
    std::string text;
    bool small;                                           /* a turn or a command under the cursor: no caption */
    int seen = 0, missing = 0;
    bool drawn = true, read = false;
};
std::vector<Line> s_lines;
constexpr int kStill = 16, kGone = 12;

void read_lines() {
    std::string all, large;
    int row = -1, large_row = -1;
    const auto add_to = [](std::string &out, int &at, const Line &l) {
        if (!out.empty()) out += l.y == at ? ", " : "\n";
        out += l.text;
        at = l.y;
    };
    bool growing = false;
    for (auto &l : s_lines) {
        if (l.drawn) { l.missing = 0; ++l.seen; } else ++l.missing;
        l.drawn = false;
        growing = growing || (!l.read && l.missing == 0 && l.seen < kStill);
    }
    std::erase_if(s_lines, [](const Line &l) { return l.missing > kGone; });
    if (growing) return;
    std::stable_sort(s_lines.begin(), s_lines.end(), [](const Line &a, const Line &b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    for (auto &l : s_lines) {
        if (l.read || l.seen < kStill) continue;
        l.read = true;
        add_to(all, row, l);
        if (!l.small) add_to(large, large_row, l);
    }
    if (!large.empty()) say(all, false, psx_mod_read_byte(kPart) == 7);       /* the party's health is at the bottom */
    else if (!all.empty()) say(all, false, false, false);
}

void drawn(int x, int y, std::string text, bool small) {
    for (auto &l : s_lines) if (l.y == y && l.x == x && l.text == text) { l.drawn = true; return; }
    s_lines.push_back({x, y, std::move(text), small});
}

int command(const char *, char *reply, int cap) {
    std::lock_guard<std::mutex> lock(s_said_lock);
    std::string all;
    for (const auto &s : s_said) all += s + "\n";
    s_said.clear();
    return std::snprintf(reply, (size_t)cap, "%s", all.substr(0, (size_t)cap - 1).c_str());
}

[[maybe_unused]] const int s_ready = psx_mod_register_command("bof4.voice", command);
}  // namespace

/* A line of text is drawn: x, y, colour, letters at most, the text (80140B2C, bof4_uncut.cpp). In a battle these are the
 * messages, the name of what somebody does, whose turn it is, and afterwards the line at the top and what was found. */
void bof4_voice_line(CPUState *cpu) {
    if (!wanted() || psx_mod_read_half(kMode) != BATTLE) return;
    const uint32_t from = cpu->gpr[31];
    if (from != behind(0x801C36D0, 0x80140B2C) && from != behind(0x801C21F0, 0x80140B2C) && from != behind(0x801C2390, 0x80140B2C) && from != behind(0x801CE984, 0x80140B2C) && from != behind(0x801D0488, 0x80140B2C)) return;
    const uint32_t text = psx_mod_read_word(cpu->gpr[29] + 16);
    if (text < 0x80010000 || text >= 0x80200000) return;
    std::string line = page_at(text, (int)(cpu->gpr[7] & 0xFF)).text;
    tidy(line);
    if (!line.empty()) drawn((int16_t)cpu->gpr[4], (int16_t)cpu->gpr[5], std::move(line), from == behind(0x801C2390, 0x80140B2C));
}

/* The next letters are about to be written (8014C884, bof4_comfort.cpp). */
void bof4_voice_script() {
    const uint32_t box = psx_mod_read_word(kBox), page = psx_mod_read_word(box + PAGE);
    if (page == s_page || psx_mod_read_byte(box + LETTERS) != 0) return;
    s_page = page;
    if (!wanted()) return;
    if (psx_mod_read_byte(page - 4) == 0x14) return;      /* the answers: read with their question */
    std::string text = page_at(page).text;
    tidy(text);
    say(text, true, (int16_t)psx_mod_read_half(psx_mod_read_word(kWindow) + 0xA) < 110);
}

bool bof4_voice_talking() { return s_talking > 0 && s_read.now(); }

void bof4_voice_step() {
#ifndef _WIN32
    if (s_talking > 0) --s_talking;
#endif
    static unsigned seen = ~0u;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        static const int kRates[] = {-3, 0, 3, 6};
        Settings s;
        s.voice = bof4_option_get("voice.name");
        if (s.voice == "default") s.voice.clear();
        s.rate = kRates[bof4_option_index("voice.speed") & 3];
        s.volume = std::atoi(bof4_option_get("voice.volume"));
        { std::lock_guard<std::mutex> lock(s_lock); s_settings = s; s_changed = true; }
        static bool was = false;
        if (was && !s_read.now()) speak("");              /* stop in the middle of a page */
        was = s_read.now() != 0;
        if (!s_captions.now()) { std::lock_guard<std::mutex> lock(s_caption_lock); s_caption.clear(); ++s_caption_number; }
    }
    if (!wanted()) return;

    if (!s_lines.empty()) read_lines();

    const uint8_t state = psx_mod_read_byte(psx_mod_read_word(kBox) + STATE);
    if (state >= 2 && state <= 5) s_page = 0;             /* it is all there: the same page can come again */
    std::lock_guard<std::mutex> lock(s_caption_lock);
    if (s_caption.empty()) return;
    const bool closed = state == 2 && psx_mod_read_byte(psx_mod_read_word(kBox) + PART) != 0;
    if (s_caption_left > 0 ? --s_caption_left == 0 : closed) { s_caption.clear(); ++s_caption_number; }
}

void bof4_voice_close() {
    { std::lock_guard<std::mutex> lock(s_lock); s_quit = true; s_wake.notify_all(); }
    if (s_thread.joinable()) s_thread.join();
}
static struct AtEnd { ~AtEnd() { bof4_voice_close(); } } s_at_end;      /* the game can end without its menu ever having been there */

std::vector<std::pair<std::string, std::string>> bof4_voices() {
    std::vector<std::pair<std::string, std::string>> out;
#ifdef _WIN32
    const auto narrow = [](const std::wstring &w) {
        std::string s;
        for (const wchar_t c : w) s += c >= 32 && c < 127 ? (char)c : '?';
        return s;
    };
    for (const char *place : kPlaces) {
        HKEY key;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, place, 0, KEY_READ, &key) != ERROR_SUCCESS) continue;
        for (DWORD i = 0; i < 64; ++i) {
            wchar_t name[128];
            DWORD n = 128;
            if (RegEnumKeyExW(key, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            const std::string id = narrow(name);
            if (std::any_of(out.begin(), out.end(), [&](const auto &v) { return v.first == id; })) continue;
            wchar_t text[160] = L"";
            DWORD size = sizeof text;
            RegGetValueW(key, name, nullptr, RRF_RT_REG_SZ, nullptr, text, &size);   /* "Microsoft Maria - Portuguese (Brazil)" */
            std::string label = narrow(text[0] ? text : name);
            if (label.rfind("Microsoft ", 0) == 0) label.erase(0, 10);
            if (const auto dash = label.find(" - "); dash != std::string::npos) label.replace(dash, 3, ", ");
            out.emplace_back(id, label);
        }
        RegCloseKey(key);
    }
#endif
    return out;
}

bool bof4_caption_low() { return s_low; }

unsigned bof4_caption_number() { std::lock_guard<std::mutex> lock(s_caption_lock); return s_caption_number; }

std::vector<std::string> bof4_caption_lines(int columns) {
    std::string text;
    { std::lock_guard<std::mutex> lock(s_caption_lock); text = s_caption; }
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        while (at < text.size() && text[at] == ' ') ++at;
        if (at < text.size() && text[at] == '\n') { ++at; continue; }
        size_t take = std::min(text.find('\n', at), text.size()) - at;
        if (take > (size_t)columns) {
            const size_t space = text.rfind(' ', at + (size_t)columns);
            take = space == std::string::npos || space <= at ? (size_t)columns : space - at;
        }
        if (take) lines.push_back(text.substr(at, take));
        at += take;
    }
    return lines;
}

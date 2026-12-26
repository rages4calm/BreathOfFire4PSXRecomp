#include "bof4_rando_gen.h"
#include <algorithm>
#include <cstdio>
#include <iterator>

namespace {
#include "bof4_places.inc"

uint64_t fnv(const std::string &text, uint64_t h = 0xCBF29CE484222325u) {
    for (const char c : text) h = (h ^ (uint8_t)c) * 0x100000001B3u;
    return h;
}

struct Stream {
    uint64_t state;
    Stream(uint64_t key, const std::string &what) : state(fnv(what, key)) {}
    uint64_t next() {
        uint64_t z = state += 0x9E3779B97F4A7C15u;
        z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
        z = (z ^ z >> 27) * 0x94D049BB133111EBu;
        return z ^ z >> 31;
    }
    uint32_t below(uint32_t n) { return (uint32_t)(((next() >> 32) * n) >> 32); }
    template <class T> void shuffle(std::vector<T> &all) {
        for (uint32_t i = (uint32_t)all.size(); i > 1; --i) std::swap(all[i - 1], all[below(i)]);
    }
};

/* Swaps until no group holds the same thing twice. group[i] is where slot i is, value[i] what is in it now, has[g][v] what
 * group g has in any case. */
void no_twins(Stream &random, const std::vector<int> &group, std::vector<int> &value, const std::vector<std::vector<bool>> &has) {
    const auto twin = [&](size_t i, int v) {
        if (has[(size_t)group[i]][(size_t)v]) return true;
        for (size_t k = 0; k < group.size(); ++k)
            if (k != i && group[k] == group[i] && value[k] == v) return true;
        return false;
    };
    for (int round = 0; round < 400; ++round) {
        bool good = true;
        for (size_t i = 0; i < value.size(); ++i) {
            if (!twin(i, value[i])) continue;
            good = false;
            const size_t n = value.size(), from = random.below((uint32_t)n);
            size_t k = from;
            for (size_t step = 0; step < n; ++step, k = (from + step) % n)
                if (group[k] != group[i] && !twin(i, value[k]) && !twin(k, value[i])) break;
            std::swap(value[i], value[k]);              /* no good partner: any, and once more */
        }
        if (good) return;
    }
}

std::vector<uint8_t> themselves() {
    std::vector<uint8_t> out(256);
    for (int i = 0; i < 256; ++i) out[(size_t)i] = (uint8_t)i;
    return out;
}
void among(std::vector<uint8_t> &out, uint64_t key, const char *what, const std::vector<uint8_t> &all) {
    std::vector<uint8_t> mixed = all;
    Stream(key, what).shuffle(mixed);
    for (size_t i = 0; i < all.size(); ++i) out[all[i]] = mixed[i];
}
}  // namespace

const std::vector<Bof4Place> &bof4_rando_places() { static const std::vector<Bof4Place> all(std::begin(kPlaces), std::end(kPlaces)); return all; }
const std::vector<Bof4Foe> &bof4_rando_foes() { static const std::vector<Bof4Foe> all(std::begin(kFoes), std::end(kFoes)); return all; }
const std::vector<Bof4Learned> &bof4_rando_learned() { static const std::vector<Bof4Learned> all(std::begin(kLearned), std::end(kLearned)); return all; }
const uint8_t *bof4_rando_goods() { return kShopGoods[0]; }

const char *bof4_rando_map(int map) {
    for (const Bof4Map &m : kMapNames) if (m.map == map) return m.name;
    return "somewhere";
}

uint64_t bof4_rando_key(const std::string &seed, const Bof4RandoChoice &c) {
    char tail[48];
    std::snprintf(tail, sizeof tail, "|c%dh%ds%dd%dl%dm%df%dt%d", c.chests, c.hidden, c.shops, c.drops, c.spells, c.masters, c.groups, c.music);
    return fnv(BOF4_RANDO_GENERATOR "|" + seed + tail);
}

std::string bof4_rando_hash(uint64_t key) {
    static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";    /* no I, L, O, U: easy to read out */
    std::string out;
    for (int i = 0; i < 8; ++i, key >>= 5) out += letters[key & 31];
    return out;
}

std::vector<Bof4Thing> bof4_rando_things(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<Bof4Thing> out, moving;
    for (const Bof4Place &p : kPlaces) {
        out.push_back(p.thing);
        if (p.hidden ? c.hidden : c.chests) moving.push_back(p.thing);
    }
    Stream(key, "places").shuffle(moving);
    size_t next = 0;
    for (size_t i = 0; i < out.size(); ++i)
        if (kPlaces[i].hidden ? c.hidden : c.chests) out[i] = moving[next++];
    return out;
}

bool bof4_rando_stays(const Bof4Thing &t) { return !t.kind && (!t.which || (t.which >= 0x4B && t.which <= 0x57) || t.which >= 0x77); }

std::vector<Bof4Foe> bof4_rando_drops(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<Bof4Foe> out = bof4_rando_foes();
    if (!c.drops) return out;
    std::vector<Bof4Thing> all;
    for (const Bof4Foe &f : out) for (const Bof4Thing &t : f.things) if (!bof4_rando_stays(t)) all.push_back(t);
    Stream(key, "drops").shuffle(all);
    size_t next = 0;
    for (Bof4Foe &f : out) for (Bof4Thing &t : f.things) if (!bof4_rando_stays(t)) t = all[next++];
    return out;
}

/* Three shops with one-of-a-kind goods, straw among them. */
bool bof4_rando_shop_stays(int shop) { return shop == 17 || shop == 39 || shop == 40; }

std::vector<uint8_t> bof4_rando_shops(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<uint8_t> table(kShopGoods[0], kShopGoods[0] + sizeof kShopGoods);
    if (!c.shops) return table;
    Stream random(key, "shops");
    for (int kind = 0; kind < 4; ++kind) {                  /* a shop keeps its kinds: weapons for weapons, and so on */
        std::vector<int> at, shop, value;
        for (int s = 0; s < kRandoShops; ++s)
            for (int i = 0, n = table[(size_t)(s * kRandoShopSize)]; i < n && !bof4_rando_shop_stays(s); ++i)
                if (const int here = s * kRandoShopSize + 2 + 2 * i; table[(size_t)here + 1] == kind) { at.push_back(here); shop.push_back(s); value.push_back(table[(size_t)here]); }
        random.shuffle(value);
        no_twins(random, shop, value, std::vector<std::vector<bool>>(kRandoShops, std::vector<bool>(256)));
        for (size_t i = 0; i < at.size(); ++i) table[(size_t)at[i]] = (uint8_t)value[i];
    }
    return table;
}

/* Functions: a seed is made before main(), when a table of another file may still be empty. */
const std::vector<uint8_t> &bof4_rando_lesson_list() {
    static const std::vector<uint8_t> all = {0x99, 0x9B, 0x59, 0x9F, 0x80, 0x81, 0x7F, 0x8D, 0x5C, 0x82, 0x83, 0x57, 0x69, 0x71, 0x6E, 0x93, 0x91, 0x92, 0x94, 0x78,
        0x8B, 0x79, 0x58, 0x5A, 0x89, 0x6B, 0x56, 0x6F, 0x6C, 0x88, 0x6A, 0x77, 0x68, 0x70, 0x9D, 0x9E, 0x7B, 0x7A, 0x96};
    return all;
}
std::vector<uint8_t> bof4_rando_lessons(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<uint8_t> out = themselves();
    if (c.masters) among(out, key, "lessons", bof4_rando_lesson_list());
    return out;
}

/* The game's own numbers for the songs of places. Small games, scenes and pairs of songs that lie over each other stay. */
const std::vector<uint8_t> &bof4_rando_track_list(bool fights) {
    static const std::vector<uint8_t> wild = {0, 11, 12, 23, 24, 29, 30, 36, 38, 54, 55, 57, 71, 72, 74, 75, 76, 80, 81, 82, 95, 119, 121},
        calm = {14, 15, 31, 34, 35, 39, 40, 41, 47, 48, 49, 50, 51, 56, 63, 65, 73, 77, 78, 79, 85, 86, 87, 94, 116, 128};
    return fights ? wild : calm;
}
std::vector<uint8_t> bof4_rando_tracks(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<uint8_t> out = themselves();
    if (c.music) { among(out, key, "wild tracks", bof4_rando_track_list(true)); among(out, key, "calm tracks", bof4_rando_track_list(false)); }
    return out;
}

/* Shining Blade, Lifestealer, Ershin's shots, Stand Out and Primus belong to who learns them. */
int bof4_rando_spell_kind(int s) {
    if (s == 0xB1 || s == 0xB2 || s == 0xB3 || s == 0xB4 || s == 0xF0 || s == 0xCA) return 3;
    return s >= 0x2C && s <= 0x34 ? 0 : s >= 0x1F && s <= 0x2B ? 1 : 2;
}

std::vector<uint8_t> bof4_rando_spells(uint64_t key, const Bof4RandoChoice &c) {
    std::vector<uint8_t> out;
    for (const Bof4Learned &l : kLearned) out.push_back(l.spell);
    if (!c.spells) return out;
    Stream random(key, "spells");
    std::vector<std::vector<bool>> has(8, std::vector<bool>(256));
    for (const auto &known : kKnown) has[known[0]][known[1]] = true;            /* what they can do from the start stays */
    for (int kind = 0; kind < 3; ++kind) {
        std::vector<int> at, who, value;
        for (size_t i = 0; i < out.size(); ++i)
            if (bof4_rando_spell_kind(kLearned[i].spell) == kind) { at.push_back((int)i); who.push_back(kLearned[i].who); value.push_back(kLearned[i].spell); }
        random.shuffle(value);
        no_twins(random, who, value, has);
        for (size_t i = 0; i < at.size(); ++i) out[(size_t)at[i]] = (uint8_t)value[i];
    }
    return out;
}

bool bof4_rando_original_groups(const uint8_t *groups) {
    const uint32_t mark = (uint32_t)fnv(std::string((const char *)groups, kRandoGroups * kRandoGroupSize));
    return std::find(std::begin(kGroupMarks), std::end(kGroupMarks), mark) != std::end(kGroupMarks);
}

bool bof4_rando_groups(uint64_t key, const Bof4RandoChoice &c, uint8_t *groups) {
    if (!c.groups) return false;
    bool together[256] = {};
    uint8_t *who[kRandoGroups][6];
    for (int g = 0; g < kRandoGroups; ++g) {
        uint8_t *const row = groups + g * kRandoGroupSize;
        int n = 0;
        for (int i = 0; i < 6; ++i) { uint8_t *const at = row + 3 * i; who[g][i] = *at != 0xFF && (row[18] || row[19]) ? at : nullptr; n += who[g][i] != nullptr; }
        for (uint8_t *const at : who[g]) if (at && n > 1) together[*at] = true;
    }
    std::vector<uint8_t *> places;
    std::vector<uint8_t> all;
    for (auto &row : who) for (uint8_t *const at : row) if (at && together[*at]) { places.push_back(at); all.push_back(*at); }
    const std::string table((const char *)groups, kRandoGroups * kRandoGroupSize);
    Stream(key, "groups " + table).shuffle(all);
    for (size_t i = 0; i < places.size(); ++i) *places[i] = all[i];
    return !places.empty();
}

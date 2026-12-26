/* Proves the shuffle: python tools/rando/check.py builds and runs this for thousands of seeds.
 * Nothing lost, nothing doubled, nothing moved that must stay, no shop or character with a twin, the same seed twice the same. */
#include "../../src/bof4_rando_gen.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

static int s_seed;
static void need(bool good, const char *what) {
    if (good) return;
    std::printf("FAILED at seed %d: %s\n", s_seed, what);
    std::exit(1);
}
static int id(const Bof4Thing &t) { return t.kind << 16 | t.which << 8 | t.many; }

int main(int argc, char **argv) {
    const int seeds = argc > 2 ? std::atoi(argv[2]) : 2000;
    std::vector<uint8_t> groups;                        /* every map's eight groups, from the player's disc */
    if (argc > 1) { std::ifstream in(argv[1], std::ios::binary); groups.assign(std::istreambuf_iterator<char>(in), {}); }
    constexpr size_t kTable = kRandoGroups * kRandoGroupSize;
    need(!groups.empty() && groups.size() % kTable == 0, "the groups are not there");
    const auto &places = bof4_rando_places();
    const auto &learned = bof4_rando_learned();
    const uint8_t *const goods = bof4_rando_goods();
    std::set<int> flags;
    for (const Bof4Place &p : places) need(flags.insert(p.hidden << 8 | p.number).second, "every place once");
    long moved = 0, all = 0;
    std::vector<std::set<int>> seen(places.size());
    for (s_seed = 0; s_seed < seeds; ++s_seed) {
        const auto bit = [](int n) { return (s_seed >> n & 1) != 0; };
        const Bof4RandoChoice c{bit(0), bit(1), bit(2), bit(3), bit(4), bit(5), bit(6), bit(7)};
        const std::string name = "check " + std::to_string(s_seed);
        const uint64_t key = bof4_rando_key(name, c);
        const auto things = bof4_rando_things(key, c);
        need(things.size() == places.size(), "as many things as places");
        std::vector<int> before, after;
        for (size_t i = 0; i < places.size(); ++i) {
            before.push_back(id(places[i].thing)); after.push_back(id(things[i]));
            if (!(places[i].hidden ? c.hidden : c.chests)) need(before.back() == after.back(), "a place that stays");
            else { ++all; moved += before.back() != after.back(); seen[i].insert(after.back()); }
        }
        std::sort(before.begin(), before.end()); std::sort(after.begin(), after.end());
        need(before == after, "nothing lost, nothing doubled in chests and hiding places");
        need(bof4_rando_things(key, c) == things, "the same seed gives the same game");
        Bof4RandoChoice more = c;
        more.shops = !c.shops;
        need(bof4_rando_key(name, more) != key, "another choice is another key");

        const auto foes = bof4_rando_drops(key, c);
        before.clear(); after.clear();
        for (size_t i = 0; i < foes.size(); ++i)
            for (int d = 0; d < 2; ++d) {
                const Bof4Thing was = bof4_rando_foes()[i].things[d], is = foes[i].things[d];
                need(bof4_rando_stays(was) == bof4_rando_stays(is) && (!bof4_rando_stays(was) || was == is), "meat, straw and nothing stay with who leaves them");
                need(c.drops || was == is, "drops stay");
                before.push_back(id(was)); after.push_back(id(is));
            }
        std::sort(before.begin(), before.end()); std::sort(after.begin(), after.end());
        need(before == after, "nothing lost, nothing doubled in the drops");

        const auto table = bof4_rando_shops(key, c);
        std::map<int, int> sold;
        for (int s = 0; s < kRandoShops; ++s) {
            const uint8_t *const was = goods + s * kRandoShopSize, *const is = &table[(size_t)(s * kRandoShopSize)];
            need(was[0] == is[0], "a shop keeps its number of goods");
            need((c.shops && !bof4_rando_shop_stays(s)) || !std::memcmp(was, is, kRandoShopSize), "a shop that stays");
            std::set<int> here;
            for (int i = 0; i < was[0]; ++i) {
                need(was[3 + 2 * i] == is[3 + 2 * i], "a shop keeps its kinds");
                need(here.insert(is[2 + 2 * i] | is[3 + 2 * i] << 8).second, "no shop sells the same thing twice");
                ++sold[was[2 + 2 * i] | was[3 + 2 * i] << 8]; --sold[is[2 + 2 * i] | is[3 + 2 * i] << 8];
            }
        }
        for (const auto &[thing, n] : sold) need(!n, "nothing lost, nothing doubled in the shops");

        const auto once = [](const std::vector<uint8_t> &out, const std::vector<uint8_t> &list, bool on, const char *what) {
            std::set<int> found;
            for (const uint8_t a : list) { found.insert(out[a]); need(on || out[a] == a, what); }
            need(found == std::set<int>(list.begin(), list.end()), what);
            const std::set<int> in(list.begin(), list.end());
            for (int a = 0; a < 256; ++a) need(in.count(a) || out[(size_t)a] == a, what);
        };
        once(bof4_rando_lessons(key, c), bof4_rando_lesson_list(), c.masters, "every lesson once");
        for (const bool fights : {true, false}) {
            const auto tracks = bof4_rando_tracks(key, c);
            std::set<int> found, list(bof4_rando_track_list(fights).begin(), bof4_rando_track_list(fights).end());
            for (const int t : list) { found.insert(tracks[(size_t)t]); need(c.music || tracks[(size_t)t] == t, "songs stay"); }
            need(found == list, "every song once, with others of its sort");
        }

        const auto spells = bof4_rando_spells(key, c);
        std::set<int> who;
        std::map<int, int> known;
        need(spells.size() == learned.size(), "as many spells as levels");
        for (size_t i = 0; i < spells.size(); ++i) {
            need(bof4_rando_spell_kind(spells[i]) == bof4_rando_spell_kind(learned[i].spell), "a spell for one of its sort");
            need((c.spells && bof4_rando_spell_kind(learned[i].spell) != 3) || spells[i] == learned[i].spell, "a spell that stays");
            need(who.insert(learned[i].who << 8 | spells[i]).second || !c.spells, "nobody learns the same twice");
            ++known[learned[i].spell]; --known[spells[i]];
        }
        for (const auto &[spell, n] : known) need(!n, "nothing lost, nothing doubled in the spells");

        for (size_t at = 0; at < groups.size(); at += kTable) {
            uint8_t made[kTable], twice[kTable];
            const uint8_t *const was = &groups[at];
            std::memcpy(made, was, kTable); std::memcpy(twice, was, kTable);
            need(bof4_rando_original_groups(was), "the disc's own groups are known");
            bof4_rando_groups(key, c, made); bof4_rando_groups(key, c, twice);
            need(!std::memcmp(made, twice, kTable), "the same groups twice");
            int count[256] = {};
            for (size_t g = 0; g < kRandoGroups; ++g) {
                const uint8_t *const a = was + g * kRandoGroupSize, *const b = made + g * kRandoGroupSize;
                need(a[18] == b[18] && a[19] == b[19], "how often a group comes");
                need(c.groups || !std::memcmp(a, b, kRandoGroupSize), "groups stay");
                int n = 0;
                for (int i = 0; i < 6; ++i) {
                    need((a[3 * i] == 0xFF) == (b[3 * i] == 0xFF) && a[3 * i + 1] == b[3 * i + 1] && a[3 * i + 2] == b[3 * i + 2], "as many enemies in the same places");
                    if (a[3 * i] != 0xFF) { ++n; ++count[a[3 * i]]; --count[b[3 * i]]; }
                }
                if (!a[18] && !a[19]) need(!std::memcmp(a, b, kRandoGroupSize), "a group for a scene stays");
            }
            for (const int n : count) need(!n, "the same enemies on the map");
        }
    }
    size_t few = 1000;
    for (const auto &s : seen) few = std::min(few, s.size());
    std::printf("%d seeds, %zu places, %zu maps with fights: all good. %.1f%% of the things lie elsewhere; every place has held at least %zu different ones.\n",
                seeds, places.size(), groups.size() / kTable, all ? 100.0 * (double)moved / (double)all : 0, few);
}

/* The Dengeki Store: a shop in a wood south-west of Mt. Glom, made with a Japanese magazine and closed in the English version.
 *
 * Both maps are still on the disc, with everything in them; only the way there is never opened and the lines are Japanese. The
 * switch opens the way once the party can go to Mt. Glom, and puts English lines in when one of the two maps is entered, and the two
 * shopkeepers' faces, which the English version still has elsewhere. Our own translation, in the way of speaking the English
 * version gives the other Manillos. Where the two maps and the story bits are is
 * from the documentation of bof4-recomp; navarchos, Ratty and FlamePurge reopened the store first, in a patch for the disc. */
#include "bof4_where.h"
#include "bof4_options.h"
#include "cpu_state.h"
#include "mod_plugins.h"

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <vector>

#ifndef BOF4_JAPAN
namespace {

constexpr uint32_t kMap = us(0x8011C944), kWood = 0x0444, kStore = 0x0234, kWorld = 0x0805;
constexpr uint32_t kGlom = us(0x8011B883), kGlomBit = 0x04;                /* story bits: the way to Mt. Glom is known; */
constexpr uint32_t kDoor = us(0x8011B889), kRoad = us(0x8011B88C), kBit = 0x20;      /* the store is open; its road is shown */
constexpr uint32_t kTexts = us(0x80010000), kCount = 256;     /* 256 places, then the lines */

struct Line { const char *text; uint32_t size; };
#define LINE(s) {s, sizeof(s)}                         /* some codes in a line are 0, so its length counts */

/* \1 a new line, \2 a new page, \27 face colours: whose box it is, \34\0 no name, \24 a question and how it is laid out,
 * \11 number kind: the name of an item, \5\3 ... \6 in another colour. */
#define SHOPKEEPER LINE("\27\1\1\"You came all zis way?\1'Ow kind of you!\2\34\0We sell many zings\1nobody else 'as!\"\24\204\14\224" \
                        "Buy\1Sell\1Trade\1Never mind")
const Line kLines[] = {
    LINE("Dengeki Store"),
    LINE("\27\0\0\"Welcome, welcome!\1Try your luck in\1zee lottery!\""),
    LINE("\27\0\0\34\0\"What will it be?\"\24\202\14\224" "Buy a ticket\1How does it work?\1Look at my ticket\1Never mind"),
    LINE("\27\0\0\"Hmm? Pardon, but you\1'ave not enough\1money.\""),
    LINE("\27\0\0\13\"What a pity! All zee\1tickets for zis\1drawing are sold.\""),
    LINE("\27\0\0\"Now you choose zee\1number of your\1ticket.\""),
    LINE("\27\0\0\"Is zis right?\"\24\202\14\202Yes\1No"),
    LINE("\27\0\0\"'Ere you are. Take\1good care of it!\"\2\27\377\377\1    You got a \5\3\11S\0\6!"),
    LINE("\27\0\0\"One ticket is only\1" "300 zenny.\2You choose zee number\1yourself when you buy\1it.\2Come back a while\1"
         "later, and we tell\1you who 'as won.\2" "First prize: 5 numbers\1Second prize: 3\1Third prize: 1\2"
         "Zee third prize is\1" "3,000 zenny, zee second\1" "30,000 zenny,\2and zee first prize\1is 300,000 zenny!\2"
         "Well? If you do not\1buy zis, what will you\1ever buy?\""),
    LINE("\27\0\0\13\"But you 'ave not a\1single ticket!\""),
    LINE("\27\0\0\"Do come again!\""),
    LINE("\27\0\0\"You come at just zee\1right time!\2We 'ave zee winning\1numbers you waited for\1so long!\2"
         "Is yours one of zem?\""),
    LINE("\27\0\0\"Zen let me check zis\1ticket for you.\""),
    LINE("\27\0\0\"...\13\13Z-\13zis is...\1Incredible!\2M-my friend, \13\1what luck you 'ave!\2\34\0Zee first prize!\1"
         "300,000 zenny,\1all yours!\2I did not zink zis\1could 'appen...\""),
    LINE("\27\0\0\"Oh! \13My friend, \1you did it!\2\34\0" "Second prize!\1" "30,000 zenny!\2"
         "Now you are 'appy you\1bought a ticket, no?\""),
    LINE("\27\0\0\"\13We 'ave...\13a winner!\2\34\0" "Third prize!\1" "3,000 zenny!\2Spend zem wisely.\""),
    LINE("\27\0\0\"...Alas, zis one wins\1nozing.\2Well, zere is always\1zee next time!\""),
    SHOPKEEPER, SHOPKEEPER, SHOPKEEPER, SHOPKEEPER, SHOPKEEPER, SHOPKEEPER,
    LINE("\27\0\0\"Ah, zose? Take one\1if you like...\2Zey are all rusty, so\1nobody will buy zem.\""),
    LINE("\1    You got a \5\3\11S\1\6!"),
    LINE("There is a rusty sword\1here..."),
    LINE("\20\2         Item shop\1     \5\2\25\11Dengeki Store\25\12\6\1      15 steps ahead"),
};

bool wanted() {
    static unsigned seen = ~0u;
    static bool on;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        on = bof4_option_index("uncut.store") > 0;
    }
    return on;
}

bool japanese() {
    return psx_mod_read_half(kTexts) == 2 * kCount && psx_mod_read_half(kTexts + 2) == 2 * kCount + 7
        && psx_mod_read_word(kTexts + 2 * kCount) == 0x64988BA2;       /* the first four of "Dengeki" */
}

/* The two Manillos' faces were taken out of the store's file. They are the same picture in two colours, and the file of another
 * map has both: put that picture and the colours where the text box looks for faces 0 and 1. */
constexpr uint32_t kLoadImage = us(0x8016BBBC), kFree = us(0x80012000);        /* (rectangle, picture); far behind the lines */
constexpr uint32_t kFaces = 0x1E080200, kColours = us(0x80037C00);         /* the parts of a map's file; the second is also where it stays */
constexpr uint32_t kShown = 0x4000;                                    /* from the colours to the copy that is shown */
constexpr uint32_t kFaceX = 962, kFaceY = 256, kFaceW = 10, kFaceH = 48;     /* video memory, two bytes a step */

void upload(CPUState *cpu, uint32_t slot, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *picture) {
    const uint32_t at = kFree + slot * 0x400;
    const uint16_t rect[] = {(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h};
    for (uint32_t i = 0; i < 4; i++) psx_mod_write_half(at + 2 * i, rect[i]);
    for (uint32_t i = 0; i < 2 * w * h; i++) psx_mod_write_byte(at + 8 + i, picture[i]);
    psx_mod_call_guest(cpu, kLoadImage, cpu->gpr[31], at, at + 8, 0, 0);
}

void faces(CPUState *cpu) {
    static const char file_name[] = "BIN/WORLD/AREAM000.EMI";
    uint32_t size = 0;
    if (!psx_mod_read_disc_file(file_name, nullptr, 0, &size) || size < 0x800) return;
    std::vector<uint8_t> file(size);
    if (!psx_mod_read_disc_file(file_name, file.data(), size, &size)) return;
    const auto word = [&](uint32_t at) { uint32_t v = 0; if (at + 4 <= file.size()) std::memcpy(&v, &file[at], 4); return v; };
    uint32_t sheet = 0, colours = 0;
    for (uint32_t i = 0, at = 0x800; i < word(0) && i < 100; at += (word(16 + 16 * i) + 0x7FF) & ~0x7FFu, i++) {
        if (word(20 + 16 * i) == kFaces && word(16 + 16 * i) >= 8192) sheet = at;
        if (word(20 + 16 * i) == kColours && word(16 + 16 * i) >= 128) colours = at;
    }
    if (!sheet || !colours || sheet + 8192 > file.size() || colours + 128 > file.size()) return;
    uint8_t face[2 * kFaceW * kFaceH];                 /* face 5; a sheet is stored in squares of 64 bytes by 32 rows */
    for (uint32_t y = 0; y < kFaceH; y++)
        for (uint32_t x = 0; x < 2 * kFaceW; x++) {
            const uint32_t from = 4 + 5 * 2 * kFaceW + x, tile = y / 32 * 2 + from / 64, at = sheet + tile * 2048 + y % 32 * 64 + from % 64;
            face[y * 2 * kFaceW + x] = at < file.size() ? file[at] : 0;
        }
    for (uint32_t i = 0; i < 2; i++) {
        upload(cpu, i, kFaceX + i * kFaceW, kFaceY, kFaceW, kFaceH, face);
        for (uint32_t k = 0; k < 32; k++) {            /* the lottery's is orange, the shop's green */
            const uint8_t c = file[colours + (i ? 0x40 : 0x60) + k];
            psx_mod_write_byte(kColours + 32 * i + k, c);
            psx_mod_write_byte(kColours + kShown + 32 * i + k, c);         /* the copy that fades and goes to the screen */
        }
    }
}

bool way_open() { return wanted() && (psx_mod_read_byte(kGlom) & kGlomBit); }

void set_way(bool open) {
    for (uint32_t at : {kDoor, kRoad}) {
        const uint8_t was = psx_mod_read_byte(at), now = open ? was | kBit : was & ~kBit;
        if (now != was) psx_mod_write_byte(at, now);
    }
}

}  // namespace

/* The way is open exactly while the switch is on. The world map draws its roads when it is loaded: they don't change while
 * it is on screen, and nobody is shut in, or left standing on a road that is gone. */
void bof4_store_step(void) {
    const uint32_t map = psx_mod_read_half(kMap);
    const bool open = way_open();
    if (map == kWorld || (!open && (map == kWood || map == kStore))) return;
    set_way(open);
}

/* A map was just loaded, and nobody in it has said anything yet. */
void bof4_store_arrive(CPUState *cpu) {
    const uint32_t map = psx_mod_read_half(kMap);
    if (map == kWorld && way_open()) set_way(true);                        /* a save made on the world map */
    if (!wanted() || (map != kWood && map != kStore) || !japanese()) return;
    uint32_t at = 2 * kCount;
    for (uint32_t i = 0; i < kCount; i++) {
        psx_mod_write_half(kTexts + 2 * i, (uint16_t)at);
        if (i >= std::size(kLines)) continue;                              /* the rest are empty and share one place */
        for (uint32_t k = 0; k < kLines[i].size; k++) psx_mod_write_byte(kTexts + at++, (uint8_t)kLines[i].text[k]);
    }
    psx_mod_write_byte(kTexts + at, 0);
    if (map == kStore) faces(cpu);
}
#else                                                  /* the Japanese disc has the store, and its way is open */
void bof4_store_step(void) {}
void bof4_store_arrive(CPUState *) {}
#endif

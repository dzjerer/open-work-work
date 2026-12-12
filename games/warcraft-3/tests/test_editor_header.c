/*
 * test_editor_header.c - the map's HM3W header at a save (games/warcraft-3/common/w3_mapdoc.c,
 * docs/editor/map-header.md) with test_editor.h's hand, in each edition. World Editor 1.29.2 writes the 512 bytes
 * before the archive fresh at every save, from war3map.w3i: the magic, a zero, the map's name as its text, its flags
 * and the count of its user slots, then zeros; the game's map list reads them without opening the archive. The editor
 * kept an opened map's header as read, so a map renamed with ed_mapinfo (or Map Properties) and saved still showed
 * its old name, flags and player count in the list. The fixture maps are bare archives (tools/wc3fixturegen.py), with
 * two user players and a computer: the opened map's test puts a header in World Editor's form before one, written
 * from its own war3map.w3i. The commands run from the command buffer in the host's real loop, as a bridge request's
 * lines do.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_props.h"

#define TH_HEADER 512 // bytes; World Editor's HM3W header before the archive, as all 187 maps of the 1.29.2 install

/* An edition: its fs_expansion, the fixture, the copy with a header, New Map's renamed map, the bare one saved. */
static struct {
    cstring_t expansion, fixture, map, renamed, raw;
    bool tft;
} const th_editions[] = {
    { "0", TE_PATHING, "Maps\\Header\\Map.w3m", "Maps\\Header\\New.w3m", "Maps\\Header\\Raw.w3m", false },
    { "1", TE_PATHING_TFT, "Maps\\Header\\Map.w3x", "Maps\\Header\\New.w3x", "Maps\\Header\\Raw.w3x", true },
};

/* A saved map as the map list and the game see it: its first TH_HEADER bytes, whether its archive starts right after
 * them, and its war3map.w3i's name (as its text), flags, user slots and players read back through the game's codecs. */
typedef struct {
    uint8_t head[TH_HEADER];
    bool behind;    /* "MPQ\x1a" at TH_HEADER */
    uint32_t magic; /* the file's first four bytes */
    char name[128];
    char *ref;      /* war3map.w3i's name field: a TRIGSTR_ reference or the text */
    uint32_t flags, users, players; /* users: players of type 1 (kPlayerTypeHuman); players: all of them */
} thSaved_t;

static uint32_t th_edition, th_ran;
static uint8_t th_written[TH_HEADER];          /* the header the opened map's test put before the fixture's archive */
static uint32_t th_flags, th_users, th_players; /* the fixture's war3map.w3i flags, user slots and players */
/* A user slot and a computer for slots the fixture leaves empty (it has players 0, 2 and 4) */
static cstring_t const th_add = "ed_player 3 user orc Red Horde\ned_player 5 computer undead Blue Host";

/* Commands into the buffer, and a cvar set after them: they all ran when th_done has the count. */
static void TH_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset th_done %u\n", cmds, ++th_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

/* World Editor's header for a name, flags and a count of user slots, byte by byte: the magic, a zero, the name and its
 * NUL, the flags, the count, zeros to TH_HEADER. */
static void TH_Header(uint8_t out[TH_HEADER], cstring_t name, uint32_t flags, uint32_t users) {
    uint32_t const magic = MAKEFOURCC('H', 'M', '3', 'W');
    size_t const len = strlen(name);
    memset(out, 0, TH_HEADER);
    memcpy(out, &magic, 4), memcpy(out + 8, name, len), memcpy(out + 9 + len, &flags, 4);
    memcpy(out + 13 + len, &users, 4);
}

/* war3map.w3i's user slots: what the header counts, as all 337 maps of the 1.29.2 install do. */
static uint32_t TH_Users(w3iFile_t const *w3i) {
    uint32_t n = 0;
    FOR_EACH_ARRAY(w3iPlayer_t, p, w3i->playerList) n += p->type == kPlayerTypeHuman;
    return n;
}

/* A map's war3map.w3i and war3map.wts from its bytes; false when it does not open. */
static bool TH_Info(w3MapDoc_t *doc, uint8_t const *bytes, uint32_t size, w3iFile_t const **w3i, wtsFile_t const **wts) {
    char err[160] = "";
    bool const ok = bytes && W3Map_Open(doc, bytes, size, err, sizeof(err));
    if (!ok) return fprintf(stderr, "test_editor_header: the map does not open: %s\n", err), false;
    W3Map_Decode(doc);
    w3MapFile_t const *wf = W3Map_Find(doc, "war3map.w3i"), *sf = W3Map_Find(doc, "war3map.wts");
    *w3i = wf ? wf->data : NULL, *wts = sf ? sf->data : NULL;
    T_NOT_NULL(*w3i);
    return *w3i != NULL;
}

/* The map the editor saved at a user map path. */
static bool TH_ReadSaved(cstring_t path, thSaved_t *s) {
    uint32_t size = 0;
    uint8_t *bytes = TE_ReadSaved(path, &size);
    w3iFile_t const *w3i;
    wtsFile_t const *wts;
    w3MapDoc_t doc;
    memset(s, 0, sizeof(*s));
    T_ASSERT(bytes && size > TH_HEADER + 4);
    if (!bytes || size <= TH_HEADER + 4) return free(bytes), false;
    uint32_t const archive = MAKEFOURCC('M', 'P', 'Q', 0x1a);
    memcpy(s->head, bytes, TH_HEADER), memcpy(&s->magic, bytes, 4);
    s->behind = !memcmp(bytes + TH_HEADER, &archive, 4);
    bool const ok = TH_Info(&doc, bytes, size, &w3i, &wts);
    if (ok) {
        snprintf(s->name, sizeof(s->name), "%s", W3_TextOf(wts, w3i->name));
        s->ref = strdup(w3i->name ? w3i->name : ""), s->flags = w3i->flags;
        s->users = TH_Users(w3i), s->players = ARRAY_COUNT(w3i->playerList);
        W3Map_Free(&doc);
    }
    free(bytes);
    return ok;
}

/* The saved map's header is World Editor's for its war3map.w3i: the name it shows, its flags and user slots. */
static void TH_CheckHeader(thSaved_t const *s, cstring_t name) {
    uint8_t want[TH_HEADER];
    TH_Header(want, name, s->flags, s->users);
    T_STREQ(s->name, name);
    T_STREQ((char const *)s->head + 8, name);
    T_ASSERT(s->behind);
    T_ASSERT(!memcmp(s->head, want, TH_HEADER));
}

/* The fixture's archive behind a header in World Editor's form from its own war3map.w3i, as a map of the user's. */
static void TH_WriteHeaded(void) {
    void *buf;
    PATHSTR disk;
    w3iFile_t const *w3i;
    wtsFile_t const *wts;
    w3MapDoc_t doc;
    int const size = FS_ReadFileQ3(th_editions[th_edition].fixture, &buf);
    T_ASSERT(size > 0);
    if (size <= 0) return;
    if (TH_Info(&doc, buf, (uint32_t)size, &w3i, &wts)) {
        th_flags = w3i->flags, th_users = TH_Users(w3i), th_players = ARRAY_COUNT(w3i->playerList);
        TH_Header(th_written, W3_TextOf(wts, w3i->name), th_flags, th_users);
        W3Map_Free(&doc);
    }
    T_ASSERT(FS_UserMapDiskPath(th_editions[th_edition].map, disk, sizeof(disk)));
    FILE *f = fopen(disk, "wb");
    T_NOT_NULL(f);
    if (f) {
        T_EQ(fwrite(th_written, 1, TH_HEADER, f), (size_t)TH_HEADER);
        T_EQ(fwrite(buf, 1, (size_t)size, f), (size_t)size);
        fclose(f);
    }
    FS_FreeFile(buf);
}

/* The headed copy opened and saved in place unchanged: the file as it was, the header World Editor wrote included.
 * An edit of the author only: World Editor's melee rule (ed_melee.c) judges the fixture, whose custom triggers make
 * it no melee map, and takes war3map.w3i's melee flag off, so the header's flags follow while its name and count
 * stay. Then renamed, given a user and a computer player and, in The Frozen Throne's format, a water tint (another
 * flag), saved again: the header names the new name, the flags and one more user slot, not two more players. */
static void TH_StepOpened(void) {
    thSaved_t s;
    char cmds[256];
    cstring_t const map = th_editions[th_edition].map;
    cstring_t const tint = th_editions[th_edition].tft ? "ed_atmosphere water 10 20 30\n" : "";
    if (Cvar_Integer("th_done", 0) != (int)th_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_STREQ(ed.doc.path, map);
        T_ASSERT(ed.doc.disk[0] != '\0'); /* a map of the user's folder: ed_save writes it in place */
        TH_Run("ed_save");
        break;
    case 1:
        T_ASSERT(TH_ReadSaved(map, &s));
        T_ASSERT(!memcmp(s.head, th_written, TH_HEADER)); /* the header World Editor wrote, byte for byte */
        T_EQ(s.flags, th_flags);
        free(s.ref);
        TH_Run("ed_mapinfo author Someone Else\ned_save");
        break;
    case 2:
        T_ASSERT(TH_ReadSaved(map, &s));
        T_ASSERT(th_flags & melee_map);
        T_EQ(s.flags, th_flags & ~(uint32_t)melee_map);
        T_EQ(s.users, th_users);
        TH_CheckHeader(&s, "Pathing fixture");
        free(s.ref);
        snprintf(cmds, sizeof(cmds), "ed_mapinfo name Renamed Map\n%s\n%sed_save", th_add, tint);
        TH_Run(cmds);
        break;
    case 3:
        T_ASSERT(TH_ReadSaved(map, &s));
        T_EQ(th_users, 2u); /* the fixture's: two users and a computer */
        T_EQ(th_players, 3u);
        T_EQ(s.users, th_users + 1);
        T_EQ(s.players, th_players + 2);
        if (th_editions[th_edition].tft) T_EQ(s.flags, (th_flags & ~(uint32_t)melee_map) | W3I_WATER_TINT);
        TH_CheckHeader(&s, "Renamed Map");
        free(s.ref);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_header, a_saved_map_writes_its_header_from_its_properties) {
    FOR_LOOP(e, sizeof(th_editions) / sizeof(*th_editions)) {
        th_edition = e, th_ran = 0;
        TE_Begin(TH_StepOpened);
        Cvar_Set("fs_expansion", th_editions[e].expansion);
        Cvar_Set("th_done", "0");
        TH_WriteHeaded();
        FS_AddUserMapsDirectory(); /* as the game does at its start (common/main.c): the user's maps open */
        TE_Run(th_editions[e].map);
        T_EQ(te.stage, 4u);
        TE_RemoveSaved(th_editions[e].map);
    }
    Cvar_Set("fs_expansion", "0");
}

/* New Map's map names itself through war3map.wts (TRIGSTR_001): renamed, its text changes in place, and the header
 * Save As writes holds the text, not the reference. */
static void TH_StepNewMap(void) {
    thSaved_t s;
    char cmds[256];
    if (Cvar_Integer("th_done", 0) != (int)th_ran) return;
    switch (te.stage) {
    case 0:
        TH_Run("ed_newmap 32 32 L 2");
        break;
    case 1:
        T_ASSERT(ed.doc.open && ed.doc.w3i && !strncmp(ed.doc.w3i->name, "TRIGSTR_", 8));
        snprintf(cmds, sizeof(cmds), "ed_mapinfo name Renamed New Map\ned_saveas %s", th_editions[th_edition].renamed);
        TH_Run(cmds);
        break;
    case 2:
        T_ASSERT(TH_ReadSaved(th_editions[th_edition].renamed, &s));
        T_ASSERT(s.ref && !strncmp(s.ref, "TRIGSTR_", 8)); /* still a reference: its entry took the new text */
        TH_CheckHeader(&s, "Renamed New Map");
        free(s.ref);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_header, a_new_maps_header_names_it_by_its_text) {
    FOR_LOOP(e, sizeof(th_editions) / sizeof(*th_editions)) {
        th_edition = e, th_ran = 0;
        TE_Begin(TH_StepNewMap);
        Cvar_Set("fs_expansion", th_editions[e].expansion);
        Cvar_Set("th_done", "0");
        TE_Run(NULL);
        T_EQ(te.stage, 3u);
        TE_RemoveSaved(th_editions[e].renamed);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A map read without a header (a bare archive, as the fixtures are, which World Editor never writes) is saved without
 * one, renamed or not: the file starts with the archive. */
static void TH_StepRaw(void) {
    thSaved_t s;
    char cmds[256];
    if (Cvar_Integer("th_done", 0) != (int)th_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        snprintf(cmds, sizeof(cmds), "ed_mapinfo name Bare Map\ned_saveas %s", th_editions[th_edition].raw);
        TH_Run(cmds);
        break;
    case 1:
        T_ASSERT(TH_ReadSaved(th_editions[th_edition].raw, &s));
        T_EQ(s.magic, (uint32_t)MAKEFOURCC('M', 'P', 'Q', 0x1a));
        T_STREQ(s.name, "Bare Map");
        free(s.ref);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_header, a_map_without_a_header_is_saved_without_one) {
    FOR_LOOP(e, sizeof(th_editions) / sizeof(*th_editions)) {
        th_edition = e, th_ran = 0;
        TE_Begin(TH_StepRaw);
        Cvar_Set("fs_expansion", th_editions[e].expansion);
        Cvar_Set("th_done", "0");
        TE_Run(th_editions[e].fixture);
        T_EQ(te.stage, 2u);
        TE_RemoveSaved(th_editions[e].raw);
    }
    Cvar_Set("fs_expansion", "0");
}

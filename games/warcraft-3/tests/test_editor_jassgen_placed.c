/*
 * test_editor_jassgen_placed.c - the globals World Editor 1.29.2 declares for the placed units and destructables a GUI
 * trigger names, and what they change in the whole script (w3_jassgen_units.c's W3_JassPlaced, w3_jassgen_whole.c,
 * docs/editor/map-script.md). The maps are the fixture's Launch-generated ones (New Map's map with a Footman) with
 * more Footmen and a destructable placed as the palettes place them; the triggers are made here, with a
 * UI\TriggerData.txt of their own. World Editor declares a placement for each reference in what it writes of the
 * triggers, a custom text's included: one only in a disabled function or a disabled trigger is not declared.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_jassgen.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TP_UNITS 6  // Footmen the test names: three by GUI functions, one in a disabled function, one in a disabled
                    // trigger, one in a custom text
#define TP_LINE 160 // bytes; one line of the script the test looks for

/* The functions the triggers name, with their parameters' types; the event and the call are Blizzard.j's. */
static char const tp_data[] = "[TriggerEvents]\n"
                              "TriggerRegisterDeathEvent=0,widget\n"
                              "[TriggerActions]\n"
                              "UnitDropItem=0,unit,integer\n"
                              "PauseAllUnitsBJ=0,boolean\n"
                              "IfThenElseMultiple=1,nothing\n"
                              "[TriggerCalls]\n"
                              "IsUnitAliveBJ=0,0,boolean,unit\n";

/* The edition a test runs in: its fs_expansion, the fixture map, war3map.wtg's version. */
static struct {
    cstring_t expansion, map;
    uint32_t wtg;
} const tp_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", WTG_ROC },
    { "1", "Maps\\Launch-generated.w3x", WTG_TFT },
};

/* One edition's map, placed objects and triggers: the Footmen's variables (0, 1 and 3 named by the GUI trigger, 2 in
 * its disabled action, 4 by the disabled trigger, 5 by the custom text) and the destructable's. */
static struct {
    char unit[TP_UNITS][32], dest[32], text[TP_LINE];
    float pos[TP_UNITS][2];
    wtgParam_t p[TP_UNITS + 2][2], call_p[1];
    wtgFunc_t call, then[1], drop[6], off[1]; /* drop: Drop's event, then its five actions */
    wtgTrigger_t trig[3];
    w3Triggers_t t;
    stbIniCache_t data;
    char *data_text;
    w3JassData_t jd;
    w3JassIn_t in;
} tp;

static bool TP_NoAbility(uint32_t id) { return (void)id, false; }
static int TP_NoFile(cstring_t name, void **buf) { return (void)name, *buf = NULL, -1; }
static void TP_Release(void *buf) { (void)buf; }

/* A variable parameter naming a placement, and an integer's. */
static wtgParam_t TP_Var(char const *name) { return (wtgParam_t){ .type = WTG_VARIABLE, .value = (char *)name }; }
static wtgParam_t TP_Zero(void) { return (wtgParam_t){ .type = WTG_STRING, .value = (char *)"0" }; }

/* UnitDropItem( unit, 0 ), its parameters in row k of tp.p. */
static wtgFunc_t TP_Drop(uint32_t k, char const *unit, bool on) {
    tp.p[k][0] = TP_Var(unit), tp.p[k][1] = TP_Zero();
    wtgFunc_t f = { .kind = WTG_ACTION, .name = (char *)"UnitDropItem", .enabled = on, .params = tp.p[k] };
    return ARRAY_COUNT(f.params) = 2, f;
}

/* Footmen and a destructable placed in the open map; their variables, as World Editor names them. */
static bool TP_Place(void) {
    uint32_t n = 0;
    /* the Unit palette's object and owner, then the Doodad palette's, as clicks in them choose */
    edu.object = -1, edu.owner = 0;
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey("hfoo")) edu.object = (int32_t)(o - edu.objects);
    T_ASSERT(edu.object >= 0);
    FOR_LOOP(i, TP_UNITS - 1) T_ASSERT(Ed_UnitPlaceAt(-300 + 100.0f * i, 300));
    edd.object = -1;
    FOR_LOOP(i, ARRAY_COUNT(edd.objects)) if (edd.objects[i].row->id == FS_SLKKey("XBar")) edd.object = (int32_t)i;
    T_ASSERT(edd.object >= 0);
    T_ASSERT(Ed_PlaceAt(-400, -200));
    unitsFile_t const *units = ed.doc.place[LAYER_UNITS];
    dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
    FOR_LOOP(i, units ? ARRAY_COUNT(units->units) : 0) {
        dooUnit_t const *u = &units->units[i];
        if (u->id != FS_SLKKey("hfoo") || n == TP_UNITS) continue;
        snprintf(tp.unit[n], sizeof(tp.unit[n]), "gg_unit_hfoo_%04u", u->editorId);
        tp.pos[n][0] = u->pos[0], tp.pos[n][1] = u->pos[1], n++;
    }
    dooDoodad_t const *d = doo && ARRAY_COUNT(doo->doodads) ? &doo->doodads[ARRAY_COUNT(doo->doodads) - 1] : NULL;
    if (d) snprintf(tp.dest, sizeof(tp.dest), "gg_dest_%.4s_%04u", (char const *)&d->id, d->editorId);
    tp.jd = (w3JassData_t){ .read = TP_NoFile, .release = TP_Release, .units = &edu.tables };
    tp.in = (w3JassIn_t){ .w3i = ed.doc.w3i, .w3e = ed.doc.w3e, .ability = TP_NoAbility, .units = units, .doo = doo,
                          .env = { "T", "U", "D", "N", "S" }, .data = &tp.jd };
    T_EQ(n, (uint32_t)TP_UNITS);
    return n == TP_UNITS && d;
}

/* The triggers: Drop's event names the destructable; its actions Footman 1, then 0 in a call's parameter, 2 in a
 * disabled action, 3 in the if's branch (The Frozen Throne; Reign of Chaos has no blocks, an action of its own), and
 * 1 again. Off is disabled and names 4; Text is a custom text that names 5. */
static void TP_Triggers(uint32_t e) {
    tp.p[TP_UNITS][0] = TP_Var(tp.dest);
    tp.drop[0] = (wtgFunc_t){ .kind = WTG_EVENT, .name = (char *)"TriggerRegisterDeathEvent", .enabled = 1, .params = tp.p[TP_UNITS] };
    ARRAY_COUNT(tp.drop[0].params) = 1;
    tp.call_p[0] = TP_Var(tp.unit[0]);
    tp.call = (wtgFunc_t){ .kind = WTG_CALL, .name = (char *)"IsUnitAliveBJ", .enabled = 1, .params = tp.call_p };
    ARRAY_COUNT(tp.call.params) = 1;
    tp.p[TP_UNITS + 1][0] = (wtgParam_t){ .type = WTG_FUNCTION, .value = (char *)"IsUnitAliveBJ", .hascall = 1, .call = &tp.call };
    tp.drop[1] = TP_Drop(0, tp.unit[1], true);
    tp.drop[2] = (wtgFunc_t){ .kind = WTG_ACTION, .name = (char *)"PauseAllUnitsBJ", .enabled = 1, .params = tp.p[TP_UNITS + 1] };
    ARRAY_COUNT(tp.drop[2].params) = 1;
    tp.drop[3] = TP_Drop(1, tp.unit[2], false);
    tp.then[0] = TP_Drop(2, tp.unit[3], true), tp.then[0].group = 1;
    if (e) {
        tp.drop[4] = (wtgFunc_t){ .kind = WTG_ACTION, .name = (char *)"IfThenElseMultiple", .enabled = 1, .subs = tp.then };
        ARRAY_COUNT(tp.drop[4].subs) = 1;
    } else tp.drop[4] = tp.then[0], tp.drop[4].group = 0;
    tp.drop[5] = TP_Drop(3, tp.unit[1], true);
    tp.off[0] = TP_Drop(4, tp.unit[4], true);
    snprintf(tp.text, sizeof(tp.text), "function InitTrig_Text takes nothing returns nothing\r\n"
             "    call UnitDropItem( %s, 0 )\r\nendfunction\r\n", tp.unit[5]);
    tp.trig[0] = (wtgTrigger_t){ .name = (char *)"Drop", .desc = (char *)"", .enabled = 1, .funcs = tp.drop };
    ARRAY_COUNT(tp.trig[0].funcs) = 6;
    tp.trig[1] = (wtgTrigger_t){ .name = (char *)"Off", .desc = (char *)"", .funcs = tp.off };
    ARRAY_COUNT(tp.trig[1].funcs) = 1;
    tp.trig[2] = (wtgTrigger_t){ .name = (char *)"Text", .desc = (char *)"", .enabled = 1, .custom = 1, .text = (uint8_t *)tp.text };
    ARRAY_COUNT(tp.trig[2].text) = (uint32_t)strlen(tp.text) + 1;
    tp.t = (w3Triggers_t){ .version = tp_editions[e].wtg, .triggers = tp.trig };
    ARRAY_COUNT(tp.t.triggers) = 3;
}

/* The map opened and the objects placed, the triggers made and the data read; false, failed, when one is not. */
static bool TP_Open(editorExport_t const *ex, uint32_t e) {
    memset(&tp, 0, sizeof(tp));
    Cvar_Set("fs_expansion", tp_editions[e].expansion);
    T_ASSERT(ex->Init(tp_editions[e].map));
    T_ASSERT(TP_Place());
    tp.data_text = strdup(tp_data);
    T_ASSERT(tp.data_text && Stb_IniCacheLoadBuffer(&tp.data, tp.data_text));
    if (!tp.data_text || !tp.unit[TP_UNITS - 1][0] || !tp.dest[0]) return false;
    return TP_Triggers(e), true;
}

static void TP_Close(editorExport_t const *ex) {
    Stb_IniCacheFree(&tp.data), free(tp.data_text);
    W3_FreeJassData(&tp.jd);
    ex->Shutdown();
}

/* The whole script of the open map with tp's triggers, the caller's to free. */
static w3Text_t TP_Whole(void) {
    w3Text_t out = { 0 };
    W3_JassWhole(&tp.in, &(w3JassWhole_t){ "Placed", "Tester", "Sat Dec 12 12:00:00 2026", &tp.t, &tp.data }, "\r\n", &out);
    return out;
}

/* Whether the text holds s, and the line of a placement's global. */
static bool TP_Has(w3Text_t const *t, char const *s) { return t->text && strstr(t->text, s); }

static char const *TP_Global(cstring_t type, cstring_t name) {
    static char line[TP_LINE];
    return snprintf(line, sizeof(line), "    %-23s %-26s = null\r\n", type, name), line;
}

/* World Editor declares a global for each placed unit, then each destructable, that what it writes of the triggers
 * names, in an event, an action, a call's parameter, a block's branch or a custom text, once: the triggers' globals
 * are followed by Footmen 1, 0, 3 and 5, then the destructable. Unit Creation sets those Footmen's globals and creates
 * the others with u; the destructable gets a CreateAllDestructables of its own, which main calls. A Footman named
 * only in a disabled function or a disabled trigger gets no global. */
TEST(editor_jassgen_placed, a_gui_triggers_units_and_destructable_get_their_globals_and_creation) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, 2) {
        char block[TP_LINE * 6], line[TP_LINE];
        if (!TP_Open(&ex, e)) {
            ex.Shutdown();
            continue;
        }
        w3Text_t out = TP_Whole();
        T_ASSERT(TP_Has(&out, "endglobals\r\n"));
        /* the last trigger's global, then the placements' in World Editor's grouping */
        snprintf(block, sizeof(block), "%s", TP_Global("trigger", "gg_trg_Text"));
        static uint32_t const declared[] = { 1, 0, 3, 5 };
        FOR_LOOP(i, 4) strncat(block, TP_Global("unit", tp.unit[declared[i]]), sizeof(block) - strlen(block) - 1);
        strncat(block, TP_Global("destructable", tp.dest), sizeof(block) - strlen(block) - 1);
        T_ASSERT(TP_Has(&out, block));
        FOR_LOOP(i, 4) {
            snprintf(line, sizeof(line), "    set %s = CreateUnit( p, 'hfoo', ", tp.unit[declared[i]]);
            T_ASSERT(TP_Has(&out, line));
        }
        static uint32_t const plain[] = { 2, 4 };
        FOR_LOOP(i, 2) {
            T_ASSERT(!TP_Has(&out, TP_Global("unit", tp.unit[plain[i]])));
            snprintf(line, sizeof(line), "    set u = CreateUnit( p, 'hfoo', %.1f, %.1f, ", tp.pos[plain[i]][0], tp.pos[plain[i]][1]);
            T_ASSERT(TP_Has(&out, line));
        }
        snprintf(line, sizeof(line), "    set %s = Create", tp.dest);
        T_ASSERT(TP_Has(&out, "function CreateAllDestructables takes nothing returns nothing\r\n") && TP_Has(&out, line));
        T_ASSERT(TP_Has(&out, "    call CreateAllDestructables(  )\r\n"));
        W3_TextFree(&out);
        TP_Close(&ex);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A script that declares the same globals in another order, as World Editor's own does: rewriting its Unit Creation
 * and destructables from the map's files writes them as the whole script made from the triggers does, so a map
 * whose script World Editor wrote comes back with the same globals and the same creation. */
TEST(editor_jassgen_placed, a_script_declaring_them_in_its_own_order_creates_them_the_same) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, 2) {
        if (!TP_Open(&ex, e)) {
            ex.Shutdown();
            continue;
        }
        w3Text_t out = TP_Whole(), units = { 0 }, dests = { 0 };
        char const *a = TP_Has(&out, TP_Global("unit", tp.unit[1])) ? strstr(out.text, TP_Global("unit", tp.unit[1])) : NULL;
        char const *b = a ? strstr(out.text, TP_Global("unit", tp.unit[3])) : NULL;
        T_ASSERT(a && b && a < b);
        if (a && b) {
            /* World Editor's script: the same lines, Footman 3's first */
            size_t const len = strlen(TP_Global("unit", tp.unit[3]));
            char *own = malloc(out.len + 1);
            T_NOT_NULL(own);
            if (own) {
                size_t const at = (size_t)(a - out.text), gap = (size_t)(b - a);
                memcpy(own, out.text, at), memcpy(own + at, b, len), memcpy(own + at + len, a, gap);
                memcpy(own + at + len + gap, b + len, out.len - (at + len + gap)), own[out.len] = '\0';
                T_ASSERT(strcmp(own, out.text) != 0);
                w3JassIn_t in = tp.in;
                uint32_t s0, e0;
                W3_JassRefs(own, out.len, &in.refs);
                W3_JassPart(&in, JG_UNITS, "\r\n", &units), W3_JassPart(&in, JG_DESTS, "\r\n", &dests);
                T_ASSERT(W3_JassFind(out.text, out.len, JG_UNITS, &s0, &e0) && units.len == e0 - s0);
                T_ASSERT(units.text && units.len == e0 - s0 && !memcmp(units.text, out.text + s0, units.len));
                T_ASSERT(W3_JassFind(out.text, out.len, JG_DESTS, &s0, &e0) && dests.len == e0 - s0);
                T_ASSERT(dests.text && dests.len == e0 - s0 && !memcmp(dests.text, out.text + s0, dests.len));
                free(own);
            }
        }
        W3_TextFree(&units), W3_TextFree(&dests), W3_TextFree(&out);
        TP_Close(&ex);
    }
    Cvar_Set("fs_expansion", "0");
}

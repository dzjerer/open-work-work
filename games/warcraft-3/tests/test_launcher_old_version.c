/*
 * test_launcher_old_version.c - a Warcraft III older than 1.29 is refused before it starts (issue #460: 1.27 started,
 * Reign of Chaos half worked and The Frozen Throne not at all). The detector reads the version from .build.info, from
 * Warcraft III.exe's version resource, or War3Patch.mpq (1.27 and older), and the launcher and chooser say why.
 */

#include "common/wc3data.h"
#include "test_launcher.h"

static void OV_Write(cstring_t dir, cstring_t name, void const *bytes, size_t size) {
    char path[MAX_PATHLEN + 64];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if ((f = fopen(path, "wb"))) fwrite(bytes, 1, size, f), fclose(f);
}

/* A stand-in Warcraft III.exe: filler, then a VS_FIXEDFILEINFO (signature, struct version, file version MS and LS)
 * at an odd offset, as the real one has it somewhere inside its resources. */
static void OV_Exe(cstring_t dir, uint16_t major, uint16_t minor, uint16_t patch, uint16_t build) {
    uint8_t exe[4096] = { 'M', 'Z' };
    uint32_t const words[] = { 0xFEEF04BD, 0x00010000, (uint32_t)major << 16 | minor, (uint32_t)patch << 16 | build };
    FOR_LOOP(w, 4) FOR_LOOP(b, 4) exe[3001 + w * 4 + b] = (uint8_t)(words[w] >> (b * 8));
    OV_Write(dir, "Warcraft III.exe", exe, sizeof(exe));
}

static void OV_Install(cstring_t name, string_t out) {
    snprintf(out, MAX_PATHLEN, "%s", Test_TempPath(name));
    test_wc3data_install(out, true);
}

TEST(wc3data, patch_127_with_war3patch_is_too_old) {
    PATHSTR dir;
    wc3Data_t data;
    char line[160];
    OV_Install("wc3data-127", dir);
    OV_Write(dir, "War3Patch.mpq", "MPQ", 3);
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_ASSERT(!data.roc && !data.tft && data.too_old);
    T_ASSERT(strstr(data.problem, "1.27 or older") && strstr(data.problem, "1.29.2"));
    WC3Data_Describe(&data, line, sizeof(line));
    T_STREQ(line, "Warcraft III 1.27 or older: too old, 1.29.2 needed");
}

TEST(wc3data, exe_version_below_129_is_too_old_and_129_plays) {
    PATHSTR dir;
    wc3Data_t data;
    char line[160];
    OV_Install("wc3data-128", dir);
    OV_Exe(dir, 1, 28, 5, 7680);
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_STREQ(data.version, "1.28.5.7680");
    T_ASSERT(data.too_old && strstr(data.problem, "1.28.5"));

    OV_Exe(dir, 1, 29, 2, 9231);
    T_ASSERT(WC3Data_Probe(dir, &data));
    T_ASSERT(!data.too_old && data.tft);
    WC3Data_Describe(&data, line, sizeof(line));
    T_STREQ(line, "Reign of Chaos + The Frozen Throne (1.29.2)");
}

/* Battle.net's own record wins: a 1.28 there is refused, and a War3Patch.mpq left over in a 1.29.2 folder is not. */
TEST(wc3data, build_info_version_decides_over_a_leftover_war3patch) {
    PATHSTR dir;
    wc3Data_t data;
    cstring_t const head = "Branch!STRING:0|Active!DEC:1|Version!STRING:0\n";
    char text[160];
    OV_Install("wc3data-buildinfo", dir);
    snprintf(text, sizeof(text), "%seu|1|1.28.6.7933\n", head);
    OV_Write(dir, ".build.info", text, strlen(text));
    T_ASSERT(!WC3Data_Probe(dir, &data) && data.too_old);

    snprintf(text, sizeof(text), "%seu|1|1.29.2.9232-legacy-tft\n", head);
    OV_Write(dir, ".build.info", text, strlen(text));
    OV_Write(dir, "War3Patch.mpq", "MPQ", 3);
    T_ASSERT(WC3Data_Probe(dir, &data) && !data.too_old);
}

/* The folder the launcher remembers turned out too old: the chooser opens and says which version and what it needs.
 * B then quits, as it does only with no install to go back to (with one it would close the chooser and time out). */
static void OV_StepRemembered(void) {
    if (lt.stage == 0 && LT_DrawnPart("1.27 or older is too old")) {
        T_ASSERT(LT_Chooser());
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
    }
}

TEST(launcher, a_too_old_folder_is_refused_with_its_version) {
    PATHSTR dir;
    LT_Begin(OV_StepRemembered);
    OV_Install("launcher-127", dir);
    OV_Write(dir, "War3Patch.mpq", "MPQ", 3);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_EQ(lt.starts, 0u);
}

/* Dropped on the chooser, a too-old folder is not taken: the chooser stays and says why. */
static char ov_drop[MAX_PATHLEN];
static void OV_StepDrop(void) {
    if (lt.stage == 0 && LT_Chooser()) LT_Drop(ov_drop), lt.stage++;
    else if (lt.stage == 1 && LT_DrawnPart("1.28.5 is too old")) {
        T_ASSERT(LT_Chooser());
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
    }
}

TEST(launcher, a_too_old_folder_dropped_on_the_chooser_is_explained) {
    LT_Begin(OV_StepDrop);
    OV_Install("launcher-128-drop", ov_drop);
    OV_Exe(ov_drop, 1, 28, 5, 7680);
    Cvar_Set("data", "");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_STREQ(Cvar_String("data", ""), "");
}

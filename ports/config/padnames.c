/* padnames.c - a title's own names for the pad's buttons (padnames.h): the file a title brings, the menu
 * entry made from it, and the lines for MiSTer.ini that keep its section [arcade] from such a title. */
#include "padnames.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const char *const STD[PAD_N] = { "A", "B", "X", "Y", "L", "R", "Select", "Start", "L2", "R2", "L3", "R3" };

const char *pad_std(int i) { return i >= 0 && i < PAD_N ? STD[i] : ""; }

/* a name main and the entry's XML take as it is: printable ASCII without the list's comma and XML's own */
static int name_ok(const char *s)
{
    size_t l = strlen(s);
    if (!l || l >= PAD_NAME)
        return 0;
    for (; *s; s++)
        if (*s < 0x20 || *s > 0x7e || strchr(",\"<>&|;", *s))
            return 0;
    return 1;
}

int pad_parse(const char *text, pad_names *p, char *err, size_t n)
{
    int seen[PAD_N] = { 0 }, ln = 0;
    for (int i = 0; i < PAD_N; i++)
        snprintf(p->names[i], PAD_NAME, "%s", STD[i]);
    p->given = 0;
    while (*text) {
        char line[200];
        size_t l = strcspn(text, "\n");
        snprintf(line, sizeof line, "%.*s", (int)(l < sizeof line - 1 ? l : sizeof line - 1), text);
        text += l + (text[l] == '\n');
        ln++;
        char *s = line, *e = line + strlen(line);
        while (e > s && isspace((unsigned char)e[-1]))
            *--e = 0;
        while (isspace((unsigned char)*s))
            s++;
        if (!*s || *s == '#')
            continue;
        char *name = s;
        while (*name && !isspace((unsigned char)*name))
            name++;
        if (*name)
            *name++ = 0;
        while (isspace((unsigned char)*name))
            name++;
        int b = 0;
        while (b < PAD_N && strcasecmp(s, STD[b]))
            b++;
        if (b == PAD_N) {
            snprintf(err, n, "line %d: %s is not a button (A B X Y L R Select Start L2 R2 L3 R3)", ln, s);
            return -1;
        }
        if (seen[b]) {
            snprintf(err, n, "line %d: %s has a line already", ln, STD[b]);
            return -1;
        }
        if (!name_ok(name)) {
            snprintf(err, n, "line %d: a name is 1 to %d characters without , \" < > & | and ;", ln, PAD_NAME - 1);
            return -1;
        }
        seen[b] = 1;
        snprintf(p->names[b], PAD_NAME, "%.*s", PAD_NAME - 1, name);
        p->given++;
    }
    if (!p->given) {
        snprintf(err, n, "no button named");
        return -1;
    }
    return 0;
}

int pad_mra(char *out, size_t n, const char *rbf, const char *setname, const pad_names *p)
{
    char names[PAD_N * PAD_NAME + 1] = "", defs[PAD_N * 8] = "";
    for (int i = 0; i < PAD_N; i++) {
        snprintf(names + strlen(names), sizeof names - strlen(names), "%s%s", i ? "," : "", p->names[i]);
        /* main hands the default list to the named buttons alone: one entry for each, none for a "-" */
        if (strcmp(p->names[i], "-"))
            snprintf(defs + strlen(defs), sizeof defs - strlen(defs), "%s%s", defs[0] ? "," : "", STD[i]);
    }
    int k = snprintf(out, n, "<misterromdescription>\n  <setname>%s</setname>\n  <rbf>%s</rbf>\n"
                     "  <buttons names=\"%s\" default=\"%s\"/>\n</misterromdescription>\n", setname, rbf, names, defs);
    return k < 0 || (size_t)k >= n ? -1 : k;
}

/* as main's set_arcade_root: the path up to the end of its first folder that starts with '_', the card's
 * top folder without one; the cores in "cores" below it */
void pad_cores_dir(const char *path, const char *card, char *out, size_t n)
{
    const char *p = strstr(path, "/_");
    if (p)
        p = strchr(p + 1, '/');
    if (p)
        snprintf(out, n, "%.*s/cores", (int)(p - path), path);
    else
        snprintf(out, n, "%s/cores", card);
}

/* ---- MiSTer.ini ------------------------------------------------------------------------------
 * Read as main reads it (cfg.cpp): a line without its comment (';') and without the characters main drops,
 * a section applies by its name ("MiSTer", the core's own name, the title's set name, a '*' ends a prefix,
 * "arcade" for an entry of the arcade kind), a "+NAME" line after a section that does not apply adds a name
 * to it, and of a setting the last value counts. Sections by the screen mode ([video=...]) are left out:
 * which one applies is only known while the core runs.
 *
 * main's settings: a number ('n', with the value it has when no line sets it), a text ('s', empty then) or a
 * list ('l': each line adds to it, so a later line cannot take one back, and those are left alone). A setting
 * that is not in the table (a newer main's) is left alone too */
static const struct {
    const char *name;
    char kind;
    int def;
} VARS[] = {
    { "ypbpr", 'n', 0 }, { "composite_sync", 'n', 1 }, { "forced_scandoubler", 'n', 0 }, { "vga_scaler", 'n', 0 },
    { "vga_sog", 'n', 0 }, { "keyrah_mode", 'n', 0 }, { "reset_combo", 'n', 0 }, { "key_menu_as_rgui", 'n', 0 },
    { "video_mode", 's', 0 }, { "video_mode_pal", 's', 0 }, { "video_mode_ntsc", 's', 0 }, { "video_info", 'n', 0 },
    { "vsync_adjust", 'n', 0 }, { "hdmi_audio_96k", 'n', 0 }, { "dvi_mode", 'n', 2 }, { "hdmi_limited", 'n', 0 },
    { "hdmi_cec", 'n', 0 }, { "hdmi_cec_sleep", 'n', 0 }, { "hdmi_cec_wake", 'n', 0 },
    { "hdmi_cec_input_mode", 'n', 1 }, { "hdmi_cec_power_on", 'n', 1 }, { "hdmi_cec_clock", 'n', 0 },
    { "kbd_nomouse", 'n', 0 }, { "mouse_throttle", 'n', 0 }, { "bootscreen", 'n', 1 }, { "vscale_mode", 'n', 0 },
    { "vscale_border", 'n', 0 }, { "rbf_hide_datecode", 'n', 0 }, { "menu_pal", 'n', 0 }, { "bootcore", 's', 0 },
    { "bootcore_timeout", 'n', 0 }, { "font", 's', 0 }, { "fb_size", 'n', 0 }, { "fb_terminal", 'n', 1 },
    { "osd_timeout", 'n', 0 }, { "direct_video", 'n', 0 }, { "osd_rotate", 'n', 0 }, { "deadzone", 'l', 0 },
    { "dpad_threshold", 'n', 50 }, { "gamepad_defaults", 'n', 0 }, { "recents", 'n', 0 },
    { "controller_info", 'n', 6 }, { "refresh_min", 'n', 0 }, { "refresh_max", 'n', 0 }, { "jamma_vid", 'n', 0 },
    { "jamma_pid", 'n', 0 }, { "jamma2_vid", 'n', 0 }, { "jamma2_pid", 'n', 0 }, { "sniper_mode", 'n', 0 },
    { "browse_expand", 'n', 1 }, { "logo", 'n', 1 }, { "shared_folder", 's', 0 }, { "no_merge_vid", 'n', 0 },
    { "no_merge_pid", 'n', 0 }, { "no_merge_vidpid", 'l', 0 }, { "custom_aspect_ratio_1", 's', 0 },
    { "custom_aspect_ratio_2", 's', 0 }, { "spinner_vid", 'n', 0 }, { "spinner_pid", 'n', 0 },
    { "spinner_axis", 'n', 0 }, { "spinner_throttle", 'n', 0 }, { "afilter_default", 's', 0 },
    { "vfilter_default", 's', 0 }, { "vfilter_vertical_default", 's', 0 }, { "vfilter_scanlines_default", 's', 0 },
    { "shmask_default", 's', 0 }, { "shmask_mode_default", 'n', 0 }, { "preset_default", 's', 0 },
    { "log_file_entry", 'n', 0 }, { "bt_auto_disconnect", 'n', 0 }, { "bt_reset_before_pair", 'n', 0 },
    { "waitmount", 's', 0 }, { "rumble", 'n', 1 }, { "wiimote_gyro", 'n', 1 }, { "wiimote_filter", 'n', 1 },
    { "wiimote_gyro_timeout", 'n', 5000 }, { "wheel_force", 'n', 50 }, { "wheel_range", 'n', 0 },
    { "hdmi_game_mode", 'n', 0 }, { "vrr_mode", 'n', 0 }, { "vrr_vesa_framerate", 'n', 0 }, { "video_off", 'n', 0 },
    { "video_off_logo", 'n', 0 }, { "player_1_controller", 'l', 0 }, { "player_2_controller", 'l', 0 },
    { "player_3_controller", 'l', 0 }, { "player_4_controller", 'l', 0 }, { "player_5_controller", 'l', 0 },
    { "player_6_controller", 'l', 0 }, { "disable_autofire", 'n', 0 }, { "video_brightness", 'n', 50 },
    { "video_contrast", 'n', 50 }, { "video_saturation", 'n', 100 }, { "video_hue", 'n', 0 },
    { "video_gain_offset", 's', 0 }, { "hdr", 'n', 0 }, { "hdr_max_nits", 'n', 1000 }, { "hdr_avg_nits", 'n', 250 },
    { "vga_mode", 's', 0 }, { "ntsc_mode", 'n', 0 }, { "controller_unique_mapping", 'l', 0 }, { "osd_lock", 's', 0 },
    { "osd_lock_time", 'n', 0 }, { "debug", 'n', 0 }, { "lookahead", 'n', 1 }, { "main", 's', 0 },
    { "vfilter_interlace_default", 's', 0 }, { "autofire_rates", 's', 0 }, { "autofire_on_directions", 'n', 0 },
    { "screenshot_image_format", 's', 0 }, { "screenshot_info", 'n', 1 }, { "xbe2_shift", 'n', 0 },
    { "spd_quirk", 'n', 0 }, { "hdmi_off", 'n', 0 }, { "keyboard_as_joystick", 'l', 0 }, { "sanity_check", 'n', 0 },
    { "remember_last_core", 'n', 0 },
};

static int var_of(const char *key)
{
    for (size_t i = 0; i < sizeof VARS / sizeof VARS[0]; i++)
        if (!strcasecmp(key, VARS[i].name))
            return (int)i;
    return -1;
}

static int ini_valid(int c)
{
    return isalnum(c) || (c && strchr("[]()-+/=#$@_,.!*:~", c));
}

/* the next line of TEXT as main keeps it, in LINE; RAW (when given) its start, for the marks; the text after it */
static const char *ini_line(const char *text, char *line, size_t n, const char **raw)
{
    size_t i = 0;
    int skip = 1, ignore = 0;
    if (raw)
        *raw = text;
    for (; *text && *text != '\n'; text++) {
        int c = (unsigned char)*text;
        if (c != ' ' && c != '\t')
            skip = 0;
        if (i >= n - 1 || c == ';')
            ignore = 1;
        if ((c == ' ' || c == '\t' || ini_valid(c)) && !ignore && !skip)
            line[i++] = (char)c;
    }
    while (i > 0 && (line[i - 1] == ' ' || line[i - 1] == '\t'))
        i--;
    line[i] = 0;
    return *text ? text + 1 : text;
}

static int mark_at(const char *raw, const char *mark)
{
    while (*raw == ' ' || *raw == '\t')
        raw++;
    return !strncmp(raw, mark, strlen(mark));
}

/* a section's or a "+" line's name against a title; ARCADE: an entry of the arcade kind */
static int ini_match(const char *name, const ini_title *t, int arcade)
{
    char buf[256];
    snprintf(buf, sizeof buf, "%s", name);
    buf[strcspn(buf, "]")] = 0;
    const char *star = strchr(buf, '*');
    if (!strcasecmp(buf, "MiSTer") || (arcade && !strcasecmp(buf, "arcade")))
        return 1;
    if (strchr(buf, '=') && !strncasecmp(buf, "video", strcspn(buf, "=")))
        return 0;
    if (star) {
        size_t l = (size_t)(strrchr(buf, '*') - buf);
        return !strncasecmp(buf, t->own, l) || !strncasecmp(buf, t->set, l);
    }
    return !strcasecmp(buf, t->own) || !strcasecmp(buf, t->set);
}

/* a settings line's key and value: 1 when LINE is one */
static int ini_kv(char *line, char **key, char **val)
{
    char *eq = strchr(line, '=');
    if (!eq || eq == line)
        return 0;
    *val = eq + 1;
    while (eq > line && (eq[-1] == ' ' || eq[-1] == '\t'))
        eq--;
    *eq = 0;
    while (**val == ' ' || **val == '\t')
        (*val)++;
    *key = line;
    return 1;
}

/* KEY's value for a title, with or without [arcade], Pinedra's block left out: 1 and VAL when a line sets
 * it, 0 and main's own value when none does */
static int ini_value(const char *text, const ini_title *t, int arcade, const char *key, char *val, size_t n)
{
    char line[1024];
    const char *raw;
    int in = 0, own = 0, set = 0, v = var_of(key);
    if (v >= 0 && VARS[v].kind == 'n')
        snprintf(val, n, "%d", VARS[v].def);
    else
        val[0] = 0;
    while (*text) {
        text = ini_line(text, line, sizeof line, &raw);
        if (mark_at(raw, INI_MARK_START))
            own = 1;
        else if (mark_at(raw, INI_MARK_END))
            own = 0, in = 0;
        if (own)
            continue;
        if (line[0] == '[')
            in = ini_match(line + 1, t, arcade);
        else if (line[0] == '+') {
            if (!in)
                in = ini_match(line + 1, t, arcade);
        } else if (in) {
            char *k, *x;
            if (ini_kv(line, &k, &x) && !strcasecmp(k, key))
                snprintf(val, n, "%s", x), set = 1;
        }
    }
    return set;
}

#define INI_KEYS 48

/* the settings a section [arcade] or one with a "+arcade" line names, each once, lists and unknown ones left
 * out. More than [arcade] changes for a title does no harm: ini_block writes a line only where the value
 * with [arcade] differs from the one without */
static int arcade_keys(const char *text, char keys[][48])
{
    char line[1024];
    const char *raw;
    int in = 0, own = 0, nk = 0;
    while (*text) {
        text = ini_line(text, line, sizeof line, &raw);
        if (mark_at(raw, INI_MARK_START))
            own = 1;
        else if (mark_at(raw, INI_MARK_END))
            own = 0, in = 0;
        if (own)
            continue;
        if (line[0] == '[' || line[0] == '+') {
            char name[256];
            snprintf(name, sizeof name, "%.*s", (int)sizeof name - 1, line + 1);
            name[strcspn(name, "]")] = 0;
            int m = !strcasecmp(name, "arcade");
            in = line[0] == '[' ? m : in || m;
        } else if (in) {
            char *k, *x;
            if (!ini_kv(line, &k, &x))
                continue;
            int v = var_of(k), have = 0;
            if (v < 0 || VARS[v].kind == 'l')
                continue;
            for (int i = 0; i < nk; i++)
                have |= !strcasecmp(keys[i], VARS[v].name);
            if (!have && nk < INI_KEYS)
                snprintf(keys[nk++], 48, "%s", VARS[v].name);
        }
    }
    return nk;
}

/* a title's name as a section's: main drops the characters it does not know, so a name with one of them is
 * cut before it and ends with '*' (0 when too little is left to tell the title from others) */
static int ini_section(const char *set, char *out, size_t n)
{
    size_t i = 0;
    for (; set[i] && i < n - 2; i++) {
        int c = (unsigned char)set[i];
        if (!(c == ' ' || ini_valid(c)) || c == '*' || c == ']' || c == '[') {
            if (i < 6)
                return 0;
            out[i++] = '*';
            break;
        }
        out[i] = (char)c;
    }
    out[i] = 0;
    return i > 0;
}

int ini_block(const char *text, const ini_title *t, int nt, char *block, size_t n)
{
    char keys[INI_KEYS][48];
    const char *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
    int nk = arcade_keys(text, keys), lines = 0;
    size_t used = 0;
    block[0] = 0;
    if (!nk || nt <= 0)
        return 0;
    /* each title's lines: the settings whose value [arcade] changes, with the value they have without it */
    char (*body)[2048] = calloc((size_t)nt, sizeof *body);
    int *done = calloc((size_t)nt, sizeof *done);
    if (!body || !done) {
        free(body), free(done);
        return -1;
    }
    for (int i = 0; i < nt; i++)
        for (int k = 0; k < nk; k++) {
            char with[400], without[400];
            ini_value(text, &t[i], 1, keys[k], with, sizeof with);
            ini_value(text, &t[i], 0, keys[k], without, sizeof without);
            if (strcmp(with, without))
                snprintf(body[i] + strlen(body[i]), sizeof body[i] - strlen(body[i]), "%s=%s%s", keys[k], without, nl);
        }
#define PUT(...) \
    do { \
        int k_ = snprintf(block + used, n - used, __VA_ARGS__); \
        if (k_ < 0 || (size_t)k_ >= n - used) { \
            free(body), free(done); \
            block[0] = 0; \
            return -1; \
        } \
        used += (size_t)k_; \
    } while (0)
    for (int i = 0; i < nt; i++) {
        char name[256];
        if (done[i] || !body[i][0] || !ini_section(t[i].set, name, sizeof name))
            continue;
        if (!used)
            PUT("%s%s", INI_MARK_START, nl);
        PUT("[%s]%s", name, nl);
        /* the titles with the same lines share the section: a "+NAME" line each */
        for (int j = i + 1; j < nt; j++)
            if (!done[j] && !strcmp(body[i], body[j]) && ini_section(t[j].set, name, sizeof name)) {
                PUT("+%s%s", name, nl);
                done[j] = 1;
            }
        PUT("%s", body[i]);
        for (const char *p = body[i]; *p; p++)
            lines += *p == '\n';
    }
    if (used)
        PUT("%s%s", INI_MARK_END, nl);
#undef PUT
    free(body), free(done);
    return lines;
}

/* Pinedra's block in TEXT: its start mark's line and the end of its end mark's line (with the line end);
 * 0 without both */
static int block_span(const char *text, const char **from, const char **to)
{
    const char *p = text, *start = NULL;
    while (*p) {
        const char *eol = p + strcspn(p, "\n");
        if (!start && mark_at(p, INI_MARK_START))
            start = p;
        else if (start && mark_at(p, INI_MARK_END)) {
            *from = start, *to = *eol ? eol + 1 : eol;
            return 1;
        }
        p = *eol ? eol + 1 : eol;
    }
    return 0;
}

int ini_block_there(const char *text)
{
    const char *a, *b;
    return block_span(text, &a, &b);
}

int ini_block_is(const char *text, const char *block)
{
    const char *a, *b;
    if (!block_span(text, &a, &b))
        return !block[0];
    if (!block[0])
        return 0;
    for (const char *p = b; *p; p++)
        if (!isspace((unsigned char)*p))
            return 0;
    return strlen(block) == (size_t)(b - a) && !strncmp(a, block, (size_t)(b - a));
}

char *ini_block_put(const char *text, const char *block)
{
    const char *a, *b, *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
    size_t tl = strlen(text);
    char *out = malloc(tl + strlen(block) + 8);
    if (!out)
        return NULL;
    if (block_span(text, &a, &b)) {
        /* the empty line put before the block goes with it */
        size_t head = (size_t)(a - text);
        memcpy(out, text, head);
        out[head] = 0;
        while (head && (out[head - 1] == '\n' || out[head - 1] == '\r' || out[head - 1] == ' ' || out[head - 1] == '\t'))
            out[--head] = 0;
        if (head)
            strcat(out, nl);
        const char *rest = b;
        while (*rest == '\r' || *rest == '\n')
            rest++;
        if (*rest) {
            strcat(out, nl);
            strcat(out, rest);
        }
    } else
        strcpy(out, text);
    if (block[0]) {
        size_t l = strlen(out);
        if (l && out[l - 1] != '\n')
            strcat(out, nl);
        if (l)
            strcat(out, nl);
        strcat(out, block);
    }
    return out;
}

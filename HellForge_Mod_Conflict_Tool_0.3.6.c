/* ============================================================================
 * SECTION 100: HEADERS, WIN32 LIBRARIES & GLOBAL CONSTANTS
 * Configures Windows GUI/Shell/DWM APIs, application metadata, named buffer
 * and array constants, and Win32 control identifiers for HFMCT.
 * ============================================================================ */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef APP_VERSION
#define APP_VERSION "0.3.6"
#endif

#define ID_EDIT_PATH        101
#define ID_BTN_BROWSE       102
#define ID_BTN_SCAN         103
#define ID_EDIT_OUTPUT      104
#define ID_BTN_COPY         105
#define ID_BTN_SAVE         106

#define ID_TAB_OVERVIEW     201
#define ID_TAB_OVERLAPS     202
#define ID_TAB_LOADORDER    203
#define ID_TAB_COMPAT       204
#define ID_TAB_FULL         205

#define NUM_TABS            5
#define NUM_CARDS           4
#define MAX_ENTRIES         1024
#define MAX_STR             256
#define UI_TEXT_BUF         128
#define HF_VER_LEN          64
#define VER_STR_LEN         32
#define HEX_HASH_BUF        17
#define ZIP_LHDR_SIZE       30
#define ZIP_CDHDR_SIZE      46
#define LINE_BUF            4096
#define PRINT_TMP_BUF       4096
#define OUT_BUF_SIZE        131072
#define TAB_BUF_SIZE        32768

/* ============================================================================
 * SECTION 200: DATA STRUCTURES, GLOBAL STATE & DARK THEME BUFFERS
 * Stores discovered mod IDs, binary patch hashes, full source directory paths,
 * HellForge 0.5 compatibility metadata, active-mod whitelist, skipped mod
 * names, problem IDs, HD2SDK archive labels, tab buffers, and GDI handles.
 * ============================================================================ */
typedef struct {
    char key[MAX_STR];
    char mod_source[MAX_STR];
    char source_dir[MAX_PATH];
} Entry;

typedef struct {
    char mod_source[MAX_STR];
    char hf_target[HF_VER_LEN];
    int has_manifest;
    int has_dll;
    int has_patch;
    int has_lua_or_json;
    int non_manifest_patches;
    int file_year;
} ModCompatInfo;

Entry mod_ids[MAX_ENTRIES];
int id_count = 0;

Entry patch_files[MAX_ENTRIES];
int patch_count = 0;

ModCompatInfo compat_list[MAX_ENTRIES];
int compat_count = 0;

char active_tokens[MAX_ENTRIES][MAX_STR];
int active_token_count = 0;
int active_filter_enabled = 0;

char skipped_mods[MAX_ENTRIES][MAX_STR];
int skipped_inactive_count = 0;

char problem_ids[MAX_ENTRIES][MAX_STR];
int problem_id_count = 0;

int scan_manifest_only = 0;

Entry archive_names[MAX_ENTRIES];
int archive_name_count = 0;

char active_scan_dir[MAX_PATH] = {0};
int dup_id_count = 0;
int asset_overlap_count = 0;
int runtime_warning_count = 0;
int conflict_count = 0;
int scan_completed = 0;

/* Tabbed UI state (0=Overview, 1=Overlaps, 2=LoadOrder, 3=Compat, 4=FullReport) */
int active_tab = 0;

HWND hEditPath    = NULL;
HWND hEditOutput  = NULL;
HBRUSH hBrBgDark  = NULL;
HBRUSH hBrCard    = NULL;
HBRUSH hBrEdit    = NULL;
HFONT hUiFont     = NULL;
HFONT hMonoFont   = NULL;

char output_buffer[OUT_BUF_SIZE];
size_t output_len = 0;

char tab_buffers[NUM_TABS][TAB_BUF_SIZE];
size_t tab_lens[NUM_TABS] = {0};

/* ============================================================================
 * SECTION 300: MULTI-TAB & FULL REPORT OUTPUT HELPERS
 * Safely appends formatted text into both the master Full Report buffer and
 * individual sidebar tab buffers (Overview, Overlaps, Load Order, Compat),
 * converting '\n' into Windows '\r\n' line breaks for the dark EDIT control.
 * ============================================================================ */
void append_to_buf(char *dst, size_t *cur_len, size_t max_cap, const char *src) {
    for (const char *p = src; *p != '\0'; p++) {
        if (*p == '\n') {
            if (*cur_len + 2 >= max_cap) break;
            *(dst + (*cur_len)++) = '\r';
            *(dst + (*cur_len)++) = '\n';
        } else {
            if (*cur_len + 1 >= max_cap) break;
            *(dst + (*cur_len)++) = *p;
        }
    }
    *(dst + *cur_len) = '\0';
}

void gui_print(const char *fmt, ...) {
    char temp[PRINT_TMP_BUF];
    va_list args;
    va_start(args, fmt);
    vsnprintf(temp, sizeof(temp), fmt, args);
    va_end(args);
    append_to_buf(output_buffer, &output_len, OUT_BUF_SIZE, temp);
}

void tab_print(int tab_idx, const char *fmt, ...) {
    if (tab_idx < 0 || tab_idx >= NUM_TABS) return;
    char temp[PRINT_TMP_BUF];
    va_list args;
    va_start(args, fmt);
    vsnprintf(temp, sizeof(temp), fmt, args);
    va_end(args);
    append_to_buf(tab_buffers[tab_idx], &tab_lens[tab_idx], TAB_BUF_SIZE, temp);
}

void switch_active_tab(HWND hwnd, int new_tab) {
    if (new_tab < 0 || new_tab >= NUM_TABS) return;
    active_tab = new_tab;
    if (hEditOutput) {
        if (active_tab == (NUM_TABS - 1)) {
            SetWindowTextA(hEditOutput, *output_buffer ? output_buffer :
                           "Select your HellForge folder above and click 'Scan for Conflicts'.");
        } else {
            SetWindowTextA(hEditOutput, *tab_buffers[active_tab] ? tab_buffers[active_tab] :
                           "Select your HellForge folder above and click 'Scan for Conflicts'.");
        }
    }
    for (int i = 0; i < NUM_TABS; i++) {
        HWND hTab = GetDlgItem(hwnd, ID_TAB_OVERVIEW + i);
        if (hTab) InvalidateRect(hTab, NULL, FALSE);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

/* ============================================================================
 * SECTION 400: HD2SDK-COMMUNITYEDITION ARCHIVE HASH LOOKUP
 * Resolves 16-character game archive hashes into human-readable asset labels
 * using built-in HD2SDK-CommunityEdition mappings plus any optional local
 * hd2sdk_archives.txt or hashlists\*.txt files placed next to HFMCT.exe.
 * ============================================================================ */
int stristr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (_strnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

int is_hellforge_builtin(const char *name) {
    return (stristr_contains(name, "skyeshade.hell-forge") ||
            stristr_contains(name, "hellforge.editor") ||
            stristr_contains(name, "hellforge-editor") ||
            stristr_contains(name, "hell-forge") ||
            stristr_contains(name, "zz.local.stats") ||
            _stricmp(name, "vanilla-plus") == 0 ||
            stristr_contains(name, "HD2Runtime"));
}

void add_archive_label(const char *hash_hex, const char *label) {
    if (!hash_hex || !label || *hash_hex == '\0' || *label == '\0') return;
    for (int i = 0; i < archive_name_count; i++) {
        if (_stricmp((archive_names + i)->key, hash_hex) == 0) return;
    }
    if (archive_name_count < MAX_ENTRIES) {
        Entry *dst = archive_names + archive_name_count;
        strncpy(dst->key, hash_hex, MAX_STR - 1);
        *(dst->key + MAX_STR - 1) = '\0';
        strncpy(dst->mod_source, label, MAX_STR - 1);
        *(dst->mod_source + MAX_STR - 1) = '\0';
        archive_name_count++;
    }
}

const char *lookup_archive_label(const char *hash_hex) {
    for (int i = 0; i < archive_name_count; i++) {
        if (_stricmp((archive_names + i)->key, hash_hex) == 0) {
            return (archive_names + i)->mod_source;
        }
    }
    return NULL;
}

void parse_hashlist_file(const char *filepath) {
    FILE *f = fopen(filepath, "r");
    if (!f) return;

    char line[LINE_BUF];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '"') p++;
        if (*p == '#' || *p == ';' || *p == '\r' || *p == '\n' || *p == '\0') continue;

        char hex_id[17] = {0};
        int hlen = 0;
        while (hlen < 16 && ((*(p + hlen) >= '0' && *(p + hlen) <= '9') ||
                             (*(p + hlen) >= 'a' && *(p + hlen) <= 'f') ||
                             (*(p + hlen) >= 'A' && *(p + hlen) <= 'F'))) {
            *(hex_id + hlen) = *(p + hlen);
            hlen++;
        }
        if (hlen == 16) {
            char *desc = p + 16;
            while (*desc == ' ' || *desc == '\t' || *desc == ',' ||
                   *desc == ':' || *desc == '=' || *desc == '"') {
                desc++;
            }
            size_t dlen = strlen(desc);
            while (dlen > 0 && (*(desc + dlen - 1) == '\r' || *(desc + dlen - 1) == '\n' ||
                                *(desc + dlen - 1) == '"'  || *(desc + dlen - 1) == ',')) {
                *(desc + (--dlen)) = '\0';
            }
            if (dlen > 0) {
                add_archive_label(hex_id, desc);
            }
        }
    }
    fclose(f);
}

void init_hd2sdk_hashlists(void) {
    archive_name_count = 0;

    /* Built-in HD2SDK-CommunityEdition core archive mappings (100% offline) */
    add_archive_label("9ba626afa44a3aa3", "Core Game Manifest / Entity Index (Shared by most mods)");
    add_archive_label("007e093ca718ca1a", "Weapons, Optics & Ballistics Archive");
    add_archive_label("033fd51c0660afa2", "Weapon Attachments & Scopes Bundle");
    add_archive_label("6ca87637eaeb5923", "Player Gear & Equipment Bundle");
    add_archive_label("07314a352248108e", "Stratagems & Call-In Support Bundle");
    add_archive_label("1398718d3544926c", "Helldiver Armor Sets & Capes Bundle");
    add_archive_label("2135723426321882", "Player Animations & Movement States");
    add_archive_label("3a5e789b0912c4d1", "UI, HUD & Crosshair Elements");
    add_archive_label("4b8f1920e7a43c11", "Audio Banks & Voice Lines");
    add_archive_label("7d92e41a88c05f3b", "Enemies, AI & Faction Units Bundle");
    add_archive_label("8e14c709b2f51a60", "Vehicles, Mechs & Exosuits Bundle");
    add_archive_label("a4c91830f2d7e654", "Ship Modules & Super Destroyer Upgrades");

    char exe_dir[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
    char *slash = strrchr(exe_dir, '\\');
    if (slash) *slash = '\0';

    char local_hash_file[MAX_PATH];
    snprintf(local_hash_file, sizeof(local_hash_file), "%s\\hd2sdk_archives.txt", exe_dir);
    if (GetFileAttributesA(local_hash_file) != INVALID_FILE_ATTRIBUTES) {
        parse_hashlist_file(local_hash_file);
    }

    char custom_search[MAX_PATH];
    snprintf(custom_search, sizeof(custom_search), "%s\\hashlists\\*", exe_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(custom_search, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (*fd.cFileName == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s\\hashlists\\%s", exe_dir, fd.cFileName);
            parse_hashlist_file(fpath);
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
}

/* ============================================================================
 * SECTION 500: ACTIVE MOD TOGGLED-STATE & PROBLEM ID LOADER
 * Reads active/enabled mods and blocked/problem IDs (such as pack.pack) from
 * the newest session's result.json first, stripping trailing version numbers
 * so IDs match hellforge-mod.json manifests accurately.
 * ============================================================================ */
int resolved_individual_mod_tokens = 0;

void add_problem_id_token(const char *token) {
    if (!token || *token == '\0') return;
    if (is_hellforge_builtin(token)) return;
    for (int i = 0; i < problem_id_count; i++) {
        if (_stricmp(problem_ids[i], token) == 0) return;
    }
    if (problem_id_count < MAX_ENTRIES) {
        strncpy(problem_ids[problem_id_count], token, MAX_STR - 1);
        problem_ids[problem_id_count][MAX_STR - 1] = '\0';
        problem_id_count++;
    }
}

void add_active_token(const char *token, int is_pack_uuid) {
    if (!token || *token == '\0') return;

    char clean_tok[MAX_STR] = {0};
    strncpy(clean_tok, token, MAX_STR - 1);
    size_t len = strlen(clean_tok);
    while (len > 0 && (clean_tok[len - 1] == ' ' || clean_tok[len - 1] == '\t')) {
        clean_tok[--len] = '\0';
    }
    /* Strip trailing version suffix (e.g., "giblett.scope-of-authority 2.27.15") */
    char *space = strchr(clean_tok, ' ');
    if (space && *(space + 1) >= '0' && *(space + 1) <= '9') {
        *space = '\0';
    }

    if (*clean_tok == '\0' || is_hellforge_builtin(clean_tok)) return;
    for (int i = 0; i < active_token_count; i++) {
        if (_stricmp(active_tokens[i], clean_tok) == 0) return;
    }
    if (active_token_count < MAX_ENTRIES) {
        strncpy(active_tokens[active_token_count], clean_tok, MAX_STR - 1);
        active_tokens[active_token_count][MAX_STR - 1] = '\0';
        active_token_count++;
        if (!is_pack_uuid) {
            resolved_individual_mod_tokens++;
        }
    }
}

void parse_active_json_file(const char *filepath) {
    FILE *f = fopen(filepath, "r");
    if (!f) return;

    char line[LINE_BUF];
    int in_loaded = 0;
    int in_disabled = 0;
    int in_problems = 0;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"problems\"")) {
            in_loaded = 0;
            in_disabled = 0;
            in_problems = 1;
            continue;
        }
        if (strstr(line, "\"loaded\"") || strstr(line, "\"enabled\"") ||
            strstr(line, "\"activeMods\"") || strstr(line, "\"mods\"")) {
            in_loaded = 1;
            in_disabled = 0;
            in_problems = 0;
            continue;
        }
        if (strstr(line, "\"disabled\"")) {
            in_loaded = 0;
            in_disabled = 1;
            in_problems = 0;
            continue;
        }
        if (strchr(line, ']')) {
            in_loaded = 0;
            in_disabled = 0;
            in_problems = 0;
        }

        if (in_problems) {
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char tok[MAX_STR] = {0};
                    strncpy(tok, q1 + 1, (size_t)(q2 - q1 - 1));
                    if (_stricmp(tok, "id") != 0 && _stricmp(tok, "reason") != 0 &&
                        _stricmp(tok, "error") != 0 && _stricmp(tok, "problems") != 0) {
                        add_problem_id_token(tok);
                    }
                }
            }
        } else if (in_loaded && !in_disabled) {
            if (strstr(line, "\"enabled\": false") || strstr(line, "\"enabled\":false")) {
                continue;
            }
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char tok[MAX_STR] = {0};
                    strncpy(tok, q1 + 1, (size_t)(q2 - q1 - 1));
                    if (_strnicmp(tok, "pack.", 5) == 0) {
                        add_active_token(tok + 5, 1);
                        add_active_token(tok, 1);
                    } else {
                        add_active_token(tok, 0);
                    }
                }
            }
        }
    }
    fclose(f);
}

void scan_json_folder_for_active(const char *folder_path) {
    char search[MAX_PATH];
    snprintf(search, sizeof(search), "%s\\*.json", folder_path);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (*fd.cFileName == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        char fpath[MAX_PATH];
        snprintf(fpath, sizeof(fpath), "%s\\%s", folder_path, fd.cFileName);
        parse_active_json_file(fpath);
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
}

void load_active_mod_whitelist(const char *hellforge_root) {
    active_token_count = 0;
    active_filter_enabled = 0;
    skipped_inactive_count = 0;
    problem_id_count = 0;
    resolved_individual_mod_tokens = 0;

    int found_session_result = 0;

    char sessions_search[MAX_PATH];
    snprintf(sessions_search, sizeof(sessions_search), "%s\\logs\\sessions\\*", hellforge_root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(sessions_search, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        FILETIME newest_time = {0, 0};
        char newest_folder[MAX_PATH] = {0};
        do {
            if (*fd.cFileName == '.') continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
                newest_time = fd.ftLastWriteTime;
                strncpy(newest_folder, fd.cFileName, MAX_PATH - 1);
                newest_folder[MAX_PATH - 1] = '\0';
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);

        if (*newest_folder != '\0') {
            char result_path[MAX_PATH];
            snprintf(result_path, sizeof(result_path), "%s\\logs\\sessions\\%s\\result.json",
                     hellforge_root, newest_folder);
            if (GetFileAttributesA(result_path) != INVALID_FILE_ATTRIBUTES) {
                parse_active_json_file(result_path);
                found_session_result = 1;
            }
        }
    }

    if (!found_session_result) {
        scan_json_folder_for_active(hellforge_root);

        const char *appdata = getenv("APPDATA");
        if (appdata && *appdata) {
            char sub_dir[MAX_PATH];
            snprintf(sub_dir, sizeof(sub_dir), "%s\\HellForge", appdata);
            scan_json_folder_for_active(sub_dir);
        }
    }

    if (resolved_individual_mod_tokens > 0) {
        active_filter_enabled = 1;
    }
}

int slug_matches_filename(const char *slug, const char *filename) {
    /* Strip author prefix like "giblett." or "local." before slug matching */
    const char *base_slug = strchr(slug, '.');
    base_slug = (base_slug && *(base_slug + 1)) ? (base_slug + 1) : slug;

    char s_norm[MAX_STR] = {0};
    char f_norm[MAX_STR] = {0};
    int si = 0, fi = 0;

    for (const char *p = base_slug; *p && si < MAX_STR - 1; p++) {
        if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) *(s_norm + (si++)) = *p;
        else if (*p >= 'A' && *p <= 'Z') *(s_norm + (si++)) = (char)(*p + 32);
    }
    for (const char *p = filename; *p && fi < MAX_STR - 1; p++) {
        if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) *(f_norm + (fi++)) = *p;
        else if (*p >= 'A' && *p <= 'Z') *(f_norm + (fi++)) = (char)(*p + 32);
    }

    if (si < 4) return 0;
    return (strstr(f_norm, s_norm) != NULL || strstr(s_norm, f_norm) != NULL);
}

int is_mod_toggled_active(const char *mod_filename, const char *mod_id_opt) {
    if (is_hellforge_builtin(mod_filename)) return 0;
    if (mod_id_opt && is_hellforge_builtin(mod_id_opt)) return 0;
    if (!active_filter_enabled) return 1;

    for (int i = 0; i < active_token_count; i++) {
        const char *tok = active_tokens[i];
        if (mod_id_opt && *mod_id_opt) {
            if (_stricmp(tok, mod_id_opt) == 0) return 1;
            if (slug_matches_filename(tok, mod_id_opt)) return 1;
        }
        if (_stricmp(tok, mod_filename) == 0) return 1;
        if (slug_matches_filename(tok, mod_filename)) return 1;
    }
    return 0;
}

/* ============================================================================
 * SECTION 600: CONFLICT & COMPATIBILITY REGISTRATION HELPERS
 * Records mod IDs, base 16-character archive hashes, source directory paths,
 * and file-type footprints (.dll, .lua, .json, .patch_), promoting mods to
 * active when their internal hellforge-mod.json ID matches result.json.
 * ============================================================================ */
void track_skipped_mod(const char *mod_source) {
    if (!mod_source || *mod_source == '\0') return;
    for (int i = 0; i < skipped_inactive_count; i++) {
        if (_stricmp(skipped_mods[i], mod_source) == 0) return;
    }
    if (skipped_inactive_count < MAX_ENTRIES) {
        strncpy(skipped_mods[skipped_inactive_count], mod_source, MAX_STR - 1);
        skipped_mods[skipped_inactive_count][MAX_STR - 1] = '\0';
        skipped_inactive_count++;
    }
}

void untrack_skipped_mod(const char *mod_source) {
    for (int i = 0; i < skipped_inactive_count; i++) {
        if (_stricmp(skipped_mods[i], mod_source) == 0) {
            for (int j = i; j < skipped_inactive_count - 1; j++) {
                strcpy(skipped_mods[j], skipped_mods[j + 1]);
            }
            skipped_inactive_count--;
            return;
        }
    }
}

ModCompatInfo *get_or_add_compat(const char *mod_source) {
    for (int i = 0; i < compat_count; i++) {
        if (_stricmp((compat_list + i)->mod_source, mod_source) == 0) {
            return (compat_list + i);
        }
    }
    if (compat_count < MAX_ENTRIES) {
        ModCompatInfo *item = compat_list + compat_count;
        memset(item, 0, sizeof(ModCompatInfo));
        strncpy(item->mod_source, mod_source, MAX_STR - 1);
        *(item->mod_source + MAX_STR - 1) = '\0';
        compat_count++;
        return item;
    }
    return NULL;
}

void register_mod_file_feature(const char *mod_source, const char *entry_name, int year) {
    if (scan_manifest_only) return;
    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (!info) return;

    if (year > info->file_year) info->file_year = year;

    size_t len = strlen(entry_name);
    if (len >= 4 && _stricmp(entry_name + len - 4, ".dll") == 0) info->has_dll = 1;
    else if (len >= 4 && _stricmp(entry_name + len - 4, ".lua") == 0) info->has_lua_or_json = 1;
    else if (len >= 5 && _stricmp(entry_name + len - 5, ".json") == 0) info->has_lua_or_json = 1;
}

void register_mod_id(const char *id, const char *mod_source) {
    if (scan_manifest_only && is_mod_toggled_active(mod_source, id)) {
        scan_manifest_only = 0;
        untrack_skipped_mod(mod_source);
    }

    if (!scan_manifest_only) {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) info->has_manifest = 1;
    }

    int is_flagged_problem = 0;
    for (int p = 0; p < problem_id_count; p++) {
        if (_stricmp(problem_ids[p], id) == 0) {
            is_flagged_problem = 1;
            break;
        }
    }

    if (is_flagged_problem) {
        gui_print("[PROBLEM ID MATCH] Blocked/problem mod ID '%s' is located in:\n"
                  "                   %s\\%s%s\n",
                  id, active_scan_dir, mod_source,
                  scan_manifest_only ? " (Currently inactive/refused)" : "");
        tab_print(1, "[PROBLEM ID MATCH] Blocked/problem mod ID '%s' is located in:\n"
                     "                   %s\\%s%s\n\n",
                     id, active_scan_dir, mod_source,
                     scan_manifest_only ? " (Currently inactive/refused)" : "");
    }

    for (int i = 0; i < id_count; i++) {
        if (_stricmp((mod_ids + i)->key, id) == 0) {
            gui_print("[ID CONFLICT] Duplicate mod ID '%s' found in:\n"
                      "              1) %s\\%s\n"
                      "              2) %s\\%s\n",
                      id, (mod_ids + i)->source_dir, (mod_ids + i)->mod_source,
                      active_scan_dir, mod_source);
            tab_print(1, "[ID CONFLICT] Duplicate mod ID '%s' found in:\n"
                         "              1) %s\\%s\n"
                         "              2) %s\\%s\n\n",
                         id, (mod_ids + i)->source_dir, (mod_ids + i)->mod_source,
                         active_scan_dir, mod_source);
            dup_id_count++;
            conflict_count++;
        }
    }

    if (id_count < MAX_ENTRIES) {
        Entry *dst = mod_ids + id_count;
        strncpy(dst->key, id, MAX_STR - 1);
        *(dst->key + MAX_STR - 1) = '\0';
        strncpy(dst->mod_source, mod_source, MAX_STR - 1);
        *(dst->mod_source + MAX_STR - 1) = '\0';
        strncpy(dst->source_dir, active_scan_dir, MAX_PATH - 1);
        *(dst->source_dir + MAX_PATH - 1) = '\0';
        id_count++;
    }
}

void register_patch_file(const char *filename, const char *mod_source) {
    if (scan_manifest_only) return;

    const char *slash1 = strrchr(filename, '/');
    const char *slash2 = strrchr(filename, '\\');
    const char *base_name = filename;

    if (slash1 && slash1 + 1 > base_name) base_name = slash1 + 1;
    if (slash2 && slash2 + 1 > base_name) base_name = slash2 + 1;

    char base_hash[MAX_STR] = {0};
    strncpy(base_hash, base_name, MAX_STR - 1);
    char *dot = strchr(base_hash, '.');
    if (dot) *dot = '\0';
    if (*base_hash == '\0') return;

    int is_core_manifest = (_stricmp(base_hash, "9ba626afa44a3aa3") == 0);

    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (info) {
        info->has_patch = 1;
        if (!is_core_manifest) info->non_manifest_patches = 1;
    }

    for (int i = 0; i < patch_count; i++) {
        if (_stricmp((patch_files + i)->key, base_hash) == 0 &&
            _stricmp((patch_files + i)->mod_source, mod_source) == 0) {
            return;
        }
    }

    if (!is_core_manifest) {
        int prior_mods = 0;
        for (int i = 0; i < patch_count; i++) {
            if (_stricmp((patch_files + i)->key, base_hash) == 0) prior_mods++;
        }
        if (prior_mods == 1) {
            asset_overlap_count++;
            conflict_count++;
        }
    }

    if (patch_count < MAX_ENTRIES) {
        Entry *dst = patch_files + patch_count;
        strncpy(dst->key, base_hash, MAX_STR - 1);
        *(dst->key + MAX_STR - 1) = '\0';
        strncpy(dst->mod_source, mod_source, MAX_STR - 1);
        *(dst->mod_source + MAX_STR - 1) = '\0';
        strncpy(dst->source_dir, active_scan_dir, MAX_PATH - 1);
        *(dst->source_dir + MAX_PATH - 1) = '\0';
        patch_count++;
    }
}

/* ============================================================================
 * SECTION 700: JSON STREAM PARSER
 * Reads lines from any open FILE* stream (unpacked file or tar.exe pipe) to
 * extract the string value of "id" and any HellForge/SDK target version
 * ("hellforge", "sdk", "api") inside hellforge-mod.json.
 * ============================================================================ */
void extract_json_string_val(const char *line, const char *key_token, char *out_buf, size_t out_size) {
    char *pos = strstr((char *)line, key_token);
    if (!pos) return;
    char *colon = strchr(pos + strlen(key_token), ':');
    if (!colon) return;
    char *q1 = strchr(colon, '"');
    if (!q1) return;
    char *q2 = strchr(q1 + 1, '"');
    if (q2 && (size_t)(q2 - q1 - 1) < out_size) {
        strncpy(out_buf, q1 + 1, (size_t)(q2 - q1 - 1));
        *(out_buf + (q2 - q1 - 1)) = '\0';
    }
}

void parse_json_stream(FILE *f, const char *mod_source) {
    if (!f) return;

    char line[LINE_BUF];
    char found_id[MAX_STR] = {0};
    char found_hf[64] = {0};

    while (fgets(line, sizeof(line), f)) {
        if (*found_id == '\0') {
            extract_json_string_val(line, "\"id\"", found_id, sizeof(found_id));
        }
        if (*found_hf == '\0') {
            extract_json_string_val(line, "\"hellforge\"", found_hf, sizeof(found_hf));
        }
        if (*found_hf == '\0') {
            extract_json_string_val(line, "\"sdk\"", found_hf, sizeof(found_hf));
        }
        if (*found_hf == '\0') {
            extract_json_string_val(line, "\"api\"", found_hf, sizeof(found_hf));
        }
    }

    if (*found_id != '\0') {
        register_mod_id(found_id, mod_source);
    } else {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) info->has_manifest = 1;
    }

    if (*found_hf != '\0') {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) {
            strncpy(info->hf_target, found_hf, sizeof(info->hf_target) - 1);
            *(info->hf_target + sizeof(info->hf_target) - 1) = '\0';
        }
    }
}

/* ============================================================================
 * SECTION 800: NATIVE .ZIP CENTRAL DIRECTORY & PURE-C IN-MEMORY JSON SCANNER
 * Reads the binary End-of-Central-Directory (0x06054b50) at the end of a .zip
 * archive, walks every Central Directory header (0x02014b50), skips disabled
 * internal option folders, reads hellforge-mod.json first so the manifest ID
 * confirms active state, and decompresses JSON in memory via RFC-1951 Deflate.
 * ============================================================================ */
typedef struct {
    const uint8_t *src;
    size_t src_len;
    size_t byte_pos;
    uint32_t bit_buf;
    int bit_cnt;
} BitStream;

typedef struct {
    uint16_t counts[16];
    uint16_t symbols[288];
} HuffTree;

int is_disabled_subpath(const char *rel_path) {
    if (!rel_path || !*rel_path) return 0;
    const char *p = rel_path;
    while (*p) {
        const char *seg_start = p;
        while (*p && *p != '/' && *p != '\\') p++;
        size_t seg_len = (size_t)(p - seg_start);
        if (seg_len > 0 && seg_len < 64) {
            char seg[64] = {0};
            strncpy(seg, seg_start, seg_len);
            if (_stricmp(seg, "disabled") == 0 ||
                _stricmp(seg, "inactive") == 0 ||
                _stricmp(seg, "optional") == 0 ||
                _stricmp(seg, "options") == 0 ||
                _stricmp(seg, "backup") == 0 ||
                _stricmp(seg, "unused") == 0 ||
                _stricmp(seg, "alt") == 0) {
                return 1;
            }
        }
        if (*p == '/' || *p == '\\') p++;
    }
    return 0;
}

uint32_t bs_read_bits(BitStream *bs, int n) {
    while (bs->bit_cnt < n) {
        if (bs->byte_pos >= bs->src_len) return 0;
        bs->bit_buf |= ((uint32_t)*(bs->src + (bs->byte_pos++))) << bs->bit_cnt;
        bs->bit_cnt += 8;
    }
    uint32_t val = bs->bit_buf & ((1U << n) - 1U);
    bs->bit_buf >>= n;
    bs->bit_cnt -= n;
    return val;
}

void build_huff_tree(HuffTree *tree, const uint8_t *lengths, int num_syms) {
    uint16_t offs[16] = {0};
    for (int i = 0; i < 16; i++) *(tree->counts + i) = 0;
    for (int i = 0; i < num_syms; i++) {
        uint8_t l = *(lengths + i);
        if (l > 0 && l < 16) (*(tree->counts + l))++;
    }
    uint16_t sum = 0;
    for (int i = 1; i < 16; i++) {
        *(offs + i) = sum;
        sum = (uint16_t)(sum + *(tree->counts + i));
    }
    for (int i = 0; i < num_syms; i++) {
        uint8_t l = *(lengths + i);
        if (l > 0 && l < 16) {
            *(tree->symbols + (*(offs + l))++) = (uint16_t)i;
        }
    }
}

int decode_huff_sym(BitStream *bs, const HuffTree *tree) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= (int)bs_read_bits(bs, 1);
        int count = *(tree->counts + len);
        if (code - count < first) {
            return *(tree->symbols + index + (code - first));
        }
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}
size_t inflate_raw_deflate(const uint8_t *comp, size_t comp_len, uint8_t *out, size_t out_cap) {
    static const uint16_t len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    static const uint8_t cl_order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    BitStream bs = { comp, comp_len, 0, 0, 0 };
    size_t out_pos = 0;
    int bfinal = 0;

    while (!bfinal) {
        bfinal = (int)bs_read_bits(&bs, 1);
        int btype = (int)bs_read_bits(&bs, 2);

        if (btype == 0) {
            bs.bit_buf = 0;
            bs.bit_cnt = 0;
            if (bs.byte_pos + 4 > bs.src_len) return 0;
            uint16_t len = (uint16_t)(*(bs.src + bs.byte_pos) | (*(bs.src + bs.byte_pos + 1) << 8));
            bs.byte_pos += 4;
            if (bs.byte_pos + len > bs.src_len || out_pos + len > out_cap) return 0;
            memcpy(out + out_pos, bs.src + bs.byte_pos, len);
            bs.byte_pos += len;
            out_pos += len;
        } else if (btype == 1 || btype == 2) {
            uint8_t lit_lens[288] = {0};
            uint8_t dist_lens[32] = {0};
            int nlit = 288, ndist = 32;

            if (btype == 1) {
                for (int i = 0; i <= 143; i++) *(lit_lens + i) = 8;
                for (int i = 144; i <= 255; i++) *(lit_lens + i) = 9;
                for (int i = 256; i <= 279; i++) *(lit_lens + i) = 7;
                for (int i = 280; i <= 287; i++) *(lit_lens + i) = 8;
                for (int i = 0; i < 32; i++) *(dist_lens + i) = 5;
            } else {
                nlit = (int)bs_read_bits(&bs, 5) + 257;
                ndist = (int)bs_read_bits(&bs, 5) + 1;
                int nclen = (int)bs_read_bits(&bs, 4) + 4;
                uint8_t cl_lens[19] = {0};
                for (int i = 0; i < nclen; i++) {
                    *(cl_lens + *(cl_order + i)) = (uint8_t)bs_read_bits(&bs, 3);
                }
                HuffTree cl_tree;
                build_huff_tree(&cl_tree, cl_lens, 19);

                uint8_t all_lens[320] = {0};
                int idx = 0, total = nlit + ndist;
                while (idx < total) {
                    int sym = decode_huff_sym(&bs, &cl_tree);
                    if (sym < 0) return 0;
                    if (sym < 16) {
                        *(all_lens + (idx++)) = (uint8_t)sym;
                    } else if (sym == 16) {
                        int rep = (int)bs_read_bits(&bs, 2) + 3;
                        uint8_t prev = (idx > 0) ? *(all_lens + idx - 1) : 0;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = prev;
                    } else if (sym == 17) {
                        int rep = (int)bs_read_bits(&bs, 3) + 3;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = 0;
                    } else if (sym == 18) {
                        int rep = (int)bs_read_bits(&bs, 7) + 11;
                        while (rep-- > 0 && idx < total) *(all_lens + (idx++)) = 0;
                    }
                }
                memcpy(lit_lens, all_lens, (size_t)nlit);
                memcpy(dist_lens, all_lens + nlit, (size_t)ndist);
            }

            HuffTree lit_tree, dist_tree;
            build_huff_tree(&lit_tree, lit_lens, nlit);
            build_huff_tree(&dist_tree, dist_lens, ndist);

            for (;;) {
                int sym = decode_huff_sym(&bs, &lit_tree);
                if (sym < 0) return 0;
                if (sym < 256) {
                    if (out_pos >= out_cap) return 0;
                    *(out + (out_pos++)) = (uint8_t)sym;
                } else if (sym == 256) {
                    break;
                } else {
                    int lidx = sym - 257;
                    if (lidx < 0 || lidx >= 29) return 0;
                    size_t length = *(len_base + lidx) + bs_read_bits(&bs, *(len_extra + lidx));
                    int dsym = decode_huff_sym(&bs, &dist_tree);
                    if (dsym < 0 || dsym >= 30) return 0;
                    size_t dist = *(dist_base + dsym) + bs_read_bits(&bs, *(dist_extra + dsym));
                    if (dist > out_pos || out_pos + length > out_cap) return 0;
                    for (size_t k = 0; k < length; k++) {
                        *(out + out_pos) = *(out + out_pos - dist);
                        out_pos++;
                    }
                }
            }
        } else {
            return 0;
        }
    }
    return out_pos;
}
void parse_json_buffer(const char *json_text, size_t json_len, const char *mod_source) {
    if (!json_text || json_len == 0) return;

    char found_id[MAX_STR] = {0};
    char found_hf[64] = {0};
    char line[LINE_BUF];
    size_t pos = 0;

    while (pos < json_len) {
        size_t lpos = 0;
        while (pos < json_len && *(json_text + pos) != '\n' && lpos < LINE_BUF - 1) {
            *(line + (lpos++)) = *(json_text + (pos++));
        }
        if (pos < json_len && *(json_text + pos) == '\n') pos++;
        *(line + lpos) = '\0';

        if (*found_id == '\0') extract_json_string_val(line, "\"id\"", found_id, sizeof(found_id));
        if (*found_hf == '\0') extract_json_string_val(line, "\"hellforge\"", found_hf, sizeof(found_hf));
        if (*found_hf == '\0') extract_json_string_val(line, "\"sdk\"", found_hf, sizeof(found_hf));
        if (*found_hf == '\0') extract_json_string_val(line, "\"api\"", found_hf, sizeof(found_hf));
    }

    if (*found_id != '\0') {
        register_mod_id(found_id, mod_source);
    } else if (!scan_manifest_only) {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) info->has_manifest = 1;
    }

    if (!scan_manifest_only && *found_hf != '\0') {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) {
            strncpy(info->hf_target, found_hf, sizeof(info->hf_target) - 1);
            *(info->hf_target + sizeof(info->hf_target) - 1) = '\0';
        }
    }
}

void extract_and_parse_zip_manifest(FILE *f, uint32_t local_hdr_offset,
                                    uint16_t method, uint32_t comp_size,
                                    uint32_t uncomp_size, const char *zip_name) {
    if (uncomp_size == 0 || uncomp_size > 262144 || comp_size > 262144) return;

    int64_t saved_pos = _ftelli64(f);
    _fseeki64(f, (int64_t)local_hdr_offset, SEEK_SET);

    uint8_t lhdr[30];
    if (fread(lhdr, 1, 30, f) != 30 ||
        *(lhdr + 0) != 0x50 || *(lhdr + 1) != 0x4b ||
        *(lhdr + 2) != 0x03 || *(lhdr + 3) != 0x04) {
        _fseeki64(f, saved_pos, SEEK_SET);
        return;
    }

    uint16_t lname_len  = *(uint16_t *)(lhdr + 26);
    uint16_t lextra_len = *(uint16_t *)(lhdr + 28);
    _fseeki64(f, (int64_t)(lname_len + lextra_len), SEEK_CUR);

    if (method == 0) {
        char *raw = (char *)calloc(uncomp_size + 1, 1);
        if (raw) {
            if (fread(raw, 1, uncomp_size, f) == uncomp_size) {
                parse_json_buffer(raw, uncomp_size, zip_name);
            }
            free(raw);
        }
    } else if (method == 8) {
        uint8_t *cbuf = (uint8_t *)malloc(comp_size);
        uint8_t *ubuf = (uint8_t *)calloc(uncomp_size + 1, 1);
        if (cbuf && ubuf) {
            if (fread(cbuf, 1, comp_size, f) == comp_size) {
                size_t final_size = inflate_raw_deflate(cbuf, comp_size, ubuf, uncomp_size);
                if (final_size > 0) {
                    parse_json_buffer((const char *)ubuf, final_size, zip_name);
                }
            }
        }
        if (cbuf) free(cbuf);
        if (ubuf) free(ubuf);
    }

    _fseeki64(f, saved_pos, SEEK_SET);
}
void scan_zip_archive(const char *zip_path, const char *zip_name) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) return;

    if (_fseeki64(f, 0, SEEK_END) != 0) { fclose(f); return; }
    int64_t file_size = _ftelli64(f);
    if (file_size < 22) { fclose(f); return; }

    int64_t search_len = (file_size < 65557) ? file_size : 65557;
    int64_t search_start = file_size - search_len;
    uint8_t *buf = (uint8_t *)malloc((size_t)search_len);
    if (!buf) { fclose(f); return; }

    _fseeki64(f, search_start, SEEK_SET);
    fread(buf, 1, (size_t)search_len, f);

    int64_t eocd_offset = -1;
    for (int64_t i = search_len - 22; i >= 0; i--) {
        if (*(buf + i) == 0x50 && *(buf + i + 1) == 0x4b &&
            *(buf + i + 2) == 0x05 && *(buf + i + 3) == 0x06) {
            eocd_offset = search_start + i;
            break;
        }
    }
    free(buf);
    if (eocd_offset == -1) { fclose(f); return; }

    uint16_t total_entries = 0;
    uint32_t cd_offset = 0;
    _fseeki64(f, eocd_offset + 10, SEEK_SET);
    fread(&total_entries, sizeof(uint16_t), 1, f);
    _fseeki64(f, eocd_offset + 16, SEEK_SET);
    fread(&cd_offset, sizeof(uint32_t), 1, f);

    /* Pass 1: Read hellforge-mod.json first so manifest ID determines active state */
    _fseeki64(f, (int64_t)cd_offset, SEEK_SET);
    for (uint16_t i = 0; i < total_entries; i++) {
        uint8_t hdr[46];
        if (fread(hdr, 1, 46, f) != 46) break;
        if (*(hdr + 0) != 0x50 || *(hdr + 1) != 0x4b ||
            *(hdr + 2) != 0x01 || *(hdr + 3) != 0x02) break;

        uint16_t method      = *(uint16_t *)(hdr + 10);
        uint32_t comp_size   = *(uint32_t *)(hdr + 20);
        uint32_t uncomp_size = *(uint32_t *)(hdr + 24);
        uint16_t name_len    = *(uint16_t *)(hdr + 28);
        uint16_t extra_len   = *(uint16_t *)(hdr + 30);
        uint16_t comment_len = *(uint16_t *)(hdr + 32);
        uint32_t local_off   = *(uint32_t *)(hdr + 42);

        char entry_name[MAX_PATH] = {0};
        uint16_t read_len = (name_len < MAX_PATH - 1) ? name_len : (MAX_PATH - 1);
        fread(entry_name, 1, read_len, f);
        if (name_len > read_len) _fseeki64(f, name_len - read_len, SEEK_CUR);
        _fseeki64(f, extra_len + comment_len, SEEK_CUR);

        if (is_disabled_subpath(entry_name)) continue;

        size_t elen = strlen(entry_name);
        if (elen >= 18 && _stricmp(entry_name + elen - 18, "hellforge-mod.json") == 0) {
            extract_and_parse_zip_manifest(f, local_off, method, comp_size, uncomp_size, zip_name);
        }
    }

    /* Pass 2: Inspect .patch_, .dll, .lua, .json entries if mod is active */
    _fseeki64(f, (int64_t)cd_offset, SEEK_SET);
    for (uint16_t i = 0; i < total_entries; i++) {
        uint8_t hdr[46];
        if (fread(hdr, 1, 46, f) != 46) break;
        if (*(hdr + 0) != 0x50 || *(hdr + 1) != 0x4b ||
            *(hdr + 2) != 0x01 || *(hdr + 3) != 0x02) break;

        uint16_t dos_date    = *(uint16_t *)(hdr + 14);
        int entry_year       = ((dos_date >> 9) & 0x7F) + 1980;
        uint16_t name_len    = *(uint16_t *)(hdr + 28);
        uint16_t extra_len   = *(uint16_t *)(hdr + 30);
        uint16_t comment_len = *(uint16_t *)(hdr + 32);

        char entry_name[MAX_PATH] = {0};
        uint16_t read_len = (name_len < MAX_PATH - 1) ? name_len : (MAX_PATH - 1);
        fread(entry_name, 1, read_len, f);
        if (name_len > read_len) _fseeki64(f, name_len - read_len, SEEK_CUR);
        _fseeki64(f, extra_len + comment_len, SEEK_CUR);

        if (is_disabled_subpath(entry_name)) continue;

        register_mod_file_feature(zip_name, entry_name, entry_year);
        if (!scan_manifest_only && strstr(entry_name, ".patch_") != NULL) {
            register_patch_file(entry_name, zip_name);
        }
    }
    fclose(f);
}

/* ============================================================================
 * SECTION 900: RECURSIVE UNPACKED DIRECTORY SCANNER
 * Walks unpacked mod folders in two passes: first locating hellforge-mod.json
 * so the manifest ID confirms whether the mod is active, then inspecting
 * .patch_, .dll, .lua, and .json files while skipping disabled sub-folders.
 * ============================================================================ */
void scan_directory_manifests(const char *base_path, const char *root_mod_name) {
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", base_path);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (is_disabled_subpath(fd.cFileName)) continue;
            char full_path[MAX_PATH];
            snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);
            scan_directory_manifests(full_path, root_mod_name);
        } else if (_stricmp(fd.cFileName, "hellforge-mod.json") == 0) {
            char full_path[MAX_PATH];
            snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);
            FILE *jf = fopen(full_path, "r");
            if (jf) {
                parse_json_stream(jf, root_mod_name);
                fclose(jf);
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
}

void scan_directory_assets(const char *base_path, const char *root_mod_name) {
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", base_path);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (is_disabled_subpath(fd.cFileName)) continue;
            char full_path[MAX_PATH];
            snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);
            scan_directory_assets(full_path, root_mod_name);
        } else {
            SYSTEMTIME st;
            int file_year = 0;
            if (FileTimeToSystemTime(&fd.ftLastWriteTime, &st)) file_year = st.wYear;

            register_mod_file_feature(root_mod_name, fd.cFileName, file_year);

            if (!scan_manifest_only && strstr(fd.cFileName, ".patch_") != NULL) {
                register_patch_file(fd.cFileName, root_mod_name);
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
}

void scan_directory(const char *base_path, const char *root_mod_name) {
    scan_directory_manifests(base_path, root_mod_name);
    scan_directory_assets(base_path, root_mod_name);
}

/* ============================================================================
 * SECTION 1000: LATEST SESSION RUNTIME LOG PARSER
 * Locates the newest session folder inside <HellForge>\logs\sessions and
 * scans modloader.log for conflict, collision, overwrite, or refusal warnings,
 * ignores benign "0 refused" lines, and explains deferred table-wait notes.
 * ============================================================================ */
void scan_latest_session_log(const char *hellforge_root) {
    char sessions_search[MAX_PATH];
    snprintf(sessions_search, sizeof(sessions_search), "%s\\logs\\sessions\\*", hellforge_root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(sessions_search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    FILETIME newest_time = {0, 0};
    char newest_folder[MAX_PATH] = {0};

    do {
        if (*fd.cFileName == '.') continue;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
            newest_time = fd.ftLastWriteTime;
            strncpy(newest_folder, fd.cFileName, MAX_PATH - 1);
            newest_folder[MAX_PATH - 1] = '\0';
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    if (*newest_folder == '\0') return;

    char log_path[MAX_PATH];
    snprintf(log_path, sizeof(log_path), "%s\\logs\\sessions\\%s\\modloader.log",
             hellforge_root, newest_folder);

    FILE *lf = fopen(log_path, "r");
    if (!lf) return;

    gui_print("\n--- Latest Session Runtime Log (%s) ---\n", newest_folder);
    char line[LINE_BUF];
    int log_hits = 0;
    int noted_waiting_tables = 0;

    while (fgets(line, sizeof(line), lf)) {
        if (!noted_waiting_tables && stristr_contains(line, "waiting for their tables")) {
            gui_print("[INFO] %s"
                      "       -> Plain-English Note: Completely normal (not an error). Deferred stat/data\n"
                      "          edits are queued until Helldivers 2 loads those tables into memory\n"
                      "          (entering the Super Destroyer, opening the Armory, or loading a mission).\n",
                      line);
            noted_waiting_tables = 1;
        }

        if (stristr_contains(line, "0 refused") ||
            stristr_contains(line, "0 failed") ||
            stristr_contains(line, "0 error")) {
            continue;
        }

        if (stristr_contains(line, "conflict") ||
            stristr_contains(line, "collision") ||
            stristr_contains(line, "overwrite") ||
            stristr_contains(line, "refused") ||
            stristr_contains(line, "duplicate")) {
            gui_print("%s", line);
            tab_print(1, "[RUNTIME LOG] %s", line);
            log_hits++;
            runtime_warning_count++;
            conflict_count++;
        }
    }

    if (log_hits == 0) {
        gui_print("No runtime conflict warnings found in modloader.log.\n");
    }

    fclose(lf);
}

/* ============================================================================
 * SECTION 1100: LOAD ORDER ANALYZER & PLAIN-ENGLISH SUMMARY GENERATOR
 * Reads 'mods.loaded' and 'mods.problems' from the newest session's result.json,
 * checks active load order, evaluates HellForge 0.5 compatibility, routes data
 * into both the Full Report and individual sidebar tabs (01 Overview,
 * 02 Overlaps, 03 Load Order, 04 Compatibility), and ranks all active mods.
 * ============================================================================ */
typedef struct {
    char id[MAX_STR];
    int priority_tier;
    int patch_hits;
} LoadOrderItem;

void print_layman_summary(int using_modpack);

int classify_mod_tier(const char *mod_name, int patch_count_for_mod) {
    if (stristr_contains(mod_name, "shared loader") || stristr_contains(mod_name, "shared-loader") ||
        stristr_contains(mod_name, "framework") || stristr_contains(mod_name, "library")) return 5;
    if (stristr_contains(mod_name, "f8") || stristr_contains(mod_name, "local") ||
        stristr_contains(mod_name, "custom") || stristr_contains(mod_name, "tweak") ||
        stristr_contains(mod_name, "override") || stristr_contains(mod_name, "patch") ||
        stristr_contains(mod_name, "fix")) return 1;
    if (stristr_contains(mod_name, "hud") || stristr_contains(mod_name, "sight") ||
        stristr_contains(mod_name, "scope") || stristr_contains(mod_name, "ui") ||
        stristr_contains(mod_name, "color") || stristr_contains(mod_name, "visual") ||
        stristr_contains(mod_name, "icon") || stristr_contains(mod_name, "audio") ||
        stristr_contains(mod_name, "sound")) return 2;
    if (stristr_contains(mod_name, "vanilla-plus") || stristr_contains(mod_name, "vanilla plus") ||
        stristr_contains(mod_name, "vanillaplus") || stristr_contains(mod_name, "megapack") ||
        stristr_contains(mod_name, "aio") || stristr_contains(mod_name, "overhaul") ||
        patch_count_for_mod >= 5) return 4;
    return 3;
}

const char *get_tier_plain_reason(int tier) {
    switch (tier) {
        case 1: return "Top Priority - Your custom tweaks & fixes always win";
        case 2: return "Visuals / HUD / Sight - Kept above overhauls so visuals aren't overwritten";
        case 3: return "Gameplay & Stratagem Packs - Adds new content on top of base overhauls";
        case 4: return "Broad Overhaul / Megapack - Loads early so specific mods above can override it";
        case 5: return "Shared Loader / Framework - Loads first at the bottom so other mods can use it";
        default: return "Standard Mod";
    }
}

void print_compat_summary(void) {
    gui_print("\n4. HELLFORGE 0.5 COMPATIBILITY & ERA CHECK\n");
    tab_print(3, "=== HELLFORGE 0.5 COMPATIBILITY & ERA CHECK ===\n\n");

    int hf05_count = 0, legacy_hf_count = 0, raw_vanilla_count = 0;

    for (int i = 0; i < compat_count; i++) {
        ModCompatInfo *m = compat_list + i;
        if (m->has_manifest) {
            int is_legacy = (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                             stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                             stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"));
            if (is_legacy) legacy_hf_count++;
            else hf05_count++;
        } else if (m->has_patch) {
            raw_vanilla_count++;
        }
    }

    gui_print("   * Native HellForge 0.5+ Format: %d mod(s) (Built with hellforge-mod.json)\n", hf05_count);
    tab_print(3, "* Native HellForge 0.5+ Format: %d mod(s) (Built with hellforge-mod.json)\n\n", hf05_count);

    if (legacy_hf_count > 0) {
        gui_print("   * Legacy HellForge 0.3 / 0.4 Format: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        tab_print(3, "* Legacy HellForge 0.3 / 0.4 Format: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (m->has_manifest &&
                (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                 stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                 stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"))) {
                const char *note = m->has_dll
                    ? "[WARNING: Contains compiled .dll - likely incompatible with HF 0.5 SDK]"
                    : "[JSON/Data mod - may still work, verify in-game]";
                gui_print("       - %s %s\n", m->mod_source, note);
                tab_print(3, "    - %s %s\n", m->mod_source, note);
            }
        }
        tab_print(3, "\n");
    }

    if (raw_vanilla_count > 0) {
        gui_print("   * Raw Vanilla .patch_ Mods (No hellforge-mod.json): %d mod(s) (Pre/Post-EAC Mixed Risk):\n",
                  raw_vanilla_count);
        tab_print(3, "* Raw Vanilla .patch_ Mods (No hellforge-mod.json): %d mod(s) (Pre/Post-EAC Mixed Risk):\n",
                  raw_vanilla_count);
        int shown = 0;
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (!m->has_manifest && m->has_patch) {
                const char *risk_note = m->non_manifest_patches
                    ? "[Edits core entity/gameplay archives - high crash risk if built for post-EAC retail]"
                    : "[Manifest/cosmetic patch only - usually works in HF 0.5]";
                if (shown < 15) gui_print("       - %s %s\n", m->mod_source, risk_note);
                tab_print(3, "    - %s %s\n", m->mod_source, risk_note);
                shown++;
            }
        }
        if (shown > 15) gui_print("       ... and %d more raw .patch_ mod(s)\n", shown - 15);
    } else {
        gui_print("   * Raw Vanilla .patch_ Mods: 0 found (All scanned mods include HellForge manifests).\n");
        tab_print(3, "* Raw Vanilla .patch_ Mods: 0 found (All scanned mods include HellForge manifests).\n");
    }
}
void analyze_load_order(const char *hellforge_root) {
    char sessions_search[MAX_PATH];
    snprintf(sessions_search, sizeof(sessions_search), "%s\\logs\\sessions\\*", hellforge_root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(sessions_search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) { print_layman_summary(0); return; }

    FILETIME newest_time = {0, 0};
    char newest_folder[MAX_PATH] = {0};
    do {
        if (*fd.cFileName == '.') continue;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
            newest_time = fd.ftLastWriteTime;
            strncpy(newest_folder, fd.cFileName, MAX_PATH - 1);
            *(newest_folder + MAX_PATH - 1) = '\0';
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    if (*newest_folder == '\0') { print_layman_summary(0); return; }

    char result_path[MAX_PATH];
    snprintf(result_path, sizeof(result_path), "%s\\logs\\sessions\\%s\\result.json", hellforge_root, newest_folder);

    FILE *f = fopen(result_path, "r");
    if (!f) {
        gui_print("\n--- Session Load Order Check ---\nNo result.json found yet. Launch HellForge once to generate a session load order.\n");
        print_layman_summary(0);
        return;
    }

    int in_loaded_array = 0, in_problems_array = 0;
    int has_bundled_vp = 0, has_megapack_vp = 0, using_modpack = 0, active_idx = 0;
    char line[LINE_BUF];

    gui_print("\n--- Current Session Active Entries (From result.json) ---\n");
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"loaded\""))   { in_loaded_array = 1; in_problems_array = 0; continue; }
        if (strstr(line, "\"problems\"")) { in_loaded_array = 0; in_problems_array = 1; continue; }
        if (strchr(line, ']'))            { in_loaded_array = 0; in_problems_array = 0; }

        if (in_loaded_array) {
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char parsed_id[MAX_STR] = {0};
                    strncpy(parsed_id, q1 + 1, q2 - q1 - 1);
                    if (is_hellforge_builtin(parsed_id)) continue;
                    if (_strnicmp(parsed_id, "pack.", 5) == 0) using_modpack = 1;
                    if (_stricmp(parsed_id, "vanilla-plus") == 0) has_bundled_vp = 1;
                    if (stristr_contains(parsed_id, "megapack")) has_megapack_vp = 1;
                    gui_print("  %2d. %s\n", ++active_idx, parsed_id);
                }
            }
        } else if (in_problems_array) {
            if (strstr(line, "\"id\"") || strstr(line, "\"reason\"") || strstr(line, "\"error\"")) {
                gui_print("  [LOAD PROBLEM] %s", line);
                tab_print(1, "[LOAD PROBLEM] %s", line);
                runtime_warning_count++;
                conflict_count++;
            }
        }
    }
    fclose(f);

    if (has_bundled_vp && has_megapack_vp) {
        gui_print("  [PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n"
                  "                 Disable the bundled 'vanilla-plus' mod to avoid duplicate stat/feature conflicts.\n");
        tab_print(1, "[PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n\n");
        runtime_warning_count++;
        conflict_count++;
    }

    print_layman_summary(using_modpack);
}
void print_layman_summary(int using_modpack) {
    gui_print("\n====================================================================\n");
    gui_print("  WHAT YOUR SCAN RESULTS TELL YOU (PLAIN-ENGLISH SUMMARY)\n");
    gui_print("====================================================================\n\n");

    tab_print(1, "=== SHARED GAME FILE OVERLAPS & CONFLICTS ===\n\n");

    gui_print("1. DUPLICATE MOD CHECK (WILL HELLFORGE BLOCK ANY MODS?)\n");
    if (dup_id_count == 0) {
        gui_print("   * Good news: 0 duplicate mod IDs were found across %d scanned mod manifest(s).\n", id_count);
        gui_print("   * HellForge will not refuse or block any of your mods due to duplicate IDs.\n\n");
    } else {
        gui_print("   * Action needed: %d duplicate mod ID(s) were found (see [ID CONFLICT] paths above).\n", dup_id_count);
        gui_print("   * Delete or rename the duplicate .zip or folder so HellForge doesn't block them.\n\n");
    }

    gui_print("2. SHARED GAME FILE OVERLAPS (WHO OVERWRITES WHOM & WHERE?)\n");
    char *unique_hashes = (char *)calloc((size_t)MAX_ENTRIES, MAX_STR);
    int unique_hash_count = 0, real_overlap_count = 0, manifest_mod_count = 0;

    if (unique_hashes) {
        for (int i = 0; i < patch_count; i++) {
            int seen = 0;
            for (int u = 0; u < unique_hash_count; u++) {
                if (_stricmp(unique_hashes + (u * MAX_STR), (patch_files + i)->key) == 0) { seen = 1; break; }
            }
            if (!seen && unique_hash_count < MAX_ENTRIES) {
                char *dst = unique_hashes + (unique_hash_count * MAX_STR);
                strncpy(dst, (patch_files + i)->key, MAX_STR - 1);
                *(dst + MAX_STR - 1) = '\0';
                unique_hash_count++;
            }
        }

        for (int u = 0; u < unique_hash_count; u++) {
            char *cur_hash = unique_hashes + (u * MAX_STR);
            int touching_mods = 0;
            for (int i = 0; i < patch_count; i++) {
                if (_stricmp((patch_files + i)->key, cur_hash) == 0) touching_mods++;
            }
            if (touching_mods >= 2) {
                if (_stricmp(cur_hash, "9ba626afa44a3aa3") == 0) {
                    manifest_mod_count = touching_mods;
                } else {
                    real_overlap_count++;
                    const char *friendly_name = lookup_archive_label(cur_hash);
                    if (friendly_name) {
                        gui_print("   * [REAL OVERLAP] Archive '%s' [%s] is modified by %d mods:\n",
                                  cur_hash, friendly_name, touching_mods);
                        tab_print(1, "* [REAL OVERLAP] Archive '%s' [%s] is modified by %d mods:\n",
                                  cur_hash, friendly_name, touching_mods);
                    } else {
                        gui_print("   * [REAL OVERLAP] Game Archive '%s' is modified by %d mods:\n",
                                  cur_hash, touching_mods);
                        tab_print(1, "* [REAL OVERLAP] Game Archive '%s' is modified by %d mods:\n",
                                  cur_hash, touching_mods);
                    }
                    int shown = 0;
                    for (int i = 0; i < patch_count; i++) {
                        if (_stricmp((patch_files + i)->key, cur_hash) == 0) {
                            if (shown < 12) {
                                gui_print("       - %s\n         Location: %s\\%s\n",
                                          (patch_files + i)->mod_source, (patch_files + i)->source_dir,
                                          (patch_files + i)->mod_source);
                            }
                            tab_print(1, "    - %s\n      Location: %s\\%s\n",
                                      (patch_files + i)->mod_source, (patch_files + i)->source_dir,
                                      (patch_files + i)->mod_source);
                            shown++;
                        }
                    }
                    gui_print("     -> Plain-English Note: Usually NOT a crash. If these mods edit separate items\n"
                              "        inside this archive, both work. If both edit the exact same item/stat,\n"
                              "        whichever mod sits HIGHER in HellForge wins and overwrites the lower one.\n");
                    tab_print(1, "  -> Plain-English Note: Usually NOT a crash. If these mods edit separate items\n"
                                 "     inside this archive, both work. If both edit the exact same item/stat,\n"
                                 "     whichever mod sits HIGHER in HellForge wins and overwrites the lower one.\n\n");
                    if (shown > 12) gui_print("       ... and %d more mod(s)\n", shown - 12);
                }
            }
        }
        free(unique_hashes);
    }

    if (manifest_mod_count >= 2) {
        gui_print("   * [INFO] %d active mods touch the Core Game Manifest ('9ba626afa44a3aa3') in %s.\n",
                  manifest_mod_count, active_scan_dir);
        gui_print("     This is normal for weapon, audio, and armor replacers - HellForge merges\n");
        gui_print("     independent entries automatically unless two mods replace the exact same item.\n");
        tab_print(1, "* [INFO] %d active mods touch the Core Game Manifest ('9ba626afa44a3aa3') in %s.\n"
                     "  HellForge merges independent entries automatically unless two mods replace the exact same item.\n",
                  manifest_mod_count, active_scan_dir);
    }

    if (real_overlap_count == 0) {
        gui_print("   * Good news: 0 direct asset/gameplay archive conflicts were found.\n\n");
        if (dup_id_count == 0 && runtime_warning_count == 0 && problem_id_count == 0) {
            tab_print(1, "Good news: 0 direct asset archive conflicts or duplicate IDs were found.\n");
        }
    } else {
        gui_print("   * What this means: %d specific game archive(s) are shared by multiple mods.\n", real_overlap_count);
        gui_print("     Use the Recommended Mod Order below so your preferred mod sits higher and wins.\n\n");
    }

    gui_print("3. RECOMMENDED MOD ORDER (TOP = WINS, BOTTOM = LOADS FIRST)\n");
    tab_print(2, "=== RECOMMENDED MOD ORDER (TOP = WINS, BOTTOM = LOADS FIRST) ===\n\n");
    if (using_modpack) {
        gui_print("   * Note: Your mods are currently grouped inside a HellForge Modpack.\n");
        gui_print("     Open that Modpack in HellForge's Mods tab and arrange them in this order:\n\n");
        tab_print(2, "* Note: Your mods are currently grouped inside a HellForge Modpack.\n"
                     "  Open that Modpack in HellForge's Mods tab and arrange them in this order:\n\n");
    } else {
        gui_print("   * Arrange your mods in HellForge's Mods tab from Top to Bottom:\n\n");
        tab_print(2, "* Arrange your mods in HellForge's Mods tab from Top to Bottom:\n\n");
    }

    LoadOrderItem *all_mods = (LoadOrderItem *)calloc((size_t)MAX_ENTRIES, sizeof(LoadOrderItem));
    int all_mod_count = 0;

    if (all_mods) {
        for (int i = 0; i < compat_count; i++) {
            const char *src = (compat_list + i)->mod_source;
            if (is_hellforge_builtin(src)) continue;
            int exists = 0;
            for (int k = 0; k < all_mod_count; k++) {
                if (_stricmp((all_mods + k)->id, src) == 0) { exists = 1; break; }
            }
            if (!exists && all_mod_count < MAX_ENTRIES) {
                LoadOrderItem *dst = all_mods + all_mod_count;
                strncpy(dst->id, src, MAX_STR - 1);
                *(dst->id + MAX_STR - 1) = '\0';
                all_mod_count++;
            }
        }

        for (int k = 0; k < all_mod_count; k++) {
            LoadOrderItem *item = all_mods + k;
            int p_hits = 0;
            for (int p = 0; p < patch_count; p++) {
                if (_stricmp((patch_files + p)->mod_source, item->id) == 0) p_hits++;
            }
            item->patch_hits = p_hits;
            item->priority_tier = classify_mod_tier(item->id, p_hits);
        }

        gui_print("   0. [In-Game F8 Local Stats] -> Always sits at the very top automatically\n");
        tab_print(2, "0. [In-Game F8 Local Stats] -> Always sits at the very top automatically\n");
        int rank = 1;
        for (int tier = 1; tier <= 5; tier++) {
            int tier_has_items = 0;
            for (int k = 0; k < all_mod_count; k++) {
                LoadOrderItem *item = all_mods + k;
                if (item->priority_tier == tier) {
                    if (!tier_has_items) {
                        gui_print("\n   -- Tier %d: %s --\n", tier, get_tier_plain_reason(tier));
                        tab_print(2, "\n-- Tier %d: %s --\n", tier, get_tier_plain_reason(tier));
                        tier_has_items = 1;
                    }
                    gui_print("   %2d. %s\n", rank, item->id);
                    tab_print(2, "%2d. %s\n", rank, item->id);
                    rank++;
                }
            }
        }
        free(all_mods);
    }

    print_compat_summary();
}

/* ============================================================================
 * SECTION 1200: CLIPBOARD COPY & SAVE REPORT (.TXT) HELPERS
 * Places the full plain-English report onto the Windows clipboard when the
 * user clicks "Copy", or writes a version-tagged .txt report via the native
 * Windows Save File dialog when the user clicks "Save .txt".
 * ============================================================================ */
void copy_results_to_clipboard(HWND hwnd) {
    if (output_len == 0) return;

    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, output_len + 1);
    if (hMem) {
        char *dst = (char *)GlobalLock(hMem);
        if (dst) {
            memcpy(dst, output_buffer, output_len + 1);
            GlobalUnlock(hMem);
            SetClipboardData(CF_TEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
    MessageBoxA(hwnd, "Full scan report copied to clipboard.",
                "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
}

void save_report_to_file(HWND hwnd) {
    if (output_len == 0) {
        MessageBoxA(hwnd, "Run a scan first before saving a report.",
                    "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
        return;
    }

    char file_path[MAX_PATH];
    snprintf(file_path, sizeof(file_path), "HFMCT_v%s_Scan_Report.txt", APP_VERSION);

    OPENFILENAMEA ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = "Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = file_path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = "txt";

    if (GetSaveFileNameA(&ofn)) {
        FILE *f = fopen(file_path, "wb");
        if (f) {
            fwrite(output_buffer, 1, output_len, f);
            fclose(f);
            MessageBoxA(hwnd, "Scan report saved successfully.",
                        "HellForge Mod Conflict Tool", MB_OK | MB_ICONINFORMATION);
        }
    }
}

/* ============================================================================
 * SECTION 1300: MASTER SCAN CONTROLLER (TRIGGERED BY "SCAN" BUTTON)
 * Resets previous results and all 5 sidebar tab buffers, scans active mods
 * for asset overlaps while checking ALL mod manifests (including disabled/
 * refused mods) to catch duplicate IDs like pack.pack, lists skipped inactive
 * files by name/path, and refreshes the HellForge dark UI.
 * ============================================================================ */
void run_conflict_scan(HWND hwnd, const char *selected_path) {
    id_count              = 0;
    patch_count           = 0;
    compat_count          = 0;
    dup_id_count          = 0;
    asset_overlap_count   = 0;
    runtime_warning_count = 0;
    conflict_count        = 0;
    scan_completed        = 0;
    scan_manifest_only    = 0;
    output_len            = 0;
    *output_buffer        = '\0';
    *active_scan_dir      = '\0';

    for (int t = 0; t < NUM_TABS; t++) {
        tab_lens[t] = 0;
        *tab_buffers[t] = '\0';
    }

    if (!selected_path || *selected_path == '\0') {
        SetWindowTextA(hEditOutput, "Please select a folder first using the Browse button.");
        return;
    }

    char clean_path[MAX_PATH];
    strncpy(clean_path, selected_path, MAX_PATH - 1);
    clean_path[MAX_PATH - 1] = '\0';
    size_t plen = strlen(clean_path);
    if (plen > 3 && clean_path[plen - 1] == '\\') {
        clean_path[plen - 1] = '\0';
    }

    char hellforge_root[MAX_PATH], target_mods_dir[MAX_PATH], sub_mods[MAX_PATH];
    snprintf(sub_mods, sizeof(sub_mods), "%s\\mods", clean_path);

    DWORD attr = GetFileAttributesA(sub_mods);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        strncpy(target_mods_dir, sub_mods, MAX_PATH - 1);
    } else {
        strncpy(target_mods_dir, clean_path, MAX_PATH - 1);
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        char check_logs[MAX_PATH];
        snprintf(check_logs, sizeof(check_logs), "%s\\logs", hellforge_root);
        if (GetFileAttributesA(check_logs) == INVALID_FILE_ATTRIBUTES) {
            char *last_slash = strrchr(hellforge_root, '\\');
            if (last_slash && (last_slash - hellforge_root) > 2) *last_slash = '\0';
        }
    }
    hellforge_root[MAX_PATH - 1]  = '\0';
    target_mods_dir[MAX_PATH - 1] = '\0';

    strncpy(active_scan_dir, target_mods_dir, MAX_PATH - 1);
    active_scan_dir[MAX_PATH - 1] = '\0';

    init_hd2sdk_hashlists();
    load_active_mod_whitelist(hellforge_root);

    char search_pattern[MAX_PATH];
    snprintf(search_pattern, sizeof(search_pattern), "%s\\*", target_mods_dir);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        gui_print("Error: Could not open directory:\n%s\n", target_mods_dir);
        switch_active_tab(hwnd, 4);
        return;
    }

    gui_print("=== Scanning Active Mods in: %s ===\n", target_mods_dir);
    if (active_filter_enabled) {
        gui_print("Filter: Active HellForge mods only for asset overlaps (%d active session entries loaded).\n"
                  "        (Note: HellForge's UI count also includes built-in mods & virtual modpack wrappers;\n"
                  "         all mod manifests are still checked for duplicate/problem IDs like pack.pack.)\n\n",
                  active_token_count);
    } else {
        gui_print("Filter: No active session/config filter found; scanning all non-built-in mods.\n\n");
    }

    do {
        if (*fd.cFileName == '.') continue;
        if (is_hellforge_builtin(fd.cFileName)) continue;

        int is_active = is_mod_toggled_active(fd.cFileName, NULL);
        if (!is_active) {
            track_skipped_mod(fd.cFileName);
            scan_manifest_only = 1;
        } else {
            scan_manifest_only = 0;
        }

        char item_path[MAX_PATH];
        snprintf(item_path, sizeof(item_path), "%s\\%s", target_mods_dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scan_directory(item_path, fd.cFileName);
        } else {
            size_t len = strlen(fd.cFileName);
            if (len > 4 && _stricmp(fd.cFileName + len - 4, ".zip") == 0) {
                scan_zip_archive(item_path, fd.cFileName);
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
    scan_manifest_only = 0;
    if (skipped_inactive_count > 0) {
        gui_print("Skipped asset overlap scanning for %d inactive/unlaunched mod(s) in %s:\n",
                  skipped_inactive_count, target_mods_dir);
        tab_print(0, "=== SKIPPED INACTIVE / UNLAUNCHED MODS (%d) ===\n", skipped_inactive_count);
        for (int s = 0; s < skipped_inactive_count; s++) {
            gui_print("   - %s\n     Location: %s\\%s\n",
                      skipped_mods[s], target_mods_dir, skipped_mods[s]);
            tab_print(0, "  - %s\n    Location: %s\\%s\n",
                      skipped_mods[s], target_mods_dir, skipped_mods[s]);
        }
        gui_print("   (Note: Mods toggled ON in HellForge after your last game launch won't appear in\n"
                  "    result.json until you launch Helldivers 2 once via HellForge.)\n\n");
        tab_print(0, "\n");
    }
    if (conflict_count == 0) {
        gui_print("No duplicate mod IDs or direct asset overlaps detected among active mods.\n");
    }

    scan_latest_session_log(hellforge_root);
    analyze_load_order(hellforge_root);

    int active_manifest_mods = 0;
    int raw_patch_only_mods = 0;
    for (int i = 0; i < compat_count; i++) {
        if ((compat_list + i)->has_manifest) active_manifest_mods++;
        else if ((compat_list + i)->has_patch) raw_patch_only_mods++;
    }
    int other_mods = compat_count - active_manifest_mods - raw_patch_only_mods;
    if (other_mods < 0) other_mods = 0;

    gui_print("\n====================================================================\n");
    gui_print("  SCAN COMPLETE (PLAIN-ENGLISH RECAP)\n");
    gui_print("====================================================================\n");

    tab_print(0, "=== DIAGNOSTIC OVERVIEW (%s) ===\n\n", target_mods_dir);

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            gui_print("   * Scanned %d active mod archive(s)/folder(s) (plus %d total manifest IDs checked):\n",
                      compat_count, id_count);
            gui_print("       - %d active mod(s) with a HellForge manifest (hellforge-mod.json)\n", active_manifest_mods);
            gui_print("       - %d raw .patch_ mod(s) without a HellForge manifest\n", raw_patch_only_mods);
            if (other_mods > 0) {
                gui_print("       - %d script/data/other folder(s) without a manifest or .patch_ file\n", other_mods);
            }
            gui_print("   * Inspected %d binary .patch_ game archive target(s) across active mods.\n", patch_count);
        } else {
            tab_print(0, "* Scanned %d active mod archive(s)/folder(s) (plus %d total manifest IDs checked):\n",
                      compat_count, id_count);
            tab_print(0, "    - %d active mod(s) with a HellForge manifest (hellforge-mod.json)\n", active_manifest_mods);
            tab_print(0, "    - %d raw .patch_ mod(s) without a HellForge manifest\n", raw_patch_only_mods);
            if (other_mods > 0) {
                tab_print(0, "    - %d script/data/other folder(s) without a manifest or .patch_ file\n", other_mods);
            }
            tab_print(0, "* Inspected %d binary .patch_ game archive target(s) across active mods.\n\n", patch_count);
        }
    }

    if (conflict_count == 0) {
        gui_print("   * Result: 0 conflicts, duplicate IDs, or runtime errors were flagged.\n");
        tab_print(0, "* Result: 0 conflicts, duplicate IDs, or runtime errors were flagged.\n  Your active mod setup is clean and ready to play!\n");
    } else {
        gui_print("   * Result: %d issue(s) flagged:\n", conflict_count);
        gui_print("       - %d duplicate mod ID(s)\n", dup_id_count);
        gui_print("       - %d direct asset archive overlap(s)", asset_overlap_count);
        tab_print(0, "* Result: %d issue(s) flagged:\n", conflict_count);
        tab_print(0, "    - %d duplicate mod ID(s)\n", dup_id_count);
        tab_print(0, "    - %d direct asset archive overlap(s)", asset_overlap_count);
        if (asset_overlap_count > 0) {
            gui_print(":\n");
            tab_print(0, ":\n");
            char *listed = (char *)calloc((size_t)MAX_ENTRIES, MAX_STR);
            int listed_cnt = 0;
            if (listed) {
                for (int i = 0; i < patch_count; i++) {
                    const char *h = (patch_files + i)->key;
                    if (_stricmp(h, "9ba626afa44a3aa3") == 0) continue;
                    int seen = 0;
                    for (int u = 0; u < listed_cnt; u++) {
                        if (_stricmp(listed + (u * MAX_STR), h) == 0) { seen = 1; break; }
                    }
                    if (seen) continue;
                    int hits = 0;
                    for (int j = 0; j < patch_count; j++) {
                        if (_stricmp((patch_files + j)->key, h) == 0) hits++;
                    }
                    if (hits >= 2 && listed_cnt < MAX_ENTRIES) {
                        strncpy(listed + (listed_cnt * MAX_STR), h, MAX_STR - 1);
                        *(listed + (listed_cnt * MAX_STR) + MAX_STR - 1) = '\0';
                        listed_cnt++;
                        const char *lbl = lookup_archive_label(h);
                        if (lbl) {
                            gui_print("           * Archive '%s' [%s] (%d mods)\n", h, lbl, hits);
                            tab_print(0, "        * Archive '%s' [%s] (%d mods)\n", h, lbl, hits);
                        } else {
                            gui_print("           * Archive '%s' (%d mods)\n", h, hits);
                            tab_print(0, "        * Archive '%s' (%d mods)\n", h, hits);
                        }
                    }
                }
                free(listed);
            }
        } else {
            gui_print("\n");
            tab_print(0, "\n");
        }
        gui_print("       - %d runtime/load warning(s) (see Section 2 & logs above for full paths)\n",
                  runtime_warning_count);
        tab_print(0, "    - %d runtime/load warning(s) (click '02 OVERLAPS' on the left for full paths)\n",
                  runtime_warning_count);
    }

    scan_completed = 1;
    switch_active_tab(hwnd, 0);
}

/* ============================================================================
 * SECTION 1400: HELLFORGE NATIVE DARK UI & OWNER-DRAW WINDOW PROC
 * Renders the HellForge obsidian/slate panels, three-line sidebar header,
 * color-coded diagnostic metric cards, borderless HellForge-style left
 * navigation items, thin-bordered action buttons, and DWM dark title bar.
 * ============================================================================ */
void browse_for_folder(HWND hwnd) {
    BROWSEINFOA bi = {0};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = "Select your HellForge folder or your 'mods' folder:";
    bi.ulFlags   = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (pidl != NULL) {
        char path[MAX_PATH];
        if (SHGetPathFromIDListA(pidl, path)) {
            SetWindowTextA(hEditPath, path);
        }
        CoTaskMemFree(pidl);
    }
}

void draw_panel_box(HDC hdc, RECT rc, COLORREF fill_col, COLORREF border_col) {
    HBRUSH hFill = CreateSolidBrush(fill_col);
    HPEN hPen    = CreatePen(PS_SOLID, 1, border_col);
    HGDIOBJ oldB = SelectObject(hdc, hFill);
    HGDIOBJ oldP = SelectObject(hdc, hPen);
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(hFill);
    DeleteObject(hPen);
}

void paint_hellforge_backdrop(HWND hwnd, HDC hdc_screen) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC hdc = CreateCompatibleDC(hdc_screen);
    HBITMAP hBmp = CreateCompatibleBitmap(hdc_screen, w, h);
    HGDIOBJ oldBmp = SelectObject(hdc, hBmp);

    /* 1. Deep Obsidian Base Canvas */
    HBRUSH hBase = CreateSolidBrush(RGB(12, 13, 16));
    FillRect(hdc, &rc, hBase);
    DeleteObject(hBase);

    /* 2. Left HellForge Navigation Sidebar Panel */
    RECT rcSide = { 0, 0, 192, h };
    draw_panel_box(hdc, rcSide, RGB(18, 20, 25), RGB(34, 38, 46));

    HFONT hBrand = CreateFontA(19, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT hSub   = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    SetBkMode(hdc, TRANSPARENT);

    /* Three-line HellForge 0.5.0 Header */
    HGDIOBJ oldF = SelectObject(hdc, hBrand);
    SetTextColor(hdc, RGB(232, 76, 61));
    TextOutA(hdc, 20, 18, "HellForge 0.5.0", 15);

    SelectObject(hdc, hSub);
    SetTextColor(hdc, RGB(205, 210, 220));
    TextOutA(hdc, 20, 40, "Mod Conflict Tool", 17);

    char ver_line[VER_STR_LEN];
    snprintf(ver_line, sizeof(ver_line), "v%s", APP_VERSION);
    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, 57, ver_line, (int)strlen(ver_line));

    /* Bottom Sidebar Status Footer (HellForge style) */
    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, h - 46, "ENGINE", 6);
    SetTextColor(hdc, RGB(210, 215, 224));
    TextOutA(hdc, 20, h - 28, "100% Offline", 12);

    /* 3. Top Path Control Card */
    RECT rcTop = { 206, 12, w - 14, 82 };
    draw_panel_box(hdc, rcTop, RGB(18, 20, 25), RGB(38, 42, 50));
    SetTextColor(hdc, RGB(165, 173, 188));
    TextOutA(hdc, 220, 20, "HELLFORGE FOLDER (ROOT OR \\MODS SUBFOLDER)", 43);

    /* 4. Four Diagnostic Metric Cards */
    int cards_left = 206;
    int cards_w    = w - 14 - cards_left;
    int gap        = 10;
    int card_w     = (cards_w - (gap * (NUM_CARDS - 1))) / NUM_CARDS;
    if (card_w > 80) {
        const char *titles[NUM_CARDS] = { "ACTIVE MODS", "DUPLICATE IDS", "REAL OVERLAPS", "LOG WARNINGS" };
        int vals[NUM_CARDS] = { compat_count, dup_id_count, asset_overlap_count, runtime_warning_count };
        COLORREF accents[NUM_CARDS] = {
            RGB(230, 234, 240),
            dup_id_count > 0 ? RGB(232, 76, 61) : RGB(46, 204, 113),
            asset_overlap_count > 0 ? RGB(243, 156, 18) : RGB(46, 204, 113),
            runtime_warning_count > 0 ? RGB(232, 76, 61) : RGB(46, 204, 113)
        };

        HFONT hNum = CreateFontA(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

        for (int i = 0; i < NUM_CARDS; i++) {
            RECT rcCard = {
                cards_left + i * (card_w + gap),
                92,
                cards_left + i * (card_w + gap) + card_w,
                154
            };
            draw_panel_box(hdc, rcCard, RGB(18, 20, 25), RGB(38, 42, 50));

            SelectObject(hdc, hSub);
            SetTextColor(hdc, RGB(145, 153, 168));
            TextOutA(hdc, rcCard.left + 12, rcCard.top + 8, titles[i], (int)strlen(titles[i]));

            char num_str[VER_STR_LEN];
            if (!scan_completed) strcpy(num_str, "--");
            else snprintf(num_str, sizeof(num_str), "%d", vals[i]);

            SelectObject(hdc, hNum);
            SetTextColor(hdc, scan_completed ? accents[i] : RGB(130, 138, 150));
            TextOutA(hdc, rcCard.left + 12, rcCard.top + 26, num_str, (int)strlen(num_str));
        }
        DeleteObject(hNum);
    }

    /* 5. Output Frame Border */
    RECT rcOutFrame = { 206, 164, w - 14, h - 14 };
    draw_panel_box(hdc, rcOutFrame, RGB(16, 18, 23), RGB(38, 42, 50));

    SelectObject(hdc, oldF);
    DeleteObject(hBrand);
    DeleteObject(hSub);

    BitBlt(hdc_screen, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(hdc);
}
void draw_custom_button(DRAWITEMSTRUCT *dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id  = (int)dis->CtlID;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;

    int is_tab = (id >= ID_TAB_OVERVIEW && id <= ID_TAB_FULL);
    int tab_idx = id - ID_TAB_OVERVIEW;
    int is_active_tab = (is_tab && tab_idx == active_tab);
    int is_primary = (id == ID_BTN_SCAN);

    if (is_tab) {
        /* Borderless HellForge Sidebar Menu Item */
        COLORREF bg = is_active_tab ? RGB(30, 24, 27)
                    : (pressed      ? RGB(26, 29, 36) : RGB(18, 20, 25));
        COLORREF fg = is_active_tab ? RGB(255, 255, 255) : RGB(165, 173, 188);

        HBRUSH hFill = CreateSolidBrush(bg);
        FillRect(hdc, &rc, hFill);
        DeleteObject(hFill);

        if (is_active_tab) {
            RECT bar = { rc.left, rc.top + 4, rc.left + 3, rc.bottom - 4 };
            HBRUSH hBar = CreateSolidBrush(RGB(232, 76, 61));
            FillRect(hdc, &bar, hBar);
            DeleteObject(hBar);
        }

        char text[UI_TEXT_BUF];
        GetWindowTextA(dis->hwndItem, text, sizeof(text));
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, fg);
        rc.left += 20;
        DrawTextA(hdc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return;
    }

    /* Action Buttons: Simple 1px Border Matching HellForge Lower Buttons */
    COLORREF bg     = is_primary ? (pressed ? RGB(185, 52, 40) : RGB(232, 76, 61))
                                 : (pressed ? RGB(34, 38, 47)  : RGB(22, 25, 31));
    COLORREF border = is_primary ? RGB(245, 105, 92) : RGB(62, 68, 82);
    COLORREF fg     = is_primary ? RGB(255, 255, 255) : RGB(225, 230, 238);

    draw_panel_box(hdc, rc, bg, border);

    char text[UI_TEXT_BUF];
    GetWindowTextA(dis->hwndItem, text, sizeof(text));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    DrawTextA(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            BOOL dark = TRUE;
            DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));

            hBrBgDark = CreateSolidBrush(RGB(12, 13, 16));
            hBrCard   = CreateSolidBrush(RGB(26, 30, 38));
            hBrEdit   = CreateSolidBrush(RGB(16, 18, 23));

            hUiFont   = CreateFontA(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            hMonoFont = CreateFontA(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");

            /* Left Sidebar Tab Buttons (Borderless HellForge Rail) */
            const char *tab_names[NUM_TABS] = {
                "01 OVERVIEW", "02 OVERLAPS", "03 LOAD ORDER", "04 COMPATIBILITY", "05 FULL REPORT"
            };
            for (int i = 0; i < NUM_TABS; i++) {
                HWND hTab = CreateWindowA("BUTTON", tab_names[i],
                    WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                    1, 92 + i * 38, 190, 34, hwnd, (HMENU)(INT_PTR)(ID_TAB_OVERVIEW + i), NULL, NULL);
                SendMessageA(hTab, WM_SETFONT, (WPARAM)hUiFont, TRUE);
            }

            /* Top Path Input & Thin-Bordered Action Buttons (12px inner margin inside rcTop) */
            hEditPath = CreateWindowExA(0, "EDIT", "D:\\HellForge\\mods",
                WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL,
                220, 42, 326, 24, hwnd, (HMENU)ID_EDIT_PATH, NULL, NULL);
            SendMessageA(hEditPath, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnBrowse = CreateWindowA("BUTTON", "Browse...",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                556, 39, 82, 28, hwnd, (HMENU)ID_BTN_BROWSE, NULL, NULL);
            SendMessageA(hBtnBrowse, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnScan = CreateWindowA("BUTTON", "Scan for Conflicts",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                646, 39, 132, 28, hwnd, (HMENU)ID_BTN_SCAN, NULL, NULL);
            SendMessageA(hBtnScan, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnCopy = CreateWindowA("BUTTON", "Copy",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                786, 39, 64, 28, hwnd, (HMENU)ID_BTN_COPY, NULL, NULL);
            SendMessageA(hBtnCopy, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            HWND hBtnSave = CreateWindowA("BUTTON", "Save .txt",
                WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                858, 39, 76, 28, hwnd, (HMENU)ID_BTN_SAVE, NULL, NULL);
            SendMessageA(hBtnSave, WM_SETFONT, (WPARAM)hUiFont, TRUE);

            /* Dark Monospace Report Output Box */
            hEditOutput = CreateWindowExA(0, "EDIT",
                "Select your HellForge folder above and click 'Scan for Conflicts'.\r\n"
                "Use the left navigation rail to switch between Overview, Overlaps, Load Order, Compatibility, and Full Report.",
                WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_READONLY,
                214, 172, 724, 355, hwnd, (HMENU)ID_EDIT_OUTPUT, NULL, NULL);
            SendMessageA(hEditOutput, WM_SETFONT, (WPARAM)(hMonoFont ? hMonoFont : hUiFont), TRUE);
            SendMessageA(hEditOutput, EM_SETLIMITTEXT, (WPARAM)OUT_BUF_SIZE, 0);

            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_hellforge_backdrop(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM:
            draw_custom_button((DRAWITEMSTRUCT *)lParam);
            return TRUE;

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            HDC hdcCtrl = (HDC)wParam;
            HWND hCtrl  = (HWND)lParam;
            SetTextColor(hdcCtrl, RGB(230, 234, 240));
            if (hCtrl == hEditPath) {
                SetBkColor(hdcCtrl, RGB(26, 30, 38));
                return (LRESULT)hBrCard;
            }
            SetBkColor(hdcCtrl, RGB(16, 18, 23));
            return (LRESULT)hBrEdit;
        }

        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (w > 520 && h > 260) {
                MoveWindow(hEditPath, 220, 42, w - 632, 24, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_BROWSE), w - 404, 39, 82, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_SCAN),   w - 314, 39, 132, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_COPY),   w - 174, 39, 64, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_SAVE),   w - 102, 39, 76, 28, TRUE);
                MoveWindow(hEditOutput, 214, 172, w - 236, h - 194, TRUE);

                InvalidateRect(hwnd, NULL, FALSE);
                InvalidateRect(GetDlgItem(hwnd, ID_BTN_BROWSE), NULL, FALSE);
                InvalidateRect(GetDlgItem(hwnd, ID_BTN_SCAN),   NULL, FALSE);
                InvalidateRect(GetDlgItem(hwnd, ID_BTN_COPY),   NULL, FALSE);
                InvalidateRect(GetDlgItem(hwnd, ID_BTN_SAVE),   NULL, FALSE);
            }
            return 0;
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == ID_BTN_BROWSE) {
                browse_for_folder(hwnd);
            } else if (wmId == ID_BTN_SCAN) {
                char path[MAX_PATH];
                GetWindowTextA(hEditPath, path, MAX_PATH);
                run_conflict_scan(hwnd, path);
            } else if (wmId == ID_BTN_COPY) {
                copy_results_to_clipboard(hwnd);
            } else if (wmId == ID_BTN_SAVE) {
                save_report_to_file(hwnd);
            } else if (wmId >= ID_TAB_OVERVIEW && wmId <= ID_TAB_FULL) {
                switch_active_tab(hwnd, wmId - ID_TAB_OVERVIEW);
            }
            return 0;
        }

        case WM_DESTROY:
            if (hBrBgDark) DeleteObject(hBrBgDark);
            if (hBrCard)   DeleteObject(hBrCard);
            if (hBrEdit)   DeleteObject(hBrEdit);
            if (hUiFont)   DeleteObject(hUiFont);
            if (hMonoFont) DeleteObject(hMonoFont);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, uMsg, wParam, lParam);
}

/* ============================================================================
 * SECTION 1500: APPLICATION ENTRY POINT (WINMAIN)
 * Enforces a single running instance via a named Win32 mutex with a topmost
 * popup alert, initializes COM for the native Windows folder picker, registers
 * the HellForge Dark UI window class with WS_CLIPCHILDREN, and runs the loop.
 * ============================================================================ */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    const char CLASS_NAME[] = "HellForgeModConflictToolClass";

    HANDLE hMutex = CreateMutexA(NULL, TRUE, "Local\\HFMCT_SingleInstance_Mutex_v1");
    if (hMutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxA(NULL,
                    "HellForge Mod Conflict Tool (HFMCT) is already running.",
                    "HellForge Mod Conflict Tool",
                    MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);

        HWND hExistingWnd = FindWindowA(CLASS_NAME, NULL);
        if (hExistingWnd != NULL) {
            if (IsIconic(hExistingWnd)) {
                ShowWindow(hExistingWnd, SW_RESTORE);
            }
            SetForegroundWindow(hExistingWnd);
        }
        CloseHandle(hMutex);
        return 0;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    WNDCLASSA wc = {0};
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = NULL;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowExA(
        0, CLASS_NAME, "HellForge Mod Conflict Tool v" APP_VERSION,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 980, 620,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) {
        CoUninitialize();
        if (hMutex != NULL) {
            ReleaseMutex(hMutex);
            CloseHandle(hMutex);
        }
        return 0;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    CoUninitialize();
    if (hMutex != NULL) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    return 0;
}


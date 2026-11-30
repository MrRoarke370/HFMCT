/* ============================================================================
 * SECTION 1: HEADERS, LIBRARIES & UI CONTROL IDs
 * Includes Windows GUI, Common Controls, and Shell APIs alongside standard C
 * libraries for binary ZIP parsing, directory traversal, and log scanning.
 * ============================================================================ */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

#define MAX_ENTRIES  4096
#define MAX_STR      512
#define LINE_BUF     2048
#define OUT_BUF_SIZE 131072

/* Control identifiers for the GUI window */
#define ID_EDIT_PATH    101
#define ID_BTN_BROWSE   102
#define ID_BTN_SCAN     103
#define ID_BTN_COPY     104
#define ID_EDIT_OUTPUT  105

/* ============================================================================
 * SECTION 2: DATA STRUCTURES & GLOBAL STATE
 * Stores discovered mod IDs, binary patch hashes, GUI window handles, and a
 * text buffer that accumulates scan output for the scrollable UI text box.
 * ============================================================================ */
typedef struct {
    char key[MAX_STR];
    char mod_source[MAX_STR];
} Entry;

Entry mod_ids[MAX_ENTRIES];
int id_count = 0;

Entry patch_files[MAX_ENTRIES];
int patch_count = 0;

int conflict_count = 0;

HWND hEditPath   = NULL;
HWND hEditOutput = NULL;

char output_buffer[OUT_BUF_SIZE];
size_t output_len = 0;

/* ============================================================================
 * SECTION 3: GUI LOGGING HELPER
 * Formats text like printf() and appends it to the GUI output buffer using
 * Windows CRLF (\r\n) line endings so it displays cleanly in the text box.
 * ============================================================================ */
void gui_print(const char *fmt, ...) {
    char temp[LINE_BUF];
    va_list args;
    va_start(args, fmt);
    vsnprintf(temp, sizeof(temp), fmt, args);
    va_end(args);

    for (size_t i = 0; temp[i] != '\0' && output_len < OUT_BUF_SIZE - 3; i++) {
        if (temp[i] == '\n') {
            output_buffer[output_len++] = '\r';
            output_buffer[output_len++] = '\n';
        } else {
            output_buffer[output_len++] = temp[i];
        }
    }
    output_buffer[output_len] = '\0';
}

/* ============================================================================
 * SECTION 4: CONFLICT REGISTRATION HELPERS
 * Records mod IDs and base 16-character archive hashes across both unpacked
 * folders and .zip archives, flagging duplicate IDs and .patch_ overlaps.
 * ============================================================================ */
void register_mod_id(const char *id, const char *mod_source) {
    for (int i = 0; i < id_count; i++) {
        if (_stricmp(mod_ids[i].key, id) == 0) {
            gui_print("[ID CONFLICT] Duplicate mod ID '%s' in '%s' and '%s'\n",
                      id, mod_ids[i].mod_source, mod_source);
            conflict_count++;
        }
    }

    if (id_count < MAX_ENTRIES) {
        strncpy(mod_ids[id_count].key, id, MAX_STR - 1);
        mod_ids[id_count].key[MAX_STR - 1] = '\0';
        strncpy(mod_ids[id_count].mod_source, mod_source, MAX_STR - 1);
        mod_ids[id_count].mod_source[MAX_STR - 1] = '\0';
        id_count++;
    }
}

void register_patch_file(const char *filename, const char *mod_source) {
    const char *slash1 = strrchr(filename, '/');
    const char *slash2 = strrchr(filename, '\\');
    const char *base_name = filename;

    if (slash1 && slash1 + 1 > base_name) {
        base_name = slash1 + 1;
    }
    if (slash2 && slash2 + 1 > base_name) {
        base_name = slash2 + 1;
    }

    char base_hash[MAX_STR] = {0};
    strncpy(base_hash, base_name, MAX_STR - 1);
    char *dot = strchr(base_hash, '.');
    if (dot) {
        *dot = '\0';
    }
    if (*base_hash == '\0') {
        return;
    }

    /* Deduplicate: skip if this mod already recorded this base archive hash */
    for (int i = 0; i < patch_count; i++) {
        if (_stricmp(patch_files[i].key, base_hash) == 0 &&
            _stricmp(patch_files[i].mod_source, mod_source) == 0) {
            return;
        }
    }

    /* Check if a different mod already touches this base archive */
    for (int i = 0; i < patch_count; i++) {
        if (_stricmp(patch_files[i].key, base_hash) == 0 &&
            _stricmp(patch_files[i].mod_source, mod_source) != 0) {
            gui_print("[PATCH OVERLAP] Archive '%s' modified by both '%s' and '%s'\n",
                      base_hash, patch_files[i].mod_source, mod_source);
            conflict_count++;
        }
    }

    if (patch_count < MAX_ENTRIES) {
        strncpy(patch_files[patch_count].key, base_hash, MAX_STR - 1);
        patch_files[patch_count].key[MAX_STR - 1] = '\0';
        strncpy(patch_files[patch_count].mod_source, mod_source, MAX_STR - 1);
        patch_files[patch_count].mod_source[MAX_STR - 1] = '\0';
        patch_count++;
    }
}

/* ============================================================================
 * SECTION 5: JSON STREAM PARSER
 * Reads lines from any open FILE* stream (unpacked file or tar.exe pipe) to
 * extract the string value of "id" inside hellforge-mod.json.
 * ============================================================================ */
void parse_json_stream(FILE *f, const char *mod_source) {
    if (!f) {
        return;
    }

    char line[LINE_BUF];
    while (fgets(line, sizeof(line), f)) {
        char *pos = strstr(line, "\"id\"");
        if (pos) {
            char *colon = strchr(pos, ':');
            if (colon) {
                char *q1 = strchr(colon, '"');
                if (q1) {
                    char *q2 = strchr(q1 + 1, '"');
                    if (q2 && (q2 - q1 - 1) < MAX_STR) {
                        char id[MAX_STR] = {0};
                        strncpy(id, q1 + 1, q2 - q1 - 1);
                        register_mod_id(id, mod_source);
                        break;
                    }
                }
            }
        }
    }
}

/* ============================================================================
 * SECTION 6: NATIVE .ZIP CENTRAL DIRECTORY SCANNER
 * Reads the binary End-of-Central-Directory (0x06054b50) at the end of a .zip
 * archive and walks every Central Directory header (0x02014b50) to inspect
 * hellforge-mod.json and .patch_ files without unpacking to disk.
 * ============================================================================ */
void scan_zip_archive(const char *zip_path, const char *zip_name) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) {
        return;
    }

    if (_fseeki64(f, 0, SEEK_END) != 0) {
        fclose(f);
        return;
    }

    int64_t file_size = _ftelli64(f);
    if (file_size < 22) {
        fclose(f);
        return;
    }

    int64_t search_len = (file_size < 65557) ? file_size : 65557;
    int64_t search_start = file_size - search_len;
    uint8_t *buf = (uint8_t *)malloc((size_t)search_len);
    if (!buf) {
        fclose(f);
        return;
    }

    _fseeki64(f, search_start, SEEK_SET);
    fread(buf, 1, (size_t)search_len, f);

    int64_t eocd_offset = -1;
    for (int64_t i = search_len - 22; i >= 0; i--) {
        if (buf[i] == 0x50 && buf[i + 1] == 0x4b &&
            buf[i + 2] == 0x05 && buf[i + 3] == 0x06) {
            eocd_offset = search_start + i;
            break;
        }
    }
    free(buf);

    if (eocd_offset == -1) {
        fclose(f);
        return;
    }

    uint16_t total_entries = 0;
    uint32_t cd_offset = 0;
    _fseeki64(f, eocd_offset + 10, SEEK_SET);
    fread(&total_entries, sizeof(uint16_t), 1, f);
    _fseeki64(f, eocd_offset + 16, SEEK_SET);
    fread(&cd_offset, sizeof(uint32_t), 1, f);

    _fseeki64(f, (int64_t)cd_offset, SEEK_SET);
    for (uint16_t i = 0; i < total_entries; i++) {
        uint8_t hdr[46];
        if (fread(hdr, 1, 46, f) != 46) {
            break;
        }

        if (*(hdr + 0) != 0x50 || *(hdr + 1) != 0x4b ||
            *(hdr + 2) != 0x01 || *(hdr + 3) != 0x02) {
            break;
        }

        uint16_t name_len    = *(uint16_t *)(hdr + 28);
        uint16_t extra_len   = *(uint16_t *)(hdr + 30);
        uint16_t comment_len = *(uint16_t *)(hdr + 32);

        char entry_name[MAX_PATH] = {0};
        uint16_t read_len = (name_len < MAX_PATH - 1) ? name_len : (MAX_PATH - 1);
        fread(entry_name, 1, read_len, f);
        if (name_len > read_len) {
            _fseeki64(f, name_len - read_len, SEEK_CUR);
        }
        _fseeki64(f, extra_len + comment_len, SEEK_CUR);

        size_t elen = strlen(entry_name);
        if (elen >= 18 && _stricmp(entry_name + elen - 18, "hellforge-mod.json") == 0) {
            char cmd[MAX_PATH * 2];
            snprintf(cmd, sizeof(cmd), "tar -xOf \"%s\" \"%s\" 2>NUL", zip_path, entry_name);
            FILE *pipe = _popen(cmd, "r");
            if (pipe) {
                parse_json_stream(pipe, zip_name);
                _pclose(pipe);
            }
        } else if (strstr(entry_name, ".patch_") != NULL) {
            register_patch_file(entry_name, zip_name);
        }
    }

    fclose(f);
}

/* ============================================================================
 * SECTION 7: RECURSIVE UNPACKED DIRECTORY SCANNER
 * Walks through unpacked mod folders looking for hellforge-mod.json and
 * binary .patch_ files.
 * ============================================================================ */
void scan_directory(const char *base_path, const char *root_mod_name) {
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", base_path);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) {
            continue;
        }

        char full_path[MAX_PATH];
        snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scan_directory(full_path, root_mod_name);
        } else {
            if (_stricmp(fd.cFileName, "hellforge-mod.json") == 0) {
                FILE *jf = fopen(full_path, "r");
                if (jf) {
                    parse_json_stream(jf, root_mod_name);
                    fclose(jf);
                }
            } else if (strstr(fd.cFileName, ".patch_") != NULL) {
                register_patch_file(fd.cFileName, root_mod_name);
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
}

/* ============================================================================
 * SECTION 8: AUTOMATIC LATEST SESSION LOG PARSER
 * Locates the newest session folder under <HellForge>\logs\sessions by file
 * write timestamp and scans its modloader.log for runtime collisions.
 * ============================================================================ */
void scan_latest_session_log(const char *hellforge_root) {
    char sessions_search[MAX_PATH];
    snprintf(sessions_search, sizeof(sessions_search), "%s\\logs\\sessions\\*", hellforge_root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(sessions_search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    FILETIME newest_time = {0, 0};
    char newest_folder[MAX_PATH] = {0};

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) {
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
                newest_time = fd.ftLastWriteTime;
                strncpy(newest_folder, fd.cFileName, MAX_PATH - 1);
                newest_folder[MAX_PATH - 1] = '\0';
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    if (*newest_folder == '\0') {
        return;
    }

    char log_path[MAX_PATH];
    snprintf(log_path, sizeof(log_path), "%s\\logs\\sessions\\%s\\modloader.log",
             hellforge_root, newest_folder);

    FILE *f = fopen(log_path, "r");
    if (!f) {
        return;
    }

    gui_print("\n--- Latest Session Runtime Log (%s) ---\n", newest_folder);
    char line[LINE_BUF];
    int log_hits = 0;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "conflict") || strstr(line, "Conflict") ||
            strstr(line, "collide")  || strstr(line, "refused")  ||
            strstr(line, "overwrite")) {
            gui_print("%s", line);
            log_hits++;
            conflict_count++;
        }
    }

    if (log_hits == 0) {
        gui_print("No runtime conflict warnings found in modloader.log.\n");
    }
    fclose(f);
}

/* ============================================================================
 * SECTION 8B: LOAD ORDER ANALYZER & RECOMMENDER
 * Reads 'mods.loaded' and 'mods.problems' from the newest session's result.json
 * (skipping HellForge's built-in system modules), flags mods left out, detects
 * Vanilla Plus Megapack + bundled vanilla-plus overlap, and suggests a 4-tier
 * top-to-bottom load order.
 * ============================================================================ */
typedef struct {
    char id[MAX_STR];
    int priority_tier; /* 1 = Top (Custom/F8/Patches), 2 = HUD/UI, 3 = Gameplay/AI, 4 = Bottom (Megapacks/Overhauls) */
    int patch_hits;
} LoadOrderItem;

int stristr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) {
        return 0;
    }
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (_strnicmp(p, needle, nlen) == 0) {
            return 1;
        }
    }
    return 0;
}

int is_hellforge_builtin(const char *mod_id) {
    return (stristr_contains(mod_id, "skyeshade.hell-forge") ||
            stristr_contains(mod_id, "hellforge.editor") ||
            stristr_contains(mod_id, "zz.local.stats"));
}

int classify_mod_tier(const char *mod_id, int patch_count_for_mod) {
    /* Tier 1 (Top): Personal F8 stat exports, custom tweaks, and compatibility patches */
    if (stristr_contains(mod_id, "f8") ||
        stristr_contains(mod_id, "local") ||
        stristr_contains(mod_id, "custom") ||
        stristr_contains(mod_id, "tweak") ||
        stristr_contains(mod_id, "override") ||
        stristr_contains(mod_id, "patch") ||
        stristr_contains(mod_id, "fix")) {
        return 1;
    }

    /* Tier 2: HUD+ and visual/UI/audio mods */
    if (stristr_contains(mod_id, "hud") ||
        stristr_contains(mod_id, "ui") ||
        stristr_contains(mod_id, "color") ||
        stristr_contains(mod_id, "visual") ||
        stristr_contains(mod_id, "icon") ||
        stristr_contains(mod_id, "audio") ||
        stristr_contains(mod_id, "sound")) {
        return 2;
    }

    /* Tier 4 (Bottom): Broad overhauls, Vanilla Plus Megapack, and All-In-One packs */
    if (stristr_contains(mod_id, "vanilla-plus") ||
        stristr_contains(mod_id, "vanillaplus") ||
        stristr_contains(mod_id, "megapack") ||
        stristr_contains(mod_id, "aio") ||
        stristr_contains(mod_id, "overhaul") ||
        patch_count_for_mod >= 5) {
        return 4;
    }

    /* Tier 3 (Middle): Standalone gameplay, weapon, stratagem, and AI mods */
    return 3;
}

void analyze_load_order(const char *hellforge_root) {
    char sessions_search[MAX_PATH];
    snprintf(sessions_search, sizeof(sessions_search), "%s\\logs\\sessions\\*", hellforge_root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(sessions_search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    FILETIME newest_time = {0, 0};
    char newest_folder[MAX_PATH] = {0};

    do {
        if (*fd.cFileName == '.') {
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
                newest_time = fd.ftLastWriteTime;
                strncpy(newest_folder, fd.cFileName, MAX_PATH - 1);
                newest_folder[MAX_PATH - 1] = '\0';
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    if (*newest_folder == '\0') {
        return;
    }

    char result_path[MAX_PATH];
    snprintf(result_path, sizeof(result_path), "%s\\logs\\sessions\\%s\\result.json",
             hellforge_root, newest_folder);

    FILE *f = fopen(result_path, "r");
    if (!f) {
        gui_print("\n--- Load Order Analysis ---\nNo result.json found yet. Launch HellForge once to generate a session load order.\n");
        return;
    }

    const int max_loaded = 256;
    LoadOrderItem *loaded = (LoadOrderItem *)calloc((size_t)max_loaded, sizeof(LoadOrderItem));
    if (!loaded) {
        fclose(f);
        return;
    }

    int loaded_count = 0;
    int in_loaded_array = 0;
    int in_problems_array = 0;
    int has_bundled_vp = 0;
    int has_megapack_vp = 0;
    char line[LINE_BUF];

    gui_print("\n--- Current Session Active Mods (From result.json) ---\n");

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"loaded\"")) {
            in_loaded_array = 1;
            in_problems_array = 0;
            continue;
        }
        if (strstr(line, "\"problems\"")) {
            in_loaded_array = 0;
            in_problems_array = 1;
            continue;
        }
        if (strchr(line, ']')) {
            in_loaded_array = 0;
            in_problems_array = 0;
        }

        if (in_loaded_array && loaded_count < max_loaded) {
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char parsed_id[MAX_STR] = {0};
                    strncpy(parsed_id, q1 + 1, q2 - q1 - 1);

                    /* Skip HellForge's internal runtime modules */
                    if (is_hellforge_builtin(parsed_id)) {
                        continue;
                    }

                    LoadOrderItem *curr = loaded + loaded_count;
                    strncpy(curr->id, parsed_id, MAX_STR - 1);
                    curr->id[MAX_STR - 1] = '\0';

                    if (_stricmp(curr->id, "vanilla-plus") == 0) {
                        has_bundled_vp = 1;
                    }
                    if (stristr_contains(curr->id, "megapack")) {
                        has_megapack_vp = 1;
                    }

                    int p_hits = 0;
                    for (int p = 0; p < patch_count; p++) {
                        if (stristr_contains(patch_files[p].mod_source, curr->id)) {
                            p_hits++;
                        }
                    }
                    curr->patch_hits = p_hits;
                    curr->priority_tier = classify_mod_tier(curr->id, p_hits);

                    gui_print("  %2d. %s\n", loaded_count + 1, curr->id);
                    loaded_count++;
                }
            }
        } else if (in_problems_array) {
            if (strstr(line, "\"id\"") || strstr(line, "\"reason\"") || strstr(line, "\"error\"")) {
                gui_print("  [LOAD PROBLEM] %s", line);
                conflict_count++;
            }
        }
    }
    fclose(f);

    if (loaded_count == 0) {
        gui_print("  No external user mods listed in result.json.\n");
        free(loaded);
        return;
    }

    int order_issues = 0;
    gui_print("\n--- Load Order Problems & Recommendations ---\n");

    if (has_bundled_vp && has_megapack_vp) {
        gui_print("  [PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n"
                  "                 Disable the bundled 'vanilla-plus' mod to avoid duplicate stat/feature conflicts.\n");
        order_issues++;
        conflict_count++;
    }

    for (int i = 0; i < loaded_count; i++) {
        LoadOrderItem *item_i = loaded + i;
        for (int j = i + 1; j < loaded_count; j++) {
            LoadOrderItem *item_j = loaded + j;
            if (item_i->priority_tier > item_j->priority_tier) {
                gui_print("  [ORDER WARNING] Broad/lower-tier mod '%s' (#%d) sits above '%s' (#%d) and may overwrite it.\n",
                          item_i->id, i + 1, item_j->id, j + 1);
                order_issues++;
            }
        }
    }

    if (order_issues == 0) {
        gui_print("  Your active mod load order follows all 4 top-wins priority rules.\n");
    } else {
        gui_print("\n--- Recommended Load Order (Drag in HellForge Mods Page: Top -> Bottom) ---\n");
        gui_print("   0. Local Stats (In-Game F8 Editor)   [Always Highest Priority]\n");
        int rank = 1;
        for (int tier = 1; tier <= 4; tier++) {
            for (int i = 0; i < loaded_count; i++) {
                LoadOrderItem *item = loaded + i;
                if (item->priority_tier == tier) {
                    const char *label = (tier == 1) ? "Custom / F8 / Compat Patch" :
                                        (tier == 2) ? "HUD+ / UI / Visuals"        :
                                        (tier == 3) ? "Standalone Gameplay / AI"   :
                                                      "Broad Overhaul / Megapack";
                    gui_print("  %2d. %-32s [%s]\n", rank++, item->id, label);
                }
            }
        }
    }

    free(loaded);
}

/* ============================================================================
 * SECTION 9: COPY RESULTS TO CLIPBOARD HELPER
 * Copies the current in-window scan results directly to the Windows clipboard
 * without creating any files on disk.
 * ============================================================================ */
void copy_results_to_clipboard(HWND hwnd) {
    if (output_len == 0) {
        MessageBoxA(hwnd,
                    "There are no scan results to copy yet.\nClick 'Scan for Conflicts' first.",
                    "Copy Results", MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (!OpenClipboard(hwnd)) {
        return;
    }
    EmptyClipboard();

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, output_len + 1);
    if (hMem) {
        char *dst = (char *)GlobalLock(hMem);
        if (dst) {
            memcpy(dst, output_buffer, output_len + 1);
            GlobalUnlock(hMem);
            SetClipboardData(CF_TEXT, hMem);
        }
    }
    CloseClipboard();

    MessageBoxA(hwnd, "Scan results copied to clipboard.", "Copied", MB_OK | MB_ICONINFORMATION);
}

/* ============================================================================
 * SECTION 10: MASTER SCAN CONTROLLER (TRIGGERED BY "SCAN" BUTTON)
 * Resets previous results, resolves whether the user picked the HellForge root
 * folder or a mods subfolder directly, skips dot-prefixed cache folders like
 * '.unpacked', scans all folders and .zip files, checks the newest session's
 * modloader.log and result.json, and prints everything in the GUI.
 * ============================================================================ */
void run_conflict_scan(const char *selected_path) {
    id_count       = 0;
    patch_count    = 0;
    conflict_count = 0;
    output_len     = 0;
    *output_buffer = '\0';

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

    char hellforge_root[MAX_PATH];
    char target_mods_dir[MAX_PATH];
    char sub_mods[MAX_PATH];
    snprintf(sub_mods, sizeof(sub_mods), "%s\\mods", clean_path);

    DWORD attr = GetFileAttributesA(sub_mods);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        /* User selected the root HellForge directory (e.g., D:\HellForge) */
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        strncpy(target_mods_dir, sub_mods, MAX_PATH - 1);
    } else {
        /* User selected a mods folder directly (e.g., D:\HellForge\mods or ...\0.5.0mods) */
        strncpy(target_mods_dir, clean_path, MAX_PATH - 1);
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);

        char check_logs[MAX_PATH];
        snprintf(check_logs, sizeof(check_logs), "%s\\logs", hellforge_root);
        if (GetFileAttributesA(check_logs) == INVALID_FILE_ATTRIBUTES) {
            char *last_slash = strrchr(hellforge_root, '\\');
            if (last_slash && (last_slash - hellforge_root) > 2) {
                *last_slash = '\0';
            }
        }
    }
    hellforge_root[MAX_PATH - 1]  = '\0';
    target_mods_dir[MAX_PATH - 1] = '\0';

    char search_pattern[MAX_PATH];
    snprintf(search_pattern, sizeof(search_pattern), "%s\\*", target_mods_dir);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        gui_print("Error: Could not open directory:\n%s\n", target_mods_dir);
        SetWindowTextA(hEditOutput, output_buffer);
        return;
    }

    gui_print("=== Scanning Mods in: %s ===\n\n", target_mods_dir);

    do {
        /* Skip '.', '..', and HellForge's internal '.unpacked' cache folder */
        if (*fd.cFileName == '.') {
            continue;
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

    if (conflict_count == 0) {
        gui_print("No duplicate mod IDs or .patch_ archive overlaps detected.\n");
    }

    scan_latest_session_log(hellforge_root);
    analyze_load_order(hellforge_root);

    gui_print("\n=== Scan Complete ===\nChecked %d mod IDs and %d patch entries (%d issue(s) flagged).\n",
              id_count, patch_count, conflict_count);

    SetWindowTextA(hEditOutput, output_buffer);
}

/* ============================================================================
 * SECTION 11: FOLDER BROWSER DIALOG & WIN32 WINDOW PROCEDURE
 * Handles the native Windows folder picker dialog (SHBrowseForFolderA),
 * Browse / Scan / Copy button click events, window resizing, and shutdown.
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

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            HWND hLabel = CreateWindowA(
                "STATIC", "Mod Folder Path (HellForge root or \\mods folder):",
                WS_VISIBLE | WS_CHILD,
                15, 12, 420, 20, hwnd, NULL, NULL, NULL
            );
            SendMessageA(hLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

            hEditPath = CreateWindowExA(
                WS_EX_CLIENTEDGE, "EDIT", "D:\\HellForge\\mods",
                WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL,
                15, 35, 455, 26, hwnd, (HMENU)ID_EDIT_PATH, NULL, NULL
            );
            SendMessageA(hEditPath, WM_SETFONT, (WPARAM)hFont, TRUE);

            HWND hBtnBrowse = CreateWindowA(
                "BUTTON", "Browse...",
                WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                480, 34, 85, 28, hwnd, (HMENU)ID_BTN_BROWSE, NULL, NULL
            );
            SendMessageA(hBtnBrowse, WM_SETFONT, (WPARAM)hFont, TRUE);

            HWND hBtnScan = CreateWindowA(
                "BUTTON", "Scan for Conflicts",
                WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                575, 34, 125, 28, hwnd, (HMENU)ID_BTN_SCAN, NULL, NULL
            );
            SendMessageA(hBtnScan, WM_SETFONT, (WPARAM)hFont, TRUE);

            HWND hBtnCopy = CreateWindowA(
                "BUTTON", "Copy Results",
                WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                710, 34, 105, 28, hwnd, (HMENU)ID_BTN_COPY, NULL, NULL
            );
            SendMessageA(hBtnCopy, WM_SETFONT, (WPARAM)hFont, TRUE);

            hEditOutput = CreateWindowExA(
                WS_EX_CLIENTEDGE, "EDIT",
                "Select your HellForge mods folder above and click 'Scan for Conflicts'.\r\n"
                "All results will appear right here inside this window.",
                WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_READONLY,
                15, 75, 800, 380, hwnd, (HMENU)ID_EDIT_OUTPUT, NULL, NULL
            );
            SendMessageA(hEditOutput, WM_SETFONT, (WPARAM)hFont, TRUE);
            return 0;
        }

        case WM_SIZE: {
            int width  = LOWORD(lParam);
            int height = HIWORD(lParam);
            if (width > 400 && height > 150) {
                MoveWindow(hEditPath, 15, 35, width - 375, 26, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_BROWSE), width - 350, 34, 85,  28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_SCAN),   width - 255, 34, 125, 28, TRUE);
                MoveWindow(GetDlgItem(hwnd, ID_BTN_COPY),   width - 120, 34, 105, 28, TRUE);
                MoveWindow(hEditOutput, 15, 75, width - 30, height - 90, TRUE);
            }
            return 0;
        }

        case WM_COMMAND: {
            if (LOWORD(wParam) == ID_BTN_BROWSE) {
                browse_for_folder(hwnd);
            } else if (LOWORD(wParam) == ID_BTN_SCAN) {
                char path[MAX_PATH];
                GetWindowTextA(hEditPath, path, MAX_PATH);
                run_conflict_scan(path);
            } else if (LOWORD(wParam) == ID_BTN_COPY) {
                copy_results_to_clipboard(hwnd);
            }
            return 0;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcA(hwnd, uMsg, wParam, lParam);
}

/* ============================================================================
 * SECTION 12: WINDOWS GUI ENTRY POINT (WinMain)
 * Initializes COM (for the folder picker dialog), registers the main window
 * class, displays the window, and runs the standard Windows message loop.
 * MrRoarke370
 * ============================================================================ */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    const char CLASS_NAME[] = "HellForgeConflictCheckerGUI";
    WNDCLASSA wc     = {0};
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);

    RegisterClassA(&wc);

    char window_title[128];
    snprintf(window_title, sizeof(window_title),
             "HellForge Mod Conflict Scanner v%s", APP_VERSION);

    HWND hwnd = CreateWindowExA(
        0, CLASS_NAME, window_title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 845, 510,
        NULL, NULL, hInstance, NULL
    );

    if (hwnd == NULL) {
        return 0;
    }

    ShowWindow(hwnd, nCmdShow);

    MSG msg = {0};
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    CoUninitialize();
    return 0;
}

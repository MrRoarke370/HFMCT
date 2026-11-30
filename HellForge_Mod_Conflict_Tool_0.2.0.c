/* ============================================================================
 * SECTION 1: HEADERS, LIBRARIES & UI CONTROL IDs
 * Includes Windows GUI, Common Controls, and Shell APIs alongside standard C
 * libraries for binary ZIP parsing, directory traversal, log scanning, and
 * version macro injection for the main window title bar.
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

#define MAX_ENTRIES  16384
#define MAX_STR      512
#define LINE_BUF     2048
#define OUT_BUF_SIZE 524288

#ifndef APP_VERSION
#define APP_VERSION "0.2.0"
#endif

/* Control identifiers for the GUI window */
#define ID_EDIT_PATH    101
#define ID_BTN_BROWSE   102
#define ID_BTN_SCAN     103
#define ID_BTN_COPY     104
#define ID_EDIT_OUTPUT  105

/* ============================================================================
 * SECTION 2: DATA STRUCTURES & GLOBAL STATE
 * Stores discovered mod IDs, binary patch hashes, HellForge 0.5 compatibility
 * metadata, GUI window handles, and a text buffer that accumulates scan
 * output for the scrollable UI text box.
 * ============================================================================ */
typedef struct {
    char key[MAX_STR];
    char mod_source[MAX_STR];
} Entry;

typedef struct {
    char mod_source[MAX_STR];
    char hf_target[64];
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
 * SECTION 4: CONFLICT & COMPATIBILITY REGISTRATION HELPERS
 * Records mod IDs, base 16-character archive hashes, and file-type footprints
 * (.dll, .lua, .json, .patch_) across unpacked folders and .zip archives,
 * flagging duplicate IDs and deduplicating archive overlap counts.
 * ============================================================================ */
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
    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (!info) return;

    if (year > info->file_year) {
        info->file_year = year;
    }

    size_t len = strlen(entry_name);
    if (len >= 4 && _stricmp(entry_name + len - 4, ".dll") == 0) {
        info->has_dll = 1;
    } else if (len >= 4 && _stricmp(entry_name + len - 4, ".lua") == 0) {
        info->has_lua_or_json = 1;
    } else if (len >= 5 && _stricmp(entry_name + len - 5, ".json") == 0) {
        info->has_lua_or_json = 1;
    }
}

void register_mod_id(const char *id, const char *mod_source) {
    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (info) {
        info->has_manifest = 1;
    }

    for (int i = 0; i < id_count; i++) {
        if (_stricmp((mod_ids + i)->key, id) == 0) {
            gui_print("[ID CONFLICT] Duplicate mod ID '%s' in '%s' and '%s'\n",
                      id, (mod_ids + i)->mod_source, mod_source);
            conflict_count++;
        }
    }

    if (id_count < MAX_ENTRIES) {
        strncpy((mod_ids + id_count)->key, id, MAX_STR - 1);
        *((mod_ids + id_count)->key + MAX_STR - 1) = '\0';
        strncpy((mod_ids + id_count)->mod_source, mod_source, MAX_STR - 1);
        *((mod_ids + id_count)->mod_source + MAX_STR - 1) = '\0';
        id_count++;
    }
}

void register_patch_file(const char *filename, const char *mod_source) {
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

    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (info) {
        info->has_patch = 1;
        if (_stricmp(base_hash, "9ba626afa44a3aa3") != 0) {
            info->non_manifest_patches = 1;
        }
    }

    for (int i = 0; i < patch_count; i++) {
        if (_stricmp((patch_files + i)->key, base_hash) == 0 &&
            _stricmp((patch_files + i)->mod_source, mod_source) == 0) {
            return;
        }
    }

    int prior_mods = 0;
    for (int i = 0; i < patch_count; i++) {
        if (_stricmp((patch_files + i)->key, base_hash) == 0) prior_mods++;
    }
    if (prior_mods == 1) conflict_count++;

    if (patch_count < MAX_ENTRIES) {
        strncpy((patch_files + patch_count)->key, base_hash, MAX_STR - 1);
        *((patch_files + patch_count)->key + MAX_STR - 1) = '\0';
        strncpy((patch_files + patch_count)->mod_source, mod_source, MAX_STR - 1);
        *((patch_files + patch_count)->mod_source + MAX_STR - 1) = '\0';
        patch_count++;
    }
}

/* ============================================================================
 * SECTION 5: JSON STREAM PARSER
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
 * SECTION 6: NATIVE .ZIP CENTRAL DIRECTORY SCANNER
 * Reads the binary End-of-Central-Directory (0x06054b50) at the end of a .zip
 * archive and walks every Central Directory header (0x02014b50) to inspect
 * hellforge-mod.json, .patch_ files, .dll plugins, and archive timestamps
 * without unpacking files to disk.
 * ============================================================================ */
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

        register_mod_file_feature(zip_name, entry_name, entry_year);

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
 * Walks through unpacked mod folders looking for hellforge-mod.json, binary
 * .patch_ files, .dll plugins, and file timestamps for compatibility checks.
 * ============================================================================ */
void scan_directory(const char *base_path, const char *root_mod_name) {
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", base_path);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;

        char full_path[MAX_PATH];
        snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scan_directory(full_path, root_mod_name);
        } else {
            SYSTEMTIME st;
            int file_year = 0;
            if (FileTimeToSystemTime(&fd.ftLastWriteTime, &st)) file_year = st.wYear;

            register_mod_file_feature(root_mod_name, fd.cFileName, file_year);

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
 * SECTION 8B: LOAD ORDER ANALYZER & PLAIN-ENGLISH SUMMARY GENERATOR
 * Reads 'mods.loaded' and 'mods.problems' from the newest session's result.json,
 * checks active load order, evaluates HellForge 0.5 vs. legacy 0.3/0.4 vs.
 * raw vanilla pre/post-EAC mod compatibility, separates normal Core Game
 * Manifest ('9ba626afa44a3aa3') edits from true asset archive overlaps, and
 * recommends a Top -> Bottom load order for all scanned mods (even when
 * bundled inside a HellForge Modpack).
 * ============================================================================ */
typedef struct {
    char id[MAX_STR];
    int priority_tier;
    int patch_hits;
} LoadOrderItem;

int stristr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (_strnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

int is_hellforge_builtin(const char *mod_id) {
    return (stristr_contains(mod_id, "skyeshade.hell-forge") ||
            stristr_contains(mod_id, "hellforge.editor") ||
            stristr_contains(mod_id, "zz.local.stats"));
}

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

    int hf05_count = 0;
    int legacy_hf_count = 0;
    int raw_vanilla_count = 0;

    for (int i = 0; i < compat_count; i++) {
        ModCompatInfo *m = compat_list + i;
        int is_legacy_hf = 0;

        if (m->has_manifest) {
            if (stristr_contains(m->hf_target, "0.3") ||
                stristr_contains(m->hf_target, "0.4") ||
                stristr_contains(m->mod_source, " 0.3") ||
                stristr_contains(m->mod_source, " 0.4") ||
                stristr_contains(m->mod_source, "hf0.3") ||
                stristr_contains(m->mod_source, "hf0.4")) {
                is_legacy_hf = 1;
            }
            if (is_legacy_hf) {
                legacy_hf_count++;
            } else {
                hf05_count++;
            }
        } else if (m->has_patch) {
            raw_vanilla_count++;
        }
    }

    gui_print("   * Native HellForge 0.5+ Format: %d mod(s) (Built with hellforge-mod.json)\n", hf05_count);

    if (legacy_hf_count > 0) {
        gui_print("   * Legacy HellForge 0.3 / 0.4 Format: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (m->has_manifest &&
                (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                 stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                 stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"))) {
                gui_print("       - %s%s\n",
                          m->mod_source,
                          m->has_dll ? " [WARNING: Contains compiled .dll - likely incompatible with HF 0.5 SDK]"
                                     : " [JSON/Data mod - may still work, verify in-game]");
            }
        }
    }

    if (raw_vanilla_count > 0) {
        gui_print("   * Raw Vanilla .patch_ Mods (No hellforge-mod.json): %d mod(s) (Pre/Post-EAC Mixed Risk):\n",
                  raw_vanilla_count);
        int shown = 0;
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (!m->has_manifest && m->has_patch) {
                if (shown < 15) {
                    const char *risk_note = m->non_manifest_patches
                        ? "[Edits core entity/gameplay archives - high crash risk if built for post-EAC retail]"
                        : "[Manifest/cosmetic patch only - usually works in HF 0.5]";
                    gui_print("       - %s %s\n", m->mod_source, risk_note);
                }
                shown++;
            }
        }
        if (shown > 15) {
            gui_print("       ... and %d more raw .patch_ mod(s)\n", shown - 15);
        }
    } else {
        gui_print("   * Raw Vanilla .patch_ Mods: 0 found (All scanned mods include HellForge manifests).\n");
    }
}
void print_layman_summary(int using_modpack) {
    gui_print("\n====================================================================\n");
    gui_print("  WHAT YOUR SCAN RESULTS TELL YOU (PLAIN-ENGLISH SUMMARY)\n");
    gui_print("====================================================================\n\n");

    int dup_ids = 0;
    for (int i = 0; i < id_count; i++) {
        for (int j = 0; j < i; j++) {
            if (_stricmp((mod_ids + i)->key, (mod_ids + j)->key) == 0) {
                dup_ids++;
                break;
            }
        }
    }

    gui_print("1. DUPLICATE MOD CHECK (WILL HELLFORGE BLOCK ANY MODS?)\n");
    if (dup_ids == 0) {
        gui_print("   * Good news: 0 duplicate mod IDs were found across your %d mods.\n", id_count);
        gui_print("   * HellForge will not refuse or block any of your mods from loading.\n\n");
    } else {
        gui_print("   * Action needed: %d duplicate mod ID(s) were found (see [ID CONFLICT] above).\n", dup_ids);
        gui_print("   * Delete the older duplicate .zip or folder so HellForge doesn't block both.\n\n");
    }

    gui_print("2. SHARED GAME FILE OVERLAPS (WHO OVERWRITES WHOM?)\n");
    char *unique_hashes = (char *)calloc((size_t)MAX_ENTRIES, MAX_STR);
    int unique_hash_count = 0;
    int real_overlap_count = 0;
    int manifest_mod_count = 0;

    if (unique_hashes) {
        for (int i = 0; i < patch_count; i++) {
            int seen = 0;
            for (int u = 0; u < unique_hash_count; u++) {
                if (_stricmp(unique_hashes + (u * MAX_STR), (patch_files + i)->key) == 0) {
                    seen = 1;
                    break;
                }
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
                    gui_print("   * [REAL OVERLAP] Game Archive '%s' is modified by %d mods:\n",
                              cur_hash, touching_mods);
                    int shown = 0;
                    for (int i = 0; i < patch_count; i++) {
                        if (_stricmp((patch_files + i)->key, cur_hash) == 0) {
                            if (shown < 12) gui_print("       - %s\n", (patch_files + i)->mod_source);
                            shown++;
                        }
                    }
                    if (shown > 12) gui_print("       ... and %d more mod(s)\n", shown - 12);
                }
            }
        }
        free(unique_hashes);
    }

    if (manifest_mod_count >= 2) {
        gui_print("   * [INFO] %d mods touch the Core Game Manifest ('9ba626afa44a3aa3').\n", manifest_mod_count);
        gui_print("     This is normal for weapon, audio, and armor replacers - HellForge merges\n");
        gui_print("     independent entries automatically unless two mods replace the exact same item.\n");
    }

    if (real_overlap_count == 0) {
        gui_print("   * Good news: 0 direct asset/gameplay archive conflicts were found.\n\n");
    } else {
        gui_print("   * What this means: %d specific game archive(s) are edited by multiple mods.\n", real_overlap_count);
        gui_print("     Whichever mod sits HIGHER in your HellForge list wins for that file, and\n");
        gui_print("     the lower mod's edits to that specific file will be overwritten.\n\n");
    }

    gui_print("3. RECOMMENDED MOD ORDER (TOP = WINS, BOTTOM = LOADS FIRST)\n");
    if (using_modpack) {
        gui_print("   * Note: Your mods are currently grouped inside a HellForge Modpack.\n");
        gui_print("     Open that Modpack in HellForge's Mods tab and arrange them in this order:\n\n");
    } else {
        gui_print("   * Arrange your mods in HellForge's Mods tab from Top to Bottom:\n\n");
    }

    LoadOrderItem *all_mods = (LoadOrderItem *)calloc((size_t)MAX_ENTRIES, sizeof(LoadOrderItem));
    int all_mod_count = 0;

    if (all_mods) {
        for (int i = 0; i < id_count; i++) {
            int exists = 0;
            for (int k = 0; k < all_mod_count; k++) {
                if (_stricmp((all_mods + k)->id, (mod_ids + i)->mod_source) == 0) { exists = 1; break; }
            }
            if (!exists && all_mod_count < MAX_ENTRIES) {
                LoadOrderItem *dst = all_mods + all_mod_count;
                strncpy(dst->id, (mod_ids + i)->mod_source, MAX_STR - 1);
                *(dst->id + MAX_STR - 1) = '\0';
                all_mod_count++;
            }
        }

        for (int i = 0; i < patch_count; i++) {
            int exists = 0;
            for (int k = 0; k < all_mod_count; k++) {
                if (_stricmp((all_mods + k)->id, (patch_files + i)->mod_source) == 0) { exists = 1; break; }
            }
            if (!exists && all_mod_count < MAX_ENTRIES) {
                LoadOrderItem *dst = all_mods + all_mod_count;
                strncpy(dst->id, (patch_files + i)->mod_source, MAX_STR - 1);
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
        int rank = 1;
        for (int tier = 1; tier <= 5; tier++) {
            int tier_has_items = 0;
            for (int k = 0; k < all_mod_count; k++) {
                LoadOrderItem *item = all_mods + k;
                if (item->priority_tier == tier) {
                    if (!tier_has_items) {
                        gui_print("\n   -- Tier %d: %s --\n", tier, get_tier_plain_reason(tier));
                        tier_has_items = 1;
                    }
                    gui_print("   %2d. %s\n", rank++, item->id);
                }
            }
        }
        free(all_mods);
    }

    print_compat_summary();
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
                conflict_count++;
            }
        }
    }
    fclose(f);

    if (has_bundled_vp && has_megapack_vp) {
        gui_print("  [PACK OVERLAP] Both bundled 'vanilla-plus' and a Vanilla Plus Megapack are active.\n"
                  "                 Disable the bundled 'vanilla-plus' mod to avoid duplicate stat/feature conflicts.\n");
        conflict_count++;
    }

    print_layman_summary(using_modpack);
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
 * modloader.log and result.json, evaluates HellForge 0.5 compatibility, and
 * prints everything in the GUI.
 * ============================================================================ */
void run_conflict_scan(const char *selected_path) {
    id_count       = 0;
    patch_count    = 0;
    compat_count   = 0;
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

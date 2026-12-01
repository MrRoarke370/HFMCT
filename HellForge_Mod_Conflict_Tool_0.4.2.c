/* ============================================================================
 * SECTION 100: CROSS-PLATFORM HEADERS, LIBRARIES & GLOBAL CONSTANTS
 * Configures Windows Win32/DWM APIs or Linux GTK3/POSIX APIs, application
 * metadata (v0.4.2), buffer constants, and control identifiers for HFMCT.
 * ============================================================================ */
#ifdef _WIN32
  #define _CRT_SECURE_NO_WARNINGS
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <shlobj.h>
  #include <commdlg.h>
  #include <dwmapi.h>
  #define PATH_SEP '\\'
  #define PATH_SEP_STR "\\"
  #define hf_stricmp _stricmp
  #define hf_strnicmp _strnicmp
  #define hf_fseek64 _fseeki64
  #define hf_ftell64 _ftelli64
#else
  #define _GNU_SOURCE
  #include <gtk/gtk.h>
  #include <dirent.h>
  #include <sys/stat.h>
  #include <sys/file.h>
  #include <fcntl.h>
  #include <unistd.h>
  #include <strings.h>
  #include <stdarg.h>
  #include <limits.h>
  #ifndef MAX_PATH
    #define MAX_PATH 4096
  #endif
  #define PATH_SEP '/'
  #define PATH_SEP_STR "/"
  #define hf_stricmp strcasecmp
  #define hf_strnicmp strncasecmp
  #define hf_fseek64 fseeko
  #define hf_ftell64 ftello
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef APP_VERSION
#define APP_VERSION "0.4.2"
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
 * names, problem IDs, HD2SDK archive labels, tab buffers, and Win32/GTK3 state.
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

char output_buffer[OUT_BUF_SIZE];
size_t output_len = 0;

char tab_buffers[NUM_TABS][TAB_BUF_SIZE];
size_t tab_lens[NUM_TABS] = {0};

#ifdef _WIN32
typedef HWND UI_WINDOW;
HWND hEditPath    = NULL;
HWND hEditOutput  = NULL;
HBRUSH hBrBgDark  = NULL;
HBRUSH hBrCard    = NULL;
HBRUSH hBrEdit    = NULL;
HFONT hUiFont     = NULL;
HFONT hMonoFont   = NULL;
#else
typedef GtkWidget *UI_WINDOW;
GtkWidget *gMainWin    = NULL;
GtkWidget *gEntryPath  = NULL;
GtkWidget *gTextView   = NULL;
GtkWidget *gTabBtns[NUM_TABS] = {0};
GtkWidget *gCardVals[NUM_CARDS] = {0};
#endif

/* ============================================================================
 * SECTION 300: MULTI-TAB & FULL REPORT OUTPUT HELPERS
 * Safely appends formatted text into both the master Full Report buffer and
 * individual sidebar tab buffers (Overview, Overlaps, Load Order, Compat),
 * using '\r\n' on Windows EDIT controls and '\n' on Linux GTK TextViews.
 * ============================================================================ */
void append_to_buf(char *dst, size_t *cur_len, size_t max_cap, const char *src) {
    for (const char *p = src; *p != '\0'; p++) {
#ifdef _WIN32
        if (*p == '\n') {
            if (*cur_len + 2 >= max_cap) break;
            *(dst + (*cur_len)++) = '\r';
            *(dst + (*cur_len)++) = '\n';
        } else {
            if (*cur_len + 1 >= max_cap) break;
            *(dst + (*cur_len)++) = *p;
        }
#else
        if (*p == '\r') continue;
        if (*cur_len + 1 >= max_cap) break;
        *(dst + (*cur_len)++) = *p;
#endif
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

void switch_active_tab(UI_WINDOW hwnd, int new_tab) {
    if (new_tab < 0 || new_tab >= NUM_TABS) return;
    active_tab = new_tab;
    const char *fallback = "Select your HellForge folder above and click 'Scan for Conflicts'.";
    const char *text = (active_tab == (NUM_TABS - 1))
        ? (*output_buffer ? output_buffer : fallback)
        : (*tab_buffers[active_tab] ? tab_buffers[active_tab] : fallback);

#ifdef _WIN32
    if (hEditOutput) SetWindowTextA(hEditOutput, text);
    for (int i = 0; i < NUM_TABS; i++) {
        HWND hTab = GetDlgItem(hwnd, ID_TAB_OVERVIEW + i);
        if (hTab) InvalidateRect(hTab, NULL, FALSE);
    }
    InvalidateRect(hwnd, NULL, FALSE);
#else
    (void)hwnd;
    if (gTextView) {
        GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(gTextView));
        gtk_text_buffer_set_text(buf, text, -1);
    }
    for (int i = 0; i < NUM_TABS; i++) {
        if (!gTabBtns[i]) continue;
        GtkStyleContext *ctx = gtk_widget_get_style_context(gTabBtns[i]);
        if (i == active_tab) gtk_style_context_add_class(ctx, "hf-tab-active");
        else gtk_style_context_remove_class(ctx, "hf-tab-active");
    }
#endif
}

/* ============================================================================
 * SECTION 400: HD2SDK-COMMUNITYEDITION ARCHIVE HASH LOOKUP
 * Resolves 16-character game archive hashes into human-readable asset labels
 * using built-in HD2SDK-CommunityEdition mappings plus any optional local
 * hd2sdk_archives.txt or hashlists/ files placed next to the HFMCT binary.
 * ============================================================================ */
int stristr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (hf_strnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

int is_hellforge_builtin(const char *name) {
    return (stristr_contains(name, "skyeshade.hell-forge") ||
            stristr_contains(name, "hellforge.editor") ||
            stristr_contains(name, "hellforge-editor") ||
            stristr_contains(name, "hell-forge") ||
            stristr_contains(name, "zz.local.stats") ||
            hf_stricmp(name, "vanilla-plus") == 0 ||
            hf_stricmp(name, "hellforge-mods.json") == 0 ||
            stristr_contains(name, "HD2Runtime"));
}

void add_archive_label(const char *hash_hex, const char *label) {
    if (!hash_hex || !label || *hash_hex == '\0' || *label == '\0') return;
    for (int i = 0; i < archive_name_count; i++) {
        if (hf_stricmp((archive_names + i)->key, hash_hex) == 0) return;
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
        if (hf_stricmp((archive_names + i)->key, hash_hex) == 0) {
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
            if (dlen > 0) add_archive_label(hex_id, desc);
        }
    }
    fclose(f);
}

void init_hd2sdk_hashlists(void) {
    archive_name_count = 0;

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
#ifdef _WIN32
    GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
#else
    ssize_t rlen = readlink("/proc/self/exe", exe_dir, MAX_PATH - 1);
    if (rlen > 0) exe_dir[rlen] = '\0';
#endif
    char *slash = strrchr(exe_dir, PATH_SEP);
    if (slash) *slash = '\0';

    char local_hash_file[MAX_PATH];
    snprintf(local_hash_file, sizeof(local_hash_file), "%s%chd2sdk_archives.txt", exe_dir, PATH_SEP);
    parse_hashlist_file(local_hash_file);

    char custom_dir[MAX_PATH];
    snprintf(custom_dir, sizeof(custom_dir), "%s%chashlists", exe_dir, PATH_SEP);
#ifdef _WIN32
    char custom_search[MAX_PATH];
    snprintf(custom_search, sizeof(custom_search), "%s\\*", custom_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(custom_search, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (*fd.cFileName == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s\\%s", custom_dir, fd.cFileName);
            parse_hashlist_file(fpath);
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR *d = opendir(custom_dir);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s/%s", custom_dir, ent->d_name);
            parse_hashlist_file(fpath);
        }
        closedir(d);
    }
#endif
}

/* ============================================================================
 * SECTION 500: ACTIVE MOD TOGGLED-STATE & PROBLEM ID LOADER
 * Reads active/enabled mods and blocked/problem IDs (such as pack.pack) from
 * the newest session's result.json first across Windows and Linux paths.
 * ============================================================================ */
int resolved_individual_mod_tokens = 0;

int find_newest_session_dir(const char *hellforge_root, char *out_folder, size_t out_size) {
    if (!out_folder || out_size == 0) return 0;
    *out_folder = '\0';
    char sessions_dir[MAX_PATH];
    snprintf(sessions_dir, sizeof(sessions_dir), "%s%clogs%csessions",
             hellforge_root, PATH_SEP, PATH_SEP);

#ifdef _WIN32
    char search[MAX_PATH];
    snprintf(search, sizeof(search), "%s\\*", sessions_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;

    FILETIME newest_time = {0, 0};
    do {
        if (*fd.cFileName == '.') continue;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            CompareFileTime(&fd.ftLastWriteTime, &newest_time) > 0) {
            newest_time = fd.ftLastWriteTime;
            strncpy(out_folder, fd.cFileName, out_size - 1);
            out_folder[out_size - 1] = '\0';
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
#else
    DIR *d = opendir(sessions_dir);
    if (!d) return 0;
    time_t newest_mtime = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        char full[MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", sessions_dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
            if (st.st_mtime >= newest_mtime) {
                newest_mtime = st.st_mtime;
                strncpy(out_folder, ent->d_name, out_size - 1);
                out_folder[out_size - 1] = '\0';
            }
        }
    }
    closedir(d);
#endif
    return (*out_folder != '\0');
}

void add_problem_id_token(const char *token) {
    if (!token || *token == '\0') return;
    if (is_hellforge_builtin(token)) return;
    for (int i = 0; i < problem_id_count; i++) {
        if (hf_stricmp(problem_ids[i], token) == 0) return;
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
    char *space = strchr(clean_tok, ' ');
    if (space && *(space + 1) >= '0' && *(space + 1) <= '9') {
        *space = '\0';
    }

    if (*clean_tok == '\0' || is_hellforge_builtin(clean_tok)) return;
    for (int i = 0; i < active_token_count; i++) {
        if (hf_stricmp(active_tokens[i], clean_tok) == 0) return;
    }
    if (active_token_count < MAX_ENTRIES) {
        strncpy(active_tokens[active_token_count], clean_tok, MAX_STR - 1);
        active_tokens[active_token_count][MAX_STR - 1] = '\0';
        active_token_count++;
        if (!is_pack_uuid) resolved_individual_mod_tokens++;
    }
}

void parse_active_json_file(const char *filepath) {
    FILE *f = fopen(filepath, "r");
    if (!f) return;

    char line[LINE_BUF];
    int in_loaded = 0, in_disabled = 0, in_problems = 0;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"problems\"")) {
            in_loaded = 0; in_disabled = 0;
            in_problems = (strchr(line, ']') == NULL) ? 1 : 0;
            continue;
        }
        if (strstr(line, "\"loaded\"") || strstr(line, "\"enabled\"") ||
            strstr(line, "\"activeMods\"") || strstr(line, "\"mods\"")) {
            in_loaded = 1; in_disabled = 0; in_problems = 0;
            if (strchr(line, ']')) in_loaded = 0;
            continue;
        }
        if (strstr(line, "\"disabled\"")) {
            in_loaded = 0; in_disabled = 1; in_problems = 0;
            if (strchr(line, ']')) in_disabled = 0;
            continue;
        }
        if (strchr(line, ']')) {
            in_loaded = 0; in_disabled = 0; in_problems = 0;
        }

        if (in_problems) {
            char *pos = strstr(line, "\"id\"");
            if (pos) {
                char *q1 = strchr(pos + 4, '"');
                if (q1) {
                    char *q2 = strchr(q1 + 1, '"');
                    if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                        char tok[MAX_STR] = {0};
                        strncpy(tok, q1 + 1, (size_t)(q2 - q1 - 1));
                        add_problem_id_token(tok);
                    }
                }
            }
        } else if (in_loaded && !in_disabled) {
            if (strstr(line, "\"enabled\": false") || strstr(line, "\"enabled\":false")) continue;
            char *pos = strstr(line, "\"id\"");
            char *q1 = pos ? strchr(pos + 4, '"') : strchr(line, '"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '"');
                if (q2 && (q2 - q1 - 1) > 0 && (q2 - q1 - 1) < MAX_STR) {
                    char tok[MAX_STR] = {0};
                    strncpy(tok, q1 + 1, (size_t)(q2 - q1 - 1));
                    if (hf_strnicmp(tok, "pack.", 5) == 0) {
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
#ifdef _WIN32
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
#else
    DIR *d = opendir(folder_path);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        size_t len = strlen(ent->d_name);
        if (len > 5 && hf_stricmp(ent->d_name + len - 5, ".json") == 0) {
            char fpath[MAX_PATH];
            snprintf(fpath, sizeof(fpath), "%s/%s", folder_path, ent->d_name);
            parse_active_json_file(fpath);
        }
    }
    closedir(d);
#endif
}

void load_active_mod_whitelist(const char *hellforge_root) {
    active_token_count = 0;
    active_filter_enabled = 0;
    skipped_inactive_count = 0;
    problem_id_count = 0;
    resolved_individual_mod_tokens = 0;

    int found_session_result = 0;
    char newest_folder[MAX_PATH] = {0};

    if (find_newest_session_dir(hellforge_root, newest_folder, sizeof(newest_folder))) {
        char result_path[MAX_PATH];
        snprintf(result_path, sizeof(result_path), "%s%clogs%csessions%c%s%cresult.json",
                 hellforge_root, PATH_SEP, PATH_SEP, PATH_SEP, newest_folder, PATH_SEP);
        FILE *chk = fopen(result_path, "r");
        if (chk) {
            fclose(chk);
            parse_active_json_file(result_path);
            found_session_result = 1;
        }
    }

    if (!found_session_result) {
        scan_json_folder_for_active(hellforge_root);
#ifdef _WIN32
        const char *appdata = getenv("APPDATA");
        if (appdata && *appdata) {
            char sub_dir[MAX_PATH];
            snprintf(sub_dir, sizeof(sub_dir), "%s\\HellForge", appdata);
            scan_json_folder_for_active(sub_dir);
        }
#else
        const char *home = getenv("HOME");
        if (home && *home) {
            char sub_dir[MAX_PATH];
            snprintf(sub_dir, sizeof(sub_dir), "%s/.config/HellForge", home);
            scan_json_folder_for_active(sub_dir);
        }
#endif
    }

    if (resolved_individual_mod_tokens > 0) {
        active_filter_enabled = 1;
    }
}

int slug_matches_filename(const char *slug, const char *filename) {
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
            if (hf_stricmp(tok, mod_id_opt) == 0) return 1;
            if (slug_matches_filename(tok, mod_id_opt)) return 1;
        }
        if (hf_stricmp(tok, mod_filename) == 0) return 1;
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
        if (hf_stricmp(skipped_mods[i], mod_source) == 0) return;
    }
    if (skipped_inactive_count < MAX_ENTRIES) {
        strncpy(skipped_mods[skipped_inactive_count], mod_source, MAX_STR - 1);
        skipped_mods[skipped_inactive_count][MAX_STR - 1] = '\0';
        skipped_inactive_count++;
    }
}

void untrack_skipped_mod(const char *mod_source) {
    for (int i = 0; i < skipped_inactive_count; i++) {
        if (hf_stricmp(skipped_mods[i], mod_source) == 0) {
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
        if (hf_stricmp((compat_list + i)->mod_source, mod_source) == 0) {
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
    if (len >= 4 && hf_stricmp(entry_name + len - 4, ".dll") == 0) info->has_dll = 1;
    else if (len >= 4 && hf_stricmp(entry_name + len - 4, ".lua") == 0) info->has_lua_or_json = 1;
    else if (len >= 5 && hf_stricmp(entry_name + len - 5, ".json") == 0) info->has_lua_or_json = 1;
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
        if (hf_stricmp(problem_ids[p], id) == 0) {
            is_flagged_problem = 1;
            break;
        }
    }

    if (is_flagged_problem) {
        gui_print("[PROBLEM ID MATCH] Blocked/problem mod ID '%s' is located in:\n"
                  "                   %s%c%s%s\n",
                  id, active_scan_dir, PATH_SEP, mod_source,
                  scan_manifest_only ? " (Currently inactive/refused)" : "");
        tab_print(1, "[PROBLEM ID MATCH] Blocked/problem mod ID '%s' is located in:\n"
                     "                   %s%c%s%s\n\n",
                     id, active_scan_dir, PATH_SEP, mod_source,
                     scan_manifest_only ? " (Currently inactive/refused)" : "");
    }

    for (int i = 0; i < id_count; i++) {
        if (hf_stricmp((mod_ids + i)->key, id) == 0) {
            gui_print("[ID CONFLICT] Duplicate mod ID '%s' found in:\n"
                      "              1) %s%c%s\n"
                      "              2) %s%c%s\n",
                      id, (mod_ids + i)->source_dir, PATH_SEP, (mod_ids + i)->mod_source,
                      active_scan_dir, PATH_SEP, mod_source);
            tab_print(1, "[ID CONFLICT] Duplicate mod ID '%s' found in:\n"
                         "              1) %s%c%s\n"
                         "              2) %s%c%s\n\n",
                         id, (mod_ids + i)->source_dir, PATH_SEP, (mod_ids + i)->mod_source,
                         active_scan_dir, PATH_SEP, mod_source);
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

    int is_core_manifest = (hf_stricmp(base_hash, "9ba626afa44a3aa3") == 0);

    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (info) {
        info->has_patch = 1;
        if (!is_core_manifest) info->non_manifest_patches = 1;
    }

    for (int i = 0; i < patch_count; i++) {
        if (hf_stricmp((patch_files + i)->key, base_hash) == 0 &&
            hf_stricmp((patch_files + i)->mod_source, mod_source) == 0) {
            return;
        }
    }

    if (!is_core_manifest) {
        int prior_mods = 0;
        for (int i = 0; i < patch_count; i++) {
            if (hf_stricmp((patch_files + i)->key, base_hash) == 0) prior_mods++;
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
 * Reads lines from any open FILE* stream to extract the string value of "id"
 * and any HellForge/SDK target version ("hellforge", "sdk", "api") inside
 * hellforge-mod.json.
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
            if (hf_stricmp(seg, "disabled") == 0 ||
                hf_stricmp(seg, "inactive") == 0 ||
                hf_stricmp(seg, "optional") == 0 ||
                hf_stricmp(seg, "options") == 0 ||
                hf_stricmp(seg, "backup") == 0 ||
                hf_stricmp(seg, "unused") == 0 ||
                hf_stricmp(seg, "alt") == 0) {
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

    int64_t saved_pos = (int64_t)hf_ftell64(f);
    hf_fseek64(f, local_hdr_offset, SEEK_SET);

    uint8_t lhdr[30];
    if (fread(lhdr, 1, 30, f) != 30 ||
        *(lhdr + 0) != 0x50 || *(lhdr + 1) != 0x4b ||
        *(lhdr + 2) != 0x03 || *(lhdr + 3) != 0x04) {
        hf_fseek64(f, saved_pos, SEEK_SET);
        return;
    }

    uint16_t lname_len  = *(uint16_t *)(lhdr + 26);
    uint16_t lextra_len = *(uint16_t *)(lhdr + 28);
    hf_fseek64(f, (int64_t)(lname_len + lextra_len), SEEK_CUR);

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

    hf_fseek64(f, saved_pos, SEEK_SET);
}

void scan_zip_archive(const char *zip_path, const char *zip_name) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) return;

    if (hf_fseek64(f, 0, SEEK_END) != 0) { fclose(f); return; }
    int64_t file_size = (int64_t)hf_ftell64(f);
    if (file_size < 22) { fclose(f); return; }

    int64_t search_len = (file_size < 65557) ? file_size : 65557;
    int64_t search_start = file_size - search_len;
    uint8_t *buf = (uint8_t *)malloc((size_t)search_len);
    if (!buf) { fclose(f); return; }

    hf_fseek64(f, search_start, SEEK_SET);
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
    hf_fseek64(f, eocd_offset + 10, SEEK_SET);
    fread(&total_entries, sizeof(uint16_t), 1, f);
    hf_fseek64(f, eocd_offset + 16, SEEK_SET);
    fread(&cd_offset, sizeof(uint32_t), 1, f);

    hf_fseek64(f, (int64_t)cd_offset, SEEK_SET);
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
        if (name_len > read_len) hf_fseek64(f, name_len - read_len, SEEK_CUR);
        hf_fseek64(f, extra_len + comment_len, SEEK_CUR);

        if (is_disabled_subpath(entry_name)) continue;

        size_t elen = strlen(entry_name);
        if (elen >= 18 && hf_stricmp(entry_name + elen - 18, "hellforge-mod.json") == 0) {
            extract_and_parse_zip_manifest(f, local_off, method, comp_size, uncomp_size, zip_name);
        }
    }

    hf_fseek64(f, (int64_t)cd_offset, SEEK_SET);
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
        if (name_len > read_len) hf_fseek64(f, name_len - read_len, SEEK_CUR);
        hf_fseek64(f, extra_len + comment_len, SEEK_CUR);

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
 * Walks unpacked mod folders in two passes across Windows and Linux: first
 * locating hellforge-mod.json, then inspecting .patch_, .dll, .lua, and .json
 * files while skipping disabled sub-folders.
 * ============================================================================ */
void scan_directory_pass(const char *base_path, const char *root_mod_name, int manifests_only) {
#ifdef _WIN32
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
            if (is_disabled_subpath(fd.cFileName)) continue;
            scan_directory_pass(full_path, root_mod_name, manifests_only);
        } else if (manifests_only) {
            if (hf_stricmp(fd.cFileName, "hellforge-mod.json") == 0) {
                FILE *jf = fopen(full_path, "r");
                if (jf) { parse_json_stream(jf, root_mod_name); fclose(jf); }
            }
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
#else
    DIR *d = opendir(base_path);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        char full_path[MAX_PATH];
        snprintf(full_path, sizeof(full_path), "%s/%s", base_path, ent->d_name);
        struct stat st;
        if (stat(full_path, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            if (is_disabled_subpath(ent->d_name)) continue;
            scan_directory_pass(full_path, root_mod_name, manifests_only);
        } else if (manifests_only) {
            if (hf_stricmp(ent->d_name, "hellforge-mod.json") == 0) {
                FILE *jf = fopen(full_path, "r");
                if (jf) { parse_json_stream(jf, root_mod_name); fclose(jf); }
            }
        } else {
            struct tm *tm_info = localtime(&st.st_mtime);
            int file_year = tm_info ? (tm_info->tm_year + 1900) : 0;
            register_mod_file_feature(root_mod_name, ent->d_name, file_year);
            if (!scan_manifest_only && strstr(ent->d_name, ".patch_") != NULL) {
                register_patch_file(ent->d_name, root_mod_name);
            }
        }
    }
    closedir(d);
#endif
}

void scan_directory(const char *base_path, const char *root_mod_name) {
    scan_directory_pass(base_path, root_mod_name, 1);
    scan_directory_pass(base_path, root_mod_name, 0);
}

/* ============================================================================
 * SECTION 1000: LATEST SESSION RUNTIME LOG PARSER
 * Locates the newest session folder inside <HellForge>/logs/sessions and
 * scans modloader.log for conflict, collision, overwrite, or refusal warnings,
 * ignores benign "0 refused" lines, and explains deferred table-wait notes.
 * ============================================================================ */
void scan_latest_session_log(const char *hellforge_root) {
    char newest_folder[MAX_PATH] = {0};
    if (!find_newest_session_dir(hellforge_root, newest_folder, sizeof(newest_folder))) return;

    char log_path[MAX_PATH];
    snprintf(log_path, sizeof(log_path), "%s%clogs%csessions%c%s%cmodloader.log",
             hellforge_root, PATH_SEP, PATH_SEP, PATH_SEP, newest_folder, PATH_SEP);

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
 * counts virtual Modpack Groups separately from Individual Mods, trims Nexus
 * upload timestamps for clean ranking lists, evaluates HellForge 0.5+
 * compatibility, and routes plain-English guidance into all 5 sidebar tabs.
 * ============================================================================ */
typedef struct {
    char id[MAX_STR];
    int priority_tier;
    int patch_hits;
} LoadOrderItem;

void print_layman_summary(int using_modpack);

void format_clean_mod_display(const char *raw_name, char *out_buf, size_t out_size) {
    if (!out_buf || out_size == 0) return;
    strncpy(out_buf, raw_name ? raw_name : "", out_size - 1);
    out_buf[out_size - 1] = '\0';

    /* Trim Nexus ISO timestamp + hash suffix (e.g., " 2026-11-27T23-55Z 8MtblTQWm.zip") */
    for (size_t i = 0; out_buf[i] != '\0'; i++) {
        if (out_buf[i] == ' ' &&
            out_buf[i + 1] == '2' && out_buf[i + 2] == '0' &&
            out_buf[i + 3] >= '0' && out_buf[i + 3] <= '9' &&
            out_buf[i + 4] >= '0' && out_buf[i + 4] <= '9' &&
            out_buf[i + 5] == '-') {
            size_t len = strlen(out_buf);
            int is_zip = (len >= 4 && hf_stricmp(out_buf + len - 4, ".zip") == 0);
            out_buf[i] = '\0';
            if (is_zip && strlen(out_buf) + 5 < out_size) {
                strcat(out_buf, ".zip");
            }
            break;
        }
    }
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
    gui_print("\n4. HELLFORGE 0.5+ COMPATIBILITY CHECK\n");
    tab_print(3, "=== HELLFORGE 0.5+ COMPATIBILITY CHECK ===\n\n");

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

    gui_print("   * HellForge 0.5+ Compatible Mods: %d of %d%s\n",
              hf05_count, compat_count,
              (hf05_count == compat_count && compat_count > 0) ? " (All up to date)" : "");
    tab_print(3, "* HellForge 0.5+ Compatible Mods: %d of %d%s\n\n",
              hf05_count, compat_count,
              (hf05_count == compat_count && compat_count > 0) ? " (All up to date)" : "");

    if (legacy_hf_count > 0) {
        gui_print("   * Older HellForge 0.3 / 0.4 Mods: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        tab_print(3, "* Older HellForge 0.3 / 0.4 Mods: %d mod(s) (Moderate-High Risk):\n", legacy_hf_count);
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (m->has_manifest &&
                (stristr_contains(m->hf_target, "0.3") || stristr_contains(m->hf_target, "0.4") ||
                 stristr_contains(m->mod_source, " 0.3") || stristr_contains(m->mod_source, " 0.4") ||
                 stristr_contains(m->mod_source, "hf0.3") || stristr_contains(m->mod_source, "hf0.4"))) {
                const char *note = m->has_dll
                    ? "[WARNING: Contains compiled .dll - likely incompatible with HF 0.5+]"
                    : "[JSON/Data mod - may still work, verify in-game]";
                gui_print("       - %s %s\n", m->mod_source, note);
                tab_print(3, "    - %s %s\n", m->mod_source, note);
            }
        }
        tab_print(3, "\n");
    }

    if (raw_vanilla_count > 0) {
        gui_print("   * Old Pre-HellForge Mods (Raw .patch_ files): %d mod(s) (Mixed Risk):\n",
                  raw_vanilla_count);
        tab_print(3, "* Old Pre-HellForge Mods (Raw .patch_ files): %d mod(s) (Mixed Risk):\n",
                  raw_vanilla_count);
        int shown = 0;
        for (int i = 0; i < compat_count; i++) {
            ModCompatInfo *m = compat_list + i;
            if (!m->has_manifest && m->has_patch) {
                const char *risk_note = m->non_manifest_patches
                    ? "[Edits core gameplay files - high crash risk if built for post-EAC retail]"
                    : "[Cosmetic/index patch only - usually works in HF 0.5+]";
                if (shown < 15) gui_print("       - %s %s\n", m->mod_source, risk_note);
                tab_print(3, "    - %s %s\n", m->mod_source, risk_note);
                shown++;
            }
        }
        if (shown > 15) gui_print("       ... and %d more raw .patch_ mod(s)\n", shown - 15);
    } else {
        gui_print("   * Old Pre-HellForge Mods: 0 found (All %d active mods are built for HellForge 0.5+).\n",
                  compat_count);
        tab_print(3, "* Old Pre-HellForge Mods: 0 found (All %d active mods are built for HellForge 0.5+).\n",
                  compat_count);
    }
}
void analyze_load_order(const char *hellforge_root) {
    char newest_folder[MAX_PATH] = {0};
    if (!find_newest_session_dir(hellforge_root, newest_folder, sizeof(newest_folder))) {
        print_layman_summary(0);
        return;
    }

    char result_path[MAX_PATH];
    snprintf(result_path, sizeof(result_path), "%s%clogs%csessions%c%s%cresult.json",
             hellforge_root, PATH_SEP, PATH_SEP, PATH_SEP, newest_folder, PATH_SEP);

    FILE *f = fopen(result_path, "r");
    if (!f) {
        gui_print("\n--- Last Launched Game Session ---\nNo result.json found yet. Launch Helldivers 2 via HellForge once to generate a session list.\n");
        print_layman_summary(0);
        return;
    }

    int in_loaded_array = 0, in_problems_array = 0;
    int has_bundled_vp = 0, has_megapack_vp = 0, using_modpack = 0;
    int pack_group_count = 0, individual_mod_count = 0;
    char individual_list[MAX_ENTRIES][MAX_STR];
    char line[LINE_BUF];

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
                    strncpy(parsed_id, q1 + 1, (size_t)(q2 - q1 - 1));
                    if (is_hellforge_builtin(parsed_id)) continue;
                    if (hf_strnicmp(parsed_id, "pack.", 5) == 0) {
                        using_modpack = 1;
                        pack_group_count++;
                    } else {
                        if (hf_stricmp(parsed_id, "vanilla-plus") == 0) has_bundled_vp = 1;
                        if (stristr_contains(parsed_id, "megapack")) has_megapack_vp = 1;
                        if (individual_mod_count < MAX_ENTRIES) {
                            strncpy(individual_list[individual_mod_count], parsed_id, MAX_STR - 1);
                            individual_list[individual_mod_count][MAX_STR - 1] = '\0';
                            individual_mod_count++;
                        }
                    }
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

    gui_print("\n--- Last Launched Game Session (%d Modpack Group(s) + %d Individual Mod(s)) ---\n"
              "  (Internal mod IDs from your last game launch; matched to your .zip files in Section 3 below)\n",
              pack_group_count, individual_mod_count);
    for (int i = 0; i < individual_mod_count; i++) {
        gui_print("  %2d. %s\n", i + 1, individual_list[i]);
    }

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
        gui_print("   * Good news: 0 duplicate mod IDs found across %d mod(s).\n", id_count);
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
                if (hf_stricmp(unique_hashes + (u * MAX_STR), (patch_files + i)->key) == 0) { seen = 1; break; }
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
                if (hf_stricmp((patch_files + i)->key, cur_hash) == 0) touching_mods++;
            }
            if (touching_mods >= 2) {
                if (hf_stricmp(cur_hash, "9ba626afa44a3aa3") == 0) {
                    manifest_mod_count = touching_mods;
                } else {
                    real_overlap_count++;
                    const char *friendly_name = lookup_archive_label(cur_hash);
                    if (friendly_name) {
                        gui_print("   * [PRIORITY NOTE] Archive '%s' [%s] is shared by %d mods:\n",
                                  cur_hash, friendly_name, touching_mods);
                        tab_print(1, "* [PRIORITY NOTE] Archive '%s' [%s] is shared by %d mods:\n",
                                  cur_hash, friendly_name, touching_mods);
                    } else {
                        gui_print("   * [PRIORITY NOTE] Game Archive '%s' is shared by %d mods:\n",
                                  cur_hash, touching_mods);
                        tab_print(1, "* [PRIORITY NOTE] Game Archive '%s' is shared by %d mods:\n",
                                  cur_hash, touching_mods);
                    }
                    int shown = 0;
                    for (int i = 0; i < patch_count; i++) {
                        if (hf_stricmp((patch_files + i)->key, cur_hash) == 0) {
                            char clean_disp[MAX_STR];
                            format_clean_mod_display((patch_files + i)->mod_source, clean_disp, sizeof(clean_disp));
                            if (shown < 12) {
                                gui_print("       - %s\n         Location: %s%c%s\n",
                                          clean_disp, (patch_files + i)->source_dir,
                                          PATH_SEP, (patch_files + i)->mod_source);
                            }
                            tab_print(1, "    - %s\n      Location: %s%c%s\n",
                                      clean_disp, (patch_files + i)->source_dir,
                                      PATH_SEP, (patch_files + i)->mod_source);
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
        gui_print("   * [INFO] %d active mods share the main game index ('9ba626afa44a3aa3') - completely\n"
                  "     normal; HellForge merges independent entries automatically.\n",
                  manifest_mod_count);
        tab_print(1, "* [INFO] %d active mods share the main game index ('9ba626afa44a3aa3') - completely\n"
                     "  normal; HellForge merges independent entries automatically.\n",
                  manifest_mod_count);
    }

    if (real_overlap_count == 0) {
        gui_print("   * Good news: 0 shared gameplay/asset archive overlaps were found.\n\n");
        if (dup_id_count == 0 && runtime_warning_count == 0) {
            tab_print(1, "Good news: 0 shared asset archive overlaps or duplicate IDs were found.\n");
        }
    } else {
        gui_print("\n");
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
                if (hf_stricmp((all_mods + k)->id, src) == 0) { exists = 1; break; }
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
                if (hf_stricmp((patch_files + p)->mod_source, item->id) == 0) p_hits++;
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
                    char clean_disp[MAX_STR];
                    format_clean_mod_display(item->id, clean_disp, sizeof(clean_disp));
                    gui_print("   %2d. %s\n", rank, clean_disp);
                    tab_print(2, "%2d. %s\n", rank, clean_disp);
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
 * Copies the full plain-English report to the Windows or Linux GTK clipboard,
 * or saves a version-tagged .txt report using the native OS file dialog.
 * ============================================================================ */
#ifdef _WIN32
void copy_results_to_clipboard(UI_WINDOW hwnd) {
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

void save_report_to_file(UI_WINDOW hwnd) {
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
#else
void show_gtk_info(GtkWidget *parent, const char *msg) {
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(parent),
        GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", msg);
    gtk_window_set_title(GTK_WINDOW(dlg), "HellForge Mod Conflict Tool");
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

void copy_results_to_clipboard(UI_WINDOW hwnd) {
    if (output_len == 0) return;
    GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(cb, output_buffer, (gint)output_len);
    show_gtk_info(hwnd, "Full scan report copied to clipboard.");
}

void save_report_to_file(UI_WINDOW hwnd) {
    if (output_len == 0) {
        show_gtk_info(hwnd, "Run a scan first before saving a report.");
        return;
    }

    char default_name[MAX_PATH];
    snprintf(default_name, sizeof(default_name), "HFMCT_v%s_Scan_Report.txt", APP_VERSION);

    GtkWidget *dlg = gtk_file_chooser_dialog_new("Save Scan Report",
        GTK_WINDOW(hwnd), GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dlg), TRUE);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), default_name);

    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (filename) {
            FILE *f = fopen(filename, "wb");
            if (f) {
                fwrite(output_buffer, 1, output_len, f);
                fclose(f);
                show_gtk_info(hwnd, "Scan report saved successfully.");
            }
            g_free(filename);
        }
    }
    gtk_widget_destroy(dlg);
}
#endif

/* ============================================================================
 * SECTION 1300: MASTER SCAN CONTROLLER (TRIGGERED BY "SCAN" BUTTON)
 * Resets previous results and all 5 sidebar tab buffers, scans active mods
 * across Windows and Linux, checks all manifests for duplicate/problem IDs,
 * lists skipped inactive mods, and prints an action-first plain-English recap.
 * ============================================================================ */
int dir_exists(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
#endif
}

void run_conflict_scan(UI_WINDOW hwnd, const char *selected_path) {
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
        switch_active_tab(hwnd, 0);
        return;
    }

    char clean_path[MAX_PATH];
    strncpy(clean_path, selected_path, MAX_PATH - 1);
    clean_path[MAX_PATH - 1] = '\0';
    size_t plen = strlen(clean_path);
    while (plen > 3 && (clean_path[plen - 1] == '\\' || clean_path[plen - 1] == '/')) {
        clean_path[--plen] = '\0';
    }

    char hellforge_root[MAX_PATH], target_mods_dir[MAX_PATH], sub_mods[MAX_PATH];
    snprintf(sub_mods, sizeof(sub_mods), "%s%cmods", clean_path, PATH_SEP);

    if (dir_exists(sub_mods)) {
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        strncpy(target_mods_dir, sub_mods, MAX_PATH - 1);
    } else {
        strncpy(target_mods_dir, clean_path, MAX_PATH - 1);
        strncpy(hellforge_root, clean_path, MAX_PATH - 1);
        char check_logs[MAX_PATH];
        snprintf(check_logs, sizeof(check_logs), "%s%clogs", hellforge_root, PATH_SEP);
        if (!dir_exists(check_logs)) {
            char *last_slash = strrchr(hellforge_root, PATH_SEP);
            if (last_slash && (last_slash - hellforge_root) > 2) *last_slash = '\0';
        }
    }
    hellforge_root[MAX_PATH - 1]  = '\0';
    target_mods_dir[MAX_PATH - 1] = '\0';

    strncpy(active_scan_dir, target_mods_dir, MAX_PATH - 1);
    active_scan_dir[MAX_PATH - 1] = '\0';

    init_hd2sdk_hashlists();
    load_active_mod_whitelist(hellforge_root);

    if (!dir_exists(target_mods_dir)) {
        gui_print("Error: Could not open directory:\n%s\n", target_mods_dir);
        switch_active_tab(hwnd, 4);
        return;
    }

    gui_print("=== Scanning Active Mods in: %s ===\n", target_mods_dir);
    if (active_filter_enabled) {
        gui_print("Scanning: Only your active mods (plus checking all files for duplicate IDs).\n\n");
    } else {
        gui_print("Scanning: All non-built-in mods in folder (no prior launch filter found).\n\n");
    }

#ifdef _WIN32
    char search_pattern[MAX_PATH];
    snprintf(search_pattern, sizeof(search_pattern), "%s\\*", target_mods_dir);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_pattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (*fd.cFileName == '.' || is_hellforge_builtin(fd.cFileName)) continue;
            int is_active = is_mod_toggled_active(fd.cFileName, NULL);
            if (!is_active) { track_skipped_mod(fd.cFileName); scan_manifest_only = 1; }
            else scan_manifest_only = 0;

            char item_path[MAX_PATH];
            snprintf(item_path, sizeof(item_path), "%s\\%s", target_mods_dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                scan_directory(item_path, fd.cFileName);
            } else {
                size_t len = strlen(fd.cFileName);
                if (len > 4 && hf_stricmp(fd.cFileName + len - 4, ".zip") == 0) {
                    scan_zip_archive(item_path, fd.cFileName);
                }
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR *d = opendir(target_mods_dir);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] == '.' || is_hellforge_builtin(ent->d_name)) continue;
            int is_active = is_mod_toggled_active(ent->d_name, NULL);
            if (!is_active) { track_skipped_mod(ent->d_name); scan_manifest_only = 1; }
            else scan_manifest_only = 0;

            char item_path[MAX_PATH];
            snprintf(item_path, sizeof(item_path), "%s/%s", target_mods_dir, ent->d_name);
            struct stat st;
            if (stat(item_path, &st) == 0 && S_ISDIR(st.st_mode)) {
                scan_directory(item_path, ent->d_name);
            } else {
                size_t len = strlen(ent->d_name);
                if (len > 4 && hf_stricmp(ent->d_name + len - 4, ".zip") == 0) {
                    scan_zip_archive(item_path, ent->d_name);
                }
            }
        }
        closedir(d);
    }
#endif
    scan_manifest_only = 0;
    if (skipped_inactive_count > 0) {
        gui_print("Skipped %d inactive/unlaunched mod(s) in %s:\n",
                  skipped_inactive_count, target_mods_dir);
        tab_print(0, "=== SKIPPED INACTIVE / UNLAUNCHED MODS (%d) ===\n", skipped_inactive_count);
        for (int s = 0; s < skipped_inactive_count; s++) {
            gui_print("   - %s\n     Location: %s%c%s\n",
                      skipped_mods[s], target_mods_dir, PATH_SEP, skipped_mods[s]);
            tab_print(0, "  - %s\n    Location: %s%c%s\n",
                      skipped_mods[s], target_mods_dir, PATH_SEP, skipped_mods[s]);
        }
        gui_print("   (Note: Mods switched ON after your last game launch appear once you launch Helldivers 2.)\n\n");
        tab_print(0, "\n");
    }
    if (conflict_count == 0) {
        gui_print("No duplicate mod IDs or shared archive overlaps detected among active mods.\n");
    }

    scan_latest_session_log(hellforge_root);
    analyze_load_order(hellforge_root);

    int active_manifest_mods = 0, raw_patch_only_mods = 0;
    for (int i = 0; i < compat_count; i++) {
        if ((compat_list + i)->has_manifest) active_manifest_mods++;
        else if ((compat_list + i)->has_patch) raw_patch_only_mods++;
    }
    int other_mods = compat_count - active_manifest_mods - raw_patch_only_mods;
    if (other_mods < 0) other_mods = 0;

    int hard_errors = dup_id_count + runtime_warning_count;

    gui_print("\n====================================================================\n");
    gui_print("  SCAN COMPLETE (PLAIN-ENGLISH RECAP)\n");
    gui_print("====================================================================\n");

    tab_print(0, "=== DIAGNOSTIC OVERVIEW (%s) ===\n\n", target_mods_dir);

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            gui_print("   * Checked %d game data file(s) across %d active mod(s):\n", patch_count, compat_count);
            gui_print("       - %d HellForge 0.5+ compatible mod(s)\n", active_manifest_mods);
            if (raw_patch_only_mods > 0) gui_print("       - %d old pre-HellForge .patch_ mod(s)\n", raw_patch_only_mods);
            if (other_mods > 0) gui_print("       - %d script/data folder(s)\n", other_mods);
        } else {
            tab_print(0, "* Checked %d game data file(s) across %d active mod(s):\n", patch_count, compat_count);
            tab_print(0, "    - %d HellForge 0.5+ compatible mod(s)\n", active_manifest_mods);
            if (raw_patch_only_mods > 0) tab_print(0, "    - %d old pre-HellForge .patch_ mod(s)\n", raw_patch_only_mods);
            if (other_mods > 0) tab_print(0, "    - %d script/data folder(s)\n", other_mods);
            tab_print(0, "\n");
        }
    }

    if (hard_errors == 0 && asset_overlap_count == 0) {
        gui_print("   * Status: Ready to play - 0 errors or overlaps found.\n");
        tab_print(0, "* Status: Ready to play - 0 errors or overlaps found.\n");
    } else if (hard_errors == 0) {
        gui_print("   * Status: Ready to play - 0 errors found (%d load-order priority note(s); follow Section 3).\n",
                  asset_overlap_count);
        tab_print(0, "* Status: Ready to play - 0 errors found (%d load-order priority note(s); click '03 LOAD ORDER').\n",
                  asset_overlap_count);
    } else {
        gui_print("   * Status: Action needed - %d blocking error(s)/warning(s) and %d priority note(s) found.\n",
                  hard_errors, asset_overlap_count);
        tab_print(0, "* Status: Action needed - %d blocking error(s)/warning(s) and %d priority note(s) found.\n",
                  hard_errors, asset_overlap_count);
    }

#ifndef _WIN32
    if (gCardVals[0]) {
        char b0[32], b1[32], b2[32], b3[32];
        snprintf(b0, sizeof(b0), "%d", compat_count);
        snprintf(b1, sizeof(b1), "%d", dup_id_count);
        snprintf(b2, sizeof(b2), "%d", asset_overlap_count);
        snprintf(b3, sizeof(b3), "%d", runtime_warning_count);
        gtk_label_set_text(GTK_LABEL(gCardVals[0]), b0);
        gtk_label_set_text(GTK_LABEL(gCardVals[1]), b1);
        gtk_label_set_text(GTK_LABEL(gCardVals[2]), b2);
        gtk_label_set_text(GTK_LABEL(gCardVals[3]), b3);
    }
#endif

    scan_completed = 1;
    switch_active_tab(hwnd, 0);
}

/* ============================================================================
 * SECTION 1400: DUAL-PLATFORM DARK UI (WIN32 & LINUX GTK3)
 * Renders the HellForge obsidian/slate panels with capitalized white "HELL"
 * and red "FORGE 0.5.0" sidebar branding on both Windows Win32 and Linux GTK3.
 * ============================================================================ */
#ifdef _WIN32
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

    HBRUSH hBase = CreateSolidBrush(RGB(12, 13, 16));
    FillRect(hdc, &rc, hBase);
    DeleteObject(hBase);

    RECT rcSide = { 0, 0, 192, h };
    draw_panel_box(hdc, rcSide, RGB(18, 20, 25), RGB(34, 38, 46));

    HFONT hBrand = CreateFontA(19, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT hSub   = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    SetBkMode(hdc, TRANSPARENT);

    /* Two-Tone Capitalized Header: White "HELL" + Red "FORGE 0.5.0" */
    HGDIOBJ oldF = SelectObject(hdc, hBrand);
    SIZE szHell = {0};
    GetTextExtentPoint32A(hdc, "HELL", 4, &szHell);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 20, 18, "HELL", 4);
    SetTextColor(hdc, RGB(232, 76, 61));
    TextOutA(hdc, 20 + szHell.cx, 18, "FORGE 0.5.0", 11);

    SelectObject(hdc, hSub);
    SetTextColor(hdc, RGB(205, 210, 220));
    TextOutA(hdc, 20, 40, "Mod Conflict Tool", 17);

    char ver_line[VER_STR_LEN];
    snprintf(ver_line, sizeof(ver_line), "v%s", APP_VERSION);
    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, 57, ver_line, (int)strlen(ver_line));

    SetTextColor(hdc, RGB(130, 138, 150));
    TextOutA(hdc, 20, h - 46, "ENGINE", 6);
    SetTextColor(hdc, RGB(210, 215, 224));
    TextOutA(hdc, 20, h - 28, "100% Offline", 12);

    RECT rcTop = { 206, 12, w - 14, 82 };
    draw_panel_box(hdc, rcTop, RGB(18, 20, 25), RGB(38, 42, 50));
    SetTextColor(hdc, RGB(165, 173, 188));
    TextOutA(hdc, 220, 20, "HELLFORGE FOLDER (ROOT OR \\MODS SUBFOLDER)", 43);

    int cards_left = 206;
    int cards_w    = w - 14 - cards_left;
    int gap        = 10;
    int card_w     = (cards_w - (gap * (NUM_CARDS - 1))) / NUM_CARDS;
    if (card_w > 80) {
        const char *titles[NUM_CARDS] = { "ACTIVE MODS", "DUPLICATE IDS", "PRIORITY NOTES", "LOG WARNINGS" };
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

            const char *tab_names[NUM_TABS] = {
                "01 OVERVIEW", "02 OVERLAPS", "03 LOAD ORDER", "04 COMPATIBILITY", "05 FULL REPORT"
            };
            for (int i = 0; i < NUM_TABS; i++) {
                HWND hTab = CreateWindowA("BUTTON", tab_names[i],
                    WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
                    1, 92 + i * 38, 190, 34, hwnd, (HMENU)(INT_PTR)(ID_TAB_OVERVIEW + i), NULL, NULL);
                SendMessageA(hTab, WM_SETFONT, (WPARAM)hUiFont, TRUE);
            }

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
            }
            return 0;
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == ID_BTN_BROWSE) browse_for_folder(hwnd);
            else if (wmId == ID_BTN_SCAN) {
                char path[MAX_PATH];
                GetWindowTextA(hEditPath, path, MAX_PATH);
                run_conflict_scan(hwnd, path);
            } else if (wmId == ID_BTN_COPY) copy_results_to_clipboard(hwnd);
            else if (wmId == ID_BTN_SAVE) save_report_to_file(hwnd);
            else if (wmId >= ID_TAB_OVERVIEW && wmId <= ID_TAB_FULL) {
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
#else
void on_gtk_browse(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Select HellForge or mods Folder",
        GTK_WINDOW(gMainWin), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Select", GTK_RESPONSE_ACCEPT, NULL);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *folder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (folder) {
            gtk_entry_set_text(GTK_ENTRY(gEntryPath), folder);
            g_free(folder);
        }
    }
    gtk_widget_destroy(dlg);
}

void on_gtk_scan(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    const char *path = gtk_entry_get_text(GTK_ENTRY(gEntryPath));
    run_conflict_scan(gMainWin, path);
}

void on_gtk_copy(GtkWidget *w, gpointer data) { (void)w; (void)data; copy_results_to_clipboard(gMainWin); }
void on_gtk_save(GtkWidget *w, gpointer data) { (void)w; (void)data; save_report_to_file(gMainWin); }

void on_gtk_tab(GtkWidget *w, gpointer data) {
    (void)w;
    switch_active_tab(gMainWin, GPOINTER_TO_INT(data));
}

void build_gtk_ui(void) {
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,
        "window { background-color: #0c0d10; color: #e6eaf0; }"
        ".hf-sidebar { background-color: #121419; border-right: 1px solid #22262e; }"
        ".hf-card { background-color: #121419; border: 1px solid #262a32; padding: 8px; }"
        ".hf-tab { background: transparent; color: #a5adbc; border: none; padding: 8px 16px; font-weight: bold; }"
        ".hf-tab-active { background-color: #1e181b; color: #ffffff; border-left: 3px solid #e84c3d; }"
        ".hf-btn { background-color: #16191f; color: #e1e6ee; border: 1px solid #3e4452; padding: 6px 12px; }"
        ".hf-btn-scan { background-color: #e84c3d; color: #ffffff; border: 1px solid #f5695c; padding: 6px 14px; font-weight: bold; }"
        "entry { background-color: #1a1e26; color: #e6eaf0; border: 1px solid #3e4452; }"
        "textview, textview text { background-color: #101217; color: #e6eaf0; font-family: monospace; }",
        -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    gMainWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(gMainWin), "HellForge Mod Conflict Tool v" APP_VERSION);
    gtk_window_set_default_size(GTK_WINDOW(gMainWin), 980, 620);
    g_signal_connect(gMainWin, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(gMainWin), hbox);

    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_size_request(sidebar, 192, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(sidebar), "hf-sidebar");
    gtk_box_pack_start(GTK_BOX(hbox), sidebar, FALSE, FALSE, 0);

    GtkWidget *lblBrand = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lblBrand),
        "<span foreground='#ffffff' weight='bold' size='large'>HELL</span>"
        "<span foreground='#e84c3d' weight='bold' size='large'>FORGE 0.5.0</span>");
    gtk_widget_set_halign(lblBrand, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblBrand, 16);
    gtk_widget_set_margin_top(lblBrand, 16);
    gtk_box_pack_start(GTK_BOX(sidebar), lblBrand, FALSE, FALSE, 0);

    GtkWidget *lblSub = gtk_label_new("Mod Conflict Tool\nv" APP_VERSION);
    gtk_widget_set_halign(lblSub, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblSub, 16);
    gtk_widget_set_margin_bottom(lblSub, 12);
    gtk_box_pack_start(GTK_BOX(sidebar), lblSub, FALSE, FALSE, 0);

    const char *tab_names[NUM_TABS] = {
        "01 OVERVIEW", "02 OVERLAPS", "03 LOAD ORDER", "04 COMPATIBILITY", "05 FULL REPORT"
    };
    for (int i = 0; i < NUM_TABS; i++) {
        gTabBtns[i] = gtk_button_new_with_label(tab_names[i]);
        gtk_button_set_relief(GTK_BUTTON(gTabBtns[i]), GTK_RELIEF_NONE);
        gtk_widget_set_halign(gTabBtns[i], GTK_ALIGN_FILL);
        gtk_style_context_add_class(gtk_widget_get_style_context(gTabBtns[i]), "hf-tab");
        if (i == 0) gtk_style_context_add_class(gtk_widget_get_style_context(gTabBtns[i]), "hf-tab-active");
        g_signal_connect(gTabBtns[i], "clicked", G_CALLBACK(on_gtk_tab), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(sidebar), gTabBtns[i], FALSE, FALSE, 0);
    }

    GtkWidget *lblEng = gtk_label_new("ENGINE\n100% Offline");
    gtk_widget_set_halign(lblEng, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lblEng, 16);
    gtk_widget_set_margin_bottom(lblEng, 14);
    gtk_box_pack_end(GTK_BOX(sidebar), lblEng, FALSE, FALSE, 0);

    GtkWidget *mainCol = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(mainCol), 12);
    gtk_box_pack_start(GTK_BOX(hbox), mainCol, TRUE, TRUE, 0);

    GtkWidget *topCard = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(topCard), "hf-card");
    gtk_box_pack_start(GTK_BOX(mainCol), topCard, FALSE, FALSE, 0);

    char def_path[MAX_PATH];
    const char *home = getenv("HOME");
    snprintf(def_path, sizeof(def_path), "%s/.local/share/Steam/steamapps/common/Helldivers 2/mods",
             home ? home : "/home");
    gEntryPath = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(gEntryPath), def_path);
    gtk_box_pack_start(GTK_BOX(topCard), gEntryPath, TRUE, TRUE, 0);

    GtkWidget *btnBrowse = gtk_button_new_with_label("Browse...");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnBrowse), "hf-btn");
    g_signal_connect(btnBrowse, "clicked", G_CALLBACK(on_gtk_browse), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnBrowse, FALSE, FALSE, 0);

    GtkWidget *btnScan = gtk_button_new_with_label("Scan for Conflicts");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnScan), "hf-btn-scan");
    g_signal_connect(btnScan, "clicked", G_CALLBACK(on_gtk_scan), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnScan, FALSE, FALSE, 0);

    GtkWidget *btnCopy = gtk_button_new_with_label("Copy");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnCopy), "hf-btn");
    g_signal_connect(btnCopy, "clicked", G_CALLBACK(on_gtk_copy), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnCopy, FALSE, FALSE, 0);

    GtkWidget *btnSave = gtk_button_new_with_label("Save .txt");
    gtk_style_context_add_class(gtk_widget_get_style_context(btnSave), "hf-btn");
    g_signal_connect(btnSave, "clicked", G_CALLBACK(on_gtk_save), NULL);
    gtk_box_pack_start(GTK_BOX(topCard), btnSave, FALSE, FALSE, 0);

    GtkWidget *cardsRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(mainCol), cardsRow, FALSE, FALSE, 0);
    const char *card_titles[NUM_CARDS] = { "ACTIVE MODS", "DUPLICATE IDS", "PRIORITY NOTES", "LOG WARNINGS" };
    for (int i = 0; i < NUM_CARDS; i++) {
        GtkWidget *cBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(cBox), "hf-card");
        GtkWidget *tLbl = gtk_label_new(card_titles[i]);
        gtk_widget_set_halign(tLbl, GTK_ALIGN_START);
        gCardVals[i] = gtk_label_new("--");
        gtk_widget_set_halign(gCardVals[i], GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(cBox), tLbl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(cBox), gCardVals[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(cardsRow), cBox, TRUE, TRUE, 0);
    }

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_box_pack_start(GTK_BOX(mainCol), scroll, TRUE, TRUE, 0);
    gTextView = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(gTextView), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(gTextView), FALSE);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(gTextView)),
        "Select your HellForge folder above and click 'Scan for Conflicts'.\n"
        "Use the left navigation rail to switch between Overview, Overlaps, Load Order, Compatibility, and Full Report.", -1);
    gtk_container_add(GTK_CONTAINER(scroll), gTextView);

    gtk_widget_show_all(gMainWin);
}
#endif

/* ============================================================================
 * SECTION 1500: CROSS-PLATFORM ENTRY POINT & MINIATURE WINDOW TASKBAR ICON
 * Draws a miniature replica of the dark HellForge window for the Windows
 * Taskbar/Title Bar icon, enforces a single running instance with a topmost
 * popup warning on Windows and Linux, and launches the main UI event loop.
 * ============================================================================ */
#ifdef _WIN32
HICON create_hfmct_mini_window_icon(int size) {
    HDC hdcScreen = GetDC(NULL);
    HDC hdcColor  = CreateCompatibleDC(hdcScreen);
    HDC hdcMask   = CreateCompatibleDC(hdcScreen);

    HBITMAP hbmColor = CreateCompatibleBitmap(hdcScreen, size, size);
    HBITMAP hbmMask  = CreateBitmap(size, size, 1, 1, NULL);

    HGDIOBJ oldColor = SelectObject(hdcColor, hbmColor);
    HGDIOBJ oldMask  = SelectObject(hdcMask, hbmMask);

    RECT rcFull = { 0, 0, size, size };
    HBRUSH hBlack = (HBRUSH)GetStockObject(BLACK_BRUSH);
    FillRect(hdcMask, &rcFull, hBlack);

    /* 1. Obsidian Base + Slate Border */
    HBRUSH hBg = CreateSolidBrush(RGB(12, 13, 16));
    HPEN hPen  = CreatePen(PS_SOLID, 1, RGB(65, 72, 86));
    HGDIOBJ oB = SelectObject(hdcColor, hBg);
    HGDIOBJ oP = SelectObject(hdcColor, hPen);
    Rectangle(hdcColor, 0, 0, size, size);
    SelectObject(hdcColor, oB);
    SelectObject(hdcColor, oP);
    DeleteObject(hBg);
    DeleteObject(hPen);

    /* 2. Left Sidebar + White/Red Brand Strip + Active Red Tab Bar */
    int side_w = (size * 26) / 100;
    if (side_w < 4) side_w = 4;
    RECT rcSide = { 1, 1, side_w, size - 1 };
    HBRUSH hSide = CreateSolidBrush(RGB(20, 23, 29));
    FillRect(hdcColor, &rcSide, hSide);
    DeleteObject(hSide);

    RECT rcBrandW = { 2, 3, 2 + (side_w / 2), 5 };
    FillRect(hdcColor, &rcBrandW, (HBRUSH)GetStockObject(WHITE_BRUSH));

    HBRUSH hRed = CreateSolidBrush(RGB(232, 76, 61));
    RECT rcBrandR = { 2 + (side_w / 2), 3, side_w - 1, 5 };
    FillRect(hdcColor, &rcBrandR, hRed);

    RECT rcTabBar = { 1, (size * 30) / 100, 3, (size * 44) / 100 };
    FillRect(hdcColor, &rcTabBar, hRed);

    /* 3. Top Search Bar + Red Scan Button */
    int main_x = side_w + 2;
    int top_h  = (size * 18) / 100;
    if (top_h < 3) top_h = 3;
    RECT rcSearch = { main_x, 2, size - 2 - ((size * 22) / 100), 2 + top_h };
    HBRUSH hCard = CreateSolidBrush(RGB(28, 32, 40));
    FillRect(hdcColor, &rcSearch, hCard);

    RECT rcScanBtn = { rcSearch.right + 1, 2, size - 2, 2 + top_h };
    FillRect(hdcColor, &rcScanBtn, hRed);
    DeleteObject(hRed);

    /* 4. Diagnostic Metric Cards Row */
    int card_y = 2 + top_h + 2;
    int card_h = (size * 16) / 100;
    if (card_h < 2) card_h = 2;
    RECT rcCards = { main_x, card_y, size - 2, card_y + card_h };
    FillRect(hdcColor, &rcCards, hCard);
    DeleteObject(hCard);

    /* 5. Main Dark Report Pane + Green Status Lines */
    int out_y = card_y + card_h + 2;
    RECT rcOut = { main_x, out_y, size - 2, size - 2 };
    HBRUSH hOut = CreateSolidBrush(RGB(17, 20, 26));
    FillRect(hdcColor, &rcOut, hOut);
    DeleteObject(hOut);

    HBRUSH hGreen = CreateSolidBrush(RGB(46, 204, 113));
    for (int ly = out_y + 2; ly < size - 3; ly += 3) {
        RECT rcLine = { main_x + 2, ly, size - 4 - ((ly * 3) % 5), ly + 1 };
        if (rcLine.right > rcLine.left) FillRect(hdcColor, &rcLine, hGreen);
    }
    DeleteObject(hGreen);

    SelectObject(hdcColor, oldColor);
    SelectObject(hdcMask, oldMask);

    ICONINFO ii = {0};
    ii.fIcon    = TRUE;
    ii.hbmMask  = hbmMask;
    ii.hbmColor = hbmColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hbmColor);
    DeleteObject(hbmMask);
    DeleteDC(hdcColor);
    DeleteDC(hdcMask);
    ReleaseDC(NULL, hdcScreen);
    return hIcon;
}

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
            if (IsIconic(hExistingWnd)) ShowWindow(hExistingWnd, SW_RESTORE);
            SetForegroundWindow(hExistingWnd);
        }
        CloseHandle(hMutex);
        return 0;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    HICON hIconBig   = create_hfmct_mini_window_icon(32);
    HICON hIconSmall = create_hfmct_mini_window_icon(16);

    WNDCLASSA wc = {0};
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = NULL;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon         = hIconBig ? hIconBig : LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowExA(
        0, CLASS_NAME, "HellForge Mod Conflict Tool v" APP_VERSION,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 980, 620,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) {
        if (hIconBig)   DestroyIcon(hIconBig);
        if (hIconSmall) DestroyIcon(hIconSmall);
        CoUninitialize();
        if (hMutex != NULL) { ReleaseMutex(hMutex); CloseHandle(hMutex); }
        return 0;
    }

    if (hIconBig)   SendMessageA(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)hIconBig);
    if (hIconSmall) SendMessageA(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    if (hIconBig)   DestroyIcon(hIconBig);
    if (hIconSmall) DestroyIcon(hIconSmall);
    CoUninitialize();
    if (hMutex != NULL) { ReleaseMutex(hMutex); CloseHandle(hMutex); }
    return 0;
}
#else
int main(int argc, char **argv) {
    gtk_init(&argc, &argv);

    int lock_fd = open("/tmp/hfmct_single_instance.lock", O_CREAT | O_RDWR, 0666);
    if (lock_fd >= 0 && flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
        GtkWidget *dlg = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
            GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
            "HellForge Mod Conflict Tool (HFMCT) is already running.");
        gtk_window_set_title(GTK_WINDOW(dlg), "HellForge Mod Conflict Tool");
        gtk_window_set_keep_above(GTK_WINDOW(dlg), TRUE);
        gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);
        close(lock_fd);
        return 0;
    }

    build_gtk_ui();
    gtk_main();

    if (lock_fd >= 0) {
        flock(lock_fd, LOCK_UN);
        close(lock_fd);
    }
    return 0;
}
#endif

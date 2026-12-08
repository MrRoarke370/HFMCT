/* ============================================================================
 * FILE: src/hfmct.h (PART 1 OF 2)
 * Shared cross-platform headers, constants, and data structures for v0.5.1.
 * ============================================================================ */
#ifndef HFMCT_H
#define HFMCT_H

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
#define APP_VERSION "0.5.1"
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
#define LINE_BUF            4096
#define PRINT_TMP_BUF       4096
#define OUT_BUF_SIZE        131072
#define TAB_BUF_SIZE        32768

typedef struct {
    char key[MAX_STR];
    char mod_source[MAX_STR];
    char source_dir[MAX_PATH];
    uint32_t crc32;
    uint32_t size_bytes;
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
    int has_luajit_syntax;
    int has_oversized_lua;
    int requires_chef_loader;
    int is_translation_pack;
    char luajit_reason[64];
} ModCompatInfo;
/* ============================================================================
 * FILE: src/hfmct.h (PART 2 OF 2)
 * Extern global declarations and cross-file function prototypes.
 * ============================================================================ */
#ifdef _WIN32
typedef HWND UI_WINDOW;
extern HWND hEditPath;
extern HWND hEditOutput;
extern HBRUSH hBrBgDark;
extern HBRUSH hBrCard;
extern HBRUSH hBrEdit;
extern HFONT hUiFont;
extern HFONT hMonoFont;
#else
typedef GtkWidget *UI_WINDOW;
extern GtkWidget *gMainWin;
extern GtkWidget *gEntryPath;
extern GtkWidget *gTextView;
extern GtkWidget *gTabBtns[NUM_TABS];
extern GtkWidget *gCardVals[NUM_CARDS];
#endif

extern Entry mod_ids[MAX_ENTRIES];
extern int id_count;
extern Entry patch_files[MAX_ENTRIES];
extern int patch_count;
extern Entry lua_scripts[MAX_ENTRIES];
extern int lua_script_count;
extern ModCompatInfo compat_list[MAX_ENTRIES];
extern int compat_count;

extern char active_tokens[MAX_ENTRIES][MAX_STR];
extern int active_token_count;
extern int active_filter_enabled;
extern char skipped_mods[MAX_ENTRIES][MAX_STR];
extern int skipped_inactive_count;
extern char problem_ids[MAX_ENTRIES][MAX_STR];
extern int problem_id_count;
extern int scan_manifest_only;

extern Entry archive_names[MAX_ENTRIES];
extern int archive_name_count;

extern char active_scan_dir[MAX_PATH];
extern int dup_id_count;
extern int dup_lua_count;
extern int asset_overlap_count;
extern int identical_overlap_count;
extern int runtime_warning_count;
extern int conflict_count;
extern int scan_completed;
extern int active_tab;

extern char output_buffer[OUT_BUF_SIZE];
extern size_t output_len;
extern char tab_buffers[NUM_TABS][TAB_BUF_SIZE];
extern size_t tab_lens[NUM_TABS];

/* Section 300 */
void gui_print(const char *fmt, ...);
void tab_print(int tab_idx, const char *fmt, ...);
void switch_active_tab(UI_WINDOW hwnd, int new_tab);

/* Section 400 */
int stristr_contains(const char *haystack, const char *needle);
int is_hellforge_builtin(const char *name);
const char *lookup_archive_label(const char *hash_hex);
void init_hd2sdk_hashlists(void);

/* Section 500 */
int find_newest_session_dir(const char *hellforge_root, char *out_folder, size_t out_size);
void load_active_mod_whitelist(const char *hellforge_root);
int is_mod_toggled_active(const char *mod_filename, const char *mod_id_opt);

/* Section 600 */
void track_skipped_mod(const char *mod_source);
void untrack_skipped_mod(const char *mod_source);
ModCompatInfo *get_or_add_compat(const char *mod_source);
void register_mod_file_feature(const char *mod_source, const char *entry_name, int year, uint32_t file_size);
void register_mod_id(const char *id, const char *mod_source);
void register_patch_file(const char *filename, const char *mod_source, uint32_t crc32, uint32_t file_size);
void register_lua_script(const char *rel_path, const char *mod_source, uint32_t file_size);
void inspect_lua_buffer(const char *lua_text, size_t lua_len, const char *mod_source);

/* Section 700 */
void extract_json_string_val(const char *line, const char *key_token, char *out_buf, size_t out_size);
void parse_json_stream(FILE *f, const char *mod_source);

/* Section 800 */
int is_disabled_subpath(const char *rel_path);
void scan_zip_archive(const char *zip_path, const char *zip_name);

/* Section 900 */
void scan_directory(const char *base_path, const char *root_mod_name);

/* Section 1000 */
void scan_latest_session_log(const char *hellforge_root);

/* Section 1100 */
void format_clean_mod_display(const char *raw_name, char *out_buf, size_t out_size);
void analyze_load_order(const char *hellforge_root);

/* Section 1200 */
void copy_results_to_clipboard(UI_WINDOW hwnd);
void save_report_to_file(UI_WINDOW hwnd);

/* Section 1300 */
void run_conflict_scan(UI_WINDOW hwnd, const char *selected_path);

/* Section 1400 */
#ifdef _WIN32
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
#else
void build_gtk_ui(void);
#endif

#endif /* HFMCT_H */

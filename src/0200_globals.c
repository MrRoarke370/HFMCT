/* ============================================================================
 * FILE: src/0100_globals.c (SECTIONS 100–200)
 * Allocates global state arrays, counters, tab buffers, and OS UI handles.
 * ============================================================================ */
#include "hfmct.h"

Entry mod_ids[MAX_ENTRIES];
int id_count = 0;

Entry patch_files[MAX_ENTRIES];
int patch_count = 0;

Entry lua_scripts[MAX_ENTRIES];
int lua_script_count = 0;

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
int dup_lua_count = 0;
int asset_overlap_count = 0;
int identical_overlap_count = 0;
int runtime_warning_count = 0;
int conflict_count = 0;
int scan_completed = 0;
int active_tab = 0;

char output_buffer[OUT_BUF_SIZE];
size_t output_len = 0;

char tab_buffers[NUM_TABS][TAB_BUF_SIZE];
size_t tab_lens[NUM_TABS] = {0};

#ifdef _WIN32
HWND hEditPath    = NULL;
HWND hEditOutput  = NULL;
HBRUSH hBrBgDark  = NULL;
HBRUSH hBrCard    = NULL;
HBRUSH hBrEdit    = NULL;
HFONT hUiFont     = NULL;
HFONT hMonoFont   = NULL;
#else
GtkWidget *gMainWin    = NULL;
GtkWidget *gEntryPath  = NULL;
GtkWidget *gTextView   = NULL;
GtkWidget *gTabBtns[NUM_TABS] = {0};
GtkWidget *gCardVals[NUM_CARDS] = {0};
#endif

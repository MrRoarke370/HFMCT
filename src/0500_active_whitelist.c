/* ============================================================================
 * FILE: src/0500_active_whitelist.c (SECTION 500 - PART 1 OF 2)
 * Reads active/enabled mods and blocked/problem IDs from the newest session's
 * result.json across Windows and Linux paths.
 * ============================================================================ */
#include "hfmct.h"

static int resolved_individual_mod_tokens = 0;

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

static void add_problem_id_token(const char *token) {
    if (!token || *token == '\0' || is_hellforge_builtin(token)) return;
    for (int i = 0; i < problem_id_count; i++) {
        if (hf_stricmp(problem_ids[i], token) == 0) return;
    }
    if (problem_id_count < MAX_ENTRIES) {
        strncpy(problem_ids[problem_id_count], token, MAX_STR - 1);
        problem_ids[problem_id_count][MAX_STR - 1] = '\0';
        problem_id_count++;
    }
}

static void add_active_token(const char *token, int is_pack_uuid) {
    if (!token || *token == '\0') return;
    char clean_tok[MAX_STR] = {0};
    strncpy(clean_tok, token, MAX_STR - 1);
    size_t len = strlen(clean_tok);
    while (len > 0 && (clean_tok[len - 1] == ' ' || clean_tok[len - 1] == '\t')) {
        clean_tok[--len] = '\0';
    }
    char *space = strchr(clean_tok, ' ');
    if (space && *(space + 1) >= '0' && *(space + 1) <= '9') *space = '\0';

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

static void parse_active_json_file(const char *filepath) {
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
static void scan_json_folder_for_active(const char *folder_path) {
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

    if (resolved_individual_mod_tokens > 0) active_filter_enabled = 1;
}

static int slug_matches_filename(const char *slug, const char *filename) {
    const char *base_slug = strchr(slug, '.');
    base_slug = (base_slug && *(base_slug + 1)) ? (base_slug + 1) : slug;

    char s_norm[MAX_STR] = {0}, f_norm[MAX_STR] = {0};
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
            if (hf_stricmp(tok, mod_id_opt) == 0 || slug_matches_filename(tok, mod_id_opt)) return 1;
        }
        if (hf_stricmp(tok, mod_filename) == 0 || slug_matches_filename(tok, mod_filename)) return 1;
    }
    return 0;
}

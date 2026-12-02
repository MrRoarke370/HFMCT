/* ============================================================================
 * FILE: src/0600_conflict_reg.c (SECTION 600 - PART 1 OF 2)
 * Records mod IDs, duplicate mods/.../*.lua paths, >4 MB script sizes,
 * Lua 5.1 vs LuaJIT syntax, and translation packs.
 * ============================================================================ */
#include "hfmct.h"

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
        if (stristr_contains(mod_source, "translation") || stristr_contains(mod_source, "locale") ||
            stristr_contains(mod_source, "spanish") || stristr_contains(mod_source, "french") ||
            stristr_contains(mod_source, "german") || stristr_contains(mod_source, "russian") ||
            stristr_contains(mod_source, "chinese") || stristr_contains(mod_source, "japanese") ||
            stristr_contains(mod_source, "korean") || stristr_contains(mod_source, "portuguese")) {
            item->is_translation_pack = 1;
        }
        compat_count++;
        return item;
    }
    return NULL;
}

void register_mod_file_feature(const char *mod_source, const char *entry_name, int year, uint32_t file_size) {
    if (scan_manifest_only) return;
    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (!info) return;

    if (year > info->file_year) info->file_year = year;

    size_t len = strlen(entry_name);
    if (len >= 4 && hf_stricmp(entry_name + len - 4, ".dll") == 0) info->has_dll = 1;
    else if (len >= 4 && hf_stricmp(entry_name + len - 4, ".lua") == 0) {
        info->has_lua_or_json = 1;
        if (file_size > 4194304U) info->has_oversized_lua = 1;
    } else if (len >= 5 && hf_stricmp(entry_name + len - 5, ".json") == 0) {
        info->has_lua_or_json = 1;
    }
}

void register_lua_script(const char *rel_path, const char *mod_source, uint32_t file_size) {
    if (scan_manifest_only || !rel_path || !*rel_path) return;

    char norm[MAX_STR] = {0};
    size_t j = 0;
    for (size_t i = 0; rel_path[i] != '\0' && j < MAX_STR - 1; i++) {
        norm[j++] = (rel_path[i] == '\\') ? '/' : rel_path[i];
    }
    const char *sub = strstr(norm, "mods/");
    const char *key_path = sub ? sub : norm;

    if (file_size > 4194304U) {
        ModCompatInfo *info = get_or_add_compat(mod_source);
        if (info) info->has_oversized_lua = 1;
    }

    for (int i = 0; i < lua_script_count; i++) {
        if (hf_stricmp(lua_scripts[i].key, key_path) == 0 &&
            hf_stricmp(lua_scripts[i].mod_source, mod_source) != 0) {
            gui_print("[LUA COLLISION] Duplicate script '%s' found in:\n"
                      "                1) %s%c%s\n"
                      "                2) %s%c%s\n",
                      key_path, lua_scripts[i].source_dir, PATH_SEP, lua_scripts[i].mod_source,
                      active_scan_dir, PATH_SEP, mod_source);
            tab_print(1, "[LUA COLLISION] Duplicate script '%s' found in:\n"
                         "                1) %s%c%s\n"
                         "                2) %s%c%s\n\n",
                         key_path, lua_scripts[i].source_dir, PATH_SEP, lua_scripts[i].mod_source,
                         active_scan_dir, PATH_SEP, mod_source);
            dup_lua_count++;
            conflict_count++;
        }
    }

    if (lua_script_count < MAX_ENTRIES) {
        Entry *dst = &lua_scripts[lua_script_count++];
        strncpy(dst->key, key_path, MAX_STR - 1);
        dst->key[MAX_STR - 1] = '\0';
        strncpy(dst->mod_source, mod_source, MAX_STR - 1);
        dst->mod_source[MAX_STR - 1] = '\0';
        strncpy(dst->source_dir, active_scan_dir, MAX_PATH - 1);
        dst->source_dir[MAX_PATH - 1] = '\0';
        dst->crc32 = 0;
        dst->size_bytes = file_size;
    }
}
void inspect_lua_buffer(const char *lua_text, size_t lua_len, const char *mod_source) {
    if (scan_manifest_only || !lua_text || lua_len == 0) return;
    ModCompatInfo *info = get_or_add_compat(mod_source);
    if (!info) return;

    char line[LINE_BUF];
    size_t pos = 0;
    while (pos < lua_len) {
        size_t lpos = 0;
        while (pos < lua_len && lua_text[pos] != '\n' && lpos < LINE_BUF - 1) {
            line[lpos++] = lua_text[pos++];
        }
        if (pos < lua_len && lua_text[pos] == '\n') pos++;
        line[lpos] = '\0';

        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0') continue;

        if (strncmp(p, "--", 2) == 0) {
            if (stristr_contains(p, "HD2-Requires:") && stristr_contains(p, "chef")) {
                info->requires_chef_loader = 1;
            }
            continue;
        }

        char *cmt = strstr(p, "--");
        if (cmt) *cmt = '\0';

        if (!info->has_luajit_syntax) {
            if (strstr(p, "require(\"ffi\")") || strstr(p, "require('ffi')") || strstr(p, "require \"ffi\"")) {
                info->has_luajit_syntax = 1;
                strcpy(info->luajit_reason, "uses LuaJIT 'ffi' library");
            } else if (strstr(p, "require(\"bit\")") || strstr(p, "require('bit')") || strstr(p, "bit.band") || strstr(p, "bit.bor")) {
                info->has_luajit_syntax = 1;
                strcpy(info->luajit_reason, "uses LuaJIT 'bit' library");
            } else if (strstr(p, "jit.opt") || strstr(p, "jit.off") || strstr(p, "jit.on")) {
                info->has_luajit_syntax = 1;
                strcpy(info->luajit_reason, "uses LuaJIT 'jit' module");
            } else if (strncmp(p, "goto ", 5) == 0 || strstr(p, " goto ") || strstr(p, "\tgoto ")) {
                info->has_luajit_syntax = 1;
                strcpy(info->luajit_reason, "uses Lua 5.2+/LuaJIT 'goto' statement");
            } else if (strstr(p, "ULL") || strstr(p, "ull")) {
                for (char *c = p; *c; c++) {
                    if (c > p && *(c - 1) >= '0' && *(c - 1) <= '9' &&
                        (strncmp(c, "ULL", 3) == 0 || strncmp(c, "ull", 3) == 0)) {
                        info->has_luajit_syntax = 1;
                        strcpy(info->luajit_reason, "uses LuaJIT 64-bit ULL integer literal");
                        break;
                    }
                }
            }
        }
    }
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
        dst->crc32 = 0;
        dst->size_bytes = 0;
        id_count++;
    }
}

void register_patch_file(const char *filename, const char *mod_source, uint32_t crc32, uint32_t file_size) {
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
        int prior_mods = 0, is_byte_identical = 0;
        for (int i = 0; i < patch_count; i++) {
            if (hf_stricmp((patch_files + i)->key, base_hash) == 0) {
                prior_mods++;
                if (crc32 != 0 && (patch_files + i)->crc32 == crc32 &&
                    (patch_files + i)->size_bytes == file_size) {
                    is_byte_identical = 1;
                }
            }
        }
        if (prior_mods == 1) {
            if (is_byte_identical) identical_overlap_count++;
            else { asset_overlap_count++; conflict_count++; }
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
        dst->crc32 = crc32;
        dst->size_bytes = file_size;
        patch_count++;
    }
}

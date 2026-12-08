/* ============================================================================
 * FILE: src/0900_dir_scanner.c (SECTION 900 - PART 1 OF 2)
 * Walks unpacked mod folders in two passes across Windows and Linux: first
 * locating hellforge-mod.json, then inspecting .patch_ CRC32s and .lua files.
 * ============================================================================ */
#include "hfmct.h"

static uint32_t compute_file_crc32(const char *filepath, uint32_t *out_size) {
    if (out_size) *out_size = 0;
    FILE *f = fopen(filepath, "rb");
    if (!f) return 0;

    uint32_t crc = 0xFFFFFFFFU, total = 0;
    uint8_t buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        total += (uint32_t)n;
        for (size_t i = 0; i < n; i++) {
            crc ^= buf[i];
            for (int b = 0; b < 8; b++) {
                crc = (crc >> 1) ^ (0xEDB88320U & (-(int32_t)(crc & 1U)));
            }
        }
    }
    fclose(f);
    if (out_size) *out_size = total;
    return ~crc;
}

static void inspect_lua_file_disk(const char *filepath, const char *mod_source) {
    FILE *f = fopen(filepath, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz > 0 && sz <= 262144) {
        fseek(f, 0, SEEK_SET);
        char *buf = (char *)calloc((size_t)sz + 1, 1);
        if (buf) {
            if (fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
                inspect_lua_buffer(buf, (size_t)sz, mod_source);
            }
            free(buf);
        }
    }
    fclose(f);
}

static void scan_directory_pass(const char *base_path, const char *rel_prefix,
                                const char *root_mod_name, int manifests_only) {
#ifdef _WIN32
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", base_path);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        char full_path[MAX_PATH], rel_path[MAX_PATH];
        snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, fd.cFileName);
        if (*rel_prefix) snprintf(rel_path, sizeof(rel_path), "%s/%s", rel_prefix, fd.cFileName);
        else snprintf(rel_path, sizeof(rel_path), "%s", fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (is_disabled_subpath(fd.cFileName)) continue;
            scan_directory_pass(full_path, rel_path, root_mod_name, manifests_only);
        } else if (manifests_only) {
            if (hf_stricmp(fd.cFileName, "hellforge-mod.json") == 0) {
                FILE *jf = fopen(full_path, "r");
                if (jf) { parse_json_stream(jf, root_mod_name); fclose(jf); }
            }
        } else {
            SYSTEMTIME st;
            int file_year = 0;
            if (FileTimeToSystemTime(&fd.ftLastWriteTime, &st)) file_year = st.wYear;
            uint32_t fsize = fd.nFileSizeLow;
            register_mod_file_feature(root_mod_name, fd.cFileName, file_year, fsize);
            if (!scan_manifest_only) {
                size_t elen = strlen(fd.cFileName);
                if (strstr(fd.cFileName, ".patch_") != NULL) {
                    uint32_t disk_sz = 0;
                    uint32_t crc = compute_file_crc32(full_path, &disk_sz);
                    register_patch_file(fd.cFileName, root_mod_name, crc, disk_sz);
                } else if (elen >= 4 && hf_stricmp(fd.cFileName + elen - 4, ".lua") == 0) {
                    register_lua_script(rel_path, root_mod_name, fsize);
                    inspect_lua_file_disk(full_path, root_mod_name);
                }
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
        char full_path[MAX_PATH], rel_path[MAX_PATH];
        snprintf(full_path, sizeof(full_path), "%s/%s", base_path, ent->d_name);
        if (*rel_prefix) snprintf(rel_path, sizeof(rel_path), "%s/%s", rel_prefix, ent->d_name);
        else snprintf(rel_path, sizeof(rel_path), "%s", ent->d_name);

        struct stat st;
        if (stat(full_path, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            if (is_disabled_subpath(ent->d_name)) continue;
            scan_directory_pass(full_path, rel_path, root_mod_name, manifests_only);
        } else if (manifests_only) {
            if (hf_stricmp(ent->d_name, "hellforge-mod.json") == 0) {
                FILE *jf = fopen(full_path, "r");
                if (jf) { parse_json_stream(jf, root_mod_name); fclose(jf); }
            }
        } else {
            struct tm *tm_info = localtime(&st.st_mtime);
            int file_year = tm_info ? (tm_info->tm_year + 1900) : 0;
            uint32_t fsize = (uint32_t)st.st_size;
            register_mod_file_feature(root_mod_name, ent->d_name, file_year, fsize);
            if (!scan_manifest_only) {
                size_t elen = strlen(ent->d_name);
                if (strstr(ent->d_name, ".patch_") != NULL) {
                    uint32_t disk_sz = 0;
                    uint32_t crc = compute_file_crc32(full_path, &disk_sz);
                    register_patch_file(ent->d_name, root_mod_name, crc, disk_sz);
                } else if (elen >= 4 && hf_stricmp(ent->d_name + elen - 4, ".lua") == 0) {
                    register_lua_script(rel_path, root_mod_name, fsize);
                    inspect_lua_file_disk(full_path, root_mod_name);
                }
            }
        }
    }
    closedir(d);
#endif
}

void scan_directory(const char *base_path, const char *root_mod_name) {
    scan_directory_pass(base_path, "", root_mod_name, 1);
    scan_directory_pass(base_path, "", root_mod_name, 0);
}

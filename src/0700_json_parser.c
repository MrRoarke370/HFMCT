/* ============================================================================
 * FILE: src/0700_json_parser.c (SECTION 700)
 * Extracts string fields ("id", "hellforge", "sdk", "api") from
 * hellforge-mod.json streams.
 * ============================================================================ */
#include "hfmct.h"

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

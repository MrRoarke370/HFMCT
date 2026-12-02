/* ============================================================================
 * FILE: src/0300_output_tabs.c (SECTION 300)
 * Appends formatted text into both the Full Report buffer and individual
 * sidebar tab buffers (Overview, Overlaps, Load Order, Compat).
 * ============================================================================ */
#include "hfmct.h"

static void append_to_buf(char *dst, size_t *cur_len, size_t max_cap, const char *src) {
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

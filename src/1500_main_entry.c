/* ============================================================================
 * FILE: src/1500_main_entry.c (SECTION 1500 - PART 1 OF 2)
 * Draws a miniature replica of the dark HellForge window for the Windows
 * Taskbar/Title Bar icon.
 * ============================================================================ */
#include "hfmct.h"

#ifdef _WIN32
static HICON create_hfmct_mini_window_icon(int size) {
    HDC hdcScreen = GetDC(NULL);
    HDC hdcColor  = CreateCompatibleDC(hdcScreen);
    HDC hdcMask   = CreateCompatibleDC(hdcScreen);

    HBITMAP hbmColor = CreateCompatibleBitmap(hdcScreen, size, size);
    HBITMAP hbmMask  = CreateBitmap(size, size, 1, 1, NULL);

    HGDIOBJ oldColor = SelectObject(hdcColor, hbmColor);
    HGDIOBJ oldMask  = SelectObject(hdcMask, hbmMask);

    RECT rcFull = { 0, 0, size, size };
    FillRect(hdcMask, &rcFull, (HBRUSH)GetStockObject(BLACK_BRUSH));

    HBRUSH hBg = CreateSolidBrush(RGB(12, 13, 16));
    HPEN hPen  = CreatePen(PS_SOLID, 1, RGB(65, 72, 86));
    HGDIOBJ oB = SelectObject(hdcColor, hBg);
    HGDIOBJ oP = SelectObject(hdcColor, hPen);
    Rectangle(hdcColor, 0, 0, size, size);
    SelectObject(hdcColor, oB);
    SelectObject(hdcColor, oP);
    DeleteObject(hBg);
    DeleteObject(hPen);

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

    int main_x = side_w + 2;
    int top_h  = (size * 18) / 100;
    if (top_h < 3) top_h = 3;
    RECT rcSearch = { main_x, 2, size - 2 - ((size * 22) / 100), 2 + top_h };
    HBRUSH hCard = CreateSolidBrush(RGB(28, 32, 40));
    FillRect(hdcColor, &rcSearch, hCard);

    RECT rcScanBtn = { rcSearch.right + 1, 2, size - 2, 2 + top_h };
    FillRect(hdcColor, &rcScanBtn, hRed);
    DeleteObject(hRed);

    int card_y = 2 + top_h + 2;
    int card_h = (size * 16) / 100;
    if (card_h < 2) card_h = 2;
    RECT rcCards = { main_x, card_y, size - 2, card_y + card_h };
    FillRect(hdcColor, &rcCards, hCard);
    DeleteObject(hCard);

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
#endif

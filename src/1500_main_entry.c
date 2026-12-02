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
#ifdef _WIN32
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

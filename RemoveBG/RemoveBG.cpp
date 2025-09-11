#include <windows.h>
#include <commctrl.h>
#include <vector>
#include <string>
#include <sstream>
#include "Resource.h"

#define MAX_LOADSTRING 100
#define IDC_LISTBOX 1001
#define IDC_BTN_COLOR 1002
#define IDC_BTN_APPLY 1003
#define IDC_COLOR_PREVIEW 1004
#define IDC_BTN_EYEDROPPER 1005

// 全域變數:
HINSTANCE hInst;
WCHAR szTitle[MAX_LOADSTRING];
WCHAR szWindowClass[MAX_LOADSTRING];

COLORREF g_ColorKey = RGB(0, 0, 0); // 預設透明色
HWND g_hListBox = NULL;
HWND g_hColorPreview = NULL;
std::vector<HWND> g_WindowHandles;

bool g_EyedropperMode = false;
HCURSOR g_hEyedropperCursor = NULL;
HHOOK g_hMouseHook = NULL;

// 函式宣告
ATOM MyRegisterClass(HINSTANCE hInstance);
BOOL InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
void EnumWindowsToList(HWND hListBox);
void SetWindowColorTransparent(HWND hwnd, COLORREF colorKey);
void UpdateColorPreview(HWND hColorPreview, COLORREF color);

// 滑鼠 hook callback
LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && wParam == WM_LBUTTONDOWN && g_EyedropperMode)
    {
        MSLLHOOKSTRUCT* pMouse = (MSLLHOOKSTRUCT*)lParam;
        POINT pt = pMouse->pt;
        HDC hdcScreen = GetDC(NULL);
        COLORREF color = GetPixel(hdcScreen, pt.x, pt.y);
        ReleaseDC(NULL, hdcScreen);
        g_ColorKey = color;
        UpdateColorPreview(g_hColorPreview, g_ColorKey);
        g_EyedropperMode = false;
        if (g_hMouseHook) {
            UnhookWindowsHookEx(g_hMouseHook);
            g_hMouseHook = NULL;
        }
        MessageBoxW(NULL, L"已取得顏色！", L"吸管取色", MB_OK);
        return 1; // 阻止事件傳遞
    }
    return CallNextHookEx(g_hMouseHook, nCode, wParam, lParam);
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR    lpCmdLine,
    _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_REMOVEBG, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    if (!InitInstance(hInstance, nCmdShow))
        return FALSE;

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(hInstance, IDI_APPLICATION);
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszMenuName = NULL;
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm = LoadIcon(wcex.hInstance, IDI_APPLICATION);
    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
    hInst = hInstance;
    HWND hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 0, 500, 400, nullptr, nullptr, hInstance, nullptr);

    if (!hWnd)
        return FALSE;

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);
    return TRUE;
}

// 枚舉視窗並加入 ListBox
BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam)
{
    WCHAR title[256];
    WCHAR className[128];
    GetWindowTextW(hwnd, title, 256);
    GetClassNameW(hwnd, className, 128);
    if (IsWindowVisible(hwnd) && wcslen(title) > 0) {
        std::wstringstream ss;
        ss << title << L" [" << className << L"] (HWND: " << hwnd << L")";
        int idx = SendMessageW((HWND)lParam, LB_ADDSTRING, 0, (LPARAM)ss.str().c_str());
        g_WindowHandles.push_back(hwnd);
    }
    return TRUE;
}

void EnumWindowsToList(HWND hListBox)
{
    g_WindowHandles.clear();
    SendMessageW(hListBox, LB_RESETCONTENT, 0, 0);
    EnumWindows(EnumWindowsProc, (LPARAM)hListBox);
}

void SetWindowColorTransparent(HWND hwnd, COLORREF colorKey)
{
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (!(exStyle & WS_EX_LAYERED)) {
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
    }
    BOOL result = SetLayeredWindowAttributes(hwnd, colorKey, 0, LWA_COLORKEY);
    if (!result) {
        MessageBoxW(NULL, L"此視窗不支援顏色透明化 (Layered Window)。", L"警告", MB_OK | MB_ICONWARNING);
    }
}

void UpdateColorPreview(HWND hColorPreview, COLORREF color)
{
    HDC hdc = GetDC(hColorPreview);
    RECT rect;
    GetClientRect(hColorPreview, &rect);
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(hdc, &rect, brush);
    DeleteObject(brush);
    ReleaseDC(hColorPreview, hdc);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
    {
        // ListBox
        g_hListBox = CreateWindowW(L"LISTBOX", NULL, WS_CHILD | WS_VISIBLE | LBS_STANDARD,
            10, 10, 320, 300, hWnd, (HMENU)IDC_LISTBOX, hInst, NULL);

        // 吸管按鈕
        CreateWindowW(L"BUTTON", L"吸管取色", WS_CHILD | WS_VISIBLE,
            350, 10, 120, 40, hWnd, (HMENU)IDC_BTN_EYEDROPPER, hInst, NULL);

        // 套用按鈕
        CreateWindowW(L"BUTTON", L"套用透明化", WS_CHILD | WS_VISIBLE,
            350, 60, 120, 40, hWnd, (HMENU)IDC_BTN_APPLY, hInst, NULL);

        // 顏色預覽色塊
        g_hColorPreview = CreateWindowW(L"STATIC", NULL, WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
            350, 120, 60, 30, hWnd, (HMENU)IDC_COLOR_PREVIEW, hInst, NULL);
        UpdateColorPreview(g_hColorPreview, g_ColorKey);

        EnumWindowsToList(g_hListBox);

        // 載入吸管游標
        g_hEyedropperCursor = LoadCursor(NULL, IDC_CROSS);
    }
    break;
    case WM_COMMAND:
    {
        int wmId = LOWORD(wParam);
        switch (wmId)
        {
        case IDC_BTN_EYEDROPPER:
        {
            g_EyedropperMode = true;
            SetCursor(g_hEyedropperCursor);
            g_hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, NULL, 0);
            MessageBoxW(hWnd, L"請在螢幕上點擊欲取色的位置。", L"吸管取色", MB_OK);
        }
        break;
        case IDC_BTN_APPLY:
        {
            int sel = SendMessageW(g_hListBox, LB_GETCURSEL, 0, 0);
            if (sel != LB_ERR && sel < (int)g_WindowHandles.size()) {
                HWND targetHwnd = g_WindowHandles[sel];
                SetWindowColorTransparent(targetHwnd, g_ColorKey);
                MessageBoxW(hWnd, L"已套用透明化！", L"提示", MB_OK);
            }
            else {
                MessageBoxW(hWnd, L"請先選擇視窗！", L"錯誤", MB_OK | MB_ICONERROR);
            }
        }
        break;
        }
    }
    break;
    case WM_DESTROY:
        if (g_hMouseHook) {
            UnhookWindowsHookEx(g_hMouseHook);
            g_hMouseHook = NULL;
        }
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}
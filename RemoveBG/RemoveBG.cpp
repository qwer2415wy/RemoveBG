#include <windows.h>
#include <d3d11.h>
#include <vector>
#include <string>
#include <dwmapi.h>

#include "ImGUI/imgui.h"
#include "ImGUI/backends/imgui_impl_win32.h"
#include "ImGUI/backends/imgui_impl_dx11.h"
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

// 全域變數
COLORREF g_ColorKey = RGB(0, 0, 0);
std::vector<HWND> g_WindowHandles;
char statusText[256] = u8"狀態：準備就緒";
int selectedWindow = -1;
bool topMostChecked = false;
bool clickThroughChecked = false;
HHOOK g_hMouseHook = NULL;
bool g_EyedropperMode = false;
ImVec2 g_lastKnownGuiSize;
bool g_isDragging = false;
POINT g_dragStartPos;
RECT g_windowStartRect;
extern HWND g_hWnd;

// 枚舉視窗
BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    WCHAR title[256];
    GetWindowTextW(hwnd, title, 256);
    if (IsWindowVisible(hwnd) && wcslen(title) > 0) {
        g_WindowHandles.push_back(hwnd);
    }
    return TRUE;
}
void EnumWindowsToList() {
    g_WindowHandles.clear();
    EnumWindows(EnumWindowsProc, 0);
}
void SetWindowColorTransparent(HWND hwnd, COLORREF colorKey) {
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (!(exStyle & WS_EX_LAYERED)) {
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
    }
    SetLayeredWindowAttributes(hwnd, colorKey, 0, LWA_COLORKEY);
}
void RemoveWindowTransparency(HWND hwnd) {
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_LAYERED) {
        SetLayeredWindowAttributes(hwnd, 0, 255, 0);
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
    }
}
void SetWindowTopMost(HWND hwnd, bool enable) {
    SetWindowPos(hwnd, enable ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
void SetWindowClickThrough(HWND hwnd, bool enable) {
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (enable)
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT | WS_EX_LAYERED);
    else
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
}

// 吸管取色功能
LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam); // 前向宣告

void StartEyedropper() {
    g_EyedropperMode = true;
    SetCursor(LoadCursor(NULL, IDC_CROSS));
    g_hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, NULL, 0);
    strcpy_s(statusText, sizeof(statusText), u8"請在螢幕上點擊欲取色的位置。");
}

// 滑鼠 hook callback（只保留一份）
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
        g_EyedropperMode = false;
        if (g_hMouseHook) {
            UnhookWindowsHookEx(g_hMouseHook);
            g_hMouseHook = NULL;
        }
        sprintf_s(statusText, u8"已取得顏色！ R:%d G:%d B:%d", GetRValue(g_ColorKey), GetGValue(g_ColorKey), GetBValue(g_ColorKey));
        return 1; // 阻止事件傳遞
    }
    return CallNextHookEx(g_hMouseHook, nCode, wParam, lParam);
}

void SetupImGuiStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 12.0f;
    style.FrameRounding = 8.0f;
    style.GrabRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.FramePadding = ImVec2(10, 6);
    style.ItemSpacing = ImVec2(12, 10);
    style.WindowPadding = ImVec2(18, 18);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.97f, 0.97f, 1.0f, 0.95f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.38f, 0.55f, 0.85f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.48f, 0.65f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.28f, 0.45f, 0.75f, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.38f, 0.55f, 0.85f, 0.80f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.48f, 0.65f, 0.95f, 0.80f);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.28f, 0.45f, 0.75f, 0.80f);
    style.Colors[ImGuiCol_Separator] = ImVec4(0.60f, 0.60f, 0.80f, 0.80f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.38f, 0.55f, 0.85f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.48f, 0.65f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.28f, 0.45f, 0.75f, 1.0f);
}

void RenderImGuiUI() {
    static bool draggingWindow = false;
    static POINT dragStartMousePos = {0, 0};
    static RECT dragStartWindowRect = {0, 0, 0, 0};

    ImGui::Begin(u8"RemoveBG 視窗工具", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    ImGui::TextColored(ImVec4(0.38f, 0.55f, 0.85f, 1.0f), u8"視窗管理");
    ImGui::Separator();
    // 拖曳 ImGui 視窗時直接拖曳 Win32 視窗
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows)) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            draggingWindow = true;
            GetCursorPos(&dragStartMousePos);
            GetWindowRect(g_hWnd, &dragStartWindowRect);
        }
    }
    if (draggingWindow && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        POINT currentPos;
        GetCursorPos(&currentPos);
        int deltaX = currentPos.x - dragStartMousePos.x;
        int deltaY = currentPos.y - dragStartMousePos.y;
        int newX = dragStartWindowRect.left + deltaX;
        int newY = dragStartWindowRect.top + deltaY;
        SetWindowPos(g_hWnd, NULL, newX, newY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (draggingWindow && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        draggingWindow = false;
    }
    if (ImGui::Button(u8"刷新視窗列表", ImVec2(160, 0))) {
        EnumWindowsToList();
        strcpy_s(statusText, sizeof(statusText), u8"已刷新視窗列表");
    }
    std::vector<std::string> windowNames;
    for (HWND hwnd : g_WindowHandles) {
        WCHAR title[256];
        GetWindowTextW(hwnd, title, 256);
        char mbTitle[256] = {};
        WideCharToMultiByte(CP_UTF8, 0, title, -1, mbTitle, sizeof(mbTitle), NULL, NULL);
        windowNames.push_back(std::string(mbTitle));
    }
    if (!windowNames.empty()) {
        ImGui::ListBox(u8"視窗列表", &selectedWindow,
            [](void* data, int idx, const char** out_text) {
                auto& names = *static_cast<std::vector<std::string>*>(data);
                *out_text = names[idx].c_str();
                return true;
            },
            &windowNames, (int)windowNames.size(), 8);
    }
    if (selectedWindow >= 0 && selectedWindow < (int)g_WindowHandles.size()) {
        ImGui::Text(u8"目前選取視窗: %s", windowNames[selectedWindow].c_str());
    }
    else {
        ImGui::Text(u8"尚未選取視窗");
    }
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.38f, 0.55f, 0.85f, 1.0f), u8"顏色選擇");
    ImGui::Separator();
    ImVec4 colorPreview = ImVec4(
        (float)GetRValue(g_ColorKey) / 255.0f,
        (float)GetGValue(g_ColorKey) / 255.0f,
        (float)GetBValue(g_ColorKey) / 255.0f,
        1.0f);
    ImGui::ColorButton(u8"顏色預覽", colorPreview, ImGuiColorEditFlags_NoPicker, ImVec2(60, 30));
    ImGui::SameLine();
    ImGui::Text(u8"R: %d  G: %d  B: %d", GetRValue(g_ColorKey), GetGValue(g_ColorKey), GetBValue(g_ColorKey));
    ImGui::Spacing();
    if (ImGui::Button(u8"吸管取色", ImVec2(160, 0))) {
        StartEyedropper();
    }
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.38f, 0.55f, 0.85f, 1.0f), u8"視窗操作");
    ImGui::Separator();
    if (ImGui::Button(u8"套用透明化", ImVec2(160, 0)) && selectedWindow >= 0) {
        SetWindowColorTransparent(g_WindowHandles[selectedWindow], g_ColorKey);
        strcpy_s(statusText, sizeof(statusText), u8"已套用透明化！");
    }
    ImGui::SameLine();
    if (ImGui::Button(u8"取消透明化", ImVec2(160, 0)) && selectedWindow >= 0) {
        RemoveWindowTransparency(g_WindowHandles[selectedWindow]);
        strcpy_s(statusText, sizeof(statusText), u8"已取消透明化！");
    }
    if (ImGui::Checkbox(u8"始終置頂", &topMostChecked) && selectedWindow >= 0) {
        SetWindowTopMost(g_WindowHandles[selectedWindow], topMostChecked);
        strcpy_s(statusText, sizeof(statusText), topMostChecked ? u8"已設為置頂" : u8"已取消置頂");
    }
    if (ImGui::Checkbox(u8"忽略滑鼠鍵盤", &clickThroughChecked) && selectedWindow >= 0) {
        SetWindowClickThrough(g_WindowHandles[selectedWindow], clickThroughChecked);
        strcpy_s(statusText, sizeof(statusText), clickThroughChecked ? u8"已忽略滑鼠鍵盤" : u8"已恢復滑鼠鍵盤");
    }
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.38f, 0.55f, 0.85f, 1.0f), u8"狀態");
    ImGui::Separator();
    ImGui::Text(u8"%s", statusText);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 180);
    if (ImGui::Button(u8"關閉", ImVec2(160, 0))) {
        PostQuitMessage(0);
    }
    g_lastKnownGuiSize = ImGui::GetWindowSize();
    ImGui::End();
}

// Win32 + DX11 + ImGui 初始化/主迴圈
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
HWND g_hWnd = NULL;
ID3D11Device* g_pd3dDevice = NULL;
ID3D11DeviceContext* g_pd3dDeviceContext = NULL;
IDXGISwapChain* g_pSwapChain = NULL;
ID3D11RenderTargetView* g_mainRenderTargetView = NULL;

void CleanupDeviceD3D() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = NULL; }
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = NULL; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = NULL; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = NULL; }
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 800;
    sd.BufferDesc.Height = 600;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
        featureLevelArray, 2, D3D11_SDK_VERSION,
        &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);

    return SUCCEEDED(hr);
}

void CreateRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = NULL; }
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

// 處理 ImGui 視窗的透明度和拖動
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    // 只有在 ImGui context 已建立時才呼叫 ImGui_ImplWin32_WndProcHandler
    if (ImGui::GetCurrentContext() != nullptr) {
        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
            return true;
    }
    // 只有在 ImGui context 已建立時才取得 IO
    ImGuiIO* pIO = ImGui::GetCurrentContext() ? &ImGui::GetIO() : nullptr;
    switch (msg) {
    case WM_LBUTTONDOWN:
    {
        if (!pIO || !pIO->WantCaptureMouse) {
            g_isDragging = true;
            GetCursorPos(&g_dragStartPos);
            GetWindowRect(hWnd, &g_windowStartRect);
            SetCapture(hWnd);
        }
        return 0;
    }
    case WM_LBUTTONUP:
    {
        g_isDragging = false;
        ReleaseCapture();
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        if (g_isDragging) {
            POINT currentPos;
            GetCursorPos(&currentPos);

            // 計算滑鼠移動的位移
            int deltaX = currentPos.x - g_dragStartPos.x;
            int deltaY = currentPos.y - g_dragStartPos.y;

            // 計算視窗新的位置
            int newX = g_windowStartRect.left + deltaX;
            int newY = g_windowStartRect.top + deltaY;

            // 使用 SetWindowPos 即時移動視窗
            SetWindowPos(hWnd, NULL, newX, newY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_NCCALCSIZE:
    {
        if (wParam == TRUE) {
            return 0;
        }
        break;
    }
    case WM_SIZE:
        if (g_pd3dDevice != NULL && wParam != SIZE_MINIMIZED) {
            if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = NULL; }
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_DESTROY:
        CleanupDeviceD3D();
        PostQuitMessage(0);
        return 0;
    case WM_NCHITTEST:
    {
        // 只有在 ImGui context 已建立時才取得 IO
        if (pIO && pIO->WantCaptureMouse) {
            break;
        }
        LRESULT hit = DefWindowProc(hWnd, msg, wParam, lParam);
        if (hit == HTCLIENT) {
            return HTCAPTION;
        }
        return hit;
    }
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L, hInstance, NULL, NULL, NULL, NULL, L"RemoveBG", NULL };
    RegisterClassEx(&wc);

    g_hWnd = CreateWindow(wc.lpszClassName, L"RemoveBG", WS_POPUP, 100, 100, 50, 50, NULL, NULL, wc.hInstance, NULL);

    if (!g_hWnd) {
        MessageBoxA(NULL, u8"CreateWindow 失敗！", u8"錯誤", MB_OK);
        return 0;
    }

    if (!CreateDeviceD3D(g_hWnd)) {
        MessageBoxA(NULL, u8"DX11 初始化失敗！", u8"錯誤", MB_OK);
        return 0;
    }

    CreateRenderTarget();
    if (!g_mainRenderTargetView) {
        MessageBoxA(NULL, u8"DX11 RenderTargetView 建立失敗！", u8"錯誤", MB_OK);
        return 0;
    }

    // ImGui 初始化
    ImGui::CreateContext();
    ImGui_ImplWin32_Init(g_hWnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);
    ImGui::StyleColorsLight();
    SetupImGuiStyle();

    // 使用 Windows 已安裝的中文字型（微軟正黑體）
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->AddFontFromFileTTF(u8"C:\\Windows\\Fonts\\msjh.ttc", 20.0f, NULL, io.Fonts->GetGlyphRangesChineseFull());

    ShowWindow(g_hWnd, SW_SHOWDEFAULT);
    UpdateWindow(g_hWnd);

    // --- 新增開始：啟用 DWM 透明效果 ---
    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(g_hWnd, &margins);
    // --- 新增結束 ---

    MSG msg;
    ZeroMemory(&msg, sizeof(msg));
    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            continue;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        RenderImGuiUI();
        if (g_lastKnownGuiSize.x > 0 && g_lastKnownGuiSize.y > 0)
        {
            RECT rect;
            GetClientRect(g_hWnd, &rect); // 獲取目前視窗客戶區的大小

            // 比較 HWND 的大小和 ImGui UI 的大小
            if (rect.right != (LONG)g_lastKnownGuiSize.x || rect.bottom != (LONG)g_lastKnownGuiSize.y)
            {
                // 如果不匹配，就調整 HWND 的大小以適應 ImGui UI
                // 使用 SWP_NOMOVE 確保視窗位置不變，只改變大小
                SetWindowPos(g_hWnd, NULL, 0, 0, (int)g_lastKnownGuiSize.x, (int)g_lastKnownGuiSize.y, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        ImGui::Render();
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, NULL);
        float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    // 程式結束前復原被選取視窗
    if (selectedWindow >= 0 && selectedWindow < (int)g_WindowHandles.size()) {
        HWND hwnd = g_WindowHandles[selectedWindow];
        RemoveWindowTransparency(hwnd);
        SetWindowTopMost(hwnd, false);
        SetWindowClickThrough(hwnd, false);
    }

    CleanupDeviceD3D();
    UnregisterClass(wc.lpszClassName, hInstance);
    return 0;
}
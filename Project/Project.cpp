#include <filesystem>
#include "Driver/Driver.hpp"
#include "Memory.h"
#include <string>

#include "Interface/Requeriments/imgui.h"
#include "Interface/Requeriments/imgui_impl_win32.h"
#include "Interface/Requeriments/imgui_impl_dx11.h"

#include <d3d11.h>
#include <tchar.h>
#include <dwmapi.h>
#include <iostream>
#include <chrono>
#include <thread>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static bool g_SwapChainOccluded = false;
static UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

bool menu_visible = true;
DWORD64 virtualaddy = 0;
DWORD64 g_pioneerBase = 0;

// Forward declarations
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void Render(HWND hwnd);
bool GetPioneerBaseAddress();

HWND FoundWindow = nullptr;

BOOL CALLBACK EnumWindowsCallback(HWND hwnd, LPARAM lParam)
{
    DWORD windowPID = 0;
    GetWindowThreadProcessId(hwnd, &windowPID);

    if (windowPID == Kernel::pid)
    {
        FoundWindow = hwnd;
        return FALSE;
    }

    return TRUE;
}

HWND FindWindowByPID(DWORD pid)
{
    FoundWindow = nullptr;
    EnumWindows(EnumWindowsCallback, 0);
    return FoundWindow;
}

bool GetPioneerBaseAddress() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, Kernel::pid);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        std::cout << "[!] Failed to create module snapshot. Error: " << GetLastError() << std::endl;
        return false;
    }

    MODULEENTRY32W me32;
    me32.dwSize = sizeof(MODULEENTRY32W);

    if (Module32FirstW(hSnapshot, &me32)) {
        do {
            std::wstring moduleName(me32.szModule);
            if (moduleName == L"PioneerGame.exe") {
                g_pioneerBase = (DWORD64)me32.modBaseAddr;
                CloseHandle(hSnapshot);
                return true;
            }
        } while (Module32NextW(hSnapshot, &me32));
    }

    CloseHandle(hSnapshot);
    return false;
}

int APIENTRY WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    Sleep(200);
    system("color e");

    if (AllocConsole())
    {
        FILE* Dummy;
        freopen_s(&Dummy, "CONOUT$", "w", stdout);
        freopen_s(&Dummy, "CONIN$", "r", stdin);
    }

    std::cout << "=========================\n";
    std::cout << "    Arc Raiders Cheat    \n";
    std::cout << "=========================\n";

    // Initialize CPU-Z driver
    std::cout << "[*] Initializing CPU-Z driver..." << std::endl;
    if (!Kernel::checkload())
    {
        std::cout << "[!] Driver not initialized. Make sure CPU-Z is running as Administrator!" << std::endl;
        std::cout << "[!] Also make sure to run 'sc stop cpuz162' in PowerShell as Admin" << std::endl;
        MessageBoxA(0, "CPU-Z Driver not found!\n\nMake sure CPU-Z is running as Administrator before starting this cheat.\n\nAlso run in PowerShell: sc stop cpuz162", "Driver Error", MB_ICONERROR);
    }

    Sleep(500);

    // Run comprehensive memory tests
    std::cout << "\n[*] Running memory diagnostics..." << std::endl;
    Memory::TestPhysicalRead();

    Sleep(200);
    Kernel::autth(667);

    std::cout << "\n[*] Looking for PioneerGame.exe..." << std::endl;
    Kernel::pid = Kernel::getpid(L"PioneerGame.exe");
    int waitCount = 0;
    while (!Kernel::pid && waitCount < 30)
    {
        Sleep(1000);
        Kernel::pid = Kernel::getpid(L"PioneerGame.exe");
        waitCount++;
        std::cout << "[*] Waiting for PioneerGame.exe... (" << waitCount << "s)" << std::endl;
    }

    if (!Kernel::pid) {
        std::cout << "[!] Could not find PioneerGame.exe process!" << std::endl;
        MessageBoxA(0, "PioneerGame.exe not found!\n\nMake sure the game is running.", "Process Error", MB_ICONERROR);
    }
    else {
        std::cout << "[+] Found process PID: " << Kernel::pid << std::endl;

        // Set the PID in PageTableWalker
        g_pageWalker.SetProcessId(Kernel::pid);

        // Try to get CR3
        std::cout << "[*] Attempting to get CR3 for process..." << std::endl;
        uint64_t cr3 = g_pageWalker.GetProcessCr3();
        if (cr3 != 0) {
            std::cout << "[+] CR3 obtained successfully: 0x" << std::hex << cr3 << std::dec << std::endl;
        }
        else {
            std::cout << "[!] Failed to get CR3. Virtual translation may not work!" << std::endl;
        }
    }

    HWND targetwindow = nullptr;
    if (Kernel::pid) {
        int windowWaitCount = 0;
        while (!targetwindow && windowWaitCount < 20)
        {
            targetwindow = FindWindowByPID(Kernel::pid);
            Sleep(500);
            windowWaitCount++;
        }
    }

    RECT rect = {};
    int gameWidth = 1920;
    int gameHeight = 1080;
    int gameX = 0;
    int gameY = 0;

    if (targetwindow) {
        GetWindowRect(targetwindow, &rect);
        gameWidth = rect.right - rect.left;
        gameHeight = rect.bottom - rect.top;
        gameX = rect.left;
        gameY = rect.top;
        std::cout << "[+] Game window found, size: " << gameWidth << "x" << gameHeight << std::endl;
    }
    else {
        std::cout << "[!] Game window not found, using fullscreen overlay" << std::endl;
        gameWidth = GetSystemMetrics(SM_CXSCREEN);
        gameHeight = GetSystemMetrics(SM_CYSCREEN);
        gameX = 0;
        gameY = 0;
    }

    if (Kernel::pid) {
        if (GetPioneerBaseAddress()) {
            virtualaddy = g_pioneerBase;
            std::cout << "[*] Base address (via snapshot): 0x" << std::hex << virtualaddy << std::dec << std::endl;
        }
        else {
            std::cout << "[!] Could not get base address via snapshot!" << std::endl;
            virtualaddy = 0x140000000;
            std::cout << "[*] Using fallback base address: 0x" << std::hex << virtualaddy << std::dec << std::endl;
        }
    }
    else {
        virtualaddy = 0x140000000;
        std::cout << "[*] Using fallback base address: 0x" << std::hex << virtualaddy << std::dec << std::endl;
    }

    Sleep(200);
    Kernel::g_process_base = virtualaddy;

    std::cout << "[+] Game window position: " << gameX << "," << gameY << " Size: " << gameWidth << "x" << gameHeight << std::endl;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"UnrealWindow";

    RegisterClassExW(&wc);

    const HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT,
        wc.lpszClassName,
        L"UnrealWindow",
        WS_POPUP,
        gameX,
        gameY,
        gameWidth,
        gameHeight,
        nullptr,
        nullptr,
        wc.hInstance,
        nullptr
    );

    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);

    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 0;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi = main_scale;
    style.WindowRounding = 12.f;
    style.FrameRounding = 8.f;
    style.GrabRounding = 8.f;
    style.TabRounding = 10.f;
    style.WindowBorderSize = 0.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.08f, 0.95f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.09f, 0.09f, 0.12f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.13f, 0.13f, 0.18f, 1.00f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.13f, 0.18f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.18f, 0.24f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.32f, 0.65f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.20f, 0.55f, 0.95f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.16f, 0.16f, 0.22f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.20f, 0.20f, 0.28f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.32f, 0.65f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.13f, 0.13f, 0.18f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.20f, 0.32f, 0.65f, 1.00f);
    colors[ImGuiCol_TabActive] = ImVec4(0.18f, 0.26f, 0.50f, 1.00f);
    colors[ImGuiCol_Separator] = ImVec4(0.30f, 0.30f, 0.40f, 1.00f);
    colors[ImGuiCol_Text] = ImVec4(0.95f, 0.95f, 0.98f, 1.00f);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);
    ImVec4 clear_color = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    bool done = false;
    menu_visible = true;

    std::cout << "\n[+] Overlay initialized and running" << std::endl;
    std::cout << "[*] Press INSERT to show/hide menu" << std::endl;
    std::cout << "[*] Press END to exit" << std::endl;
    std::cout << "[*] Memory debug info available in 'Memory Debug' tab\n" << std::endl;

    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        if (GetAsyncKeyState(VK_INSERT) & 0x1)
            menu_visible = !menu_visible;

        if (GetAsyncKeyState(VK_END) & 0x1)
            SendMessage(hwnd, WM_CLOSE, 0, 0);

        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (menu_visible) {
            if (exStyle & WS_EX_TRANSPARENT) {
                SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
            }
            ShowWindow(hwnd, SW_SHOW);
        }
        else {
            if (!(exStyle & WS_EX_TRANSPARENT)) {
                SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);
            }
        }

        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        Render(hwnd);

        ImGui::Render();
        const float clear_color_with_alpha[4] = {
            clear_color.x * clear_color.w,
            clear_color.y * clear_color.w,
            clear_color.z * clear_color.w,
            clear_color.w
        };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    g_cpuDriver.Cleanup();

    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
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
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
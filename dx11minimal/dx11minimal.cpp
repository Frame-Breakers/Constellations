#define _CRT_SECURE_NO_WARNINGS

#define LivePT_EditMode true
#define LivePT_WheelEditMode true

#include "Framework/framework.h"
#include <stdexcept>
//#include "math.h"
#include <stdlib.h>
#include <iostream>
//#include <cmath>
#include <sstream>
#include <algorithm>
#include <deque>
#include "Engine/Lib/timer.h"
#include <mmsystem.h> 

HINSTANCE hInst;
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

float starSize = 30;
int startTime;
float circleRadius;
int currentDayIndex = -1;
int currentMonthIndex = -1;
int currentColorIndex = -1;
float camDist = 100;//we have this in camera state

#include "Framework/resource.h"
#include "LevelManagerClass.h"

LevelManagerClass levelManager;

#ifdef _EDITOR // Connecting imgui for main file
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam); // Declaring a handler
#define _BORDERED_WINDOW
#endif

BOOL             InitInstance(HINSTANCE, WindowClass*);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK About(HWND, UINT, WPARAM, LPARAM);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR    lpCmdLine,
    _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2dFactory);
    if (FAILED(hr))
    {
        MessageBoxW(NULL, L"Failed to create D2D factory", L"Error", MB_OK | MB_ICONERROR);
        return -1;
    }

    levelManager = LevelManagerClass();
    levelManager.InitWindow();

    // Perform application initialization:
    if (!InitInstance(hInstance, levelManager.window))
    {
        return FALSE;
    }

    levelManager.Initialize();

    MSG msg = { 0 };

    timer::StartCounter();
#ifdef _EDITOR
    ShowCursor(TRUE);
#else
    ShowCursor(FALSE);
#endif

    // Main message loop:
    while (msg.message != WM_QUIT)
    {
        double time = timer::GetCounter();

        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT) break;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (time >= timer::nextFrameTime)
        {
            timer::lastFrameTime = timer::currentTime;
            timer::currentTime = timer::GetCounter();
            timer::deltaTime = timer::currentTime - timer::lastFrameTime;
            timer::deltaTimeS = timer::deltaTime / 1000;

            //timer::CalcDeltaAverage();
            timer::frameBeginTime = timer::GetCounter();
            timer::nextFrameTime = timer::frameBeginTime + RENDER_DT;

            levelManager.Frame();

            timer::frameEndTime = timer::GetCounter();
            timer::frameRenderingDuration = timer::frameEndTime - timer::frameBeginTime;
        }

        Sleep((DWORD)min(RENDER_DT, max(RENDER_DT - timer::frameRenderingDuration, 0)));
    }

    levelManager.Shutdown();

    return (int) msg.wParam;
}



BOOL InitInstance(HINSTANCE hInstance, WindowClass* window)
{
    hInst = hInstance;

    // Корректное масштабирование для мониторов с высоким DPI
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
    {
        SetProcessDPIAware();
    }

    HBRUSH brush = CreateSolidBrush(RGB(0, 0, 0));

    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInst;
    wcex.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_DX11MINIMAL));
    wcex.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_SMALL));
    wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = brush;
    wcex.lpszClassName = L"EngineWindowClass";

#ifdef _BORDERED_WINDOW
    wcex.style = CS_CLASSDC;
    RegisterClassExW(&wcex);

    int width = GetSystemMetrics(SM_CXSCREEN);
    int height = GetSystemMetrics(SM_CYSCREEN);

    // Размер окна в обычном (неразвернутом) режиме — 80% от экрана
    int normalW = (int)(width * 0.8f);
    int normalH = (int)(height * 0.8f);
    int posX = (width - normalW) / 2;
    int posY = (height - normalH) / 2;

    window->hWnd = CreateWindowW(
        L"EngineWindowClass", L"Engine",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_MAXIMIZE,
        posX, posY, normalW, normalH,
        NULL, NULL, hInst, NULL
    );
#else
    wcex.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    RegisterClassExW(&wcex);

    // Определяем монитор, на котором сейчас находится курсор
    POINT cursorPos;
    GetCursorPos(&cursorPos);
    HMONITOR hMonitor = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTOPRIMARY);

    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfoW(hMonitor, &mi);

    int x = mi.rcMonitor.left;
    int y = mi.rcMonitor.top;
    int width = mi.rcMonitor.right - mi.rcMonitor.left;
    int height = mi.rcMonitor.bottom - mi.rcMonitor.top;

    // Чистый WS_POPUP без WS_MAXIMIZE перекрывает весь монитор вместе с панелью задач
    window->hWnd = CreateWindowW(
        L"EngineWindowClass", L"Engine",
        WS_POPUP | WS_VISIBLE,
        x, y, width, height,
        NULL, NULL, hInst, NULL
    );
#endif

    if (!window->hWnd) return FALSE;

    ShowWindow(window->hWnd, SW_SHOW);
    UpdateWindow(window->hWnd);

    window->InitWindow();

    return TRUE;
}

//
//  FUNCTION: WndProc(HWND, UINT, WPARAM, LPARAM)
//
//  PURPOSE: Processes messages for the main window.
//
//  WM_COMMAND  - process the application menu
//  WM_PAINT    - Paint the main window
//  WM_DESTROY  - post a quit message and return
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
#ifdef _EDITOR
    if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam)) // If ImGui has processed a message, we stop passing it on to the game
        return true;
#endif

    switch (message)
    {
    case WM_KEYDOWN:
#ifndef _EDITOR
        if (wParam == VK_ESCAPE)
        {
            PostQuitMessage(0);
            return 0;
        }
#endif
        break;

    case WM_MOUSEWHEEL:
    {
        float zDelta = GET_WHEEL_DELTA_WPARAM(wParam);
        //Camera::HandleMouseWheel(zDelta);
        break;
    }
    case WM_COMMAND:
    {
        int wmId = LOWORD(wParam);
        switch (wmId)
        {
        case IDM_ABOUT:
            DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
            break;
        case IDM_EXIT:
            DestroyWindow(hWnd);
            break;
        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
        }
        break;
    }
#ifdef _EDITOR
    case WM_SIZE:
    {
        if (wParam != SIZE_MINIMIZED)
        {
            UINT newWidth = LOWORD(lParam);
            UINT newHeight = HIWORD(lParam);

            if (newWidth > 0 && newHeight > 0)
            {
                ImGui_ImplDX11_InvalidateDeviceObjects();
                levelManager.window->UpdateWindow((int)newWidth, (int)newHeight);
                Dx11Resize((int)newWidth, (int)newHeight);
                ImGui_ImplDX11_CreateDeviceObjects();
            }
        }
        break;
    }
#endif
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        EndPaint(hWnd, &ps);
        break;
    }
    case WM_CLOSE:
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// Message handler for about box.
INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
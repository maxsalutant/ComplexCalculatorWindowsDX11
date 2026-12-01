// Dear ImGui: standalone example application for Windows API + DirectX 11

// Learn about Dear ImGui:
// - FAQ                  https://dearimgui.com/faq
// - Getting Started      https://dearimgui.com/getting-started
// - Documentation        https://dearimgui.com/docs (same as your local docs/ folder).
// - Introduction, links and more at the top of imgui.cpp

#include "imgui.h"
#include "ComplexOperations.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <cstdio>
#include <cstring>

// Вспомогательная функция: переводит строку вида "3+4i", "3-4i", "5", "-2i" в объект Complex
Complex ParseComplex(const char* str) {
    char buf[64];
    strncpy_s(buf, str, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    // Заменяем запятые на точки, чтобы корректно считывались дробные числа
    for (int i = 0; buf[i]; i++) {
        if (buf[i] == ',') buf[i] = '.';
    }

    double r = 0.0, im = 0.0;
    if (strchr(buf, 'i') != nullptr) {
        // Считаем формат "a+bi" или "a-bi"
        if (sscanf_s(buf, "%lf%lfi", &r, &im) != 2) {
            // Если введена только мнимая часть, например "4i" или "-4i"
            r = 0.0;
            if (strcmp(buf, "i") == 0 || strcmp(buf, "+i") == 0) im = 1.0;
            else if (strcmp(buf, "-i") == 0) im = -1.0;
            else sscanf_s(buf, "%lfi", &im);
        }
    }
    else {
        // Введена только действительная часть
        sscanf_s(buf, "%lf", &r);
    }
    return Complex(r, im);
}
// Data
static ID3D11Device*            g_pd3dDevice = nullptr;
static ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
static IDXGISwapChain*          g_pSwapChain = nullptr;
static bool                     g_SwapChainOccluded = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;

// Forward declarations of helper functions
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Main code
int main(int, char**)
{
    // Make process DPI aware and obtain main monitor scale
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    // Create application window
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"ImGui Example", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Dear ImGui DirectX11 Example", WS_OVERLAPPEDWINDOW, 100, 100, (int)(1280 * main_scale), (int)(800 * main_scale), nullptr, nullptr, wc.hInstance, nullptr);

    // Initialize Direct3D
    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();
    //style.FontSizeBase = 16.0f;           // Default to 13.0f when unspecified, which allows crisp legacy font for non-4K screens.
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;

    // Setup scaling
    style.ScaleAllSizes(main_scale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = main_scale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Load Fonts
    // - If fonts are not explicitly loaded, Dear ImGui will select an embedded font: either AddFontDefaultVector() or AddFontDefaultBitmap().
    //   This selection is based on (style.FontSizeBase * style.FontScaleMain * style.FontScaleDpi) reaching a threshold.
    // - You can load multiple fonts and use ImGui::PushFont()/PopFont() to select them.
    // - If a file cannot be loaded, AddFont functions will return a nullptr. Please handle those errors in your code (e.g. use an assertion, display an error and quit).
    // - Read 'docs/FONTS.md' for more instructions and details.
    // - Use '#define IMGUI_ENABLE_FREETYPE' in your imconfig file to use FreeType for higher quality font rendering.
    // - Remember that in C/C++ if you want to include a backslash \ in a string literal you need to write a double backslash \\ !
    //io.Fonts->AddFontDefaultVector();
    //io.Fonts->AddFontDefaultBitmap();
    //io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf");
    //io.Fonts->AddFontFromFileTTF("../../misc/fonts/DroidSans.ttf");
    //io.Fonts->AddFontFromFileTTF("../../misc/fonts/Roboto-Medium.ttf");
    //io.Fonts->AddFontFromFileTTF("../../misc/fonts/Cousine-Regular.ttf");
    //ImFont* font = io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\ArialUni.ttf");
    //IM_ASSERT(font != nullptr);

    // Our state
    bool show_demo_window = true;
    bool show_another_window = false;
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

    // Main loop
    bool done = false;
    while (!done)
    {
        // Poll and handle messages (inputs, window resize, etc.)
        // See the WndProc() function below for our to dispatch events to the Win32 backend.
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

        // Handle window being minimized or screen locked
        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        // Handle window resize (we don't resize directly in the WM_SIZE handler)
        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        

        // Интерфейс калькулятора
        {
            static Complex counter; // Хранит полный ответ (real и imagin), по умолчанию 0 + 0i
            static char y[128] = "";

            ImGui::Begin("Complex number calculator");

            ImGui::SetWindowFontScale(1.2f);
            ImGui::TextWrapped("Enter a complex number in algebraic form (a + bi)");

            ImGui::SetWindowFontScale(1.8f);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 13.0f)); // Подгоняет высоту поля под ~50px

            // Разница ширины окна и кнопки (100px) и место под текст справа (~100px)
            float inputWidth = ImGui::GetContentRegionAvail().x - 320.0f;
            if (inputWidth < 150.0f) inputWidth = 150.0f; // минимальный порог при сжатии
            ImGui::SetNextItemWidth(inputWidth);

            // 1. Автофокус при запуске и реакция на клавишу Enter
            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }
            bool enterPressed = ImGui::InputText("##input", y, IM_COUNTOF(y), ImGuiInputTextFlags_EnterReturnsTrue);

            // Ловим нажатие Enter / Numpad Enter, даже если фокус ушёл с поля ввода после клика по кнопкам
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
                (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))) {
                enterPressed = true;
            }

            ImGui::PopStyleVar(); // Возвращаем стандартные отступы

            // Ставим кнопку "=" строго в ту же строку
            ImGui::SameLine();
            ImGui::SetWindowFontScale(2.5f);

            // 2. Срабатывание по клику на "=" ИЛИ по нажатию Enter
            if (ImGui::Button("=", ImVec2(100, 50)) || enterPressed) {
                // Убираем пробелы, если выражение вводили с клавиатуры
                char cleanY[128];
                int j = 0;
                for (int i = 0; y[i] != '\0' && j < 127; i++) {
                    if (y[i] != ' ') cleanY[j++] = y[i];
                }
                cleanY[j] = '\0';

                char leftStr[64] = "", rightStr[64] = "";
                char op = 0;
                bool parsed = false;

                // Вариант А: Ищем формат "(число1) знак (число2)" уже в очищенной строке cleanY
                if (sscanf_s(cleanY, "(%63[^)])%c(%63[^)])", leftStr, (unsigned)sizeof(leftStr), &op, 1, rightStr, (unsigned)sizeof(rightStr)) == 3) {
                    parsed = true;
                }
                // Вариант Б: Ввод с клавиатуры без скобок (например, "3+4i-3+4i" или "5+2i")
                else {
                    const char* posI = strchr(cleanY, 'i');
                    if (posI != nullptr && *(posI + 1) != '\0') {
                        // Если у первого числа есть мнимая часть, знак операции идёт сразу после первой 'i'
                        int splitIdx = (int)(posI - cleanY) + 1;
                        op = cleanY[splitIdx];
                        if ((op == '+' || op == '-' || op == '*' || op == '/') && splitIdx < 64) {
                            strncpy_s(leftStr, cleanY, splitIdx);
                            strcpy_s(rightStr, cleanY + splitIdx + 1);
                            parsed = true;
                        }
                    }
                    else {
                        // Если первое число чисто действительное (без 'i'), ищем первый знак операции после первой цифры
                        for (int i = 1; cleanY[i] != '\0'; i++) {
                            if (cleanY[i] == '+' || cleanY[i] == '-' || cleanY[i] == '*' || cleanY[i] == '/') {
                                op = cleanY[i];
                                if (i < 64) {
                                    strncpy_s(leftStr, cleanY, i);
                                    strcpy_s(rightStr, cleanY + i + 1);
                                    parsed = true;
                                }
                                break;
                            }
                        }
                    }
                }

                if (parsed) {
                    Complex c1 = ParseComplex(leftStr);
                    Complex c2 = ParseComplex(rightStr);

                    if (op == '+') counter = c1 + c2;
                    else if (op == '-') counter = c1 - c2;
                    else if (op == '*') counter = c1 * c2;
                    else if (op == '/') counter = c1 / c2;
                }
            }

            // Вывод результата справа (полное комплексное число)
            ImGui::SetWindowFontScale(1.5f);
            ImGui::SameLine();
            if (counter.getImag() >= 0)
                ImGui::Text("%.2f + %.2fi", counter.getReal(), counter.getImag());
            else
                ImGui::Text("%.2f - %.2fi", counter.getReal(), -counter.getImag());

            // --- Адаптивные кнопки снизу ---
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            float availWidth = ImGui::GetContentRegionAvail().x;
            float spacing = ImGui::GetStyle().ItemSpacing.x;
            float btnHeight = 45.0f;

            // 60% ширины окна под цифры слева, 40% под операции справа
            float leftWidth = availWidth * 0.60f - spacing;
            float rightWidth = availWidth * 0.40f;

            // 1. ЛЕВЫЙ БЛОК: 10 цифр + запятая (сетка 3 колонки)
            ImGui::BeginGroup();
            float numBtnW = (leftWidth - spacing * 2.0f) / 3.0f;
            if (numBtnW < 30.0f) numBtnW = 30.0f;

            const char* numButtons[] = {
                "7", "8", "9",
                "4", "5", "6",
                "1", "2", "3",
                "0", ","
            };

            for (int k = 0; k < 11; k++) {
                // Кнопка "0" занимает 2 колонки для ровной сетки
                float w = (k == 9) ? (numBtnW * 2.0f + spacing) : numBtnW;

                if (ImGui::Button(numButtons[k], ImVec2(w, btnHeight))) {
                    size_t len = strlen(y);
                    if (len + 1 < IM_COUNTOF(y)) {
                        y[len] = *numButtons[k];
                        y[len + 1] = '\0';
                    }
                }

                // Оставляем на той же строке все кнопки, кроме крайних правых в ряду (9, 6, 3 и запятая)
                if (k != 2 && k != 5 && k != 8 && k != 10) {
                    ImGui::SameLine();
                }
            }
            ImGui::EndGroup();

            // Переходим в правую часть окна
            ImGui::SameLine();

            // 2. ПРАВЫЙ БЛОК: операции ("/", "*", "-", "+", "(", ")", "abs", "i", "C", "<-")
            ImGui::BeginGroup();
            float opBtnW = (rightWidth - spacing) / 2.0f;
            if (opBtnW < 40.0f) opBtnW = 40.0f;

            const char* opButtons[] = {
                "/", "*",
                "-", "+",
                "(", ")",
                "abs", "i",
                "C", "<-"
            };

            for (int k = 0; k < 10; k++) {
                if (ImGui::Button(opButtons[k], ImVec2(opBtnW, btnHeight))) {
                    if (strcmp(opButtons[k], "abs") == 0) {
                        // Вызов метода модуля из класса Complex (мнимая часть становится 0)
                        Complex c = ParseComplex(y);
                        counter = Complex(c.abs(), 0.0);
                    }
                    else if (strcmp(opButtons[k], "C") == 0) {
                        // Очистка поля ввода и сброс результата в 0 + 0i
                        *y = '\0';
                        counter = Complex(0.0, 0.0);
                    }
                    else if (strcmp(opButtons[k], "<-") == 0) {
                        // Удаление последнего символа (Backspace)
                        size_t len = strlen(y);
                        if (len > 0) {
                            y[len - 1] = '\0';
                        }
                    }
                    else {
                        size_t len = strlen(y);
                        if (len + 1 < IM_COUNTOF(y)) {
                            y[len] = *opButtons[k];
                            y[len + 1] = '\0';
                        }
                    }
                }

                // По 2 кнопки в строке
                if (k % 2 == 0) {
                    ImGui::SameLine();
                }
            }
            ImGui::EndGroup();

            ImGui::SetWindowFontScale(1.0f);
            ImGui::End();
        }

        // Rendering
        ImGui::Render();
        const float clear_color_with_alpha[4] = { clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        // Present
        HRESULT hr = g_pSwapChain->Present(1, 0);   // Present with vsync
        //HRESULT hr = g_pSwapChain->Present(0, 0); // Present without vsync
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Helper functions

bool CreateDeviceD3D(HWND hWnd)
{
    // Setup swap chain
    // This is a basic setup. Optimally could use e.g. DXGI_SWAP_EFFECT_FLIP_DISCARD and handle fullscreen mode differently. See #8979 for suggestions.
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
    //createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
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

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
// You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
// - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application, or clear/overwrite your copy of the mouse data.
// - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application, or clear/overwrite your copy of the keyboard data.
// Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam); // Queue resize
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

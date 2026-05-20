#pragma execution_character_set("utf-8")

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <objidl.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <uxtheme.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <chrono>

#include <shellapi.h>
#include <shlobj.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <commdlg.h>
#include <commctrl.h>
#include <wininet.h>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "wininet.lib")

using namespace Gdiplus;

HINSTANCE g_hInstance = NULL;

const std::wstring CURRENT_VERSION = L"1.0";
const std::wstring URL_VERSION = L"https://whitecloudk.netlify.app/version.txt";
const std::wstring URL_CHANGES = L"https://whitecloudk.netlify.app/changes.txt";
const std::wstring URL_UPDATE = L"https://whitecloudk.netlify.app/WhiteCloud%20Launcher.exe";

// ==========================================
// ГЛОБАЛЬНЫЙ МЕНЕДЖЕР ОВЕРЛЕЯ
// ==========================================
namespace OverlayManager {
    HWND hOverlay = NULL;
    bool isVisible = false;

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_PAINT) {
            PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
            HBRUSH hBg = CreateSolidBrush(RGB(0, 0, 0)); FillRect(hdc, &rc, hBg); DeleteObject(hBg);
            HBRUSH hb = CreateSolidBrush(RGB(139, 92, 246));
            for (int i = 0; i < 4; i++) { FrameRect(hdc, &rc, hb); InflateRect(&rc, -1, -1); }
            DeleteObject(hb); EndPaint(hwnd, &ps); return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void Init() {
        WNDCLASSW oc = { 0 }; oc.lpfnWndProc = WndProc; oc.hInstance = g_hInstance; oc.lpszClassName = L"WC_OVERLAY_STATIC"; RegisterClassW(&oc);
        hOverlay = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
            L"WC_OVERLAY_STATIC", L"", WS_POPUP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, oc.hInstance, NULL);
        SetLayeredWindowAttributes(hOverlay, RGB(0, 0, 0), 255, LWA_COLORKEY);
    }

    void Show(bool show) {
        if (!hOverlay) return;
        if (show && !isVisible) { ShowWindow(hOverlay, SW_SHOWNOACTIVATE); InvalidateRect(hOverlay, NULL, TRUE); isVisible = true; }
        else if (!show && isVisible) { ShowWindow(hOverlay, SW_HIDE); isVisible = false; }
    }
}

// ==========================================
// СИСТЕМА ТЕМАТИЧЕСКИХ ДИЗАЙНОВ
// ==========================================
struct UITheme {
    Color mainAccent; Color dangerAccent;
    Color bgBase; Color cardBase;
    int cornerRadius; int moonOffsetX; int moonOffsetY;
};

namespace Themes {
    UITheme Launcher = { Color(255, 139, 92, 246), Color(255, 244, 63, 94), Color(255, 9, 9, 11), Color(255, 24, 24, 27), 12, 0, 0 };
    UITheme HoldClicker = { Color(255, 245, 158, 11), Color(255, 239, 68, 68), Color(255, 12, 10, 9), Color(255, 28, 25, 23), 8, 495, 0 };
    UITheme AutoClicker = { Color(255, 16, 185, 129), Color(255, 239, 68, 68), Color(255, 5, 10, 8), Color(255, 15, 23, 20), 8, 0, 305 };
    UITheme Reaper = { Color(255, 220, 38, 38), Color(255, 220, 38, 38), Color(255, 15, 5, 5), Color(255, 25, 10, 10), 12, 575, 290 };
    UITheme Injector = { Color(255, 6, 182, 212), Color(255, 239, 68, 68), Color(255, 8, 15, 25), Color(255, 15, 23, 42), 8, 0, 0 };
}

// ==========================================
// ОБЩИЕ УТИЛИТЫ И ДИЗАЙН-СИСТЕМА
// ==========================================
struct Anim {
    float current = 0.0f; float target = 0.0f; float speed = 0.28f;
    bool tick() {
        if (abs(current - target) > 0.005f) { current += (target - current) * speed; return true; }
        if (current != target) { current = target; return true; }
        return false;
    }
};

struct GDIButton {
    Rect bounds; std::wstring textInactive; std::wstring textActive;
    Anim hover; Anim state; bool isDanger = false;
};

Color LerpColor(Color c1, Color c2, float t) {
    if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
    return Color(255, (BYTE)(c1.GetR() + (c2.GetR() - c1.GetR()) * t), (BYTE)(c1.GetG() + (c2.GetG() - c1.GetG()) * t), (BYTE)(c1.GetB() + (c2.GetB() - c1.GetB()) * t));
}

int ClampAlpha(float alpha) { int a = (int)alpha; if (a < 0) return 0; if (a > 255) return 255; return a; }

void AddRoundRectPath(GraphicsPath& path, int x, int y, int width, int height, int radius) {
    if (radius <= 0) { path.AddRectangle(Rect(x, y, width, height)); return; }
    path.AddArc(x, y, radius * 2, radius * 2, 180, 90); path.AddArc(x + width - radius * 2, y, radius * 2, radius * 2, 270, 90);
    path.AddArc(x + width - radius * 2, y + height - radius * 2, radius * 2, radius * 2, 0, 90); path.AddArc(x, y + height - radius * 2, radius * 2, radius * 2, 90, 90);
    path.CloseFigure();
}

void DrawPremiumTitle(Graphics& g, const std::wstring& text, Font* font, Color baseCol, Color accentCol, PointF pos) {
    std::wstring prefix = L"WhiteCloud";
    SolidBrush baseBrush(baseCol);
    SolidBrush accentBrush(accentCol);
    StringFormat sf(StringFormat::GenericTypographic());

    if (text.find(prefix) == 0) {
        std::wstring suffix = text.substr(prefix.length());
        g.DrawString(prefix.c_str(), -1, font, pos, &sf, &baseBrush);

        RectF bounds;
        g.MeasureString(prefix.c_str(), -1, font, pos, &sf, &bounds);
        pos.X += bounds.Width;

        g.DrawString(suffix.c_str(), -1, font, pos, &sf, &accentBrush);
    }
    else {
        g.DrawString(text.c_str(), -1, font, pos, &sf, &baseBrush);
    }
}

void DrawModernAppBackground(Graphics& g, RECT rc, const std::wstring& title, const UITheme& theme) {
    SolidBrush bgBrush(theme.bgBase); g.FillRectangle(&bgBrush, 0, 0, (INT)rc.right, (INT)rc.bottom);
    int radius = 700;
    GraphicsPath glowPath; glowPath.AddEllipse(theme.moonOffsetX - radius, theme.moonOffsetY - radius, radius * 2, radius * 2);
    PathGradientBrush pgb(&glowPath); pgb.SetCenterPoint(PointF((REAL)theme.moonOffsetX, (REAL)theme.moonOffsetY));
    Color centerColor(50, theme.mainAccent.GetR(), theme.mainAccent.GetG(), theme.mainAccent.GetB());
    Color surroundColor(0, theme.bgBase.GetR(), theme.bgBase.GetG(), theme.bgBase.GetB());
    int count = 1; pgb.SetCenterColor(centerColor); pgb.SetSurroundColors(&surroundColor, &count); g.FillPath(&pgb, &glowPath);

    FontFamily ff(L"Segoe UI");
    Font titleFont(&ff, 24, FontStyleBold, UnitPixel);
    DrawPremiumTitle(g, title, &titleFont, Color(255, 245, 245, 245), theme.mainAccent, PointF(30, 20));
}

void DrawContentCard(Graphics& g, int x, int y, int w, int h, const UITheme& theme) {
    GraphicsPath path; AddRoundRectPath(path, x, y, w, h, theme.cornerRadius);
    SolidBrush cardBrush(theme.cardBase); g.FillPath(&cardBrush, &path);
    Pen borderPen(Color(255, theme.cardBase.GetR() + 15, theme.cardBase.GetG() + 15, theme.cardBase.GetB() + 15), 1.0f); g.DrawPath(&borderPen, &path);
}

void DrawModernButton(Graphics& g, GDIButton& btn, FontFamily* ff, const UITheme& theme) {
    GraphicsPath btnPath; AddRoundRectPath(btnPath, btn.bounds.X, btn.bounds.Y, btn.bounds.Width, btn.bounds.Height, theme.cornerRadius - 2);
    Color accentColor = btn.isDanger ? theme.dangerAccent : theme.mainAccent;
    Color inactiveBg = Color(255, theme.cardBase.GetR() + 10, theme.cardBase.GetG() + 10, theme.cardBase.GetB() + 10);
    Color stateBaseColor = LerpColor(inactiveBg, accentColor, btn.state.current);
    Color hoverHighlight = LerpColor(stateBaseColor, Color(255, 255, 255, 255), btn.hover.current * 0.15f);

    if (btn.hover.current > 0.01f) {
        int glowAlpha = (int)(btn.hover.current * 35);
        Pen glowPen(Color(glowAlpha, accentColor.GetR(), accentColor.GetG(), accentColor.GetB()), 4.0f);
        g.DrawPath(&glowPen, &btnPath);
    }
    SolidBrush bgBrush(hoverHighlight); g.FillPath(&bgBrush, &btnPath);
    Pen borderPen(LerpColor(Color(255, inactiveBg.GetR() + 15, inactiveBg.GetG() + 15, inactiveBg.GetB() + 15), accentColor, (std::max)(btn.hover.current, btn.state.current)), 1.0f);
    g.DrawPath(&borderPen, &btnPath);
    Font btnFont(ff, 13, FontStyleBold, UnitPixel); StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
    RectF textRect((REAL)btn.bounds.X, (REAL)btn.bounds.Y, (REAL)btn.bounds.Width, (REAL)btn.bounds.Height);
    Color txtInactiveFinal = LerpColor(Color(255, 170, 170, 180), Color(255, 255, 255, 255), btn.hover.current);
    Color txtActiveFinal = Color(255, 255, 255, 255);

    if (btn.state.current < 0.99f) {
        SolidBrush b(Color(ClampAlpha((1.0f - btn.state.current) * 255.0f), txtInactiveFinal.GetR(), txtInactiveFinal.GetG(), txtInactiveFinal.GetB()));
        g.DrawString(btn.textInactive.c_str(), -1, &btnFont, textRect, &sf, &b);
    }
    if (btn.state.current > 0.01f) {
        SolidBrush b(Color(ClampAlpha(btn.state.current * 255.0f), txtActiveFinal.GetR(), txtActiveFinal.GetG(), txtActiveFinal.GetB()));
        g.DrawString(btn.textActive.c_str(), -1, &btnFont, textRect, &sf, &b);
    }
}

LRESULT CALLBACK ModernSliderSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    if (msg == WM_PAINT) {
        UITheme* theme = (UITheme*)dwRefData; if (!theme) theme = &Themes::Launcher;
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
        HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBM = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); SelectObject(memDC, memBM);
        {
            Graphics g(memDC); g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush hBg(theme->cardBase); g.FillRectangle(&hBg, 0, 0, rc.right, rc.bottom);
            RECT rcChan; SendMessage(hwnd, TBM_GETCHANNELRECT, 0, (LPARAM)&rcChan); int cy = (rcChan.bottom + rcChan.top) / 2;
            GraphicsPath trackPath; AddRoundRectPath(trackPath, rcChan.left, cy - 1, rcChan.right - rcChan.left, 2, 1);
            SolidBrush trackBrush(Color(255, theme->cardBase.GetR() + 40, theme->cardBase.GetG() + 40, theme->cardBase.GetB() + 40)); g.FillPath(&trackBrush, &trackPath);
            RECT rcThumb; SendMessage(hwnd, TBM_GETTHUMBRECT, 0, (LPARAM)&rcThumb); int thumbX = rcThumb.left + (rcThumb.right - rcThumb.left) / 2;
            GraphicsPath progPath; AddRoundRectPath(progPath, rcChan.left, cy - 1, thumbX - rcChan.left, 2, 1);
            SolidBrush progBrush(theme->mainAccent); g.FillPath(&progBrush, &progPath);
            int radius = 6; SolidBrush shadowBrush(Color(80, 0, 0, 0)); g.FillEllipse(&shadowBrush, thumbX - radius + 1, cy - radius + 1, radius * 2, radius * 2);
            SolidBrush thumbBrush(Color(255, 255, 255, 255)); g.FillEllipse(&thumbBrush, thumbX - radius, cy - radius, radius * 2, radius * 2);
        }
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY); DeleteObject(memBM); DeleteDC(memDC); EndPaint(hwnd, &ps); return 0;
    }
    if (msg == WM_ERASEBKGND) return 1; return DefSubclassProc(hwnd, msg, wp, lp);
}

std::wstring GetKeyNameStr(int vk) {
    if (vk == 0) return L"NONE"; wchar_t name[64]; UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (GetKeyNameTextW(sc << 16, name, 64)) return name; return L"KEY " + std::to_wstring(vk);
}

// ==========================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ОБНОВЛЕНИЯ
// ==========================================
namespace UpdaterUtils {
    std::string WideToUtf8(const std::wstring& wstr) {
        if (wstr.empty()) return std::string();
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
        std::string strTo(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
        return strTo;
    }

    std::wstring HttpDownloadString(const std::wstring& url) {
        std::wstring result;
        HINTERNET hInternet = InternetOpenW(L"WhiteCloudUpdater", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (hInternet) {
            HINTERNET hUrl = InternetOpenUrlW(hInternet, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
            if (hUrl) {
                DWORD statusCode = 0;
                DWORD length = sizeof(statusCode);
                // Проверяем, что сервер вернул код 200 OK (файл найден)
                if (HttpQueryInfoW(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &statusCode, &length, NULL) && statusCode == 200) {
                    char buffer[2048];
                    DWORD bytesRead = 0;
                    std::string tempStr;
                    while (InternetReadFile(hUrl, buffer, sizeof(buffer) - 1, &bytesRead) && bytesRead > 0) {
                        buffer[bytesRead] = '\0';
                        tempStr.append(buffer, bytesRead);
                    }
                    int size_needed = MultiByteToWideChar(CP_UTF8, 0, tempStr.c_str(), (int)tempStr.length(), NULL, 0);
                    if (size_needed > 0) {
                        result.resize(size_needed);
                        MultiByteToWideChar(CP_UTF8, 0, tempStr.c_str(), (int)tempStr.length(), &result[0], size_needed);
                    }
                }
                InternetCloseHandle(hUrl);
            }
            InternetCloseHandle(hInternet);
        }
        return result;
    }

    bool HttpDownloadFile(const std::wstring& url, const std::wstring& filePath) {
        bool success = false;
        HINTERNET hInternet = InternetOpenW(L"WhiteCloudUpdater", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (hInternet) {
            HINTERNET hUrl = InternetOpenUrlW(hInternet, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
            if (hUrl) {
                DWORD statusCode = 0;
                DWORD length = sizeof(statusCode);
                // Проверяем, что сервер вернул код 200 OK
                if (HttpQueryInfoW(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &statusCode, &length, NULL) && statusCode == 200) {
                    HANDLE hFile = CreateFileW(filePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                    if (hFile != INVALID_HANDLE_VALUE) {
                        char buffer[4096];
                        DWORD bytesRead = 0;
                        DWORD bytesWritten = 0;
                        success = true;
                        while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
                            if (!WriteFile(hFile, buffer, bytesRead, &bytesWritten, NULL) || bytesWritten != bytesRead) {
                                success = false;
                                break;
                            }
                        }
                        CloseHandle(hFile);
                    }
                }
                InternetCloseHandle(hUrl);
            }
            InternetCloseHandle(hInternet);
        }
        return success;
    }

    bool IsNewVersionAvailable(const std::wstring& current, const std::wstring& server) {
        if (server.empty()) return false;

        // Если прилетел HTML (например, 404 ошибка), это точно не версия
        if (server.find(L"<html") != std::wstring::npos || server.find(L"<!DOCTYPE") != std::wstring::npos) {
            return false;
        }

        try {
            double curVal = std::stod(current);
            double srvVal = std::stod(server);
            return srvVal > curVal;
        }
        catch (...) {
            // Если парсинг упал (например, кривые данные), обновления нет
            return false;
        }
    }

    std::wstring ParseChangelog(const std::wstring& text, int langIndex) {
        std::wstring targetTag = (langIndex == 1) ? L"[RU]" : L"[EN]";
        std::wstring altTag = (langIndex == 1) ? L"[EN]" : L"[RU]";

        size_t startPos = text.find(targetTag);
        if (startPos == std::wstring::npos) return L"No changelog available.";

        startPos += targetTag.length();
        size_t endPos = text.find(altTag, startPos);

        std::wstring section = (endPos == std::wstring::npos) ? text.substr(startPos) : text.substr(startPos, endPos - startPos);

        size_t first = section.find_first_not_of(L"\r\n ");
        if (first == std::wstring::npos) return L"";
        size_t last = section.find_last_not_of(L"\r\n ");
        return section.substr(first, (last - first + 1));
    }

    void ExecuteSelfReplace(const std::wstring& currentPath, const std::wstring& updatePath) {
        std::wstring batPath = L"updater.bat";
        HANDLE hFile = CreateFileW(batPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD pid = GetCurrentProcessId();
            std::string script =
                "@echo off\n"
                ":loop\n"
                "taskkill /F /PID " + std::to_string(pid) + " >nul 2>&1\n"
                "timeout /t 1 /nobreak >nul\n"
                "del \"" + WideToUtf8(currentPath) + "\"\n"
                "if exist \"" + WideToUtf8(currentPath) + "\" goto loop\n"
                "move \"" + WideToUtf8(updatePath) + "\" \"" + WideToUtf8(currentPath) + "\"\n"
                "start \"\" \"" + WideToUtf8(currentPath) + "\" --updated\n"
                "del \"%~f0\"\n";

            DWORD written;
            WriteFile(hFile, script.c_str(), (DWORD)script.length(), &written, NULL);
            CloseHandle(hFile);

            ShellExecuteW(NULL, L"open", batPath.c_str(), NULL, NULL, SW_HIDE);
        }
    }

    bool CheckUpdatedFlag() {
        int argc;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        bool hasFlag = false;
        if (argv) {
            for (int i = 1; i < argc; ++i) {
                if (wcscmp(argv[i], L"--updated") == 0) {
                    hasFlag = true;
                    break;
                }
            }
            LocalFree(argv);
        }
        return hasFlag;
    }
}

// ==========================================
// 1. HOLD CLICKER
// ==========================================
namespace HoldClickerModule {
    std::atomic<bool> isRunning{ false }; std::atomic<bool> threadActive{ false }; HWND hMainWnd = NULL; std::vector<GDIButton> buttons;
    std::atomic<bool> is_active{ false }; std::atomic<int> click_delay{ 20 }; std::atomic<int> bind_key{ 0 };
    std::atomic<bool> ignore_bind_press{ false };
    bool waiting_for_key = false; float window_alpha = 0.0f;

    void ClickerThreadLogic() {
        timeBeginPeriod(1); bool overlay_visible = false;
        while (threadActive) {
            int key = bind_key.load();
            if (is_active && key != 0) {
                if ((GetAsyncKeyState(key) & 0x8000) != 0) {
                    if (ignore_bind_press) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(2));
                        continue;
                    }
                    if (!overlay_visible) { OverlayManager::Show(true); overlay_visible = true; }
                    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0); mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
                    std::this_thread::sleep_for(std::chrono::milliseconds((std::max)(1, click_delay.load()))); continue;
                }
                else ignore_bind_press = false;
            }
            else ignore_bind_press = false;
            if (overlay_visible) { OverlayManager::Show(false); overlay_visible = false; }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } timeEndPeriod(1);
    }

    void OnPaint(HDC hdc, RECT& rc) {
        Graphics g(hdc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        DrawModernAppBackground(g, rc, L"WhiteCloud Hold Clicker", Themes::HoldClicker); FontFamily ff(L"Segoe UI");
        DrawContentCard(g, 30, 70, 420, 130, Themes::HoldClicker);

        buttons[1].textInactive = waiting_for_key ? L"PRESS ANY KEY..." : L"BIND: " + GetKeyNameStr(bind_key);
        buttons[1].textActive = buttons[1].textInactive;
        for (auto& btn : buttons) DrawModernButton(g, btn, &ff, Themes::HoldClicker);

        DrawContentCard(g, 30, 220, 420, 90, Themes::HoldClicker);
        Font fMain(&ff, 12, FontStyleBold, UnitPixel); SolidBrush whiteBrush(Color(255, 210, 210, 210));
        g.DrawString((L"Delay Speed: " + std::to_wstring(click_delay) + L" ms").c_str(), -1, &fMain, PointF(45.0f, 235.0f), &whiteBrush);
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            buttons.clear();
            buttons.push_back({ Rect(50, 85, 380, 45), L"ENABLE SYSTEM", L"SYSTEM ACTIVE", Anim(), Anim(), false });
            buttons.push_back({ Rect(50, 140, 380, 45), L"", L"", Anim(), Anim(), false });
            HWND hSlider = CreateWindowExW(0, TRACKBAR_CLASSW, NULL, WS_CHILD | WS_VISIBLE | TBS_HORZ, 40, 260, 400, 30, hwnd, (HMENU)100, NULL, NULL);
            SendMessageW(hSlider, TBM_SETRANGE, TRUE, MAKELPARAM(1, 100)); SendMessageW(hSlider, TBM_SETPOS, TRUE, 20);
            SetWindowSubclass(hSlider, ModernSliderSubclass, 0, (DWORD_PTR)&Themes::HoldClicker);
            window_alpha = 0.0f; SetTimer(hwnd, 1, 16, NULL); BOOL value = TRUE; DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_TIMER: {
            bool dirty = false;
            if (window_alpha < 1.0f) { window_alpha += 0.2f; if (window_alpha > 0.99f) window_alpha = 1.0f; SetLayeredWindowAttributes(hwnd, 0, (BYTE)(window_alpha * 255), LWA_ALPHA); dirty = true; }
            buttons[0].state.target = is_active ? 1.0f : 0.0f;
            for (auto& btn : buttons) { if (btn.hover.tick()) dirty = true; if (btn.state.tick()) dirty = true; }
            if (dirty) InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_MOUSEMOVE: { POINT pt = { LOWORD(lp), HIWORD(lp) }; for (auto& btn : buttons) { float tgt = (pt.x >= btn.bounds.X && pt.x <= btn.bounds.X + btn.bounds.Width && pt.y >= btn.bounds.Y && pt.y <= btn.bounds.Y + btn.bounds.Height) ? 1.0f : 0.0f; if (btn.hover.target != tgt) btn.hover.target = tgt; } return 0; }
        case WM_LBUTTONDOWN: { SetFocus(hwnd); POINT pt = { LOWORD(lp), HIWORD(lp) }; for (size_t i = 0; i < buttons.size(); ++i) { if (pt.x >= buttons[i].bounds.X && pt.x <= buttons[i].bounds.X + buttons[i].bounds.Width && pt.y >= buttons[i].bounds.Y && pt.y <= buttons[i].bounds.Y + buttons[i].bounds.Height) { if (i == 0) is_active = !is_active; if (i == 1) waiting_for_key = true; InvalidateRect(hwnd, NULL, FALSE); } } return 0; }
        case WM_HSCROLL: if ((HWND)lp == GetDlgItem(hwnd, 100)) { int pos = (int)SendMessage((HWND)lp, TBM_GETPOS, 0, 0); click_delay = (pos < 1) ? 1 : pos; InvalidateRect(hwnd, NULL, FALSE); } break;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: if (waiting_for_key) { bind_key = (int)wp; waiting_for_key = false; ignore_bind_press = true; InvalidateRect(hwnd, NULL, FALSE); } return 0;
        case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); SelectObject(memDC, memBitmap); OnPaint(memDC, rc); BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY); DeleteObject(memBitmap); DeleteDC(memDC); EndPaint(hwnd, &ps); return 0; }
        case WM_DESTROY: threadActive = false; isRunning = false; hMainWnd = NULL; PostQuitMessage(0); return 0;
        } return DefWindowProcW(hwnd, msg, wp, lp);
    }
    void Start() {
        if (isRunning) return; isRunning = true; threadActive = true;
        std::thread([]() { std::thread(ClickerThreadLogic).detach(); HINSTANCE hInst = g_hInstance; WNDCLASSW wc = { 0 }; wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"WC_HOLD_CLICKER"; WNDCLASSW tmp; if (!GetClassInfoW(hInst, L"WC_HOLD_CLICKER", &tmp)) RegisterClassW(&wc); hMainWnd = CreateWindowExW(WS_EX_LAYERED, L"WC_HOLD_CLICKER", L"WhiteCloud Hold Clicker", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 495, 365, NULL, NULL, hInst, NULL); SetLayeredWindowAttributes(hMainWnd, 0, 0, LWA_ALPHA); ShowWindow(hMainWnd, SW_SHOW); UpdateWindow(hMainWnd); MSG m; while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); } }).detach();
    }
    void Stop() { if (hMainWnd) SendMessage(hMainWnd, WM_CLOSE, 0, 0); }
}

// ==========================================
// 2. AUTO CLICKER
// ==========================================
namespace AutoClickerModule {
    std::atomic<bool> isRunning{ false }; std::atomic<bool> threadActive{ false }; HWND hMainWnd = NULL; HHOOK g_hHook = NULL; std::vector<GDIButton> buttons;
    bool is_active = false; bool is_clicking = false; int bind_key = 0; int click_delay = 10; bool waiting_for_key = false; float window_alpha = 0.0f;

    void ClickerThread() {
        timeBeginPeriod(1);
        while (threadActive) {
            if (is_active && is_clicking && bind_key != 0) { INPUT in = { 0 }; in.type = INPUT_MOUSE; in.mi.dwFlags = MOUSEEVENTF_LEFTDOWN; SendInput(1, &in, sizeof(INPUT)); in.mi.dwFlags = MOUSEEVENTF_LEFTUP; SendInput(1, &in, sizeof(INPUT)); Sleep(click_delay > 0 ? click_delay : 1); }
            else Sleep(10);
        } timeEndPeriod(1);
    }
    LRESULT CALLBACK GlobalKeyHook(int nCode, WPARAM wParam, LPARAM lParam) {
        static bool key_was_down = false;
        if (nCode == HC_ACTION) {
            KBDLLHOOKSTRUCT* p = (KBDLLHOOKSTRUCT*)lParam;
            if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                if (waiting_for_key) {
                    bind_key = p->vkCode; waiting_for_key = false; key_was_down = true;
                    if (hMainWnd) InvalidateRect(hMainWnd, NULL, FALSE); return 1;
                }
                if (is_active && bind_key != 0 && p->vkCode == bind_key) {
                    if (!key_was_down) { is_clicking = !is_clicking; OverlayManager::Show(is_clicking); key_was_down = true; if (hMainWnd) InvalidateRect(hMainWnd, NULL, FALSE); }
                }
            }
            else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) { if (p->vkCode == bind_key) key_was_down = false; }
        }
        return CallNextHookEx(g_hHook, nCode, wParam, lParam);
    }
    void OnPaint(HDC hdc, RECT& rc) {
        Graphics g(hdc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        DrawModernAppBackground(g, rc, L"WhiteCloud Auto Clicker", Themes::AutoClicker); FontFamily ff(L"Segoe UI");

        DrawContentCard(g, 30, 70, 420, 80, Themes::AutoClicker);
        buttons[1].textInactive = waiting_for_key ? L"PRESS..." : L"BIND: " + GetKeyNameStr(bind_key);
        buttons[1].textActive = buttons[1].textInactive;
        for (auto& btn : buttons) DrawModernButton(g, btn, &ff, Themes::AutoClicker);

        DrawContentCard(g, 30, 165, 420, 80, Themes::AutoClicker);
        Font fMain(&ff, 12, FontStyleBold, UnitPixel); SolidBrush whiteBrush(Color(255, 210, 210, 210));
        g.DrawString((L"Click Delay: " + std::to_wstring(click_delay) + L" ms").c_str(), -1, &fMain, PointF(45.0f, 180.0f), &whiteBrush);

        Color stateColor = is_clicking ? Themes::AutoClicker.mainAccent : Color(255, 100, 100, 105);
        SolidBrush stateBrush(stateColor); g.DrawString(is_clicking ? L"STATE: SPAMMING" : L"STATE: IDLE", -1, &fMain, PointF(290.0f, 180.0f), &stateBrush);
    }
    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            buttons.clear();
            buttons.push_back({ Rect(50, 85, 190, 45), L"OFF", L"ACTIVE", Anim(), Anim(), false });
            buttons.push_back({ Rect(250, 85, 180, 45), L"", L"", Anim(), Anim(), false });
            HWND hSlider = CreateWindowExW(0, TRACKBAR_CLASSW, NULL, WS_CHILD | WS_VISIBLE | TBS_HORZ, 40, 205, 400, 30, hwnd, (HMENU)100, NULL, NULL); SendMessageW(hSlider, TBM_SETRANGE, TRUE, MAKELPARAM(1, 100)); SendMessageW(hSlider, TBM_SETPOS, TRUE, 10);
            SetWindowSubclass(hSlider, ModernSliderSubclass, 0, (DWORD_PTR)&Themes::AutoClicker); window_alpha = 0.0f; SetTimer(hwnd, 1, 16, NULL); BOOL value = TRUE; DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_TIMER: {
            bool dirty = false;
            if (window_alpha < 1.0f) { window_alpha += 0.2f; if (window_alpha > 0.99f) window_alpha = 1.0f; SetLayeredWindowAttributes(hwnd, 0, (BYTE)(window_alpha * 255), LWA_ALPHA); dirty = true; }
            buttons[0].state.target = is_active ? 1.0f : 0.0f;
            for (auto& btn : buttons) { if (btn.hover.tick()) dirty = true; if (btn.state.tick()) dirty = true; }
            if (dirty) InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_MOUSEMOVE: { POINT pt = { LOWORD(lp), HIWORD(lp) }; for (auto& btn : buttons) btn.hover.target = (pt.x >= btn.bounds.X && pt.x <= btn.bounds.X + btn.bounds.Width && pt.y >= btn.bounds.Y && pt.y <= btn.bounds.Y + btn.bounds.Height) ? 1.0f : 0.0f; return 0; }
        case WM_LBUTTONDOWN: { SetFocus(hwnd); POINT pt = { LOWORD(lp), HIWORD(lp) }; for (size_t i = 0; i < buttons.size(); ++i) { if (pt.x >= buttons[i].bounds.X && pt.x <= buttons[i].bounds.X + buttons[i].bounds.Width && pt.y >= buttons[i].bounds.Y && pt.y <= buttons[i].bounds.Y + buttons[i].bounds.Height) { if (i == 0) { is_active = !is_active; if (!is_active) { is_clicking = false; OverlayManager::Show(false); } } if (i == 1) waiting_for_key = true; InvalidateRect(hwnd, NULL, FALSE); } } return 0; }
        case WM_HSCROLL: if ((HWND)lp == GetDlgItem(hwnd, 100)) { int pos = (int)SendMessage((HWND)lp, TBM_GETPOS, 0, 0); click_delay = (pos < 1) ? 1 : pos; InvalidateRect(hwnd, NULL, FALSE); } break;
        case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); SelectObject(memDC, memBitmap); OnPaint(memDC, rc); BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY); DeleteObject(memBitmap); DeleteDC(memDC); EndPaint(hwnd, &ps); return 0; }
        case WM_DESTROY: threadActive = false; isRunning = false; hMainWnd = NULL; PostQuitMessage(0); return 0;
        } return DefWindowProcW(hwnd, msg, wp, lp);
    }
    void Start() {
        if (isRunning) return; isRunning = true; threadActive = true; g_hHook = SetWindowsHookExW(WH_KEYBOARD_LL, GlobalKeyHook, g_hInstance, 0);
        std::thread([]() { std::thread(ClickerThread).detach(); HINSTANCE hInst = g_hInstance; WNDCLASSW wc = { 0 }; wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"WC_AUTO_CLICKER"; WNDCLASSW tmp; if (!GetClassInfoW(hInst, L"WC_AUTO_CLICKER", &tmp)) RegisterClassW(&wc); hMainWnd = CreateWindowExW(WS_EX_LAYERED, L"WC_AUTO_CLICKER", L"WhiteCloud Auto Clicker", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 495, 305, NULL, NULL, hInst, NULL); SetLayeredWindowAttributes(hMainWnd, 0, 0, LWA_ALPHA); ShowWindow(hMainWnd, SW_SHOW); UpdateWindow(hMainWnd); MSG m; while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); } }).detach();
    }
    void Stop() { threadActive = false; if (g_hHook) { UnhookWindowsHookEx(g_hHook); g_hHook = NULL; } OverlayManager::Show(false); if (hMainWnd) SendMessage(hMainWnd, WM_CLOSE, 0, 0); }
}

// ==========================================
// 3. REAPER
// ==========================================
namespace ReaperModule {
    std::atomic<bool> isRunning{ false }; HWND hMainWnd = NULL; float window_alpha = 0.0f; std::vector<GDIButton> buttons; bool is_active = true; bool waiting_for_key = false; UINT current_key = 0x58; UINT current_mod = MOD_ALT;
    void UpdateHotkey(HWND hwnd) { UnregisterHotKey(hwnd, 1); if (is_active && current_key != 0) RegisterHotKey(hwnd, 1, current_mod, current_key); }
    void ReapProcess() {
        if (!is_active) return; HWND target = GetForegroundWindow(); DWORD currentPid = GetCurrentProcessId(); DWORD targetPid; GetWindowThreadProcessId(target, &targetPid);
        if (targetPid == currentPid || target == GetShellWindow()) return; HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, targetPid);
        if (hProc) { wchar_t procName[MAX_PATH]; DWORD size = MAX_PATH; if (QueryFullProcessImageNameW(hProc, 0, procName, &size)) { std::wstring path(procName); size_t lastSlash = path.find_last_of(L"\\"); std::wstring fileName = (lastSlash != std::wstring::npos) ? path.substr(lastSlash + 1) : path; if (_wcsicmp(fileName.c_str(), L"explorer.exe") == 0) { CloseHandle(hProc); return; } } TerminateProcess(hProc, 0); CloseHandle(hProc); }
    }
    std::wstring GetFullBindName() { std::wstring res = L""; if (current_mod & MOD_CONTROL) res += L"CTRL + "; if (current_mod & MOD_SHIFT) res += L"SHIFT + "; if (current_mod & MOD_ALT) res += L"ALT + "; wchar_t name[64]; UINT scanCode = MapVirtualKey(current_key, MAPVK_VK_TO_VSC); if (GetKeyNameTextW(scanCode << 16, name, 64)) res += name; else res += L"KEY " + std::to_wstring(current_key); return res; }
    void OnPaint(HDC hdc, RECT& rc) {
        Graphics g(hdc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        DrawModernAppBackground(g, rc, L"WhiteCloud Reaper", Themes::Reaper); FontFamily ff(L"Segoe UI");
        DrawContentCard(g, 30, 70, 500, 160, Themes::Reaper);

        buttons[1].textInactive = waiting_for_key ? L"PRESS KEYS..." : L"HOTKEY: " + GetFullBindName();
        buttons[1].textActive = buttons[1].textInactive;
        for (auto& btn : buttons) DrawModernButton(g, btn, &ff, Themes::Reaper);
    }
    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            UpdateHotkey(hwnd); buttons.clear();
            buttons.push_back({ Rect(50, 90, 460, 50), L"STATUS: DISARMED", L"STATUS: ARMED", Anim(), Anim(), false });
            buttons.push_back({ Rect(50, 155, 460, 50), L"", L"", Anim(), Anim(), false });
            window_alpha = 0.0f; SetTimer(hwnd, 1, 16, NULL); BOOL value = TRUE; DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_TIMER: {
            bool dirty = false;
            if (window_alpha < 1.0f) { window_alpha += 0.2f; if (window_alpha > 0.99f) window_alpha = 1.0f; SetLayeredWindowAttributes(hwnd, 0, (BYTE)(window_alpha * 255), LWA_ALPHA); dirty = true; }
            buttons[0].state.target = is_active ? 1.0f : 0.0f;
            for (auto& btn : buttons) { if (btn.hover.tick()) dirty = true; if (btn.state.tick()) dirty = true; }
            if (dirty) InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_MOUSEMOVE: { POINT pt = { LOWORD(lp), HIWORD(lp) }; for (auto& btn : buttons) btn.hover.target = (pt.x >= btn.bounds.X && pt.x <= btn.bounds.X + btn.bounds.Width && pt.y >= btn.bounds.Y && pt.y <= btn.bounds.Y + btn.bounds.Height) ? 1.0f : 0.0f; return 0; }
        case WM_LBUTTONDOWN: { SetFocus(hwnd); POINT pt = { LOWORD(lp), HIWORD(lp) }; for (size_t i = 0; i < buttons.size(); ++i) { if (pt.x >= buttons[i].bounds.X && pt.x <= buttons[i].bounds.X + buttons[i].bounds.Width && pt.y >= buttons[i].bounds.Y && pt.y <= buttons[i].bounds.Y + buttons[i].bounds.Height) { if (i == 0) { is_active = !is_active; UpdateHotkey(hwnd); } if (i == 1) { waiting_for_key = true; current_mod = 0; } InvalidateRect(hwnd, NULL, FALSE); } } return 0; }
        case WM_KEYDOWN: case WM_SYSKEYDOWN: if (waiting_for_key) { UINT vk = (UINT)wp; if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL) current_mod |= MOD_CONTROL; else if (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) current_mod |= MOD_ALT; else if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) current_mod |= MOD_SHIFT; else { current_key = vk; waiting_for_key = false; UpdateHotkey(hwnd); } InvalidateRect(hwnd, NULL, FALSE); } return 0;
        case WM_HOTKEY: ReapProcess(); return 0;
        case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); SelectObject(memDC, memBitmap); OnPaint(memDC, rc); BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY); DeleteObject(memBitmap); DeleteDC(memDC); EndPaint(hwnd, &ps); return 0; }
        case WM_DESTROY: UnregisterHotKey(hwnd, 1); isRunning = false; hMainWnd = NULL; PostQuitMessage(0); return 0;
        } return DefWindowProcW(hwnd, msg, wp, lp);
    }
    void Start() {
        if (isRunning) return; isRunning = true;
        std::thread([]() { HINSTANCE hInst = g_hInstance; WNDCLASS wc = { 0 }; wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = TEXT("WC_REAPER_ULTRA_FAST"); WNDCLASS tmp; if (!GetClassInfo(hInst, TEXT("WC_REAPER_ULTRA_FAST"), &tmp)) RegisterClass(&wc); hMainWnd = CreateWindowEx(WS_EX_LAYERED, TEXT("WC_REAPER_ULTRA_FAST"), TEXT("WhiteCloud Reaper"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 575, 290, NULL, NULL, hInst, NULL); SetLayeredWindowAttributes(hMainWnd, 0, 0, LWA_ALPHA); ShowWindow(hMainWnd, SW_SHOW); UpdateWindow(hMainWnd); MSG m; while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); } }).detach();
    }
    void Stop() { if (hMainWnd) SendMessage(hMainWnd, WM_CLOSE, 0, 0); }
}

// ==========================================
// 4. INJECTOR
// ==========================================
namespace InjectorModule {
    wchar_t selectedDllPath[MAX_PATH] = L"NO FILE SELECTED"; wchar_t selectedProcName[256] = L"NO PROCESS SELECTED"; DWORD targetPid = 0; HWND hProcMgr = NULL; HWND hMainWnd = NULL; std::atomic<bool> isRunning{ false }; float window_alpha = 0.0f; std::vector<GDIButton> buttons; struct ProcInfo { std::wstring name; DWORD pid; }; std::vector<ProcInfo> allProcs;
    bool set_debug_privilege(bool enable) { HANDLE hToken; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) return false; LUID luid; if (!LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &luid)) { CloseHandle(hToken); return false; } TOKEN_PRIVILEGES tp; tp.PrivilegeCount = 1; tp.Privileges[0].Luid = luid; tp.Privileges[0].Attributes = enable ? SE_PRIVILEGE_ENABLED : 0; AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(TOKEN_PRIVILEGES), NULL, NULL); CloseHandle(hToken); return true; }
    bool perform_injection(DWORD pid, const wchar_t* dllPath) {
        if (pid == 0 || wcscmp(dllPath, L"NO FILE SELECTED") == 0) return false; set_debug_privilege(true); wchar_t fullPath[MAX_PATH]; GetFullPathNameW(dllPath, MAX_PATH, fullPath, NULL); HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid); if (!hProc || hProc == INVALID_HANDLE_VALUE) { MessageBoxW(hMainWnd, L"Failed to open process (Run as Admin!)", L"Error", MB_OK | MB_ICONERROR); return false; } char dllPathA[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, fullPath, -1, dllPathA, MAX_PATH, NULL, NULL); void* loc = VirtualAllocEx(hProc, NULL, MAX_PATH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!loc) { CloseHandle(hProc); return false; } WriteProcessMemory(hProc, loc, dllPathA, strlen(dllPathA) + 1, NULL); HANDLE hThread = CreateRemoteThread(hProc, NULL, 0, (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"), loc, 0, NULL); if (hThread) { WaitForSingleObject(hThread, INFINITE); DWORD exitCode = 0; GetExitCodeThread(hThread, &exitCode); CloseHandle(hThread); CloseHandle(hProc); if (exitCode == 0) { MessageBoxW(hMainWnd, L"LoadLibrary failed (Check DLL architecture)", L"Error", MB_OK | MB_ICONERROR); return false; } MessageBoxW(hMainWnd, L"Successfully injected!", L"WhiteCloud", MB_OK | MB_ICONINFORMATION); return true; } CloseHandle(hProc); return false;
    }
    bool has_visible_window(DWORD pid) { struct EnData { DWORD pid; bool visible; } data = { pid, false }; EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL { EnData* d = (EnData*)lp; DWORD p; GetWindowThreadProcessId(hwnd, &p); if (p == d->pid && IsWindowVisible(hwnd) && GetWindowTextLengthW(hwnd) > 0) { d->visible = true; return FALSE; } return TRUE; }, (LPARAM)&data); return data.visible; }
    void ScanProcesses() { allProcs.clear(); HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W pe = { sizeof(pe) }; if (Process32FirstW(hSnap, &pe)) { do { if (pe.th32ProcessID != GetCurrentProcessId() && has_visible_window(pe.th32ProcessID)) { allProcs.push_back({ pe.szExeFile, pe.th32ProcessID }); } } while (Process32NextW(hSnap, &pe)); } CloseHandle(hSnap); std::sort(allProcs.begin(), allProcs.end(), [](const ProcInfo& a, const ProcInfo& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; }); }
    void RefreshProcList(HWND hList, const wchar_t* filter) { ListView_DeleteAllItems(hList); int idx = 0; for (const auto& p : allProcs) { std::wstring s = p.name, f = filter; std::transform(s.begin(), s.end(), s.begin(), ::towlower); std::transform(f.begin(), f.end(), f.begin(), ::towlower); if (f.empty() || s.find(f) != std::wstring::npos) { LVITEMW lvi = { 0 }; lvi.mask = LVIF_TEXT; lvi.iItem = idx; lvi.pszText = (LPWSTR)p.name.c_str(); SendMessageW(hList, LVM_INSERTITEMW, 0, (LPARAM)&lvi); wchar_t ps[32]; swprintf_s(ps, L"%d", p.pid); LVITEMW lviSub = { 0 }; lviSub.iSubItem = 1; lviSub.pszText = ps; SendMessageW(hList, LVM_SETITEMTEXTW, idx, (LPARAM)&lviSub); idx++; } } }
    LRESULT CALLBACK ProcListWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        static HWND hList, hSearch; COLORREF bgRef = RGB(Themes::Injector.bgBase.GetR(), Themes::Injector.bgBase.GetG(), Themes::Injector.bgBase.GetB()); COLORREF cardRef = RGB(Themes::Injector.cardBase.GetR(), Themes::Injector.cardBase.GetG(), Themes::Injector.cardBase.GetB());
        switch (msg) {
        case WM_CREATE: {
            hList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_VISIBLE | WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_NOCOLUMNHEADER, 10, 10, 315, 300, hwnd, NULL, NULL, NULL); SetWindowTheme(hList, L"DarkMode_Explorer", NULL); SendMessage(hList, LVM_SETBKCOLOR, 0, (LPARAM)bgRef); SendMessage(hList, LVM_SETTEXTCOLOR, 0, (LPARAM)RGB(230, 230, 230)); SendMessage(hList, LVM_SETTEXTBKCOLOR, 0, (LPARAM)bgRef); ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER); LVCOLUMNW col = { 0 }; col.mask = LVCF_WIDTH; col.cx = 210; SendMessageW(hList, LVM_INSERTCOLUMNW, 0, (LPARAM)&col); col.cx = 80; SendMessageW(hList, LVM_INSERTCOLUMNW, 1, (LPARAM)&col);
            CreateWindowW(L"STATIC", L"SEARCH:", WS_VISIBLE | WS_CHILD, 10, 325, 60, 20, hwnd, NULL, NULL, NULL); hSearch = CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL | WS_BORDER, 75, 323, 145, 22, hwnd, (HMENU)2004, NULL, NULL); CreateWindowW(L"BUTTON", L"REFRESH", WS_VISIBLE | WS_CHILD, 230, 320, 95, 28, hwnd, (HMENU)2005, NULL, NULL); CreateWindowW(L"BUTTON", L"SELECT", WS_VISIBLE | WS_CHILD, 10, 375, 150, 40, hwnd, (HMENU)2002, NULL, NULL); CreateWindowW(L"BUTTON", L"CLOSE", WS_VISIBLE | WS_CHILD, 175, 375, 150, 40, hwnd, (HMENU)2003, NULL, NULL);
            ScanProcesses(); RefreshProcList(hList, L""); break;
        }
        case WM_CTLCOLORSTATIC: { SetTextColor((HDC)wp, RGB(180, 180, 180)); SetBkColor((HDC)wp, bgRef); return (LRESULT)CreateSolidBrush(bgRef); } case WM_CTLCOLOREDIT: { SetTextColor((HDC)wp, RGB(240, 240, 240)); SetBkColor((HDC)wp, cardRef); return (LRESULT)CreateSolidBrush(cardRef); }
        case WM_COMMAND: if (HIWORD(wp) == EN_CHANGE) { wchar_t f[256]; GetWindowTextW(hSearch, f, 256); RefreshProcList(hList, f); } if (LOWORD(wp) == 2005) { ScanProcesses(); wchar_t f[256]; GetWindowTextW(hSearch, f, 256); RefreshProcList(hList, f); } if (LOWORD(wp) == 2002) { int i = ListView_GetNextItem(hList, -1, LVNI_SELECTED); if (i != -1) { LVITEMW lvi0 = { 0 }; lvi0.iSubItem = 0; lvi0.cchTextMax = 256; lvi0.pszText = selectedProcName; SendMessageW(hList, LVM_GETITEMTEXTW, i, (LPARAM)&lvi0); wchar_t pb[32]; LVITEMW lvi1 = { 0 }; lvi1.iSubItem = 1; lvi1.cchTextMax = 32; lvi1.pszText = pb; SendMessageW(hList, LVM_GETITEMTEXTW, i, (LPARAM)&lvi1); targetPid = wcstoul(pb, NULL, 10); hProcMgr = NULL; DestroyWindow(hwnd); if (hMainWnd) InvalidateRect(hMainWnd, NULL, FALSE); } } if (LOWORD(wp) == 2003) { hProcMgr = NULL; DestroyWindow(hwnd); } break;
        case WM_CLOSE: hProcMgr = NULL; DestroyWindow(hwnd); break;
        } return DefWindowProcW(hwnd, msg, wp, lp);
    }
    void OnPaint(HDC hdc, RECT& rc) {
        Graphics g(hdc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        DrawModernAppBackground(g, rc, L"WhiteCloud Injector", Themes::Injector); FontFamily ff(L"Segoe UI"); Font subFont(&ff, 13, FontStyleBold, UnitPixel);
        DrawContentCard(g, 30, 70, 420, 150, Themes::Injector);
        SolidBrush dimBrush(Color(255, 150, 160, 180)); g.DrawString(selectedProcName, -1, &subFont, PointF(230, 95), &dimBrush);
        std::wstring shortDll = selectedDllPath; if (shortDll.length() > 25) shortDll = L"..." + shortDll.substr(shortDll.length() - 22);
        g.DrawString(shortDll.c_str(), -1, &subFont, PointF(230, 165), &dimBrush);
        for (auto& btn : buttons) DrawModernButton(g, btn, &ff, Themes::Injector);
    }
    LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            buttons.clear();
            buttons.push_back({ Rect(45, 85, 170, 40), L"SELECT PROC", L"SELECT PROC", Anim(), Anim(), false });
            buttons.push_back({ Rect(45, 155, 170, 40), L"SELECT DLL", L"SELECT DLL", Anim(), Anim(), false });
            buttons.push_back({ Rect(30, 240, 420, 50), L"INJECT", L"INJECT", Anim(), Anim(), false }); window_alpha = 0.0f; SetTimer(hwnd, 1, 16, NULL); BOOL value = TRUE; DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_TIMER: {
            bool dirty = false;
            if (window_alpha < 1.0f) { window_alpha += 0.2f; if (window_alpha > 0.99f) window_alpha = 1.0f; SetLayeredWindowAttributes(hwnd, 0, (BYTE)(window_alpha * 255), LWA_ALPHA); dirty = true; }
            for (auto& btn : buttons) { if (btn.hover.tick()) dirty = true; }
            if (dirty) InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_MOUSEMOVE: { POINT pt = { LOWORD(lp), HIWORD(lp) }; for (auto& btn : buttons) btn.hover.target = (pt.x >= btn.bounds.X && pt.x <= btn.bounds.X + btn.bounds.Width && pt.y >= btn.bounds.Y && pt.y <= btn.bounds.Y + btn.bounds.Height) ? 1.0f : 0.0f; return 0; }
        case WM_LBUTTONDOWN: { SetFocus(hwnd); POINT pt = { LOWORD(lp), HIWORD(lp) }; for (size_t i = 0; i < buttons.size(); ++i) { if (pt.x >= buttons[i].bounds.X && pt.x <= buttons[i].bounds.X + buttons[i].bounds.Width && pt.y >= buttons[i].bounds.Y && pt.y <= buttons[i].bounds.Y + buttons[i].bounds.Height) { if (i == 0 && !hProcMgr) { WNDCLASSW wcP = { 0 }; wcP.lpfnWndProc = ProcListWndProc; wcP.lpszClassName = L"WC_INJ_MGR_V1"; wcP.hbrBackground = CreateSolidBrush(RGB(Themes::Injector.bgBase.GetR(), Themes::Injector.bgBase.GetG(), Themes::Injector.bgBase.GetB())); wcP.hInstance = g_hInstance; RegisterClassW(&wcP); hProcMgr = CreateWindowExW(0, L"WC_INJ_MGR_V1", L"Process Manager", WS_POPUP | WS_VISIBLE | WS_BORDER, 400, 200, 335, 430, hwnd, NULL, NULL, NULL); BOOL value = TRUE; DwmSetWindowAttribute(hProcMgr, 20, &value, sizeof(value)); } if (i == 1) { OPENFILENAMEW ofn = { sizeof(ofn) }; wchar_t szF[MAX_PATH] = { 0 }; ofn.hwndOwner = hwnd; ofn.lpstrFile = szF; ofn.nMaxFile = MAX_PATH; ofn.lpstrFilter = L"DLL Files\0*.dll\0"; if (GetOpenFileNameW(&ofn)) { wcscpy_s(selectedDllPath, szF); InvalidateRect(hwnd, NULL, FALSE); } } if (i == 2) perform_injection(targetPid, selectedDllPath); } } return 0; }
        case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); SelectObject(memDC, memBitmap); OnPaint(memDC, rc); BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY); DeleteObject(memBitmap); DeleteDC(memDC); EndPaint(hwnd, &ps); return 0; }
        case WM_DESTROY: if (hProcMgr) DestroyWindow(hProcMgr); isRunning = false; hMainWnd = NULL; PostQuitMessage(0); return 0;
        } return DefWindowProcW(hwnd, msg, wp, lp);
    }
    void Start() {
        if (isRunning) return; isRunning = true;
        std::thread([]() { INITCOMMONCONTROLSEX icex; icex.dwSize = sizeof(INITCOMMONCONTROLSEX); icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES; InitCommonControlsEx(&icex); HINSTANCE hInst = g_hInstance; WNDCLASSW wc = { 0 }; wc.lpfnWndProc = MainWndProc; wc.hInstance = hInst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"WHITECLOUD_INJ_MAIN"; WNDCLASSW tmp; if (!GetClassInfoW(hInst, L"WHITECLOUD_INJ_MAIN", &tmp)) RegisterClassW(&wc); hMainWnd = CreateWindowExW(WS_EX_LAYERED, L"WHITECLOUD_INJ_MAIN", L"WhiteCloud Injector", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 495, 350, NULL, NULL, hInst, NULL); SetLayeredWindowAttributes(hMainWnd, 0, 0, LWA_ALPHA); ShowWindow(hMainWnd, SW_SHOW); UpdateWindow(hMainWnd); MSG m; while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); } }).detach();
    }
    void Stop() { if (hMainWnd) SendMessage(hMainWnd, WM_CLOSE, 0, 0); }
}

// ==========================================
// 5. ГРАФИЧЕСКИЙ ИНТЕРФЕЙС ЛОАДЕРА
// ==========================================
enum class AppType { HOLD_CLICKER, AUTO_CLICKER, INTERNAL_REAPER, INTERNAL_INJECTOR };
enum class Lang { EN, RU };

struct AppData {
    std::wstring name; std::wstring descEn; std::wstring descRu; AppType type;
    bool isGroupHeader = false; std::wstring groupName; bool isRunning = false;
    RECT cardRect; RECT buttonRect;
    Anim btnHover; Anim cardHover; Anim stateAnim;
};

class WhiteCloudLauncher {
private:
    HWND m_hwnd; std::vector<AppData> m_apps; ULONG_PTR m_gdiplusToken;
    Font* m_fontGroup; Font* m_fontSmall; Font* m_fontBtn; Font* m_fontCardTitle;
    Lang m_currentLang = Lang::EN; Anim m_langAnim;
    RECT langContainerRect = { 730, 35, 830, 75 };

    // Состояния обновления
    std::atomic<bool> m_updateCheckFinished{ false };
    std::atomic<bool> m_isUpdateAvailable{ false };
    std::atomic<bool> m_showPromptSignal{ false };
    bool m_updateLater = false;
    bool m_isDownloading = false;
    Anim m_updateBtnHover;
    RECT m_updateIconRect = { 680, 35, 715, 75 };

public:
    WhiteCloudLauncher(HINSTANCE hInstance) {
        GdiplusStartupInput gdiplusStartupInput; GdiplusStartup(&m_gdiplusToken, &gdiplusStartupInput, NULL);
        m_fontGroup = new Font(L"Segoe UI", 11, FontStyleBold); m_fontCardTitle = new Font(L"Segoe UI", 15, FontStyleBold);
        m_fontSmall = new Font(L"Segoe UI", 10, FontStyleRegular); m_fontBtn = new Font(L"Segoe UI", 10, FontStyleBold);

        WNDCLASSEXW wcex = { sizeof(WNDCLASSEX) }; wcex.style = CS_HREDRAW | CS_VREDRAW;
        wcex.lpfnWndProc = WndProc; wcex.hInstance = hInstance; wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wcex.lpszClassName = L"WhiteCloudLauncherClass"; RegisterClassExW(&wcex);

        m_hwnd = CreateWindowExW(0, L"WhiteCloudLauncherClass", L"WhiteCloud Launcher", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 860, 700, nullptr, nullptr, hInstance, this);
        ApplyDarkThemeAndMica(); InitializeApps(); SetTimer(m_hwnd, 1, 16, NULL);

        // Проверка флага первого запуска после обновления
        if (UpdaterUtils::CheckUpdatedFlag()) {
            ShowSuccessChangelog();
        }

        // Асинхронный запуск проверки версии
        AsyncCheckVersion();
    }
    ~WhiteCloudLauncher() { delete m_fontGroup; delete m_fontSmall; delete m_fontBtn; delete m_fontCardTitle; GdiplusShutdown(m_gdiplusToken); }
    void Show() { ShowWindow(m_hwnd, SW_SHOW); UpdateWindow(m_hwnd); }

private:
    void ApplyDarkThemeAndMica() { BOOL value = TRUE; DwmSetWindowAttribute(m_hwnd, 20, &value, sizeof(value)); }

    void InitializeApps() {
        m_apps.push_back({ L"", L"", L"", AppType::HOLD_CLICKER, true, L"CLICKERS" });
        m_apps.push_back({ L"WhiteCloud Hold Clicker", L"Hold your bind to spam clicks automatically.", L"Удерживайте кнопку для автоматического спама кликов.", AppType::HOLD_CLICKER });
        m_apps.push_back({ L"WhiteCloud Auto Clicker", L"Toggle continuous spamming with a single key.", L"Переключайте непрерывный спам одной клавишей.", AppType::AUTO_CLICKER });

        m_apps.push_back({ L"", L"", L"", AppType::HOLD_CLICKER, true, L"UTILITIES" });
        m_apps.push_back({ L"WhiteCloud Reaper", L"Instantly terminate the active window/process.", L"Мгновенно завершает активное окно/процесс.", AppType::INTERNAL_REAPER });
        m_apps.push_back({ L"WhiteCloud Injector", L"Inject your custom DLLs into any process.", L"Инъекция пользовательских DLL в любой процесс.", AppType::INTERNAL_INJECTOR });

        int xL = 40, xR = 430, y = 140; bool isLeft = true;
        for (auto& app : m_apps) {
            if (app.isGroupHeader) { if (!isLeft) { y += 170; isLeft = true; } app.cardRect = { 40, y, 810, y + 30 }; y += 40; }
            else {
                app.cardRect = { isLeft ? xL : xR, y, (isLeft ? xL : xR) + 360, y + 150 }; app.buttonRect = { app.cardRect.left + 20, app.cardRect.bottom - 45, app.cardRect.right - 20, app.cardRect.bottom - 15 };
                if (!isLeft) y += 170; isLeft = !isLeft;
            }
        }
    }

    void AsyncCheckVersion() {
        std::thread([this]() {
            std::wstring srvVersion = UpdaterUtils::HttpDownloadString(URL_VERSION);
            // Очистка строки версии от лишних символов
            srvVersion.erase(std::remove_if(srvVersion.begin(), srvVersion.end(), iswspace), srvVersion.end());
            if (!srvVersion.empty() && UpdaterUtils::IsNewVersionAvailable(CURRENT_VERSION, srvVersion)) {
                m_isUpdateAvailable = true;
                m_showPromptSignal = true; // Триггер для вывода сообщения в главном GUI-потоке
            }
            m_updateCheckFinished = true;
            }).detach();
    }

    void PromptUpdate() {
        std::wstring msg = (m_currentLang == Lang::RU) ?
            L"Доступно новое обновление WhiteCloud! Желаете обновиться?" :
            L"A new update for WhiteCloud is available! Do you want to update?";
        std::wstring title = L"WhiteCloud Launcher Auto-Update";

        int res = MessageBoxW(m_hwnd, msg.c_str(), title.c_str(), MB_YESNO | MB_ICONQUESTION);
        if (res == IDYES) {
            StartUpdateDownload();
        }
        else {
            m_updateLater = true;
            InvalidateRect(m_hwnd, NULL, FALSE);
        }
    }

    void StartUpdateDownload() {
        if (m_isDownloading) return;
        m_isDownloading = true;
        m_updateLater = false;

        std::thread([this]() {
            wchar_t curExePath[MAX_PATH];
            GetModuleFileNameW(NULL, curExePath, MAX_PATH);

            std::wstring updatePath = L"update.exe";
            if (UpdaterUtils::HttpDownloadFile(URL_UPDATE, updatePath)) {
                UpdaterUtils::ExecuteSelfReplace(curExePath, updatePath);
                PostQuitMessage(0);
            }
            else {
                m_isDownloading = false;
                std::wstring errMsg = (m_currentLang == Lang::RU) ?
                    L"Произошла ошибка при загрузке обновления!" :
                    L"An error occurred while downloading the update!";
                MessageBoxW(m_hwnd, errMsg.c_str(), L"Update Failed", MB_OK | MB_ICONERROR);
            }
            }).detach();
    }

    void ShowSuccessChangelog() {
        std::thread([this]() {
            std::wstring changelogRaw = UpdaterUtils::HttpDownloadString(URL_CHANGES);
            std::wstring parsedChanges = UpdaterUtils::ParseChangelog(changelogRaw, (m_currentLang == Lang::RU) ? 1 : 0);

            std::wstring title = L"WhiteCloud Launcher";
            std::wstring message = (m_currentLang == Lang::RU) ?
                L"WhiteCloud Launcher успешно обновлен!\n\nСписок изменений:\n" :
                L"WhiteCloud Launcher updated successfully!\n\nChangelog:\n";

            message += parsedChanges;
            MessageBoxW(m_hwnd, message.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
            }).detach();
    }

    void RenderUI(HDC hdc, RECT rcClient) {
        HDC hdcMem = CreateCompatibleDC(hdc); HBITMAP hbmMem = CreateCompatibleBitmap(hdc, rcClient.right, rcClient.bottom); HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, hbmMem);
        Graphics g(hdcMem); g.SetSmoothingMode(SmoothingModeHighQuality); g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias); g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

        DrawModernAppBackground(g, rcClient, L"WhiteCloud Launcher", Themes::Launcher);

        SolidBrush textBrush(Color(255, 250, 250, 250)); SolidBrush groupBrush(Color(255, 100, 100, 110));

        float lA = m_langAnim.current;
        SolidBrush textMutedEn(Color(ClampAlpha((1.0f - lA) * 255.0f), 150, 150, 160));
        SolidBrush textMutedRu(Color(ClampAlpha(lA * 255.0f), 150, 150, 160));
        g.DrawString(L"Minimalistic, modern, and always up-to-date.", -1, m_fontSmall, PointF(35, 70), &textMutedEn);
        g.DrawString(L"Минималистично, красиво, всегда актуально.", -1, m_fontSmall, PointF(35, 70), &textMutedRu);

        // КНОПКА ОБНОВЛЕНИЯ «ПОЗЖЕ» (Индикатор Chrome)
        if (m_isUpdateAvailable && m_updateLater) {
            GraphicsPath updatePath; AddRoundRectPath(updatePath, m_updateIconRect.left, m_updateIconRect.top, 35, 40, 8);
            Color upBg = LerpColor(Color(255, 30, 30, 35), Themes::Launcher.mainAccent, m_updateBtnHover.current);
            SolidBrush upBrush(upBg); g.FillPath(&upBrush, &updatePath);

            Pen arrowPen(Color(255, 255, 255, 255), 2.2f);
            arrowPen.SetStartCap(LineCapRound); arrowPen.SetEndCap(LineCapRound);

            float cx = m_updateIconRect.left + 17.5f;
            float cy = m_updateIconRect.top + 20.0f;

            g.DrawLine(&arrowPen, cx, cy - 8, cx, cy + 4);
            g.DrawLine(&arrowPen, cx - 4, cy, cx, cy + 4);
            g.DrawLine(&arrowPen, cx + 4, cy, cx, cy + 4);
            g.DrawLine(&arrowPen, cx - 6, cy + 8, cx + 6, cy + 8);
        }

        GraphicsPath langContPath; AddRoundRectPath(langContPath, langContainerRect.left, langContainerRect.top, 100, 40, 8);
        SolidBrush langContBg(Color(255, 30, 30, 35)); g.FillPath(&langContBg, &langContPath);

        float pillX = langContainerRect.left + 4 + (lA * 46.0f);
        GraphicsPath pillPath; AddRoundRectPath(pillPath, (int)pillX, langContainerRect.top + 4, 46, 32, 6);
        SolidBrush pillBrush(Themes::Launcher.mainAccent); g.FillPath(&pillBrush, &pillPath);

        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
        Color enCol = LerpColor(Color(255, 120, 120, 130), Color(255, 255, 255, 255), 1.0f - lA);
        Color ruCol = LerpColor(Color(255, 120, 120, 130), Color(255, 255, 255, 255), lA);
        SolidBrush enTBrush(enCol); SolidBrush ruTBrush(ruCol);

        g.DrawString(L"EN", -1, m_fontBtn, RectF((REAL)langContainerRect.left + 4, (REAL)langContainerRect.top + 4, 46, 32), &sfC, &enTBrush);
        g.DrawString(L"RU", -1, m_fontBtn, RectF((REAL)langContainerRect.left + 50, (REAL)langContainerRect.top + 4, 46, 32), &sfC, &ruTBrush);

        int indexCounter = 0;
        for (auto& app : m_apps) {
            if (app.isGroupHeader) {
                SolidBrush grpRu(Color(ClampAlpha(lA * 255.0f), 100, 100, 110)); SolidBrush grpEn(Color(ClampAlpha((1.0f - lA) * 255.0f), 100, 100, 110));
                std::wstring grpNameRu = app.groupName == L"CLICKERS" ? L"КЛИКЕРЫ" : L"УТИЛИТЫ";
                g.DrawString(app.groupName.c_str(), -1, m_fontGroup, PointF((REAL)app.cardRect.left, (REAL)app.cardRect.top), &grpEn);
                g.DrawString(grpNameRu.c_str(), -1, m_fontGroup, PointF((REAL)app.cardRect.left, (REAL)app.cardRect.top), &grpRu); continue;
            }
            indexCounter++;

            GraphicsState gState = g.Save();
            float cx = app.cardRect.left + (app.cardRect.right - app.cardRect.left) / 2.0f; float cy = app.cardRect.top + (app.cardRect.bottom - app.cardRect.top) / 2.0f;
            g.TranslateTransform(cx, cy); g.RotateTransform(((indexCounter % 2 == 0) ? 0.4f : -0.4f) * app.cardHover.current);
            float scale = 1.0f + (0.015f * app.cardHover.current); g.ScaleTransform(scale, scale); g.TranslateTransform(-cx, -cy);

            GraphicsPath path; AddRoundRectPath(path, app.cardRect.left, app.cardRect.top, app.cardRect.right - app.cardRect.left, app.cardRect.bottom - app.cardRect.top, 12);
            SolidBrush cardBrush(LerpColor(Themes::Launcher.cardBase, Color(255, 20, 15, 25), app.stateAnim.current)); g.FillPath(&cardBrush, &path);
            Pen borderPen(LerpColor(Color(255, 45, 45, 50), Themes::Launcher.mainAccent, app.stateAnim.current), 1.0f); g.DrawPath(&borderPen, &path);

            DrawPremiumTitle(g, app.name, m_fontCardTitle, Color(255, 250, 250, 250), Themes::Launcher.mainAccent, PointF((REAL)(app.cardRect.left + 20), (REAL)(app.cardRect.top + 20)));

            g.DrawString(app.descEn.c_str(), -1, m_fontSmall, RectF((REAL)(app.cardRect.left + 20), (REAL)(app.cardRect.top + 50), 320, 40), nullptr, &textMutedEn);
            g.DrawString(app.descRu.c_str(), -1, m_fontSmall, RectF((REAL)(app.cardRect.left + 20), (REAL)(app.cardRect.top + 50), 320, 40), nullptr, &textMutedRu);

            SolidBrush statEnOff(Color(ClampAlpha((1.0f - app.stateAnim.current) * (1.0f - lA) * 255.0f), 100, 100, 110));
            SolidBrush statRuOff(Color(ClampAlpha((1.0f - app.stateAnim.current) * lA * 255.0f), 100, 100, 110));
            SolidBrush statEnOn(Color(ClampAlpha(app.stateAnim.current * (1.0f - lA) * 255.0f), Themes::Launcher.mainAccent.GetR(), Themes::Launcher.mainAccent.GetG(), Themes::Launcher.mainAccent.GetB()));
            SolidBrush statRuOn(Color(ClampAlpha(app.stateAnim.current * lA * 255.0f), Themes::Launcher.mainAccent.GetR(), Themes::Launcher.mainAccent.GetG(), Themes::Launcher.mainAccent.GetB()));

            RectF statRect((REAL)(app.cardRect.left + 260), (REAL)(app.cardRect.top + 23), 80, 20);
            g.DrawString(L"OFF", -1, m_fontBtn, statRect, nullptr, &statEnOff); g.DrawString(L"ВЫКЛ", -1, m_fontBtn, statRect, nullptr, &statRuOff);
            g.DrawString(L"RUNNING", -1, m_fontBtn, statRect, nullptr, &statEnOn); g.DrawString(L"АКТИВНО", -1, m_fontBtn, statRect, nullptr, &statRuOn);

            GraphicsPath btnPath; AddRoundRectPath(btnPath, app.buttonRect.left, app.buttonRect.top, app.buttonRect.right - app.buttonRect.left, app.buttonRect.bottom - app.buttonRect.top, 6);
            Color hoverBaseColor = LerpColor(Color(255, 250, 250, 250), Color(255, 40, 20, 20), app.stateAnim.current);
            Color hoverTargetColor = LerpColor(Themes::Launcher.mainAccent, Themes::Launcher.dangerAccent, app.stateAnim.current);
            SolidBrush btnBgBrush(LerpColor(hoverBaseColor, hoverTargetColor, app.btnHover.current)); g.FillPath(&btnBgBrush, &btnPath);

            Color textBaseColor = LerpColor(Color(255, 9, 9, 11), Themes::Launcher.dangerAccent, app.stateAnim.current);
            Color textFinalCol = LerpColor(textBaseColor, Color(255, 255, 255, 255), app.btnHover.current);

            SolidBrush btnEnOff(Color(ClampAlpha((1.0f - app.stateAnim.current) * (1.0f - lA) * 255.0f), textFinalCol.GetR(), textFinalCol.GetG(), textFinalCol.GetB()));
            SolidBrush btnRuOff(Color(ClampAlpha((1.0f - app.stateAnim.current) * lA * 255.0f), textFinalCol.GetR(), textFinalCol.GetG(), textFinalCol.GetB()));
            SolidBrush btnEnOn(Color(ClampAlpha(app.stateAnim.current * (1.0f - lA) * 255.0f), textFinalCol.GetR(), textFinalCol.GetG(), textFinalCol.GetB()));
            SolidBrush btnRuOn(Color(ClampAlpha(app.stateAnim.current * lA * 255.0f), textFinalCol.GetR(), textFinalCol.GetG(), textFinalCol.GetB()));

            RectF btnRF((REAL)app.buttonRect.left, (REAL)app.buttonRect.top, (REAL)(app.buttonRect.right - app.buttonRect.left), (REAL)(app.buttonRect.bottom - app.buttonRect.top));
            g.DrawString(L"LAUNCH", -1, m_fontBtn, btnRF, &sfC, &btnEnOff); g.DrawString(L"ЗАПУСТИТЬ", -1, m_fontBtn, btnRF, &sfC, &btnRuOff);
            g.DrawString(L"STOP", -1, m_fontBtn, btnRF, &sfC, &btnEnOn); g.DrawString(L"ОСТАНОВИТЬ", -1, m_fontBtn, btnRF, &sfC, &btnRuOn);
            g.Restore(gState);
        }
        BitBlt(hdc, 0, 0, rcClient.right, rcClient.bottom, hdcMem, 0, 0, SRCCOPY); SelectObject(hdcMem, hbmOld); DeleteObject(hbmMem); DeleteDC(hdcMem);
    }

    void HandleMouseClick(int x, int y) {
        if (m_isUpdateAvailable && m_updateLater && x >= m_updateIconRect.left && x <= m_updateIconRect.right && y >= m_updateIconRect.top && y <= m_updateIconRect.bottom) {
            PromptUpdate();
            return;
        }

        if (x >= langContainerRect.left && x <= langContainerRect.left + 50 && y >= langContainerRect.top && y <= langContainerRect.bottom) { m_currentLang = Lang::EN; m_langAnim.target = 0.0f; return; }
        if (x >= langContainerRect.left + 50 && x <= langContainerRect.right && y >= langContainerRect.top && y <= langContainerRect.bottom) { m_currentLang = Lang::RU; m_langAnim.target = 1.0f; return; }

        for (auto& app : m_apps) {
            if (app.isGroupHeader) continue;
            if (x >= app.buttonRect.left && x <= app.buttonRect.right && y >= app.buttonRect.top && y <= app.buttonRect.bottom) {
                if (app.type == AppType::HOLD_CLICKER) { if (HoldClickerModule::isRunning) HoldClickerModule::Stop(); else HoldClickerModule::Start(); }
                else if (app.type == AppType::AUTO_CLICKER) { if (AutoClickerModule::isRunning) AutoClickerModule::Stop(); else AutoClickerModule::Start(); }
                else if (app.type == AppType::INTERNAL_REAPER) { if (ReaperModule::isRunning) ReaperModule::Stop(); else ReaperModule::Start(); }
                else if (app.type == AppType::INTERNAL_INJECTOR) { if (InjectorModule::isRunning) InjectorModule::Stop(); else InjectorModule::Start(); }
            }
        }
    }

    void HandleMouseMove(int x, int y) {
        m_updateBtnHover.target = (m_isUpdateAvailable && m_updateLater && x >= m_updateIconRect.left && x <= m_updateIconRect.right && y >= m_updateIconRect.top && y <= m_updateIconRect.bottom) ? 1.0f : 0.0f;

        for (auto& app : m_apps) {
            if (app.isGroupHeader) continue;
            app.btnHover.target = (x >= app.buttonRect.left && x <= app.buttonRect.right && y >= app.buttonRect.top && y <= app.buttonRect.bottom) ? 1.0f : 0.0f;
            app.cardHover.target = (x >= app.cardRect.left && x <= app.cardRect.right && y >= app.cardRect.top && y <= app.cardRect.bottom) ? 1.0f : 0.0f;
        }
    }

    void OnTimer() {
        bool dirty = false;
        if (m_langAnim.tick()) dirty = true;
        if (m_updateBtnHover.tick()) dirty = true;

        if (m_showPromptSignal) {
            m_showPromptSignal = false;
            PromptUpdate();
        }

        for (auto& app : m_apps) {
            if (app.isGroupHeader) continue;
            if (app.btnHover.tick()) dirty = true;
            if (app.cardHover.tick()) dirty = true;

            bool isR = false;
            if (app.type == AppType::HOLD_CLICKER) isR = HoldClickerModule::isRunning;
            else if (app.type == AppType::AUTO_CLICKER) isR = AutoClickerModule::isRunning;
            else if (app.type == AppType::INTERNAL_REAPER) isR = ReaperModule::isRunning;
            else if (app.type == AppType::INTERNAL_INJECTOR) isR = InjectorModule::isRunning;

            if (app.isRunning != isR) { app.isRunning = isR; app.stateAnim.target = isR ? 1.0f : 0.0f; }
            if (app.stateAnim.tick()) dirty = true;
        }
        if (dirty) InvalidateRect(m_hwnd, NULL, FALSE);
    }

public:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        WhiteCloudLauncher* pThis = nullptr;
        if (msg == WM_NCCREATE) { CREATESTRUCT* pCreate = (CREATESTRUCT*)lParam; pThis = (WhiteCloudLauncher*)pCreate->lpCreateParams; SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)pThis); }
        else { pThis = (WhiteCloudLauncher*)GetWindowLongPtr(hwnd, GWLP_USERDATA); }
        if (pThis) {
            switch (msg) {
            case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); pThis->RenderUI(hdc, rc); EndPaint(hwnd, &ps); return 0; }
            case WM_MOUSEMOVE: pThis->HandleMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)); return 0;
            case WM_LBUTTONDOWN: pThis->HandleMouseClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)); return 0;
            case WM_TIMER: pThis->OnTimer(); return 0;
            case WM_ERASEBKGND: return 1;
            case WM_DESTROY: PostQuitMessage(0); return 0;
            }
        } return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
};

// ==========================================
// ГЛАВНАЯ ТОЧКА ВХОДА ДЛЯ WINDOWS EXE
// ==========================================
int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    g_hInstance = hInstance;

    // Инициализация Common Controls для ListView в инжекторе
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    // Инициализация оверлея
    OverlayManager::Init();

    // Создание и показ лаунчера
    WhiteCloudLauncher launcher(hInstance);
    launcher.Show();

    // Цикл обработки сообщений Windows
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Принудительная остановка фоновых потоков модулей перед завершением работы
    HoldClickerModule::Stop();
    AutoClickerModule::Stop();
    ReaperModule::Stop();
    InjectorModule::Stop();

    return (int)msg.wParam;
}
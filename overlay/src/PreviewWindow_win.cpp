// The desktop preview window: the same picture as in VR, scaled to fit.
// Keys in the window (or with Ctrl+Alt held, from anywhere, even while in VR):
//   R            put the VR display in front of you again
//   Up / Down    move the level window up or down 3 dB
//   PgUp / PgDn  zoom in / out: 6 dB (fine detail), 30 dB (standard), 60, 90
// Esc closes.

#include "Platform.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

namespace dfz
{
namespace
{
    struct Key { UINT vk; PreviewWindow::Command command; };
    const Key keys[] = {
        { 'R',      PreviewWindow::Command::recentre },
        { VK_UP,    PreviewWindow::Command::levelUp },
        { VK_DOWN,  PreviewWindow::Command::levelDown },
        { VK_PRIOR, PreviewWindow::Command::zoomIn },
        { VK_NEXT,  PreviewWindow::Command::zoomOut },
        { VK_ADD,   PreviewWindow::Command::zoomIn },
        { VK_SUBTRACT, PreviewWindow::Command::zoomOut },
    };

    class Win32Preview : public PreviewWindow
    {
    public:
        Win32Preview (int width, int height) : imageW (width), imageH (height)
        {
            WNDCLASSW wc {};
            wc.lpfnWndProc = &Win32Preview::proc;
            wc.hInstance = GetModuleHandleW (nullptr);
            wc.lpszClassName = L"DucksFizzPreview";
            wc.hCursor = LoadCursor (nullptr, IDC_ARROW);
            wc.hIcon = LoadIcon (GetModuleHandleW (nullptr), MAKEINTRESOURCE (1));
            wc.hbrBackground = (HBRUSH) GetStockObject (BLACK_BRUSH);
            RegisterClassW (&wc);

            // Start at a size that fits most screens, keeping the picture's shape.
            const int screenW = GetSystemMetrics (SM_CXSCREEN);
            const int startW = std::min (width, (int) (screenW * 0.8));
            const int startH = startW * height / width;
            RECT r { 0, 0, startW, startH };
            AdjustWindowRect (&r, WS_OVERLAPPEDWINDOW, FALSE);

            hwnd = CreateWindowW (wc.lpszClassName, L"Duck's Fizz", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                  CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                                  nullptr, nullptr, wc.hInstance, this);

            for (int i = 0; i < 5; ++i)
                RegisterHotKey (hwnd, i + 1, MOD_CONTROL | MOD_ALT, keys[i].vk);
            bgra.resize ((size_t) width * height * 4);
        }

        ~Win32Preview() override
        {
            if (hwnd != nullptr)
            {
                for (int i = 0; i < 5; ++i)
                    UnregisterHotKey (hwnd, i + 1);
                DestroyWindow (hwnd);
            }
        }

        bool pump() override
        {
            MSG msg;
            while (PeekMessageW (&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage (&msg);
                DispatchMessageW (&msg);
            }
            return ! closed;
        }

        void show (const Canvas& image) override
        {
            if (closed || image.width() != imageW || image.height() != imageH)
                return;

            // RGBA with alpha -> BGRA over a black background, for GDI.
            const uint8_t* src = image.pixels();
            for (size_t i = 0; i < bgra.size(); i += 4)
            {
                const unsigned a = src[i + 3];
                bgra[i + 0] = (uint8_t) (src[i + 2] * a / 255);
                bgra[i + 1] = (uint8_t) (src[i + 1] * a / 255);
                bgra[i + 2] = (uint8_t) (src[i + 0] * a / 255);
                bgra[i + 3] = 255;
            }

            InvalidateRect (hwnd, nullptr, FALSE);
        }

        void setStatus (const std::string& text) override
        {
            if (text == status)
                return;
            status = text;
            SetWindowTextA (hwnd, text.c_str());
        }

        std::vector<Command> takeCommands() override
        {
            std::vector<Command> out;
            out.swap (commands);
            return out;
        }

    private:
        static LRESULT CALLBACK proc (HWND h, UINT msg, WPARAM wp, LPARAM lp)
        {
            if (msg == WM_NCCREATE)
                SetWindowLongPtrW (h, GWLP_USERDATA, (LONG_PTR) ((CREATESTRUCTW*) lp)->lpCreateParams);

            auto* self = (Win32Preview*) GetWindowLongPtrW (h, GWLP_USERDATA);

            if (self != nullptr)
            {
                switch (msg)
                {
                    case WM_PAINT:   self->paint(); return 0;
                    case WM_ERASEBKGND: return 1;
                    case WM_HOTKEY:
                        if (wp >= 1 && wp <= 5)
                            self->commands.push_back (keys[wp - 1].command);
                        return 0;
                    case WM_KEYDOWN:
                        for (auto& k : keys)
                            if (wp == k.vk)
                                self->commands.push_back (k.command);
                        if (wp == VK_ESCAPE) PostMessageW (h, WM_CLOSE, 0, 0);
                        return 0;
                    case WM_CLOSE:   self->closed = true; ShowWindow (h, SW_HIDE); return 0;
                    default: break;
                }
            }

            return DefWindowProcW (h, msg, wp, lp);
        }

        void paint()
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint (hwnd, &ps);
            RECT rc;
            GetClientRect (hwnd, &rc);

            // Fit the picture in the window, letterboxed.
            const int cw = rc.right, ch = rc.bottom;
            int dw = cw, dh = cw * imageH / imageW;
            if (dh > ch) { dh = ch; dw = ch * imageW / imageH; }
            const int dx = (cw - dw) / 2, dy = (ch - dh) / 2;

            BITMAPINFO bi {};
            bi.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = imageW;
            bi.bmiHeader.biHeight = -imageH;   // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;

            SetStretchBltMode (dc, HALFTONE);
            SetBrushOrgEx (dc, 0, 0, nullptr);
            StretchDIBits (dc, dx, dy, dw, dh, 0, 0, imageW, imageH, bgra.data(), &bi, DIB_RGB_COLORS, SRCCOPY);

            // Black bars around the picture.
            HBRUSH black = (HBRUSH) GetStockObject (BLACK_BRUSH);
            RECT bars[] = { { 0, 0, cw, dy }, { 0, dy + dh, cw, ch }, { 0, dy, dx, dy + dh }, { dx + dw, dy, cw, dy + dh } };
            for (auto& b : bars)
                FillRect (dc, &b, black);

            EndPaint (hwnd, &ps);
        }

        HWND hwnd = nullptr;
        int imageW, imageH;
        std::vector<uint8_t> bgra;
        std::string status;
        bool closed = false;
        std::vector<Command> commands;
    };
}

std::unique_ptr<PreviewWindow> PreviewWindow::create (int width, int height)
{
    return std::make_unique<Win32Preview> (width, height);
}
} // namespace dfz

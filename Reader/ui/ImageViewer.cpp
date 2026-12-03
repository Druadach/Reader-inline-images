#include "ImageViewer.h"
#include "IRenderer.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdio>

static void vlog(const char* fmt, ...)
{
    FILE* fp = _wfopen(L"C:\\reader-test\\dbg.txt", L"a");
    if (!fp) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(fp, fmt, ap);
    va_end(ap);
    fclose(fp);
}

namespace
{
    const wchar_t* kViewerClass = L"ReaderImageViewer";
    const int kMargin = 24;
    ImageViewer* s_viewer = nullptr;
}

ImageViewer::ImageViewer()
    : m_hWnd(NULL)
    , m_hBitmap(NULL)
    , m_hasAlpha(false)
    , m_width(0)
    , m_height(0)
    , m_scale(1.0)
    , m_offsetX(0)
    , m_offsetY(0)
    , m_dragging(false)
{
    m_dragOrigin = { 0, 0 };
    m_dragOffset = { 0, 0 };
}

ImageViewer::~ImageViewer()
{
    if (m_hBitmap)
    {
        DeleteObject(m_hBitmap);
        m_hBitmap = NULL;
    }
}

bool ImageViewer::show(HWND owner, const BookImage* image)
{
    if (!image || image->data.empty()) return false;

    if (s_viewer) s_viewer->close();

    ImageViewer* viewer = new ImageViewer();
    if (!viewer->create(owner, image))
    {
        delete viewer;
        return false;
    }
    s_viewer = viewer;
    return true;
}

bool ImageViewer::create(HWND owner, const BookImage* image)
{
    // 解码一次，转成 HBITMAP；渲染器的 Image 对象用完即删，位图独立
    Image* decoded = IRenderer::instance()->loadImageFromStream(image->data.data(), (int)image->data.size());
    vlog("[viewer] decode=%p size=%d\n", (void*)decoded, (int)image->data.size());
    if (!decoded) return false;

    m_width = decoded->width();
    m_height = decoded->height();
    m_hasAlpha = decoded->hasAlpha();
    m_hBitmap = decoded->getHBITMAP();
    delete decoded;
    vlog("[viewer] bitmap=%p %dx%d alpha=%d\n", (void*)m_hBitmap, m_width, m_height, (int)m_hasAlpha);
    if (!m_hBitmap || m_width <= 0 || m_height <= 0) return false;

    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    if (!GetClassInfoExW(GetModuleHandleW(NULL), kViewerClass, &wc))
    {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = wndProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = kViewerClass;
        if (!RegisterClassExW(&wc)) { vlog("[viewer] RegisterClass fail %lu\n", GetLastError()); return false; }
    }

    // 居中放在 owner 所在显示器的工作区，最大 90%
    HMONITOR monitor = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfoW(monitor, &mi);
    const RECT& work = mi.rcWork;
    const int maxW = (int)((work.right - work.left) * 0.9);
    const int maxH = (int)((work.bottom - work.top) * 0.9);

    double fit = (std::min)((double)maxW / m_width, (double)maxH / m_height);
    if (fit > 1.0) fit = 1.0;             // 小图不放大
    m_scale = fit;

    int winW = (int)(m_width * m_scale) + kMargin * 2;
    int winH = (int)(m_height * m_scale) + kMargin * 2 + 24;
    if (winW < 240) winW = 240;
    if (winH < 200) winH = 200;

    int x = work.left + (work.right - work.left - winW) / 2;
    int y = work.top + (work.bottom - work.top - winH) / 2;

    m_hWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kViewerClass, L"查看图片",
        WS_POPUP, x, y, winW, winH, owner, NULL, GetModuleHandleW(NULL), this);
    vlog("[viewer] CreateWindow hwnd=%p err=%lu size=%dx%d scale=%.3f\n", (void*)m_hWnd, GetLastError(), winW, winH, m_scale);
    if (!m_hWnd) return false;

    m_offsetX = kMargin;
    m_offsetY = kMargin;
    ShowWindow(m_hWnd, SW_SHOW);
    SetForegroundWindow(m_hWnd);
    SetFocus(m_hWnd);
    return true;
}

void ImageViewer::close()
{
    if (m_hWnd)
    {
        DestroyWindow(m_hWnd);
        m_hWnd = NULL;
    }
    if (s_viewer == this) s_viewer = nullptr;
    delete this;
}

LRESULT CALLBACK ImageViewer::wndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    ImageViewer* self = nullptr;
    if (message == WM_NCCREATE)
    {
        LPCREATESTRUCTW cs = (LPCREATESTRUCTW)lParam;
        self = (ImageViewer*)cs->lpCreateParams;
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)self);
        if (self) self->m_hWnd = hWnd;
    }
    else
    {
        self = (ImageViewer*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    }

    if (self) return self->handleMessage(message, wParam, lParam);
    return DefWindowProcW(hWnd, message, wParam, lParam);
}

LRESULT ImageViewer::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hWnd, &ps);
        paint(hdc);
        EndPaint(m_hWnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEWHEEL:
    {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(m_hWnd, &pt);
        zoom(GET_WHEEL_DELTA_WPARAM(wParam), pt.x, pt.y);
        return 0;
    }
    case WM_LBUTTONDOWN:
        m_dragging = true;
        m_dragOrigin = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        m_dragOffset = { m_offsetX, m_offsetY };
        SetCapture(m_hWnd);
        return 0;
    case WM_MOUSEMOVE:
        if (m_dragging)
        {
            m_offsetX = m_dragOffset.x + (GET_X_LPARAM(lParam) - m_dragOrigin.x);
            m_offsetY = m_dragOffset.y + (GET_Y_LPARAM(lParam) - m_dragOrigin.y);
            InvalidateRect(m_hWnd, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (m_dragging)
        {
            m_dragging = false;
            ReleaseCapture();
        }
        return 0;
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
        close();
        return 0;
    case WM_KEYDOWN:
        if (VK_ESCAPE == wParam || VK_SPACE == wParam)
        {
            close();
            return 0;
        }
        break;
    case WM_KILLFOCUS:
        close();
        return 0;
    case WM_DESTROY:
        if (s_viewer == this) s_viewer = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(m_hWnd, message, wParam, lParam);
}

void ImageViewer::paint(HDC hdc)
{
    RECT rc;
    GetClientRect(m_hWnd, &rc);
    FillRect(hdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));

    if (m_hBitmap)
    {
        const int drawW = (int)(m_width * m_scale);
        const int drawH = (int)(m_height * m_scale);
        HDC memDC = CreateCompatibleDC(hdc);
        HGDIOBJ old = SelectObject(memDC, m_hBitmap);
        SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, NULL);

        if (m_hasAlpha)
        {
            BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
            AlphaBlend(hdc, m_offsetX, m_offsetY, drawW, drawH, memDC, 0, 0, m_width, m_height, bf);
        }
        else
        {
            StretchBlt(hdc, m_offsetX, m_offsetY, drawW, drawH, memDC, 0, 0, m_width, m_height, SRCCOPY);
        }

        SelectObject(memDC, old);
        DeleteDC(memDC);
    }

    RECT rcHint = rc;
    rcHint.top = rcHint.bottom - 24;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(150, 150, 150));
    DrawTextW(hdc, L"滚轮缩放 · 拖动平移 · Esc / 右键关闭", -1, &rcHint, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
}

void ImageViewer::zoom(int delta, int mouseX, int mouseY)
{
    if (!m_hBitmap || delta == 0) return;

    const double oldScale = m_scale;
    double factor = delta > 0 ? 1.15 : 1.0 / 1.15;
    double next = oldScale * factor;
    if (next < 0.05) next = 0.05;
    if (next > 16.0) next = 16.0;
    if (next == oldScale) return;

    // 以鼠标位置为中心缩放
    const double imgX = (mouseX - m_offsetX) / oldScale;
    const double imgY = (mouseY - m_offsetY) / oldScale;
    m_scale = next;
    m_offsetX = (int)(mouseX - imgX * m_scale);
    m_offsetY = (int)(mouseY - imgY * m_scale);

    InvalidateRect(m_hWnd, NULL, FALSE);
}

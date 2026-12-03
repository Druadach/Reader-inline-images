#pragma once
#include "framework.h"
#include "types.h"

// 双击正文插图后弹出的放大查看窗口：滚轮缩放、拖动平移、Esc/右键关闭
class ImageViewer
{
public:
    static bool show(HWND owner, const BookImage* image);

private:
    ImageViewer();
    ~ImageViewer();

    bool create(HWND owner, const BookImage* image);
    void close();
    void paint(HDC hdc);
    void zoom(int delta, int mouseX, int mouseY);
    void clampOffset();

    static LRESULT CALLBACK wndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);

private:
    HWND    m_hWnd;
    HBITMAP m_hBitmap;
    bool    m_hasAlpha;
    int     m_width;        // 图片原始像素
    int     m_height;
    double  m_scale;        // 显示缩放
    int     m_offsetX;      // 图片左上角在客户区的坐标
    int     m_offsetY;
    bool    m_dragging;
    POINT   m_dragOrigin;
    POINT   m_dragOffset;
};

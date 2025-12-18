#include "WindowHelper.h"
#include <QGuiApplication>

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

WindowHelper::WindowHelper(QObject *parent)
    : QObject(parent)
{
}

WindowHelper::~WindowHelper()
{
#ifdef Q_OS_WIN
    if (m_aeroSnapEnabled) {
        qApp->removeNativeEventFilter(this);
    }
#endif
}

void WindowHelper::setWindow(QQuickWindow* window)
{
    if (m_window != window) {
        m_window = window;
        emit windowChanged();
        
        if (m_window && m_aeroSnapEnabled) {
            enableAeroSnap();
        }
    }
}

void WindowHelper::setTitleBarHeight(int height)
{
    if (m_titleBarHeight != height) {
        m_titleBarHeight = height;
        emit titleBarHeightChanged();
    }
}

void WindowHelper::setResizeMargin(int margin)
{
    if (m_resizeMargin != margin) {
        m_resizeMargin = margin;
        emit resizeMarginChanged();
    }
}

void WindowHelper::enableAeroSnap()
{
#ifdef Q_OS_WIN
    if (!m_window) return;
    
    // Install native event filter
    if (!m_aeroSnapEnabled) {
        qApp->installNativeEventFilter(this);
        m_aeroSnapEnabled = true;
    }
    
    // Get window handle
    HWND hwnd = reinterpret_cast<HWND>(m_window->winId());
    if (!hwnd) return;
    
    // Enable shadow and DWM effects
    MARGINS margins = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    
    // Set window style to enable Aero Snap
    LONG style = GetWindowLong(hwnd, GWL_STYLE);
    style |= WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;
    SetWindowLong(hwnd, GWL_STYLE, style);
    
    // Force window to update
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
#endif
}

#ifdef Q_OS_WIN
bool WindowHelper::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType != "windows_generic_MSG" || !m_window)
        return false;
    
    MSG* msg = static_cast<MSG*>(message);
    HWND hwnd = reinterpret_cast<HWND>(m_window->winId());
    
    if (msg->hwnd != hwnd)
        return false;
    
    switch (msg->message) {
    case WM_NCCALCSIZE: {
        // Return 0 to remove the standard frame
        if (msg->wParam == TRUE) {
            *result = 0;
            return true;
        }
        break;
    }
    
    case WM_NCHITTEST: {
        // Get cursor position
        POINT pt = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
        ScreenToClient(hwnd, &pt);
        
        RECT rc;
        GetClientRect(hwnd, &rc);
        
        int width = rc.right - rc.left;
        int height = rc.bottom - rc.top;
        int x = pt.x;
        int y = pt.y;
        
        // Check resize borders
        bool left = x < m_resizeMargin;
        bool right = x >= width - m_resizeMargin;
        bool top = y < m_resizeMargin;
        bool bottom = y >= height - m_resizeMargin;
        
        if (top && left) {
            *result = HTTOPLEFT;
            return true;
        }
        if (top && right) {
            *result = HTTOPRIGHT;
            return true;
        }
        if (bottom && left) {
            *result = HTBOTTOMLEFT;
            return true;
        }
        if (bottom && right) {
            *result = HTBOTTOMRIGHT;
            return true;
        }
        if (top) {
            *result = HTTOP;
            return true;
        }
        if (bottom) {
            *result = HTBOTTOM;
            return true;
        }
        if (left) {
            *result = HTLEFT;
            return true;
        }
        if (right) {
            *result = HTRIGHT;
            return true;
        }
        
        // Title bar area for dragging and snap
        if (y < m_titleBarHeight && y >= m_resizeMargin) {
            *result = HTCAPTION;
            return true;
        }
        
        // Client area
        *result = HTCLIENT;
        return true;
    }
    
    case WM_GETMINMAXINFO: {
        // Handle maximize to respect taskbar
        MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(msg->lParam);
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (monitor) {
            MONITORINFO mi;
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfo(monitor, &mi)) {
                mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
                mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
                mmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
                mmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
            }
        }
        *result = 0;
        return true;
    }
    }
    
    return false;
}
#endif


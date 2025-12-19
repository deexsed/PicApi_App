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
        // Отключить native event filter для старого окна
        if (m_window && m_aeroSnapEnabled) {
            qApp->removeNativeEventFilter(this);
            m_aeroSnapEnabled = false;
        }
        
        m_window = window;
        m_isClosing = false;
        emit windowChanged();
        
        // Подключить обработчик закрытия окна
        if (m_window) {
            QObject::connect(m_window, &QQuickWindow::destroyed, this, [this]() {
                m_isClosing = true;
                if (m_aeroSnapEnabled) {
                    qApp->removeNativeEventFilter(this);
                    m_aeroSnapEnabled = false;
                }
                m_window = nullptr;
            });
            
            if (m_aeroSnapEnabled) {
                enableAeroSnap();
            }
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

void WindowHelper::setControlButtonsWidth(int width)
{
    if (m_controlButtonsWidth != width) {
        m_controlButtonsWidth = width;
        emit controlButtonsWidthChanged();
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
    
    // Get window handle - проверяем валидность окна
    WId wid = m_window->winId();
    if (wid == 0) return;
    HWND hwnd = reinterpret_cast<HWND>(wid);
    if (!hwnd || !IsWindow(hwnd)) return;
    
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

void WindowHelper::disableAeroSnap()
{
#ifdef Q_OS_WIN
    m_isClosing = true;
    if (m_aeroSnapEnabled) {
        qApp->removeNativeEventFilter(this);
        m_aeroSnapEnabled = false;
    }
#endif
}

void WindowHelper::toggleMaximize()
{
#ifdef Q_OS_WIN
    if (!m_window) return;
    
    WId wid = m_window->winId();
    if (wid == 0) return;
    HWND hwnd = reinterpret_cast<HWND>(wid);
    if (!hwnd || !IsWindow(hwnd)) return;
    
    WINDOWPLACEMENT wp;
    wp.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd, &wp);
    
    if (wp.showCmd == SW_MAXIMIZE) {
        // Restore to previous position
        ShowWindow(hwnd, SW_RESTORE);
    } else {
        // Maximize on current monitor
        ShowWindow(hwnd, SW_MAXIMIZE);
    }
#else
    if (!m_window) return;
    
    if (m_window->visibility() == QWindow::Maximized) {
        m_window->showNormal();
    } else {
        m_window->showMaximized();
    }
#endif
}

bool WindowHelper::isMaximized() const
{
#ifdef Q_OS_WIN
    if (!m_window) return false;
    
    WId wid = m_window->winId();
    if (wid == 0) return false;
    HWND hwnd = reinterpret_cast<HWND>(wid);
    if (!hwnd || !IsWindow(hwnd)) return false;
    
    WINDOWPLACEMENT wp;
    wp.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd, &wp);
    
    return wp.showCmd == SW_MAXIMIZE;
#else
    if (!m_window) return false;
    return m_window->visibility() == QWindow::Maximized;
#endif
}

#ifdef Q_OS_WIN
bool WindowHelper::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    // Не обрабатывать события, если окно закрывается или уничтожено
    if (eventType != "windows_generic_MSG" || !m_window || m_isClosing)
        return false;
    
    MSG* msg = static_cast<MSG*>(message);
    WId wid = m_window->winId();
    if (wid == 0) return false;
    HWND hwnd = reinterpret_cast<HWND>(wid);
    
    // Проверяем валидность окна перед обработкой событий
    if (!hwnd || !IsWindow(hwnd))
        return false;
    
    if (msg->hwnd != hwnd)
        return false;
    
    switch (msg->message) {
    case WM_NCCALCSIZE: {
        if (msg->wParam == TRUE) {
            NCCALCSIZE_PARAMS* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam);
            
            // Check if window is maximized
            WINDOWPLACEMENT wp;
            wp.length = sizeof(WINDOWPLACEMENT);
            GetWindowPlacement(hwnd, &wp);
            
            if (wp.showCmd == SW_MAXIMIZE) {
                // When maximized, Windows adds an invisible border that extends
                // beyond the screen. We need to compensate for this.
                HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                if (monitor) {
                    MONITORINFO mi;
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfo(monitor, &mi)) {
                        // Set the client area to exactly match the work area
                        params->rgrc[0] = mi.rcWork;
                    }
                }
            }
            // For non-maximized state, return 0 to remove the standard frame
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
        
        // FIRST: Check if cursor is in window control buttons area (top-right)
        // These must be clickable at the very edge of the window
        bool inControlButtonsArea = (x >= width - m_controlButtonsWidth) && (y < m_titleBarHeight);
        if (inControlButtonsArea) {
            *result = HTCLIENT;  // Let QML handle button clicks
            return true;
        }
        
        // Check resize borders (but not in control buttons area)
        bool left = x < m_resizeMargin;
        bool right = x >= width - m_resizeMargin;
        bool top = y < m_resizeMargin;
        bool bottom = y >= height - m_resizeMargin;
        
        if (top && left) {
            *result = HTTOPLEFT;
            return true;
        }
        // Skip HTTOPRIGHT - control buttons area already handled above
        if (top && right && !inControlButtonsArea) {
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
        // Exclude window control buttons on the right side
        if (y < m_titleBarHeight && y >= m_resizeMargin) {
            // Check if cursor is over the window control buttons (right side)
            if (x >= width - m_controlButtonsWidth) {
                *result = HTCLIENT;  // Let QML handle button clicks
                return true;
            }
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


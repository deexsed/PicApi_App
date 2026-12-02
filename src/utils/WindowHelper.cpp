#include "WindowHelper.h"

#include <QCoreApplication>
#include <QPlatformSurfaceEvent>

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
    disableAeroSnap();
}

void WindowHelper::setWindow(QQuickWindow *window)
{
    if (m_window == window)
        return;

    QObject::disconnect(m_windowDestroyed);
#ifdef Q_OS_WIN
    if (m_window)
        m_window->removeEventFilter(this);
    detachNativeFrame();
#endif

    m_window = window;
    if (window) {
        m_windowDestroyed = connect(window, &QObject::destroyed, this, [this] {
#ifdef Q_OS_WIN
            detachNativeFrame();
#endif
            emit windowChanged();
        });
#ifdef Q_OS_WIN
        window->installEventFilter(this);
        attachNativeFrame();
#endif
    }
    emit windowChanged();
}

void WindowHelper::setTitleBarHeight(int height)
{
    if (m_titleBarHeight == height)
        return;
    m_titleBarHeight = height;
    emit titleBarHeightChanged();
}

void WindowHelper::setResizeMargin(int margin)
{
    if (m_resizeMargin == margin)
        return;
    m_resizeMargin = margin;
    emit resizeMarginChanged();
}

void WindowHelper::setControlButtonsWidth(int width)
{
    if (m_controlButtonsWidth == width)
        return;
    m_controlButtonsWidth = width;
    emit controlButtonsWidthChanged();
}

void WindowHelper::enableAeroSnap()
{
#ifdef Q_OS_WIN
    m_aeroSnapEnabled = true;
    attachNativeFrame();
#endif
}

void WindowHelper::disableAeroSnap()
{
#ifdef Q_OS_WIN
    m_aeroSnapEnabled = false;
    detachNativeFrame();
#endif
}

void WindowHelper::toggleMaximize()
{
    if (!m_window)
        return;
    if (isMaximized())
        m_window->showNormal();
    else
        m_window->showMaximized();
}

bool WindowHelper::isMaximized() const
{
    return m_window && m_window->visibility() == QWindow::Maximized;
}

#ifdef Q_OS_WIN
bool WindowHelper::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_window && event->type() == QEvent::PlatformSurface) {
        const auto *surfaceEvent = static_cast<QPlatformSurfaceEvent *>(event);
        if (surfaceEvent->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated)
            attachNativeFrame();
        else
            detachNativeFrame();
    }
    return QObject::eventFilter(watched, event);
}

void WindowHelper::attachNativeFrame()
{
    if (!m_aeroSnapEnabled || m_nativeWindowId || !m_window || !m_window->handle()
        || !QCoreApplication::instance())
        return;

    auto hwnd = reinterpret_cast<HWND>(m_window->winId());
    if (!hwnd || !IsWindow(hwnd))
        return;

    m_nativeWindowId = reinterpret_cast<WId>(hwnd);
    QCoreApplication::instance()->installNativeEventFilter(this);
    const MARGINS margins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    const LONG style = GetWindowLong(hwnd, GWL_STYLE);
    SetWindowLong(hwnd, GWL_STYLE, style | WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
}

void WindowHelper::detachNativeFrame()
{
    if (!m_nativeWindowId)
        return;

    m_nativeWindowId = 0;
    if (m_interactiveGeometryChange) {
        m_interactiveGeometryChange = false;
        emit interactiveGeometryChangeChanged();
    }
    if (auto *app = QCoreApplication::instance())
        app->removeNativeEventFilter(this);
}

bool WindowHelper::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType != "windows_generic_MSG" || !m_nativeWindowId)
        return false;

    const auto *msg = static_cast<MSG *>(message);
    auto hwnd = reinterpret_cast<HWND>(m_nativeWindowId);
    if (msg->hwnd != hwnd || !m_window)
        return false;

    if (msg->message == WM_ENTERSIZEMOVE || msg->message == WM_EXITSIZEMOVE) {
        const bool interactive = msg->message == WM_ENTERSIZEMOVE;
        if (m_interactiveGeometryChange != interactive) {
            m_interactiveGeometryChange = interactive;
            emit interactiveGeometryChangeChanged();
        }
        return false;
    }

    if (m_window->visibility() == QWindow::FullScreen)
        return false;

    switch (msg->message) {
    case WM_NCCALCSIZE:
        if (msg->wParam != TRUE)
            return false;
        if (IsZoomed(hwnd)) {
            MONITORINFO monitor{};
            monitor.cbSize = sizeof(monitor);
            if (GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
                reinterpret_cast<NCCALCSIZE_PARAMS *>(msg->lParam)->rgrc[0] = monitor.rcWork;
        }
        *result = 0;
        return true;

    case WM_NCHITTEST: {
        const qreal scale = m_window->devicePixelRatio();
        POINT point{GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
        ScreenToClient(hwnd, &point);
        RECT rect{};
        GetClientRect(hwnd, &rect);
        const auto titleHeight = qRound(m_titleBarHeight * scale);
        const auto buttonWidth = qRound(m_controlButtonsWidth * scale);
        const auto margin = qRound(m_resizeMargin * scale);
        *result = HTCLIENT;
        if (point.y >= 0 && point.y < titleHeight && point.x >= rect.right - buttonWidth)
            return true;

        if (!IsZoomed(hwnd)) {
            const bool left = point.x < margin;
            const bool right = point.x >= rect.right - margin;
            if (point.y < margin)
                *result = left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
            else if (point.y >= rect.bottom - margin)
                *result = left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
            else if (left || right)
                *result = left ? HTLEFT : HTRIGHT;
        }
        if (*result == HTCLIENT && point.y >= 0 && point.y < titleHeight)
            *result = HTCAPTION;
        return true;
    }

    case WM_GETMINMAXINFO: {
        const qreal scale = m_window->devicePixelRatio();
        auto *limits = reinterpret_cast<MINMAXINFO *>(msg->lParam);
        limits->ptMinTrackSize.x = qRound(m_window->minimumWidth() * scale);
        limits->ptMinTrackSize.y = qRound(m_window->minimumHeight() * scale);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        if (GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) {
            limits->ptMaxPosition.x = monitor.rcWork.left - monitor.rcMonitor.left;
            limits->ptMaxPosition.y = monitor.rcWork.top - monitor.rcMonitor.top;
            limits->ptMaxSize.x = monitor.rcWork.right - monitor.rcWork.left;
            limits->ptMaxSize.y = monitor.rcWork.bottom - monitor.rcWork.top;
        }
        *result = 0;
        return true;
    }

    default:
        return false;
    }
}
#endif

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>

#ifdef Q_OS_WIN
#include <QAbstractNativeEventFilter>
#endif

class WindowHelper : public QObject
#ifdef Q_OS_WIN
    , public QAbstractNativeEventFilter
#endif
{
    Q_OBJECT
    Q_PROPERTY(bool interactiveGeometryChange READ interactiveGeometryChange NOTIFY interactiveGeometryChangeChanged)
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(int titleBarHeight READ titleBarHeight WRITE setTitleBarHeight NOTIFY titleBarHeightChanged)
    Q_PROPERTY(int resizeMargin READ resizeMargin WRITE setResizeMargin NOTIFY resizeMarginChanged)
    Q_PROPERTY(int controlButtonsWidth READ controlButtonsWidth WRITE setControlButtonsWidth NOTIFY controlButtonsWidthChanged)

public:
    explicit WindowHelper(QObject *parent = nullptr);
    ~WindowHelper() override;

    bool interactiveGeometryChange() const { return m_interactiveGeometryChange; }
    QQuickWindow *window() const { return m_window; }
    void setWindow(QQuickWindow *window);

    int titleBarHeight() const { return m_titleBarHeight; }
    void setTitleBarHeight(int height);
    int resizeMargin() const { return m_resizeMargin; }
    void setResizeMargin(int margin);
    int controlButtonsWidth() const { return m_controlButtonsWidth; }
    void setControlButtonsWidth(int width);

    Q_INVOKABLE void enableAeroSnap();
    Q_INVOKABLE void disableAeroSnap();
    Q_INVOKABLE void toggleMaximize();
    Q_INVOKABLE bool isMaximized() const;

signals:
    void windowChanged();
    void interactiveGeometryChangeChanged();
    void titleBarHeightChanged();
    void resizeMarginChanged();
    void controlButtonsWidthChanged();

private:
#ifdef Q_OS_WIN
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;
    void attachNativeFrame();
    void detachNativeFrame();

    WId m_nativeWindowId = 0;
    bool m_aeroSnapEnabled = false;
#endif
    bool m_interactiveGeometryChange = false;
    QPointer<QQuickWindow> m_window;
    QMetaObject::Connection m_windowDestroyed;
    int m_titleBarHeight = 32;
    int m_resizeMargin = 8;
    int m_controlButtonsWidth = 138;
};

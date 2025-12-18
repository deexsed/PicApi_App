#ifndef WINDOWHELPER_H
#define WINDOWHELPER_H

#include <QObject>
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
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(int titleBarHeight READ titleBarHeight WRITE setTitleBarHeight NOTIFY titleBarHeightChanged)
    Q_PROPERTY(int resizeMargin READ resizeMargin WRITE setResizeMargin NOTIFY resizeMarginChanged)

public:
    explicit WindowHelper(QObject *parent = nullptr);
    ~WindowHelper();

    QQuickWindow* window() const { return m_window; }
    void setWindow(QQuickWindow* window);

    int titleBarHeight() const { return m_titleBarHeight; }
    void setTitleBarHeight(int height);

    int resizeMargin() const { return m_resizeMargin; }
    void setResizeMargin(int margin);

    Q_INVOKABLE void enableAeroSnap();

#ifdef Q_OS_WIN
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

signals:
    void windowChanged();
    void titleBarHeightChanged();
    void resizeMarginChanged();

private:
    QQuickWindow* m_window = nullptr;
    int m_titleBarHeight = 32;
    int m_resizeMargin = 8;
    bool m_aeroSnapEnabled = false;
};

#endif // WINDOWHELPER_H


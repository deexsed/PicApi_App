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
    Q_PROPERTY(int controlButtonsWidth READ controlButtonsWidth WRITE setControlButtonsWidth NOTIFY controlButtonsWidthChanged)

public:
    explicit WindowHelper(QObject *parent = nullptr);
    ~WindowHelper();

    QQuickWindow* window() const { return m_window; }
    void setWindow(QQuickWindow* window);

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

#ifdef Q_OS_WIN
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

signals:
    void windowChanged();
    void titleBarHeightChanged();
    void resizeMarginChanged();
    void controlButtonsWidthChanged();

private:
    QQuickWindow* m_window = nullptr;
    int m_titleBarHeight = 32;
    int m_resizeMargin = 8;
    int m_controlButtonsWidth = 138;  // Default: 3 buttons * 46px
    bool m_aeroSnapEnabled = false;
    bool m_isClosing = false;
};

#endif // WINDOWHELPER_H


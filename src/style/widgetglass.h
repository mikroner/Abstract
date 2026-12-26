// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../common/widgetsettings.h"
#include <QObject>
#include <QRegion>
#include <QSet>
#include <QStyle>

class QApplication;
class QColor;
class QGraphicsView;
class QPainter;
class QWidget;

namespace Abstract {
class WidgetGlass final : public QObject {
public:
    // Alpha availability can be injected by the offscreen smoke test.
    using AlphaSupport = bool (*)();
    explicit WidgetGlass(QObject *parent = nullptr, AlphaSupport supportsAlpha = nullptr);
    void start(QApplication *app);
    void stop(QApplication *app);
    bool fill(QPainter *p, const QRect &rect, const QColor &color, const QWidget *w) const;
    static DolphinSurface surface(const QWidget *w);
    // Dolphin-specific layout paths continue using isClient().
    static bool isClient(const QWidget *w);
    static bool isSupportedClient(const QWidget *w);
    static WidgetApplication application();
    static bool nativeKonsoleClient(const QWidget *w);
    static QColor paneColor(const QWidget *w);
    static QColor tabStripColor(const QWidget *w);
    static QColor dividerColor(const QWidget *w);
    static void setDetailRowPalette(QGraphicsView *view, int opacity, int targetOpacity=-1);
    static void paintDetailHeader(QPainter *p,const QRect &rect,const QColor &pane,const QColor &ink,int opacity,QStyle::State state);
    static QColor adaptiveButtonTint(const QPalette &palette, bool activeWindow, QStyle::State state);
    // Find the nearest owning region without enrolling every child for blur.
    static const QWidget *controlRegion(const QWidget *w);
    int controlOpacity(const QWidget *w) const;
    static int settingsNativeOpacity(const QWidget *w);
    static QColor itemTint(const QPalette &palette, bool activeWindow, QStyle::State state);
    static bool hasGlassItemPalette(const QPalette &palette);
    bool itemGlass(const QWidget *w, const QPalette &palette) const;
    int opacity(const QWidget *w) const;
    int regionOpacity(const QWidget *w, DolphinSurface kind) const;
    int dividerOpacity(const QWidget *w) const;
    static bool isDockSeparator(const QWidget *w);
    static QRegion dockSeparatorMask(const QWidget *w);
    static void paintDockSeparator(QPainter *p, const QRegion &mask, const QColor &color, int opacity);
    static bool dividerWantsBlur(const DolphinSurfaceValue &sidebar, const DolphinSurfaceValue &files) {
        return (sidebar.translucent() && sidebar.blur) || (files.translucent() && files.blur);
    }
    QRegion blurRegion(const QWidget *window) const;
    static constexpr int blendDividerOpacity(int sidebar, int files) { return (sidebar+files+1)/2; }
    static void sourceFill(QPainter *p, const QRect &rect, QColor color, int opacity);
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    bool running = false;
    bool active = false;
    AlphaSupport alphaSupport;
    WidgetApplication appKind = WidgetApplication::Unsupported;
    DolphinValues values{};
    QSet<QWidget *> pending;
    int rowTargetOpacity() const;
    bool prepare(QWidget *window);
    void schedule(QWidget *window);
    void updateBlur(QWidget *window);
    bool translucent(const QWidget *w) const;
    static bool isMain(const QWidget *w);
    static QRect clientRect(const QWidget *w, const QWidget *window);
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../common/quicksettings.h"
#include <QObject>
#include <QColor>
#include <QRect>
#include <QRegion>
#include <QVector>
#include <memory>

class QApplication;
class QPainter;
class QQuickItem;
class QQuickWindow;

namespace Abstract {
inline constexpr auto settingsNativeAlphaProperty="_abstract_settings_native_alpha";
inline constexpr auto settingsNativeRowsProperty="_abstract_settings_native_rows";
struct QuickLayer {
    QRect rect;
    QColor color;
    int opacity=100;
    bool blur=false;
    bool operator==(const QuickLayer &) const = default;
};
using QuickLayers=QVector<QuickLayer>;

// A single backdrop paints the final alpha, not source-over stacked
// rectangular tints. Later layers (navigation/header) supersede earlier ones.
void paintQuickLayers(QPainter *p,const QuickLayers &layers);
QRegion quickBlurRegion(const QuickLayers &layers);
qreal quickOverlayOpacity(int backing,int target);

class QuickGlass final : public QObject {
    Q_OBJECT
public:
    using AlphaSupport=bool (*)();
    explicit QuickGlass(QObject *parent=nullptr,AlphaSupport supportsAlpha=nullptr);
    ~QuickGlass() override;
    void start(QApplication *app);
    void stop(QApplication *app);
    static bool isApplicationWindow(const QQuickWindow *window);
    static bool isSimpleBackground(const QQuickItem *background);
protected:
    bool eventFilter(QObject *object,QEvent *event) override;
private:
    struct Private;
    std::unique_ptr<Private> d;
    void refresh();
    void refreshSettings();
private Q_SLOTS:
    void schedule();
};
}

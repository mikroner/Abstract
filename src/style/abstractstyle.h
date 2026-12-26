// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QProxyStyle>

class QApplication;
namespace Abstract {
class WidgetGlass;
class QuickGlass;
class Style final : public QProxyStyle {
public:
    explicit Style(QStyle *base, bool (*supportsAlpha)() = nullptr);
    void polish(QApplication *app) override;
    void unpolish(QApplication *app) override;
    void polish(QWidget *widget) override;
    void polish(QPalette &palette) override;
    void unpolish(QWidget *widget) override;
    void drawPrimitive(PrimitiveElement, const QStyleOption *, QPainter *, const QWidget *) const override;
    void drawControl(ControlElement, const QStyleOption *, QPainter *, const QWidget *) const override;
    void drawComplexControl(ComplexControl, const QStyleOptionComplex *, QPainter *, const QWidget *) const override;
    QSize sizeFromContents(ContentsType, const QStyleOption *, const QSize &, const QWidget *) const override;
    int pixelMetric(PixelMetric, const QStyleOption *, const QWidget *) const override;
    QRect subElementRect(SubElement, const QStyleOption *, const QWidget *) const override;
    QRect subControlRect(ComplexControl, const QStyleOptionComplex *, SubControl, const QWidget *) const override;
    SubControl hitTestComplexControl(ComplexControl, const QStyleOptionComplex *, const QPoint &, const QWidget *) const override;
protected:
    bool eventFilter(QObject *,QEvent *) override;
private:
    WidgetGlass *glass;
    QuickGlass *quickGlass;
};
}

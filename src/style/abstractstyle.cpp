// SPDX-License-Identifier: GPL-3.0-or-later
#include "abstractstyle.h"
#include "widgetglass.h"
#include "quickglass.h"
#include "../common/abstractpalette.h"
#include "../common/scrollbarpaint.h"
#include <QEvent>
#include <QVariant>
#include <QTransform>
#include <QRegion>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>
#include <QToolBar>
#include <QMenuBar>
#include <QMainWindow>
#include <QDebug>
#include <QAbstractButton>
#include <QSlider>
#include <QPolygonF>
#include <QToolButton>
#include <QLineEdit>
#include <QComboBox>
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QMenu>
#include <QTabBar>
#include <QTabWidget>
#include <QScrollBar>
#include <QApplication>
#include <QSettings>
#include <QFontMetrics>
#include <algorithm>
#include <limits>

namespace Abstract {
namespace {
constexpr qreal radius = 6;
QColor mix(const QColor &a, const QColor &b, qreal weight)
{
    return QColor::fromRgbF(a.redF()*(1-weight)+b.redF()*weight,
                           a.greenF()*(1-weight)+b.greenF()*weight,
                           a.blueF()*(1-weight)+b.blueF()*weight);
}
QColor color(const QStyleOption *o, QPalette::ColorRole role)
{
    const auto group = !(o->state & QStyle::State_Enabled) ? QPalette::Disabled :
                       (o->state & QStyle::State_Active) ? QPalette::Active : QPalette::Inactive;
    return o->palette.color(group, role);
}
// Konsole may retain an explicit menu palette across window activation or
// application color scheme changes. Use its actual toolbar palette instead
// of treating the menu as an independent header.
bool konsoleWindow(const QWidget *w)
{
    return w && qobject_cast<const QMainWindow *>(w->window())
        && (w->window()->inherits("Konsole::MainWindow")
            || QApplication::applicationName().compare(QStringLiteral("konsole"),Qt::CaseInsensitive)==0);
}
bool konsoleMenu(const QWidget *w)
{
    return qobject_cast<const QMenuBar *>(w) && konsoleWindow(w);
}
QPalette konsoleHeaderPalette(const QWidget *w)
{
    const auto *owner=w->window();
    const auto toolbars=owner->findChildren<QToolBar *>(QString(),Qt::FindDirectChildrenOnly);
    for(const auto *toolbar:toolbars)
        if(!toolbar->isHidden() && !toolbar->isFloating())return toolbar->palette();
    return owner->palette();
}
// Abstract's Button and Header color sets intentionally share the titlebar
// color. Use the actual window state even when a particular child is disabled.
QColor headerColor(const QStyleOption *o,const QWidget *w=nullptr)
{
    const bool active=w?w->window()->isActiveWindow():bool(o->state & QStyle::State_Active);
    const QPalette palette=konsoleMenu(w)?konsoleHeaderPalette(w):o->palette;
    const auto m=Palette::mode(palette);
    if(m!=Palette::Mode::Other)return Palette::header(m,active);
    return palette.color(active?QPalette::Active:QPalette::Inactive,QPalette::Button);
}
QColor scrollbarBackground(const QStyleOption *o,const QWidget *w)
{
    const auto group=(w?w->isActiveWindow():bool(o->state & QStyle::State_Active))
        ?QPalette::Active:QPalette::Inactive;
    // Non-Dolphin applications keep their own view palette, rather than a
    // hardcoded Window color that would draw a different rectangular gutter.
    for(auto *parent=w;parent;parent=parent->parentWidget()) {
        if(const auto *area=qobject_cast<const QAbstractScrollArea *>(parent)) {
            const auto *viewport=area->viewport();
            if(viewport) {
                const auto bg=viewport->palette().color(group,viewport->backgroundRole());
                if(bg.alpha()==255 || (w && w->window()->testAttribute(Qt::WA_TranslucentBackground)))return bg;
            }
            return area->palette().color(group,QPalette::Window);
        }
        if(parent->isWindow())break;
    }
    return o->palette.color(group,QPalette::Window);
}
bool inHeader(const QWidget *w)
{
    for(auto *parent=w;parent;parent=parent->parentWidget()) {
        if(qobject_cast<const QToolBar *>(parent)||qobject_cast<const QMenuBar *>(parent))return true;
        if(parent->isWindow())break;
    }
    return false;
}
QColor toolSurface(const QStyleOption *o,const QWidget *w)
{
    const QColor bg=inHeader(w)?headerColor(o):color(o,QPalette::Window);
    const auto group=(o->state & QStyle::State_Active)?QPalette::Active:QPalette::Inactive;
    const QColor ink=o->palette.color(group,QPalette::WindowText);
    qreal amount=.03;
    if(!(o->state & QStyle::State_Enabled)) amount*=.55;
    else if(o->state & QStyle::State_Sunken) amount+=.12;
    else if(o->state & QStyle::State_MouseOver) amount+=.055;
    return mix(bg,ink,amount);
}
const QWidget *navigator(const QWidget *w)
{
    for(auto *parent=w;parent;parent=parent->parentWidget()) {
        if(parent->inherits("KUrlNavigator"))return parent;
        if(parent->isWindow())break;
    }
    return nullptr;
}
bool embeddedEditor(const QWidget *w)
{
    const auto *edit=qobject_cast<const QLineEdit *>(w);
    if(!edit)return false;
    for(auto *parent=edit->parentWidget();parent;parent=parent->parentWidget()) {
        if(const auto *combo=qobject_cast<const QComboBox *>(parent))
            return combo->isEditable() && combo->lineEdit()==edit;
        if(parent->isWindow())break;
    }
    return false;
}
bool embeddedButton(const QWidget *w)
{
    if(navigator(w))return true;
    for(auto *parent=w?w->parentWidget():nullptr;parent;parent=parent->parentWidget()) {
        if(qobject_cast<const QLineEdit *>(parent))return true;
        if(parent->isWindow())break;
    }
    return false;
}
QStyleOption widgetState(const QStyleOption *o,const QWidget *w)
{
    QStyleOption opt=*o;
    if(w) {
        // KUrlNavigator may send State_None even when its window is active.
        opt.state.setFlag(QStyle::State_Active,w->isActiveWindow());
        opt.state.setFlag(QStyle::State_Enabled,w->isEnabled());
        const QWidget *focus=QApplication::focusWidget();
        opt.state.setFlag(QStyle::State_HasFocus,w->hasFocus() || (focus && w->isAncestorOf(focus)));
    }
    return opt;
}
QColor fieldFill(const QStyleOption *o,const QWidget *w,qreal amount=.065)
{
    const QColor bg=(inHeader(w)||navigator(w))?headerColor(o):color(o,QPalette::Window);
    return mix(bg,color(o,QPalette::WindowText),amount);
}
QColor surface(const QStyleOption *o, qreal strength = .075)
{
    if (!(o->state & QStyle::State_Enabled)) strength *= .55;
    else if (o->state & QStyle::State_Sunken) strength += .12;
    else if (o->state & QStyle::State_MouseOver) strength += .055;
    return mix(color(o,QPalette::Window), color(o,QPalette::WindowText), strength);
}
QColor outline(const QStyleOption *o) { return mix(color(o,QPalette::Window), color(o,QPalette::WindowText), .22); }
QColor accent(const QStyleOption *o) { return color(o,QPalette::Highlight); }
QColor translucentTint(QColor ink,qreal alpha)
{
    ink.setAlphaF(alpha);
    return ink;
}
bool actualActive(const QStyleOption *o,const QWidget *w)
{
    return w?w->isActiveWindow():bool(o->state & QStyle::State_Active);
}
QColor glassInk(const QStyleOption *o,const QWidget *w,QPalette::ColorRole role=QPalette::WindowText)
{
    return o->palette.color(actualActive(o,w)?QPalette::Active:QPalette::Inactive,role);
}
QColor glassControlTint(const QStyleOption *o,const QWidget *w)
{
    return WidgetGlass::adaptiveButtonTint(o->palette,actualActive(o,w),o->state);
}
QColor glassAccent(const QStyleOption *o,const QWidget *w,qreal alpha)
{
    return translucentTint(glassInk(o,w,QPalette::Highlight),alpha);
}
const QWidget *itemOwner(const QStyleOptionViewItem *item,const QWidget *w,QPainter *p)
{
    if(w)return w;
    if(item && item->widget)return item->widget;
    return dynamic_cast<const QWidget *>(p->device());
}
bool focused(const QStyleOption *o)
{
    return (o->state & QStyle::State_Enabled) && (o->state & QStyle::State_HasFocus);
}
void rounded(QPainter *p, QRectF r, QColor fill, QColor line = QColor(), qreal rad = radius)
{
    if (r.width() <= 0 || r.height() <= 0) return;
    p->save(); p->setRenderHint(QPainter::Antialiasing);
    p->setPen(line.isValid() ? QPen(line,1) : QPen(Qt::NoPen));
    p->setBrush(fill);
    if (line.isValid()) r.adjust(.5,.5,-.5,-.5);
    p->drawRoundedRect(r,rad,rad);
    p->restore();
}
QRect centered(const QRect &r, int w, int h)
{
    return QRect(r.x()+(r.width()-w)/2,r.y()+(r.height()-h)/2,w,h);
}
bool verticalTab(QTabBar::Shape shape)
{
    return shape==QTabBar::RoundedEast || shape==QTabBar::TriangularEast ||
           shape==QTabBar::RoundedWest || shape==QTabBar::TriangularWest;
}
QTransform tabTransform(const QRect &r,QTabBar::Shape shape)
{
    const qreal x=r.x(),y=r.y(),w=r.width(),h=r.height();
    switch(shape) {
    case QTabBar::RoundedSouth: case QTabBar::TriangularSouth:
        return QTransform(1,0,0,-1,x,y+h);
    case QTabBar::RoundedWest: case QTabBar::TriangularWest:
        return QTransform(0,1,1,0,x,y);
    case QTabBar::RoundedEast: case QTabBar::TriangularEast:
        return QTransform(0,1,-1,0,x+w,y);
    default: return QTransform(1,0,0,1,x,y);
    }
}
void connectedTab(QPainter *p,const QStyleOptionTab *tab,const QWidget *w,const WidgetGlass *glass)
{
    const QRect r=tab->rect;
    const bool selected=tab->state & QStyle::State_Selected;
    const bool hover=tab->state & QStyle::State_MouseOver;
    const bool dolphin=WidgetGlass::isClient(w);
    const bool glassTab=glass->opacity(w)<100;
    const QColor strip=(dolphin || glassTab)?WidgetGlass::tabStripColor(w):color(tab,QPalette::Window);
    // Flat tabs have no individual rounded rectangle or outline whatsoever.
    if(!selected && !hover)return;
    const qreal width=verticalTab(tab->shape)?r.height():r.width();
    const qreal height=(verticalTab(tab->shape)?r.width():r.height())-(selected?0:1);
    if(width<3||height<3)return;
    p->save();p->setRenderHint(QPainter::Antialiasing);
    p->setTransform(tabTransform(r,tab->shape),true);
    const qreal left=.5,right=width-.5,top=2.5;
    const qreal rad=qMin<qreal>(6,qMin((right-left)/2,height-top));
    QPainterPath edge;
    edge.moveTo(left,height);edge.lineTo(left,top+rad);
    edge.quadTo(left,top,left+rad,top);edge.lineTo(right-rad,top);
    edge.quadTo(right,top,right,top+rad);edge.lineTo(right,height);
    QPainterPath fill=edge;fill.closeSubpath();
    QColor bg=selected?(dolphin?WidgetGlass::paneColor(w):color(tab,QPalette::Base))
                       :mix(strip,color(tab,QPalette::WindowText),.045);
    if(dolphin || glassTab) {
        bg.setAlpha(qRound(glass->opacity(w)*255.0/100));
        // Replace the tab strip's alpha; do not accumulate two coats.
        p->setCompositionMode(QPainter::CompositionMode_Source);
    }
    p->fillPath(fill,bg);
    if(dolphin || glassTab)p->setCompositionMode(QPainter::CompositionMode_SourceOver);
    if(selected) {
        // Only the outside edge is traced: the pane-facing side is open.
        const auto edgeColor=glass->opacity(w)<100
            ?translucentTint(glassInk(tab,w),.15):mix(strip,color(tab,QPalette::WindowText),.15);
        p->setPen(QPen(edgeColor,1));
        p->setBrush(Qt::NoBrush);p->drawPath(edge);
    }
    p->restore();
}
// KFilePlacesView paints its own item labels using palette.text() rather
// than explicitly selecting the inactive group. Scope the fix to this view,
// leaving application palettes, semantic colors and other widgets untouched.
void updatePlacesPalette(QWidget *w,bool inactive)
{
    if(w->property("_abstract_places_guard").toBool())return;
    const QVariant saved=w->property("_abstract_places_original");
    const auto m=Palette::mode(w->palette());
    if(!inactive || m==Palette::Mode::Other) {
        if(!saved.isValid())return;
        w->setProperty("_abstract_places_guard",true);
        const bool explicitPalette=w->property("_abstract_places_explicit").toBool();
        w->setProperty("_abstract_places_original",QVariant());
        w->setProperty("_abstract_places_explicit",QVariant());
        // Restore inherited palettes by clearing the local override.
        if(!explicitPalette)w->setPalette(QPalette());
        else if(m!=Palette::Mode::Other)w->setPalette(saved.value<QPalette>());
        w->setProperty("_abstract_places_guard",QVariant());
        w->update();
        if(auto *view=qobject_cast<QAbstractItemView *>(w))view->viewport()->update();
        return;
    }
    const QPalette current=w->palette();
    if(!saved.isValid()) {
        w->setProperty("_abstract_places_original",QVariant::fromValue(current));
        w->setProperty("_abstract_places_explicit",w->testAttribute(Qt::WA_SetPalette));
    }
    const bool explicitPalette=w->property("_abstract_places_explicit").toBool();
    QPalette local=explicitPalette?w->property("_abstract_places_original").value<QPalette>():QPalette();
    const QColor ink=Palette::text(m,false);
    bool changed=false;
    for(auto role:{QPalette::Text,QPalette::WindowText,QPalette::ButtonText,
                   QPalette::HighlightedText,QPalette::PlaceholderText}) {
        for(auto group:{QPalette::Active,QPalette::Inactive}) {
            changed|=current.color(group,role)!=ink;
            local.setColor(group,role,ink);
        }
    }
    if(!changed)return;
    w->setProperty("_abstract_places_guard",true);
    w->setPalette(local);
    w->setProperty("_abstract_places_guard",QVariant());
    w->update();
    if(auto *view=qobject_cast<QAbstractItemView *>(w))view->viewport()->update();
}
int sbWidth()
{
    static const int width = [] { QSettings c(QSettings::IniFormat,QSettings::UserScope,"Abstract","style");
        return std::clamp(c.value("ScrollbarWidth",12).toInt(),8,24); }();
    return width;
}
void arrow(QPainter *p,const QRect &r,QColor c)
{
    p->save(); p->setRenderHint(QPainter::Antialiasing); p->setPen(QPen(c,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    const QPointF m=r.center(); p->drawPolyline(QPolygonF{m+QPointF(-4,-2),m+QPointF(0,2),m+QPointF(4,-2)}); p->restore();
}
}
Style::Style(QStyle *base,bool (*supportsAlpha)()) : QProxyStyle(base), glass(new WidgetGlass(this,supportsAlpha)), quickGlass(new QuickGlass(this,supportsAlpha)) { setObjectName("Abstract"); }
void Style::polish(QApplication *app) { QProxyStyle::polish(app); glass->start(app); quickGlass->start(app); }
void Style::unpolish(QApplication *app) { quickGlass->stop(app); glass->stop(app); QProxyStyle::unpolish(app); }
void Style::polish(QWidget *w)
{
    QProxyStyle::polish(w);
    if(konsoleWindow(w) && (w->isWindow() || konsoleMenu(w)))w->installEventFilter(this);
    if(embeddedEditor(w) || (navigator(w) && qobject_cast<QComboBox *>(w))) {
        w->setProperty("_abstract_input_background",int(w->autoFillBackground()) |
                       (int(w->testAttribute(Qt::WA_OpaquePaintEvent))<<1));
        w->setAutoFillBackground(false);
        w->setAttribute(Qt::WA_OpaquePaintEvent,false);
    }
    if(qobject_cast<QTabBar *>(w)) {
        w->setProperty("_abstract_tab_background",int(w->backgroundRole())*2+int(w->autoFillBackground()));
        w->setBackgroundRole(QPalette::Window);
        w->setAutoFillBackground(true);
    }
    if(w->inherits("KFilePlacesView")) {
        w->installEventFilter(this);
        updatePlacesPalette(w,!w->isActiveWindow());
    }
    if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w) ||
        qobject_cast<QComboBox *>(w) || qobject_cast<QTabBar *>(w) ||
        qobject_cast<QScrollBar *>(w)) w->setAttribute(Qt::WA_Hover,true);
}
void Style::unpolish(QWidget *w)
{
    if(qobject_cast<QMainWindow *>(w) || qobject_cast<QMenuBar *>(w))w->removeEventFilter(this);
    if(w->inherits("KFilePlacesView")) {
        w->removeEventFilter(this);
        updatePlacesPalette(w,false);
    }
    if(const auto saved=w->property("_abstract_input_background");saved.isValid()) {
        w->setAutoFillBackground(saved.toInt()&1);
        w->setAttribute(Qt::WA_OpaquePaintEvent,saved.toInt()&2);
        w->setProperty("_abstract_input_background",QVariant());
    }
    if(const auto saved=w->property("_abstract_tab_background");saved.isValid()) {
        w->setBackgroundRole(QPalette::ColorRole(saved.toInt()/2));
        w->setAutoFillBackground(saved.toInt()&1);
        w->setProperty("_abstract_tab_background",QVariant());
    }
    QProxyStyle::unpolish(w);
}
bool Style::eventFilter(QObject *object,QEvent *event)
{
    if(auto *w=qobject_cast<QWidget *>(object);konsoleWindow(w)) {
        switch(event->type()) {
        case QEvent::WindowActivate:case QEvent::WindowDeactivate:
        case QEvent::ActivationChange:case QEvent::PaletteChange:
        case QEvent::ApplicationPaletteChange:case QEvent::Show:
            // Do not wait for hover or menu interaction to invalidate the
            // backing store. Updating is queued until activation is settled.
            if(w->isWindow()) {
                for(auto *bar:w->findChildren<QMenuBar *>()) {
                    if(bar->window()!=w)continue;
                    bar->update();
                    if(qEnvironmentVariableIsSet("ABSTRACT_DEBUG_KONSOLE")) {
                        QStyleOption opt;opt.initFrom(bar);
                        qInfo() << "Abstract Konsole menu:" << "active" << w->isActiveWindow()
                                << "header" << headerColor(&opt,bar).name()
                                << "local button" << opt.palette.color(QPalette::Active,QPalette::Button).name();
                    }
                }
            } else if(konsoleMenu(w))w->update();
            break;
        default:break;
        }
    }
    if(auto *w=qobject_cast<QWidget *>(object);w && w->inherits("KFilePlacesView")) {
        switch(event->type()) {
        case QEvent::WindowActivate:updatePlacesPalette(w,false);break;
        case QEvent::WindowDeactivate:updatePlacesPalette(w,true);break;
        case QEvent::Show:case QEvent::ActivationChange:case QEvent::PaletteChange:case QEvent::ApplicationPaletteChange:
            updatePlacesPalette(w,!w->isActiveWindow());break;
        default:break;
        }
    }
    return QProxyStyle::eventFilter(object,event);
}
void Style::polish(QPalette &p)
{
    QProxyStyle::polish(p);
    Palette::applyInactive(p);
}
int Style::pixelMetric(PixelMetric m,const QStyleOption *o,const QWidget *w) const
{
    switch(m) {
    case PM_ButtonMargin: return 12;
    case PM_IndicatorWidth: case PM_IndicatorHeight:
    case PM_ExclusiveIndicatorWidth: case PM_ExclusiveIndicatorHeight: return 20;
    case PM_ScrollBarExtent: return sbWidth();
    case PM_ScrollBarSliderMin: return 30;
    case PM_SliderThickness: case PM_SliderLength: return 18;
    case PM_SplitterWidth: return 8;
    case PM_DockWidgetSeparatorExtent:
        if(WidgetGlass::isClient(w))return 1;
        return QProxyStyle::pixelMetric(m,o,w);
    case PM_ToolBarItemSpacing: return 4;
    case PM_ToolBarFrameWidth: case PM_MenuBarPanelWidth: return 0;
    case PM_TabBarTabOverlap: return 0;
    case PM_TabBarBaseOverlap: return 1;
    default: return QProxyStyle::pixelMetric(m,o,w);
    }
}
QSize Style::sizeFromContents(ContentsType t,const QStyleOption *o,const QSize &s,const QWidget *w) const
{
    auto z=QProxyStyle::sizeFromContents(t,o,s,w);
    switch(t) {
    case CT_PushButton: case CT_LineEdit: case CT_ComboBox:
        z.setHeight(qMax(30,z.height())); break;
    case CT_ToolButton: {
        z.setHeight(qMax(30,z.height()));
        const auto *b=qstyleoption_cast<const QStyleOptionToolButton *>(o);
        if(b && (b->features & QStyleOptionToolButton::HasMenu) &&
           !(b->features & QStyleOptionToolButton::MenuButtonPopup))
            z.setWidth(qMax(z.width(),s.width()+qMax(12,pixelMetric(PM_MenuButtonIndicator,o,w))+8));
        break;
    }
    case CT_MenuItem: {
        const auto *mi=qstyleoption_cast<const QStyleOptionMenuItem *>(o);
        if(mi && mi->menuItemType!=QStyleOptionMenuItem::Separator) z.setHeight(qMax(28,z.height()));
        break;
    }
    default: break;
    }
    return z;
}
QRect Style::subElementRect(SubElement element,const QStyleOption *option,const QWidget *w) const
{
    // Breeze reserves a document-mode margin for its frame. Abstract has no
    // frame there: attach the page directly to the real tab bar geometry.
    if((element==SE_TabWidgetTabContents || element==SE_TabWidgetTabPane)
       && WidgetGlass::isClient(w)) {
        const auto *widget=qobject_cast<const QTabWidget *>(w);
        const auto *tab=qstyleoption_cast<const QStyleOptionTabWidgetFrame *>(option);
        if(widget && widget->documentMode() && tab) {
            QRect pane=tab->rect;
            if(tab->tabBarSize.isEmpty())return pane;
            const QRect bar=QProxyStyle::subElementRect(SE_TabWidgetTabBar,option,w);
            if(bar.isEmpty())return pane;
            switch(tab->shape) {
            case QTabBar::RoundedSouth:case QTabBar::TriangularSouth:pane.setBottom(bar.top()-1);break;
            case QTabBar::RoundedWest:case QTabBar::TriangularWest:pane.setLeft(bar.right()+1);break;
            case QTabBar::RoundedEast:case QTabBar::TriangularEast:pane.setRight(bar.left()-1);break;
            default:pane.setTop(bar.bottom()+1);break;
            }
            return pane.intersected(tab->rect);
        }
    }
    return QProxyStyle::subElementRect(element,option,w);
}
void Style::drawPrimitive(PrimitiveElement e,const QStyleOption *o,QPainter *p,const QWidget *w) const
{
    if(!o || !p) return;
    const QRect r=o->rect;
    switch(e) {
    case PE_Widget:
        if(WidgetGlass::settingsNativeOpacity(w)<100 && glass->fill(p,r,color(o,w->backgroundRole()),w))return;
        break;
    case PE_PanelButtonCommand:
        if(glass->controlOpacity(w)<100)
            rounded(p,r.adjusted(0,1,0,-1),glassControlTint(o,w),focused(o)?glassAccent(o,w,.55):QColor());
        else rounded(p,r.adjusted(0,1,0,-1),surface(o),focused(o)?accent(o):outline(o));
        return;
    case PE_PanelMenuBar:
        // QMenuBar constructs its own paint options and can omit State_Active.
        if(!glass->fill(p,r,headerColor(o,w),w))p->fillRect(r,headerColor(o,w)); return;
    case PE_PanelToolBar:
        if(!glass->fill(p,r,headerColor(o,w),w))p->fillRect(r,headerColor(o,w)); return;
    case PE_PanelButtonTool: {
        const bool on=o->state & State_On;
        if(embeddedButton(w) && !(o->state & (State_On|State_MouseOver|State_Sunken|State_HasFocus)))return;
        const bool keyboardFocus=focused(o) && (o->state & State_KeyboardFocusChange);
        if(glass->controlOpacity(w)<100) {
            // Paint only a low-alpha contrasting tint on top of the glass.
            // Source-over leaves the existing toolbar alpha and the label intact.
            const auto tint=WidgetGlass::adaptiveButtonTint(o->palette,w->isActiveWindow(),o->state);
            p->save();p->setCompositionMode(QPainter::CompositionMode_SourceOver);
            rounded(p,r.adjusted(1,1,-1,-1),tint,keyboardFocus?glassAccent(o,w,.55):QColor());
            p->restore();return;
        }
        const QColor fill=toolSurface(o,w);
        rounded(p,r.adjusted(1,1,-1,-1),on?mix(fill,accent(o),.26):fill,
                keyboardFocus?accent(o):QColor()); return;
    }
    case PE_PanelLineEdit: case PE_FrameLineEdit: {
        // A composed URL navigator owns its full surface. Its frameless combo
        // and child line edit must never paint their own backgrounds.
        if(embeddedEditor(w))return;
        if(w && qobject_cast<const QLineEdit *>(w) && qobject_cast<const QAbstractSpinBox *>(w->parentWidget())
           && WidgetGlass::settingsNativeOpacity(w->parentWidget())<100)return;
        if(w && w->inherits("KUrlNavigator")) {
            const auto opt=widgetState(o,w);
            if(glass->fill(p,r,fieldFill(&opt,w),w))
                rounded(p,r,Qt::transparent,focused(&opt)?glassAccent(&opt,w,.55):QColor());
            else rounded(p,r,fieldFill(&opt,w),focused(&opt)?accent(&opt):QColor());
            return;
        }
        if(glass->controlOpacity(w)<100) {
            const auto opt=widgetState(o,w);
            // The region already owns its background: field and focus
            // feedback are overlays, not a second solid rectangle.
            const auto edge=focused(&opt)?glassAccent(&opt,w,.55):QColor();
            if(e==PE_PanelLineEdit) {
                const auto tint=translucentTint(glassInk(&opt,w),focused(&opt)?.10:.065);
                rounded(p,r,tint,edge);
            } else if(edge.isValid()) rounded(p,r,Qt::transparent,edge);
            return;
        }
        QColor fill=fieldFill(o,w);
        if(const auto *le=qobject_cast<const QLineEdit *>(w);le&&le->isReadOnly())fill=fieldFill(o,w,.025);
        if(e==PE_PanelLineEdit)rounded(p,r,fill,focused(o)?accent(o):QColor());
        else if(focused(o))rounded(p,r,Qt::transparent,accent(o));
        return;
    }
    case PE_FrameTabWidget:
        // A native KCM tab pane can paint an opaque frame even though its
        // parent/child widget backings are translucent. Only the diagnostic's
        // enrolled QTabWidget gets this fill; other apps retain native style.
        if(w && qobject_cast<const QTabWidget *>(w) && WidgetGlass::settingsNativeOpacity(w)<100
           && glass->fill(p,r,color(o,QPalette::Window),w)) {
            rounded(p,r,Qt::transparent,translucentTint(glassInk(o,w),.22),3);
            return;
        }
        break;
    case PE_FrameTabBarBase: {
        const auto *base=qstyleoption_cast<const QStyleOptionTabBarBase *>(o);
        if(!base)break;
        const bool dolphin=WidgetGlass::isClient(w);
        const bool glassTab=glass->opacity(w)<100;
        const QColor strip=(dolphin || glassTab)?WidgetGlass::tabStripColor(w):color(o,QPalette::Window);
        if(!glass->fill(p,r,strip,w))p->fillRect(r,strip);
        const auto selected=r.intersected(base->selectedTabRect);
        if(dolphin) {
            const auto pane=WidgetGlass::paneColor(w);
            const auto opacity=glass->opacity(w);
            WidgetGlass::sourceFill(p,selected,pane,opacity);
            // No stroke between the tab strip and file view. The overlap
            // pixel is part of the pane, not a darker separator band.
            QRect edge;
            switch(base->shape) {
            case QTabBar::RoundedSouth:case QTabBar::TriangularSouth:edge=QRect(r.left(),r.top(),r.width(),1);break;
            case QTabBar::RoundedWest:case QTabBar::TriangularWest:edge=QRect(r.right(),r.top(),1,r.height());break;
            case QTabBar::RoundedEast:case QTabBar::TriangularEast:edge=QRect(r.left(),r.top(),1,r.height());break;
            default:edge=QRect(r.left(),r.bottom(),r.width(),1);break;
            }
            WidgetGlass::sourceFill(p,edge.intersected(r),pane,glass->regionOpacity(w,DolphinSurface::Files));
            return;
        }
        if(glassTab)WidgetGlass::sourceFill(p,selected,color(o,QPalette::Base),glass->opacity(w));
        else p->fillRect(selected,color(o,QPalette::Base));
        // Other applications keep their classic pane seam.
        p->save();p->setClipRegion(QRegion(r).subtracted(QRegion(base->selectedTabRect)),Qt::IntersectClip);
        p->setPen(glassTab?translucentTint(glassInk(o,w),.15):mix(strip,color(o,QPalette::WindowText),.15));
        switch(base->shape) {
        case QTabBar::RoundedSouth:case QTabBar::TriangularSouth:p->drawLine(r.topLeft(),r.topRight());break;
        case QTabBar::RoundedWest:case QTabBar::TriangularWest:p->drawLine(r.topRight(),r.bottomRight());break;
        case QTabBar::RoundedEast:case QTabBar::TriangularEast:p->drawLine(r.topLeft(),r.bottomLeft());break;
        default:p->drawLine(r.bottomLeft(),r.bottomRight());break;
        }
        p->restore();return;
    }
    case PE_IndicatorCheckBox: case PE_IndicatorRadioButton: {
        const bool radio=e==PE_IndicatorRadioButton;
        const bool checked=(o->state & State_On)||(o->state & State_NoChange);
        QRectF a=centered(r,qMin(20,r.width()),qMin(20,r.height()));
        const bool adaptive=glass->controlOpacity(w)<100;
        QColor fill=adaptive?(checked?glassAccent(o,w,.38):translucentTint(glassInk(o,w),.10))
                            :(checked?accent(o):surface(o,.10));
        rounded(p,a.adjusted(1,1,-1,-1),fill,focused(o)?(adaptive?glassAccent(o,w,.55):accent(o)):QColor(),radio?10:4);
        if(checked) {
            p->save(); p->setRenderHint(QPainter::Antialiasing);
            const auto ink=adaptive?glassInk(o,w):color(o,QPalette::HighlightedText);
            const auto m=a.center(); p->setPen(QPen(ink,2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            if(radio) { p->setPen(Qt::NoPen);p->setBrush(ink);p->drawEllipse(m,4,4); }
            else if(o->state & State_NoChange) p->drawLine(m+QPointF(-5,0),m+QPointF(5,0));
            else p->drawPolyline(QPolygonF{m+QPointF(-5,0),m+QPointF(-1,4),m+QPointF(5,-4)});
            p->restore();
        } return;
    }
    case PE_PanelItemViewRow:
    case PE_PanelItemViewItem: {
        const auto *item=qstyleoption_cast<const QStyleOptionViewItem *>(o);
        if(!item)break;
        const auto *owner=itemOwner(item,w,p);
        const bool adaptive=glass->itemGlass(owner,item->palette);
        if(e==PE_PanelItemViewRow && !adaptive)break;
        if(adaptive) {
            // The row and item primitives can both be called by Qt; only
            // the item primitive supplies hover/selection feedback.
            p->save();p->setCompositionMode(QPainter::CompositionMode_SourceOver);
            if(e==PE_PanelItemViewItem) {
                bool configuredRows=false;
                const int rows=owner?owner->property(settingsNativeRowsProperty).toInt(&configuredRows):100;
                const qreal rowAlpha=configuredRows?quickOverlayOpacity(WidgetGlass::settingsNativeOpacity(owner),rows):.10;
                if(item->backgroundBrush.style()==Qt::SolidPattern) {
                    auto bg=item->backgroundBrush.color();
                    if(bg.alpha()==255) {
                        // Explicit model colors in native Settings KCMs
                        // may be color samples, not normal row fill.
                        const bool neutral=bg==color(o,QPalette::Base) || bg==color(o,QPalette::AlternateBase)
                            || bg==color(o,QPalette::Window);
                        if(WidgetGlass::settingsNativeOpacity(owner)==100 || neutral)bg.setAlphaF(rowAlpha);
                    }
                    p->fillRect(r,bg);
                } else if(item->features & QStyleOptionViewItem::Alternate) {
                    auto tint=configuredRows?color(o,QPalette::AlternateBase):glassInk(o,owner);
                    tint.setAlphaF(configuredRows?rowAlpha:.08);
                    p->fillRect(r,tint);
                }
                if(o->state & (State_Selected|State_MouseOver))
                    rounded(p,r.adjusted(1,1,-1,-1),WidgetGlass::itemTint(item->palette,actualActive(o,owner),o->state),QColor(),4);
            }
            p->restore();return;
        }
        if(item->backgroundBrush.style()!=Qt::NoBrush)p->fillRect(r,item->backgroundBrush);
        else if(item->features & QStyleOptionViewItem::Alternate)p->fillRect(r,color(o,QPalette::AlternateBase));
        if(o->state & State_Selected)rounded(p,r.adjusted(1,1,-1,-1),accent(o),QColor(),4);
        else if(o->state & State_MouseOver)rounded(p,r.adjusted(1,1,-1,-1),surface(o,.08),QColor(),4);
        return;
    }
    case PE_PanelMenu:
        if(glass->fill(p,r,color(o,QPalette::Window),w)) {
            rounded(p,r,Qt::transparent,translucentTint(glassInk(o,w),.22)); return;
        }
        rounded(p,r,color(o,QPalette::Window),outline(o)); return;
    case PE_PanelTipLabel:
        rounded(p,r,color(o,QPalette::ToolTipBase),outline(o)); return;
    case PE_FrameFocusRect: {
        const auto *owner=w?w:dynamic_cast<const QWidget *>(p->device());
        const auto edge=glass->itemGlass(owner,o->palette)?glassAccent(o,owner,.45):accent(o);
        rounded(p,r.adjusted(1,1,-1,-1),Qt::transparent,edge,4); return;
    }
    case PE_PanelScrollAreaCorner: {
        const auto kind=WidgetGlass::surface(w);
        if(WidgetGlass::settingsNativeOpacity(w)<100)
            WidgetGlass::sourceFill(p,r,scrollbarBackground(o,w),glass->opacity(w));
        else if((kind==DolphinSurface::Sidebar || kind==DolphinSurface::Files)
           && (WidgetGlass::isClient(w) || glass->opacity(w)<100))
            WidgetGlass::sourceFill(p,r,WidgetGlass::paneColor(w),glass->opacity(w));
        else {
            const auto background=scrollbarBackground(o,w);
            WidgetGlass::sourceFill(p,r,background,qRound(background.alphaF()*100));
        }
        return;
    }
    case PE_IndicatorDockWidgetResizeHandle:
        if(WidgetGlass::isClient(w)) {
            // Qt's dock-area layout uses this primitive; retain the native
            // one-logical-pixel separator and its larger invisible hit zone.
            // The style option describes the actual separator, not the
            // extended mouse target. Cover every pixel of that rectangle.
            WidgetGlass::paintDockSeparator(p,QRegion(r),WidgetGlass::dividerColor(w),glass->dividerOpacity(w));
            return;
        }
        break;
    case PE_IndicatorToolBarSeparator: {
        p->save();p->setPen(glass->controlOpacity(w)<100?translucentTint(glassInk(o,w),.20):outline(o));
        if(o->state & State_Horizontal) p->drawLine(r.center().x(),r.top()+4,r.center().x(),r.bottom()-4);
        else p->drawLine(r.left()+4,r.center().y(),r.right()-4,r.center().y());
        p->restore(); return;
    }
    default: break;
    }
    QProxyStyle::drawPrimitive(e,o,p,w);
}
void Style::drawControl(ControlElement e,const QStyleOption *o,QPainter *p,const QWidget *w) const
{
    if(!o || !p) return;
    const QRect r=o->rect;
    switch(e) {
    case CE_ItemViewItem: {
        const auto *item=qstyleoption_cast<const QStyleOptionViewItem *>(o);
        if(!item || !glass->itemGlass(itemOwner(item,w,p),item->palette))break;
        auto copy=*item;
        for(auto group:{QPalette::Active,QPalette::Inactive,QPalette::Disabled})
            copy.palette.setColor(group,QPalette::HighlightedText,copy.palette.color(group,QPalette::Text));
        QProxyStyle::drawControl(e,&copy,p,w);return;
    }
    case CE_RubberBand: {
        const auto *owner=w?w:dynamic_cast<const QWidget *>(p->device());
        if(!glass->itemGlass(owner,o->palette))break;
        rounded(p,r,glassAccent(o,owner,.16),glassAccent(o,owner,.52),2);
        return;
    }
    case CE_PushButton:
        drawControl(CE_PushButtonBevel,o,p,w);
        QProxyStyle::drawControl(CE_PushButtonLabel,o,p,w);
        return;
    case CE_PushButtonBevel:
        drawPrimitive(PE_PanelButtonCommand,o,p,w);
        if(const auto *b=qstyleoption_cast<const QStyleOptionButton *>(o); b && (b->features & QStyleOptionButton::HasMenu))
            arrow(p,QRect(r.right()-20,r.top(),20,r.height()),color(o,QPalette::ButtonText));
        return;
    case CE_TabBarTab:
        drawControl(CE_TabBarTabShape,o,p,w);
        drawControl(CE_TabBarTabLabel,o,p,w);
        return;
    case CE_TabBarTabShape: {
        auto *tab=qstyleoption_cast<const QStyleOptionTab *>(o);
        if (!tab) break;
        connectedTab(p,tab,w,glass);
        return;
    }
    case CE_ComboBoxLabel: {
        const auto *cb=qstyleoption_cast<const QStyleOptionComboBox *>(o);
        if(!cb || !cb->editable)break;
        // CommonStyle fills an icon-sized Base rectangle for editable combos.
        // Paint just the icon, using the native edit-field and RTL geometry.
        if(!cb->currentIcon.isNull()) {
            const QRect edit=subControlRect(CC_ComboBox,cb,SC_ComboBoxEditField,w);
            const QRect icon=alignedRect(cb->direction,Qt::AlignLeft|Qt::AlignVCenter,
                                        QSize(cb->iconSize.width()+4,edit.height()),edit);
            p->save();p->setClipRect(edit,Qt::IntersectClip);
            cb->currentIcon.paint(p,centered(icon,cb->iconSize.width(),cb->iconSize.height()),
                                  Qt::AlignCenter,(cb->state & State_Enabled)?QIcon::Normal:QIcon::Disabled);
            p->restore();
        }
        return;
    }
    case CE_TabBarTabLabel: {
        p->save(); auto f=p->font(); f.setWeight(QFont::Normal);p->setFont(f);
        auto *source=qstyleoption_cast<const QStyleOptionTab *>(o);
        if(!source){p->restore();break;}
        auto tab=*source;
        QProxyStyle::drawControl(e,&tab,p,w); p->restore(); return;
    }
    case CE_ToolBar:
        if(!glass->fill(p,r,headerColor(o,w),w))p->fillRect(r,headerColor(o,w)); return;
    case CE_MenuBarEmptyArea:
        if(!glass->fill(p,r,headerColor(o,w),w))p->fillRect(r,headerColor(o,w)); return;
    case CE_MenuBarItem: {
        const auto *mi=qstyleoption_cast<const QStyleOptionMenuItem *>(o);
        if(!mi)break;
        // Menu selection/focus is not the top-level window's activation.
        // Preserve the item's enabled, hovered and selected flags.
        auto menu=*mi;
        if(w)menu.state.setFlag(State_Active,w->window()->isActiveWindow());
        const QColor bg=headerColor(&menu,w);
        if(!glass->fill(p,r,bg,w))p->fillRect(r,bg);
        if(menu.state & (State_Selected|State_Sunken))
            rounded(p,r.adjusted(2,1,-2,-1),glass->controlOpacity(w)<100?glassAccent(&menu,w,.25):mix(bg,accent(&menu),.24),QColor(),4);
        // Draw only the item's contents: Breeze must not repaint the header.
        p->save(); p->setFont(mi->font);
        int flags=Qt::AlignCenter|Qt::TextShowMnemonic;
        if(!styleHint(SH_UnderlineShortcut,&menu,w))flags|=Qt::TextHideMnemonic;
        QPalette pal=menu.palette;
        if(konsoleMenu(w)) {
            const auto header=konsoleHeaderPalette(w);
            for(auto group:{QPalette::Active,QPalette::Inactive,QPalette::Disabled})
                pal.setColor(group,QPalette::WindowText,header.color(group,QPalette::WindowText));
        }
        pal.setCurrentColorGroup(!(menu.state & State_Enabled)?QPalette::Disabled:
                                (menu.state & State_Active)?QPalette::Active:QPalette::Inactive);
        if(!mi->icon.isNull()) {
            const int size=pixelMetric(PM_SmallIconSize,&menu,w);
            mi->icon.paint(p,centered(r,size,size),Qt::AlignCenter,
                           (menu.state & State_Enabled)?QIcon::Normal:QIcon::Disabled);
        } else drawItemText(p,r,flags,pal,menu.state & State_Enabled,mi->text,QPalette::WindowText);
        p->restore(); return;
    }
    case CE_MenuEmptyArea:
        if(glass->fill(p,r,color(o,QPalette::Window),w))return;
        break;
    case CE_MenuItem: {
        const auto *mi=qstyleoption_cast<const QStyleOptionMenuItem *>(o);
        if(!mi) break;
        // Delegate item content and keyboard shortcut layout; paint selection ourselves.
        if(o->state & State_Selected) {
            const bool enabled=o->state & State_Enabled;
            const auto tint=glass->controlOpacity(w)<100
                ?(enabled?glassAccent(o,w,.25):translucentTint(glassInk(o,w),.06))
                :(enabled?mix(color(o,QPalette::Window),accent(o),.24):surface(o,.06));
            rounded(p,r.adjusted(3,1,-3,-1),tint,QColor(),4);
            QStyleOptionMenuItem copy=*mi;
            copy.state &= ~State_Selected;
            // Underlying style normally paints no background for unselected items.
            QProxyStyle::drawControl(e,&copy,p,w);
            return;
        }
        break;
    }
    case CE_Header: {
        const auto *header=qstyleoption_cast<const QStyleOptionHeader *>(o);
        const bool native=WidgetGlass::settingsNativeOpacity(w)<100;
        if(!header || (!native && (WidgetGlass::surface(w)!=DolphinSurface::Files || glass->opacity(w)==100)))break;
        // KItemListHeaderWidget supplies padding options without a widget
        // palette or State_Active, unlike regular column sections.
        auto copy=*header;
        if(!native)copy.palette=w->window()->palette();
        copy.state.setFlag(State_Active,w->isActiveWindow());
        copy.palette.setCurrentColorGroup(w->isActiveWindow()?QPalette::Active:QPalette::Inactive);
        p->save();p->setClipRect(r,Qt::IntersectClip);
        drawControl(CE_HeaderSection,&copy,p,w);
        copy.rect=subElementRect(SE_HeaderLabel,&copy,w);
        if(copy.rect.isValid() && !copy.text.isEmpty())drawControl(CE_HeaderLabel,&copy,p,w);
        if(header->sortIndicator!=QStyleOptionHeader::None) {
            copy.rect=r;
            copy.rect=subElementRect(SE_HeaderArrow,&copy,w);
            if(copy.rect.isValid())drawPrimitive(PE_IndicatorHeaderArrow,&copy,p,w);
        }
        p->restore();return;
    }
    case CE_HeaderEmptyArea:
    case CE_HeaderSection:
        if(const int native=WidgetGlass::settingsNativeOpacity(w);native<100) {
            const auto group=w->isActiveWindow()?QPalette::Active:QPalette::Inactive;
            WidgetGlass::paintDetailHeader(p,r,w->palette().color(group,QPalette::Window),
                                          w->palette().color(group,QPalette::WindowText),native,o->state);
            return;
        }
        if(const auto *owner=WidgetGlass::controlRegion(w);
           owner && (WidgetGlass::surface(owner)==DolphinSurface::Files
                  || WidgetGlass::surface(owner)==DolphinSurface::Sidebar)
           && glass->opacity(owner)<100) {
            const auto group=w->isActiveWindow()?QPalette::Active:QPalette::Inactive;
            const auto pane=WidgetGlass::paneColor(w);
            const auto ink=w->window()->palette().color(group,QPalette::WindowText);
            WidgetGlass::paintDetailHeader(p,r,pane,ink,glass->opacity(owner),o->state);
            return;
        }
        if(e==CE_HeaderEmptyArea)break;
        p->fillRect(r,surface(o,.08));
        p->save();p->setPen(glass->controlOpacity(w)<100?translucentTint(glassInk(o,w),.20):outline(o));p->drawLine(r.bottomLeft(),r.bottomRight());p->restore();return;
    case CE_HeaderLabel: {
        p->save();auto f=p->font();f.setWeight(QFont::Normal);p->setFont(f);
        QProxyStyle::drawControl(e,o,p,w);p->restore();return;
    }
    case CE_Splitter: {
        const bool adaptive=glass->controlOpacity(w)<100;
        p->save(); if(!adaptive)p->fillRect(r,color(o,QPalette::Window)); p->setRenderHint(QPainter::Antialiasing);
        const bool vertical=r.height()>r.width(); const QPoint c=r.center();
        p->setPen(Qt::NoPen);p->setBrush(adaptive?translucentTint(glassInk(o,w),.25):surface(o,.25));
        if(vertical) { p->drawRect(c.x(),r.top(),1,r.height()); for(int j=-1;j<=1;j++)p->drawEllipse(QPointF(c.x(),c.y()+j*5),1.4,1.4); }
        else { p->drawRect(r.left(),c.y(),r.width(),1); for(int j=-1;j<=1;j++)p->drawEllipse(QPointF(c.x()+j*5,c.y()),1.4,1.4); }
        p->restore();return;
    }
    case CE_ProgressBarGroove: {
        const auto *bar=qstyleoption_cast<const QStyleOptionProgressBar *>(o);
        if(!bar)break;
        const bool horiz=bar->state & State_Horizontal;
        const QRect track=horiz?centered(r,r.width(),qMin(r.height(),8)):centered(r,qMin(r.width(),8),r.height());
        rounded(p,track,glass->controlOpacity(w)<100?translucentTint(glassInk(o,w),.13):surface(o,.13),QColor(),4);return;
    }
    case CE_ProgressBarContents: {
        const auto *bar=qstyleoption_cast<const QStyleOptionProgressBar *>(o);
        if(!bar || bar->minimum==bar->maximum) break; // retain Breeze busy animation
        const bool horiz=bar->state & State_Horizontal;
        QRect track=horiz?centered(r,r.width(),qMin(r.height(),8)):centered(r,qMin(r.width(),8),r.height());
        const qreal fraction=std::clamp((qreal(bar->progress)-bar->minimum)/(qreal(bar->maximum)-bar->minimum),0.0,1.0);
        const bool reversed=bar->invertedAppearance ^ (horiz && bar->direction==Qt::RightToLeft);
        if(horiz) { const int n=qRound(track.width()*fraction); if(reversed)track.setLeft(track.right()-n+1);else track.setWidth(n); }
        else { const int n=qRound(track.height()*fraction);if(reversed)track.setHeight(n);else track.setTop(track.bottom()-n+1); }
        rounded(p,track,glass->controlOpacity(w)<100?glassAccent(o,w,.48):accent(o),QColor(),4);return;
    }
    default: break;
    }
    QProxyStyle::drawControl(e,o,p,w);
}
QRect Style::subControlRect(ComplexControl c,const QStyleOptionComplex *o,SubControl sub,const QWidget *w) const
{
    if(c==CC_ScrollBar) {
        const auto *s=qstyleoption_cast<const QStyleOptionSlider *>(o);
        if(!s)return {};
        const QRect r=s->rect; const bool h=s->orientation==Qt::Horizontal;
        const int length=h?r.width():r.height();
        if(length<=0)return {};
        const qint64 range=qint64(s->maximum)-s->minimum;
        const int thumb=range<=0?length:std::clamp(int(qreal(length)*s->pageStep/(range+qMax(1,s->pageStep))),qMin(30,length),length);
        const int pos=QStyle::sliderPositionFromValue(s->minimum,s->maximum,s->sliderPosition,length-thumb,s->upsideDown);
        auto rectAt=[&](int a,int n){return h?QRect(r.x()+a,r.y(),n,r.height()):QRect(r.x(),r.y()+a,r.width(),n);};
        switch(sub){
        case SC_ScrollBarGroove:return r;
        case SC_ScrollBarSlider:return rectAt(pos,thumb);
        case SC_ScrollBarSubPage:return s->upsideDown?rectAt(pos+thumb,length-pos-thumb):rectAt(0,pos);
        case SC_ScrollBarAddPage:return s->upsideDown?rectAt(0,pos):rectAt(pos+thumb,length-pos-thumb);
        default:return {};
        }
    }
    return QProxyStyle::subControlRect(c,o,sub,w);
}
QStyle::SubControl Style::hitTestComplexControl(ComplexControl c,const QStyleOptionComplex *o,const QPoint &pt,const QWidget *w) const
{
    if(c==CC_ScrollBar) {
        for(auto sub:{SC_ScrollBarSlider,SC_ScrollBarSubPage,SC_ScrollBarAddPage})
            if(subControlRect(c,o,sub,w).contains(pt)) return sub;
        return SC_None;
    }
    return QProxyStyle::hitTestComplexControl(c,o,pt,w);
}
void Style::drawComplexControl(ComplexControl c,const QStyleOptionComplex *o,QPainter *p,const QWidget *w) const
{
    if(!o||!p)return;
    const QRect r=o->rect;
    if(c==CC_ComboBox) {
        auto cb=qstyleoption_cast<const QStyleOptionComboBox *>(o);
        if(!cb){QProxyStyle::drawComplexControl(c,o,p,w);return;}
        // The surrounding KUrlNavigator paints the whole field. Other combos
        // remain single-surface owners of their embedded editors.
        if(!(navigator(w) && (cb->editable || !cb->frame))) {
            if(glass->controlOpacity(w)<100)
                rounded(p,r,glassControlTint(o,w),focused(o)?glassAccent(o,w,.55):QColor());
            else rounded(p,r,fieldFill(o,w),focused(o)?accent(o):QColor());
        }
        if(cb->subControls & SC_ComboBoxArrow)
            arrow(p,subControlRect(c,o,SC_ComboBoxArrow,w),color(o,QPalette::ButtonText));
        return; // Qt draws CE_ComboBoxLabel separately
    }
    if(c==CC_SpinBox && WidgetGlass::settingsNativeOpacity(w)<100) {
        const auto *spin=qstyleoption_cast<const QStyleOptionSpinBox *>(o);
        if(!spin){QProxyStyle::drawComplexControl(c,o,p,w);return;}
        // Preserve the base style's sizing and hit targets. Paint only the
        // ordinary field fill and the two native indicator glyphs.
        if(spin->frame && (spin->subControls & SC_SpinBoxFrame))
            rounded(p,r,glassControlTint(o,w),focused(o)?glassAccent(o,w,.55)
                                      :translucentTint(glassInk(o,w),.20));
        for(auto control:{SC_SpinBoxUp,SC_SpinBoxDown}) {
            if(!(spin->subControls & control))continue;
            QStyleOption indicator;
            indicator.initFrom(w);indicator.palette=o->palette;
            indicator.direction=o->direction;
            indicator.rect=subControlRect(c,o,control,w);
            indicator.state=o->state;
            const bool up=control==SC_SpinBoxUp;
            const bool enabled=bool(spin->stepEnabled & (up?QAbstractSpinBox::StepUpEnabled:QAbstractSpinBox::StepDownEnabled));
            indicator.state.setFlag(State_Enabled,enabled && bool(o->state & State_Enabled));
            if(!indicator.rect.isEmpty() && (o->activeSubControls & control) && (o->state & State_MouseOver))
                rounded(p,indicator.rect.adjusted(1,1,-1,-1),translucentTint(glassInk(o,w),.12));
            if(spin->buttonSymbols!=QAbstractSpinBox::NoButtons)
                QProxyStyle::drawPrimitive(spin->buttonSymbols==QAbstractSpinBox::PlusMinus
                    ?(up?PE_IndicatorSpinPlus:PE_IndicatorSpinMinus)
                    :(up?PE_IndicatorSpinUp:PE_IndicatorSpinDown),&indicator,p,w);
        }
        return;
    }
    if(c==CC_ToolButton) {
        auto b=qstyleoption_cast<const QStyleOptionToolButton *>(o);
        if(!b){QProxyStyle::drawComplexControl(c,o,p,w);return;}
        drawPrimitive(PE_PanelButtonTool,o,p,w);
        QStyleOptionToolButton label=*b;
        label.rect=subControlRect(c,o,SC_ToolButton,w);
        if(label.rect.isEmpty())label.rect=r;
        QRect menuRect;
        if(b->features & QStyleOptionToolButton::MenuButtonPopup) {
            menuRect=subControlRect(c,o,SC_ToolButtonMenu,w);
        } else if(b->features & QStyleOptionToolButton::HasMenu) {
            // Reserve a real trailing column. The old corner arrow overlapped
            // the navigation symbol. Mirror the layout in RTL.
            const int width=qMin(r.width()/2,qMax(12,pixelMetric(PM_MenuButtonIndicator,o,w)));
            menuRect=visualRect(b->direction,r,QRect(r.right()-width+1,r.top(),width,r.height()));
            label.rect=visualRect(b->direction,r,QRect(r.left(),r.top(),r.width()-width,r.height()));
        }
        // Exactly one native label and one menu indicator. Clear only menu
        // features in the paint copy; the real widget retains native hit tests.
        label.features.setFlag(QStyleOptionToolButton::HasMenu,false);
        label.features.setFlag(QStyleOptionToolButton::MenuButtonPopup,false);
        label.features.setFlag(QStyleOptionToolButton::PopupDelay,false);
        label.state &= ~(State_HasFocus|State_KeyboardFocusChange);
        QProxyStyle::drawControl(CE_ToolButtonLabel,&label,p,w);
        if(!menuRect.isEmpty()) {
            QStyleOption indicator;
            indicator.rect=menuRect;
            indicator.state=o->state;
            indicator.palette=o->palette;
            indicator.direction=o->direction;
            QProxyStyle::drawPrimitive(PE_IndicatorArrowDown,&indicator,p,w);
        }
        return;
    }
    if(c==CC_ScrollBar) {
        const auto *s=qstyleoption_cast<const QStyleOptionSlider *>(o);
        if(!s)return;
        const auto kind=WidgetGlass::surface(w);
        const bool pane=(kind==DolphinSurface::Files || kind==DolphinSurface::Sidebar)
            && (WidgetGlass::isClient(w) || glass->opacity(w)<100);
        const auto bg=pane?WidgetGlass::paneColor(w):scrollbarBackground(o,w);
        const auto group=(w?w->isActiveWindow():bool(o->state & State_Active))?QPalette::Active:QPalette::Inactive;
        const auto ink=pane?w->window()->palette().color(group,QPalette::WindowText)
                           :o->palette.color(group,QPalette::WindowText);
        const auto thumb=s->minimum==s->maximum?QRect():subControlRect(c,o,SC_ScrollBarSlider,w).adjusted(2,2,-2,-2);
        const bool over=bool(o->activeSubControls & SC_ScrollBarSlider);
        const auto native=WidgetGlass::settingsNativeOpacity(w);
        paintScrollbar(p,r,thumb,bg,ink,native<100?native:pane?glass->opacity(w):qRound(bg.alphaF()*100),
                       bool(o->state & State_Enabled),over,over && bool(o->state & State_Sunken));
        return;
    }
    if(c==CC_Slider) {
        const auto *s=qstyleoption_cast<const QStyleOptionSlider *>(o);
        if(!s)return;
        // Let Breeze draw ticks and calculate hit-test geometry, without painting its handle/groove.
        if(s->tickPosition!=QSlider::NoTicks){auto ticks=*s;ticks.subControls=SC_SliderTickmarks;QProxyStyle::drawComplexControl(c,&ticks,p,w);}
        QRect handle=subControlRect(c,o,SC_SliderHandle,w);
        QRect groove=subControlRect(c,o,SC_SliderGroove,w);
        if(s->orientation==Qt::Horizontal) groove=centered(groove,groove.width(),6);
        else groove=centered(groove,6,groove.height());
        const bool adaptive=glass->controlOpacity(w)<100;
        rounded(p,groove,adaptive?translucentTint(glassInk(o,w),.16):surface(o,.16),QColor(),3);
        QRect filled=groove;
        if(s->orientation==Qt::Horizontal) { if(s->upsideDown)filled.setLeft(handle.center().x());else filled.setRight(handle.center().x()); }
        else { if(s->upsideDown)filled.setTop(handle.center().y());else filled.setBottom(handle.center().y()); }
        rounded(p,filled.intersected(groove),adaptive?glassAccent(o,w,.45):accent(o),QColor(),3);
        rounded(p,centered(handle,qMin(18,handle.width()),qMin(18,handle.height())),adaptive?glassAccent(o,w,.72):accent(o),focused(o)?color(o,QPalette::WindowText):QColor(),9);
        return;
    }
    QProxyStyle::drawComplexControl(c,o,p,w);
}
} // namespace Abstract

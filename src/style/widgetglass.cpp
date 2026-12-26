// SPDX-License-Identifier: GPL-3.0-or-later
#include "widgetglass.h"
#include "quickglass.h"
#include "../common/abstractpalette.h"
#include "../common/adaptivebutton.h"
#include <KWindowEffects>
#include <KWindowSystem>
#include <KX11Extras>
#include <QApplication>
#include <QAbstractItemView>
#include <QAbstractButton>
#include <QComboBox>
#include <QLineEdit>
#include <QProgressBar>
#include <QSlider>
#include <QAbstractScrollArea>
#include <QDockWidget>
#include <QEvent>
#include <QDebug>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QStatusBar>
#include <QScrollBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QVariant>
#include <QWindow>

namespace Abstract {
namespace {
constexpr auto enrolled = "_abstract_dolphin_alpha";
constexpr auto oldAttributes = "_abstract_dolphin_old_attributes";
constexpr auto oldOpaque = "_abstract_dolphin_old_opaque";
constexpr auto oldAutoFill = "_abstract_dolphin_old_autofill";
bool isExtraBar(DolphinSurface kind)
{
    return kind == DolphinSurface::SearchBar || kind == DolphinSurface::FilterBar
        || kind == DolphinSurface::SelectionBar;
}
bool hasSupportedOwner(const QWidget *w)
{
    // Menus can be nested native popups. Their parent chain can go through
    // another menu before reaching the main window.
    for(auto *parent=w?w->parentWidget():nullptr;parent;parent=parent->parentWidget()) {
        if(WidgetGlass::isSupportedClient(parent))return true;
        if(parent->isWindow() && !qobject_cast<const QMenu *>(parent))break;
    }
    return false;
}
bool isComboPopup(const QWidget *w)
{
    return w && w->isWindow() && w->inherits("QComboBoxPrivateContainer")
        && hasSupportedOwner(w);
}
bool isTabCorner(const QWidget *w)
{
    if(const auto *tabs=qobject_cast<const QTabWidget *>(w->parentWidget()))
        return tabs->cornerWidget(Qt::TopLeftCorner)==w || tabs->cornerWidget(Qt::TopRightCorner)==w;
    return false;
}
bool standardDockView(const QAbstractScrollArea *area)
{
    // Respect application-specific editors, image/preview panels and
    // terminal widgets. Only an ordinary item view directly installed in a
    // dock is considered safe to enroll in the shared sidebar region.
    const auto *view=qobject_cast<const QAbstractItemView *>(area);
    if(!view)return false;
    for(auto *parent=view->parentWidget();parent;parent=parent->parentWidget()) {
        if(const auto *dock=qobject_cast<const QDockWidget *>(parent))return dock->widget()==view;
        if(parent->isWindow())break;
    }
    return false;
}
void suppressControlBackground(QWidget *w)
{
    if (!w->property(oldAutoFill).isValid())
        w->setProperty(oldAutoFill, w->autoFillBackground());
    if (w->autoFillBackground()) w->setAutoFillBackground(false);
    if (!w->property(enrolled).toBool() && !w->property(oldOpaque).isValid())
        w->setProperty(oldOpaque, w->testAttribute(Qt::WA_OpaquePaintEvent));
    w->setAttribute(Qt::WA_OpaquePaintEvent, false);
}

bool inSidebar(const QWidget *w)
{
    for (auto *p = w; p; p = p->parentWidget()) {
        if (qobject_cast<const QDockWidget *>(p))
            return p->objectName() == "placesDock" || p->objectName() == "foldersDock"
                || p->objectName() == "infoDock";
        if (p->isWindow()) break;
    }
    return false;
}

bool inFileContainer(const QWidget *w)
{
    for (auto *p = w; p; p = p->parentWidget()) {
        if (p->inherits("KItemListContainer")) return true;
        if (p->isWindow()) break;
    }
    return false;
}

constexpr auto detailsOriginal="_abstract_details_original_palette";
constexpr auto detailsApplied="_abstract_details_applied_palette";
constexpr auto detailsGuard="_abstract_details_palette_guard";
constexpr QPalette::ColorGroup groups[]={QPalette::Active,QPalette::Inactive,QPalette::Disabled};

constexpr QPalette::ColorRole detailRoles[]={QPalette::AlternateBase,QPalette::Highlight,QPalette::HighlightedText};
// Dolphin versions differ in whether
// their KItemListView reads the QGraphicsView or the QGraphicsScene palette.
// Track both independently so later application palette changes are retained.
template<class Target> void setAlternateRows(Target *target,const QPalette &owner,int opacity,int targetOpacity)
{
    if(!target)return;
    auto palette=target->palette();
    const auto saved=target->property(detailsOriginal);
    const auto applied=target->property(detailsApplied);
    auto original=saved.isValid()?saved.template value<QPalette>():palette;
    if(applied.isValid()) {
        const auto previous=applied.template value<QPalette>();
        for(auto group:groups) for(auto role:detailRoles)
            if(palette.brush(group,role)!=previous.brush(group,role))
                original.setBrush(group,role,palette.brush(group,role));
    }
    if(opacity>=100) {
        if(!saved.isValid())return;
        for(auto group:groups) for(auto role:detailRoles) palette.setBrush(group,role,original.brush(group,role));
        target->setProperty(detailsOriginal,QVariant());
        target->setProperty(detailsApplied,QVariant());
    } else {
        // KItemListWidget fills AlternateBase with SourceOver, so a full
        // pane alpha would compound the opacity. Use only a subtle neutral
        // overlay, scaled down as glass becomes more transparent.
        for(auto group:groups) {
            auto tint=owner.color(group,targetOpacity<0?QPalette::WindowText:QPalette::AlternateBase);
            const auto alpha=targetOpacity<0 ? .08*std::clamp(opacity,0,100)/100.
                : std::clamp(qreal(targetOpacity-opacity)/(100-opacity),0.,1.);
            tint.setAlphaF(alpha);
            palette.setColor(group,QPalette::AlternateBase,tint);
            auto highlight=owner.color(group,QPalette::Highlight);
            highlight.setAlphaF(.30);
            palette.setColor(group,QPalette::Highlight,highlight);
            // The accent is an overlay, not a solid selection background.
            palette.setColor(group,QPalette::HighlightedText,palette.color(group,QPalette::Text));
        }
        target->setProperty(detailsOriginal,QVariant::fromValue(original));
        target->setProperty(detailsApplied,QVariant::fromValue(palette));
    }
    if(target->palette()!=palette)target->setPalette(palette);
}

bool compositorSupportsAlpha()
{
    return KWindowSystem::isPlatformWayland()
        || (KWindowSystem::isPlatformX11() && KX11Extras::compositingActive());
}
}

WidgetGlass::WidgetGlass(QObject *parent,AlphaSupport supportsAlpha)
    : QObject(parent),alphaSupport(supportsAlpha?supportsAlpha:compositorSupportsAlpha) {}

WidgetApplication WidgetGlass::application()
{
    return widgetApplication(QApplication::applicationName());
}
bool WidgetGlass::nativeKonsoleClient(const QWidget *w)
{
    return w && application()==WidgetApplication::Konsole
        && qobject_cast<const QMainWindow *>(w->window());
}
bool WidgetGlass::isSupportedClient(const QWidget *w)
{
    if(isClient(w))return true;
    if(!w || !qobject_cast<const QMainWindow *>(w->window()))return false;
    const auto app=application();
    return app==WidgetApplication::Konsole || app==WidgetApplication::Standard;
}

bool WidgetGlass::isMain(const QWidget *w)
{
    return w && w->isWindow() && qobject_cast<const QMainWindow *>(w)
        && (w->inherits("DolphinMainWindow") || w->objectName().startsWith("Dolphin#"));
}

bool WidgetGlass::isClient(const QWidget *w)
{
    return w && isMain(w->window());
}

QColor WidgetGlass::paneColor(const QWidget *w)
{
    const auto *window = w->window();
    // KFilePlacesView deliberately makes its viewport brush transparent; its
    // real background is the surrounding Window surface, not Base or black.
    QColor color = window->palette().color(window->isActiveWindow() ? QPalette::Active : QPalette::Inactive,
                                           QPalette::Window);
    color.setAlpha(255);
    return color;
}

void WidgetGlass::setDetailRowPalette(QGraphicsView *view,int opacity,int targetOpacity)
{
    if(!view || view->property(detailsGuard).toBool())return;
    view->setProperty(detailsGuard,true);
    const auto owner=view->window()->palette();
    setAlternateRows(view,owner,opacity,targetOpacity);
    setAlternateRows(view->scene(),owner,opacity,targetOpacity);
    view->setProperty(detailsGuard,QVariant());
}

int WidgetGlass::rowTargetOpacity() const
{
    const auto &rows=values[size_t(DolphinSurface::AlternatingRows)];
    return rows.enabled?rows.opacity:-1;
}

QColor WidgetGlass::tabStripColor(const QWidget *w)
{
    // Keep a subtle non-accent contrast from the selected tab/pane.
    return paneColor(w).darker(108);
}

QColor WidgetGlass::dividerColor(const QWidget *w)
{
    const auto pane = paneColor(w);
    // Keep the neutral hue, but reduce the contrast of the resize separator.
    return pane.darker(pane.lightness() < 128 ? 128 : 115);
}

QColor WidgetGlass::adaptiveButtonTint(const QPalette &palette, bool activeWindow, QStyle::State state)
{
    return adaptiveTint(palette.color(activeWindow ? QPalette::Active : QPalette::Inactive, QPalette::WindowText),
                        bool(state & QStyle::State_Enabled),bool(state & QStyle::State_Sunken),
                        bool(state & QStyle::State_On),bool(state & QStyle::State_MouseOver));
}

const QWidget *WidgetGlass::controlRegion(const QWidget *w)
{
    for (auto *parent = w; parent; parent = parent->parentWidget()) {
        if (surface(parent) != DolphinSurface::None) return parent;
        if (parent->isWindow()) break;
    }
    return nullptr;
}

int WidgetGlass::settingsNativeOpacity(const QWidget *w)
{
    if(!w || !w->window()->testAttribute(Qt::WA_TranslucentBackground))return 100;
    bool ok=false;
    const int value=w->property(settingsNativeAlphaProperty).toInt(&ok);
    return ok && value>=0 && value<100?value:100;
}
int WidgetGlass::controlOpacity(const QWidget *w) const
{
    // Only the explicit mode-6 bridge sets this marker. It does not enroll
    // System Settings in the independent ordinary Widgets blur policy.
    for(auto *parent=w;parent;parent=parent->parentWidget()) {
        const auto value=settingsNativeOpacity(parent);
        if(value<100 || (parent->window()->testAttribute(Qt::WA_TranslucentBackground)
            && parent->property(settingsNativeAlphaProperty).toInt()==100))return value;
        if(parent->isWindow())break;
    }
    return opacity(controlRegion(w));
}

QColor WidgetGlass::itemTint(const QPalette &palette, bool activeWindow, QStyle::State state)
{
    const auto group=activeWindow?QPalette::Active:QPalette::Inactive;
    const bool selected=state & QStyle::State_Selected;
    const bool hover=state & QStyle::State_MouseOver;
    QColor tint=palette.color(group,selected?QPalette::Highlight:QPalette::WindowText);
    tint.setAlphaF(selected?(hover?.36:.30):hover?.10:0.);
    return tint;
}

bool WidgetGlass::hasGlassItemPalette(const QPalette &palette)
{
    // Graphics items sometimes invoke QStyle without a QWidget. Selection alpha
    // and neutral selected text mark enrolled file views, including row overrides.
    return palette.color(QPalette::Active,QPalette::Highlight).alpha()==qRound(.30*255.)
        && palette.color(QPalette::Active,QPalette::HighlightedText)==palette.color(QPalette::Active,QPalette::Text);
}

bool WidgetGlass::itemGlass(const QWidget *w, const QPalette &palette) const
{
    if (w) {
        if(settingsNativeOpacity(w)<100)return true;
        const auto *owner=controlRegion(w);
        if (owner) return opacity(owner)<100;
    }
    return active && hasGlassItemPalette(palette);
}

int WidgetGlass::opacity(const QWidget *w) const
{
    const int native=settingsNativeOpacity(w);
    if(native<100)return native;
    return translucent(w) ? values[size_t(surface(w))].opacity : 100;
}

int WidgetGlass::regionOpacity(const QWidget *w,DolphinSurface kind) const
{
    if(!active || !isSupportedClient(w) || !w->window()->property(enrolled).toBool()
       || kind==DolphinSurface::None || kind==DolphinSurface::Count)return 100;
    const auto &v=values[size_t(kind)];
    return v.translucent()?v.opacity:100;
}

int WidgetGlass::dividerOpacity(const QWidget *w) const
{
    return blendDividerOpacity(regionOpacity(w,DolphinSurface::Sidebar),regionOpacity(w,DolphinSurface::Files));
}

// With PM_DockWidgetSeparatorExtent == 1, Qt creates a plain QWidget
// over the actual separator. Its mask is the visible line; the larger
// unmasked geometry is only the native resize hit target.
bool WidgetGlass::isDockSeparator(const QWidget *w)
{
    return isClient(w) && w->objectName()==QStringLiteral("qt_qmainwindow_extended_splitter")
        && qobject_cast<const QMainWindow *>(w->parentWidget());
}

QRegion WidgetGlass::dockSeparatorMask(const QWidget *w)
{
    if(!isDockSeparator(w))return {};
    // Never paint or blur the extra invisible resize hit area.
    return w->mask().intersected(w->rect());
}

void WidgetGlass::paintDockSeparator(QPainter *p,const QRegion &mask,const QColor &color,int opacity)
{
    for(const QRect &rect:mask)sourceFill(p,rect,color,opacity);
}

DolphinSurface WidgetGlass::surface(const QWidget *w)
{
    if (!w) return DolphinSurface::None;
    if (w->isWindow() && qobject_cast<const QMenu *>(w)
        && (application()==WidgetApplication::Dolphin || hasSupportedOwner(w))) return DolphinSurface::Popup;
    if (isComboPopup(w))return DolphinSurface::Popup;
    if (!isSupportedClient(w)) return DolphinSurface::None;
    const bool dolphin=isClient(w);
    if (qobject_cast<const QMenuBar *>(w)) return DolphinSurface::MenuBar;
    if (qobject_cast<const QToolBar *>(w) && !w->isWindow()) return DolphinSurface::ToolBar;
    if (qobject_cast<const QTabBar *>(w) || (!dolphin && isTabCorner(w))) return DolphinSurface::Tabs;
    if (qobject_cast<const QStatusBar *>(w) || (dolphin && w->inherits("DolphinStatusBar"))) return DolphinSurface::StatusBar;
    if(dolphin) {
        if(w->inherits("KUrlNavigator"))return DolphinSurface::AddressBar;
        if(w->inherits("Search::Bar") || w->inherits("DolphinSearchBox"))return DolphinSurface::SearchBar;
        if(w->inherits("FilterBar"))return DolphinSurface::FilterBar;
        if(w->inherits("SelectionMode::TopBar") || w->inherits("SelectionMode::BottomBar"))return DolphinSurface::SelectionBar;
    } else if(nativeKonsoleClient(w) && w->inherits("Konsole::IncrementalSearchBar")) {
        return DolphinSurface::SearchBar;
    }

    // Enroll rectangular gutters and the corner together with their view.
    const QAbstractScrollArea *area=qobject_cast<const QAbstractScrollArea *>(w);
    if(!area && (qobject_cast<const QScrollBar *>(w)
        || w->objectName()==QStringLiteral("qt_scrollarea_hcontainer")
        || w->objectName()==QStringLiteral("qt_scrollarea_vcontainer"))) {
        for(auto *parent=w->parentWidget();parent;parent=parent->parentWidget()) {
            if((area=qobject_cast<const QAbstractScrollArea *>(parent)))break;
            if(parent->isWindow())break;
        }
    }
    if(!area) {
        const auto *parentArea=qobject_cast<const QAbstractScrollArea *>(w->parentWidget());
        if(parentArea && parentArea->viewport()==w)area=parentArea;
    }
    if(area) {
        if(dolphin) {
            if(inSidebar(area))return DolphinSurface::Sidebar;
            if(inFileContainer(area))return DolphinSurface::Files;
        } else if(standardDockView(area)) {
            return DolphinSurface::Sidebar;
        }
    }
    if(dolphin && inSidebar(w) && qobject_cast<const QDockWidget *>(w))
        return DolphinSurface::Sidebar;
    return DolphinSurface::None;
}


void WidgetGlass::start(QApplication *app)
{
    if(!app || running)return;
    appKind=application();
    if(appKind==WidgetApplication::Unsupported)return;
    if(appKind==WidgetApplication::Dolphin)values=readDolphinValues();
    else {
        const auto settings=readWidgetValues();
        values=settings.effective(appKind);
        // The SearchBar row currently identifies Konsole's native search
        // widget only. Do not select alpha for another app just because it
        // is the only enabled global option.
        if(appKind==WidgetApplication::Standard)
            values[size_t(DolphinSurface::SearchBar)]={};
    }
    active=alphaSupport()
        && std::any_of(values.begin(),values.begin()+size_t(DolphinSurface::AlternatingRows),
                       [](const auto &v){return v.translucent();});
    // Dolphin still needs its opaque pane fixes when glass is disabled.
    if(!active && appKind!=WidgetApplication::Dolphin)return;
    running=true;
    app->installEventFilter(this);
}
void WidgetGlass::stop(QApplication *app)
{
    if (!running) return;
    running = false;
    active = false;
    app->removeEventFilter(this);
    for (auto *w : app->allWidgets()) {
        if(auto *view=qobject_cast<QGraphicsView *>(w);view && view->property(detailsOriginal).isValid())
            setDetailRowPalette(view,100);
        if (w->property(oldAutoFill).isValid()) {
            w->setAutoFillBackground(w->property(oldAutoFill).toBool());
            w->setProperty(oldAutoFill, QVariant());
        }
        if (w->property(oldOpaque).isValid()) {
            w->setAttribute(Qt::WA_OpaquePaintEvent, w->property(oldOpaque).toBool());
            w->setProperty(oldOpaque, QVariant());
        }
        if (w->property(enrolled).toBool()) {
            const bool native=appKind==WidgetApplication::Konsole && w->isWindow()
                && qobject_cast<QMainWindow *>(w);
            if(!native && w->windowHandle() && compositorSupportsAlpha())
                KWindowEffects::enableBlurBehind(w->windowHandle(), false);
            const int flags = w->property(oldAttributes).toInt();
            // The compositor's native surface format cannot reliably change
            // once mapped. Restore normal backgrounds; restart to drop alpha.
            if (!native) {
                if (!w->testAttribute(Qt::WA_WState_Created))
                    w->setAttribute(Qt::WA_TranslucentBackground, flags & 1);
                w->setAttribute(Qt::WA_NoSystemBackground, flags & 2);
                w->setAttribute(Qt::WA_OpaquePaintEvent, flags & 4);
            }
            w->setProperty(enrolled, QVariant());
            w->setProperty(oldAttributes, QVariant());
            w->update();
        }
    }
}

bool WidgetGlass::prepare(QWidget *window)
{
    if (!active || !window) return false;
    if (window->property(enrolled).toBool()) return true;
    const bool main=isSupportedClient(window) && window->isWindow();
    const bool native=main && nativeKonsoleClient(window);
    if (main) {
        if (!std::any_of(values.begin(), values.end()-1, [](const auto &v){return v.translucent();})) return false;
        if(native) {
            // Konsole already chooses its own alpha format. Wait for it to
            // finish initializing; don't change its native window attributes.
            if(!window->testAttribute(Qt::WA_TranslucentBackground))return false;
        } else if(appKind==WidgetApplication::Standard && window->testAttribute(Qt::WA_TranslucentBackground)) {
            // An application already using native transparency owns that
            // surface/blur. Do not replace its effect or background.
            return false;
        }
    } else if (surface(window) != DolphinSurface::Popup || !values[size_t(DolphinSurface::Popup)].translucent()) {
        return false;
    }
    // Never call winId() or recreate the window to obtain alpha late.
    if (window->testAttribute(Qt::WA_WState_Created) && !window->testAttribute(Qt::WA_TranslucentBackground)) {
        if (!window->property("_abstract_dolphin_alpha_unavailable").toBool()) {
            window->setProperty("_abstract_dolphin_alpha_unavailable", true);
            qWarning() << "Abstract: window already has a native opaque surface; restart the application.";
        }
        return false;
    }
    const int flags = int(window->testAttribute(Qt::WA_TranslucentBackground))
        | (int(window->testAttribute(Qt::WA_NoSystemBackground)) << 1)
        | (int(window->testAttribute(Qt::WA_OpaquePaintEvent)) << 2);
    window->setProperty(oldAttributes, flags);
    window->setProperty(enrolled, true);
    if(!native) {
        window->setAttribute(Qt::WA_TranslucentBackground);
        window->setAttribute(Qt::WA_OpaquePaintEvent, false);
    }
    return true;
}

bool WidgetGlass::translucent(const QWidget *w) const
{
    const auto kind = surface(w);
    return active && kind != DolphinSurface::None && w->window()->property(enrolled).toBool()
        && w->window()->testAttribute(Qt::WA_TranslucentBackground)
        && values[size_t(kind)].translucent();
}

void WidgetGlass::sourceFill(QPainter *p, const QRect &rect, QColor color, int opacity)
{
    p->save();
    p->setCompositionMode(QPainter::CompositionMode_Source);
    color.setAlpha(qRound(std::clamp(opacity,0,100) * 255.0 / 100));
    p->fillRect(rect, color);
    p->restore();
}

void WidgetGlass::paintDetailHeader(QPainter *p,const QRect &rect,const QColor &pane,const QColor &ink,int opacity,QStyle::State state)
{
    const auto mix=[&](qreal tint){
        return QColor::fromRgbF(pane.redF()*(1-tint)+ink.redF()*tint,
                                pane.greenF()*(1-tint)+ink.greenF()*tint,
                                pane.blueF()*(1-tint)+ink.blueF()*tint);
    };
    const qreal tint=(state & QStyle::State_Sunken)?.14:(state & QStyle::State_MouseOver)?.10:.055;
    sourceFill(p,rect,mix(tint),opacity);
    // The thin separator has the same transparency as the header itself.
    sourceFill(p,QRect(rect.left(),rect.bottom(),rect.width(),1).intersected(rect),mix(.12),opacity);
}

bool WidgetGlass::fill(QPainter *p, const QRect &rect, const QColor &color, const QWidget *w) const
{
    const int native=settingsNativeOpacity(w);
    if(native<100) {sourceFill(p,rect,color,native);return true;}
    if (!translucent(w)) return false;
    sourceFill(p, rect, color, values[size_t(surface(w))].opacity);
    return true;
}

QRect WidgetGlass::clientRect(const QWidget *w, const QWidget *window)
{
    QRect region(w->mapTo(window, QPoint()), w->size());
    for (auto *p = w->parentWidget(); p && p != window; p = p->parentWidget())
        region = region.intersected(QRect(p->mapTo(window, QPoint()), p->size()));
    return region.intersected(window->rect());
}

void WidgetGlass::schedule(QWidget *window)
{
    if (!window || pending.contains(window)
        || (nativeKonsoleClient(window) && window->isWindow())) return;
    pending.insert(window);
    QPointer<QWidget> guard(window);
    QTimer::singleShot(0, this, [this, window, guard] {
        pending.remove(window);
        if (active && guard) updateBlur(guard);
    });
}

QRegion WidgetGlass::blurRegion(const QWidget *window) const
{
    QRegion blur, noBlur;
    if (surface(window) == DolphinSurface::Popup) {
        const auto &v=values[size_t(DolphinSurface::Popup)];
        if(v.blur && v.translucent())blur=QRegion(window->rect());
    } else {
        for (auto *child : window->findChildren<QWidget *>()) {
            if (child->window() != window || !child->isVisibleTo(window))continue;
            if(isDockSeparator(child)) {
                const auto area=dockSeparatorMask(child)
                    .translated(child->mapTo(window,QPoint()))
                    .intersected(clientRect(child,window));
                if(dividerOpacity(window)<100 && dividerWantsBlur(values[size_t(DolphinSurface::Sidebar)],
                                                                 values[size_t(DolphinSurface::Files)]))blur+=area;
                else noBlur+=area;
                continue;
            }
            const auto kind = surface(child);
            if(kind==DolphinSurface::None)continue;
            const auto &v = values[size_t(kind)];
            const auto area = clientRect(child, window);
            if (v.translucent() && v.blur) blur += area;
            else noBlur += area;
        }
    }
    return blur.subtracted(noBlur);
}

void WidgetGlass::updateBlur(QWidget *window)
{
    if (!window->property(enrolled).toBool() || !window->windowHandle() || !window->isVisible()
        || !compositorSupportsAlpha()) return;
    if(isSupportedClient(window) && !ownsClientBlur(appKind))return;
    const auto blur=blurRegion(window);
    // An empty QRegion would mean blur the whole window, not zero pixels.
    KWindowEffects::enableBlurBehind(window->windowHandle(), !blur.isEmpty(), blur);
}

bool WidgetGlass::eventFilter(QObject *object, QEvent *event)
{
    auto *w = qobject_cast<QWidget *>(object);
    if (!running) return false;
    if(!w) {
        if(event->type()==QEvent::PaletteChange) {
            if(auto *scene=qobject_cast<QGraphicsScene *>(object))
                for(auto *view:scene->views())
                    if(surface(view)==DolphinSurface::Files)setDetailRowPalette(view,opacity(view),rowTargetOpacity());
        }
        return false;
    }
    auto *window = w->window();
    if (!window) return false;
    switch (event->type()) {
    case QEvent::ChildAdded:
    case QEvent::Polish:
    case QEvent::PolishRequest:
    case QEvent::Show:
    case QEvent::ParentChange:
        if (!prepare(window)) break;
        if(w==window && event->type()==QEvent::Show && appKind!=WidgetApplication::Dolphin) {
            for(auto *child:window->findChildren<QWidget *>()) {
                if(child->window()!=window)continue;
                const auto *owner=controlRegion(child);
                if(owner && opacity(owner)<100
                   && (owner==child || isExtraBar(surface(owner)) || isComboPopup(owner)
                       || qobject_cast<QLineEdit *>(child) || qobject_cast<QComboBox *>(child)
                       || qobject_cast<QAbstractButton *>(child) || qobject_cast<QProgressBar *>(child)
                       || qobject_cast<QSlider *>(child)))
                    suppressControlBackground(child);
            }
        }
        if(translucent(w) && w!=window && appKind!=WidgetApplication::Dolphin) {
            // Qt may fill a view, tab or toolbar before its paint event.
            // Suppress that backing only on regions we explicitly own.
            suppressControlBackground(w);
        } else if(translucent(w) && w!=window) {
            if(!w->property(oldOpaque).isValid())
                w->setProperty(oldOpaque,w->testAttribute(Qt::WA_OpaquePaintEvent));
            w->setAttribute(Qt::WA_OpaquePaintEvent,false);
        }
        if (const auto *owner=controlRegion(w); owner && opacity(owner)<100) {
            // Search/filter/selection containers and native controls can set
            // autoFillBackground themselves; that would bypass QStyle.
            // Do not disable arbitrary custom content in other regions.
            if (isExtraBar(surface(owner)) || isComboPopup(owner) || qobject_cast<QLineEdit *>(w)
                || qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractButton *>(w)
                || qobject_cast<QProgressBar *>(w) || qobject_cast<QSlider *>(w))
                suppressControlBackground(w);
        }
        if(auto *view=qobject_cast<QGraphicsView *>(w);view && surface(view)==DolphinSurface::Files)
            setDetailRowPalette(view,opacity(view),rowTargetOpacity());
        schedule(window);
        break;
    case QEvent::PaletteChange:
    case QEvent::ApplicationPaletteChange:
        if (const auto *owner=controlRegion(w); owner && opacity(owner)<100 && (isExtraBar(surface(owner)) || isComboPopup(owner)))
            suppressControlBackground(w);
        if(auto *view=qobject_cast<QGraphicsView *>(w);view && surface(view)==DolphinSurface::Files)
            setDetailRowPalette(view,opacity(view),rowTargetOpacity());
        break;
    case QEvent::Hide:
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::LayoutRequest:
    case QEvent::WindowStateChange:
    case QEvent::WinIdChange:
        if (window->property(enrolled).toBool() &&
            (w == window || isDockSeparator(w) || surface(w) != DolphinSurface::None || event->type() == QEvent::LayoutRequest))
            schedule(window);
        break;
    case QEvent::Paint: {
        if(isDockSeparator(w)) {
            // The plain masked QWidget can clear the parent's previously
            // painted separator in an alpha window. Paint its own visible
            // pixels explicitly, including on partial repaint / drag.
            QPainter p(w);
            const auto mask=dockSeparatorMask(w).intersected(static_cast<QPaintEvent *>(event)->region());
            paintDockSeparator(&p,mask,dividerColor(w),dividerOpacity(w));
            break;
        }
        const auto kind = surface(w);
        // Keep the canonical pane color even when all transparency is off.
        // Dolphin's file viewport otherwise paints the View/Base color;
        // the Places viewport uses an explicitly transparent background.
        if (isClient(w) && (kind == DolphinSurface::Files || kind == DolphinSurface::Sidebar || kind == DolphinSurface::Tabs)) {
            QPainter p(w);
            const auto background = kind == DolphinSurface::Tabs ? tabStripColor(w) : paneColor(w);
            sourceFill(&p, w->rect(), background, opacity(w));
            break;
        }
        if (!window->property(enrolled).toBool()) break;
        // A translucent native surface does not receive Qt's automatic window
        // background. Explicitly initialize all other client pixels as opaque.
        if (w == window && isSupportedClient(w)) {
            // Konsole's terminal render path owns its window's backing pixels.
            if(nativeKonsoleClient(w))break;
            QPainter p(w);
            sourceFill(&p, w->rect(), paneColor(w), 100);
        } else if (translucent(w) && (kind != DolphinSurface::Popup || isComboPopup(w))) {
            const auto group = w->isActiveWindow() ? QPalette::Active : QPalette::Inactive;
            QColor background = isExtraBar(kind) || kind==DolphinSurface::Sidebar
                ? paneColor(w) : kind==DolphinSurface::Tabs ? tabStripColor(w)
                : w->palette().color(group, QPalette::Window);
            if (kind == DolphinSurface::MenuBar || kind == DolphinSurface::ToolBar) {
                const auto mode = Palette::mode(w->palette());
                if (mode != Palette::Mode::Other) background = Palette::header(mode, w->isActiveWindow());
            }
            QPainter p(w);
            sourceFill(&p, w->rect(), background, opacity(w));
        }
        break;
    }
    default: break;
    }
    return false;
}
}

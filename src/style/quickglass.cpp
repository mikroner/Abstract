// SPDX-License-Identifier: GPL-3.0-or-later
#include "quickglass.h"
#include "unionglasscss.h"
#include "../common/abstractpalette.h"
#include <KWindowEffects>
#include <KWindowSystem>
#include <KX11Extras>
#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaProperty>
#include <QLibraryInfo>
#include <QPalette>
#include <QPainter>
#include <QPointer>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QQuickWidget>
#include <QMainWindow>
#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QPixmap>
#include <QLineEdit>
#include <QListView>
#include <QProgressBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QToolBar>
#include <QTreeView>
#include <QPaintEvent>
#include <QSet>
#include <QSurfaceFormat>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <algorithm>
#include <memory>
#include <iterator>
#include <vector>

namespace Abstract {
void paintQuickLayers(QPainter *p,const QuickLayers &layers)
{
    p->save();
    p->setCompositionMode(QPainter::CompositionMode_Source);
    for(const auto &layer:layers) {
        auto color=layer.color;
        color.setAlpha(qRound(std::clamp(layer.opacity,0,100)*255./100.));
        p->fillRect(layer.rect,color);
    }
    p->restore();
}
qreal quickOverlayOpacity(int backing,int target)
{
    backing=std::clamp(backing,0,100);
    target=std::clamp(target,0,100);
    return backing==100?1.:std::clamp(qreal(target-backing)/(100-backing),0.,1.);
}
QRegion quickBlurRegion(const QuickLayers &layers)
{
    QRegion blur;
    for(const auto &layer:layers) {
        const QRegion area(layer.rect);
        if(layer.blur && layer.opacity<100)blur+=area;
        else blur-=area;
    }
    return blur;
}

namespace {
bool compositorSupportsAlpha()
{
    return KWindowSystem::isPlatformWayland() ||
           (KWindowSystem::isPlatformX11() && KX11Extras::compositingActive());
}
// The platform may advertise org.kde.desktop using QQuickStyle before
// Abstract is polished. Changing just the environment then has lower
// priority and leaves the previously selected desktop backend in place.
constexpr auto unionQuickStyle="org.kde.union";
constexpr auto quickStyleEnvironment="QT_QUICK_CONTROLS_STYLE";
bool installedUnionQuickStyle()
{
    QStringList roots=QLibraryInfo::paths(QLibraryInfo::QmlImportsPath);
    // Qt also accepts user/vendor QML import paths. Probe exactly the
    // requested module, without loading or instantiating an engine.
    for(const char *variable:{"QML_IMPORT_PATH","QML2_IMPORT_PATH"})
        roots.append(qEnvironmentVariable(variable).split(QDir::listSeparator(),Qt::SkipEmptyParts));
    for(const auto &plugins:QCoreApplication::libraryPaths())
        roots.append(QDir(plugins).absoluteFilePath("../qml"));
    for(const auto &root:roots)
        if(QFileInfo::exists(QDir(root).filePath("org/kde/union/qmldir")))return true;
    return false;
}
QObject *objectProperty(const QObject *owner,const char *name)
{
    return owner?owner->property(name).value<QObject *>():nullptr;
}
QQuickItem *itemProperty(const QObject *owner,const char *name)
{
    return qobject_cast<QQuickItem *>(objectProperty(owner,name));
}
bool desktopStyleBackground(const QQuickItem *item)
{
    return item && (item->inherits("KQuickStyleItem") || item->inherits("QQuickStyleItem"));
}
QRect sceneRect(const QQuickItem *item,const QQuickWindow *window)
{
    if(!item || item->window()!=window || !item->isVisible())return {};
    QRectF rect=item->mapRectToScene(item->boundingRect());
    for(auto *parent=item;parent;parent=parent->parentItem()) {
        // Do not approximate rotated content with a rectangular cutout.
        if(!parent->isVisible() || !qFuzzyIsNull(parent->rotation()))return {};
        if(parent->clip())rect=rect.intersected(parent->mapRectToScene(parent->boundingRect()));
    }
    return rect.toAlignedRect().intersected(QRect(QPoint(),window->size()));
}
// QML types are runtime-generated subclasses. Match the named component
// in the meta-object inheritance chain, not arbitrary colored rectangles.
bool qmlType(const QObject *object,const char *name)
{
    if(!object)return false;
    const QByteArray expected(name);
    for(auto *meta=object->metaObject();meta;meta=meta->superClass()) {
        const QByteArray current(meta->className());
        if(current==expected || current.startsWith(expected+"_QML") || current.endsWith("::"+expected))return true;
    }
    return false;
}
bool toolbar(const QQuickItem *item)
{
    return item->inherits("QQuickToolBar") || qmlType(item,"ToolBar") || item->inherits("QQuickMenuBar")
        || item->inherits("QQuickTabBar") || qmlType(item,"PageRowGlobalToolBar")
        || qmlType(item,"AbstractApplicationHeader") || qmlType(item,"ToolBarPageHeader")
        || qmlType(item,"PageRowGlobalToolBarUI") || qmlType(item,"AbstractPageHeader");
}
bool shadowedRectangle(const QQuickItem *item)
{
    return qmlType(item,"ShadowedRectangle") || qmlType(item,"ShadowedRectangleItem");
}
bool flatToolbarFill(const QQuickItem *owner,const QQuickItem *bg)
{
    if(!owner || !bg || !toolbar(owner) || itemProperty(owner,"background")!=bg
       || !bg->inherits("QQuickRectangle") || bg->property("radius").toReal()!=0.
       || objectProperty(bg,"gradient"))return false;
    // The background property is the semantic ownership contract.
    // Kirigami can implement a separator as either a named control or
    // an anonymous thin rectangle. Accept edge lines, not arbitrary
    // painted content. The background may have style-defined insets.
    const auto children=bg->childItems();
    const auto bounds=bg->boundingRect();
    return std::all_of(children.begin(),children.end(),[bg,bounds](const QQuickItem *child){
        if(qmlType(child,"Separator") || qmlType(child,"ToolSeparator")
           || child->inherits("QQuickToolSeparator"))return true;
        if(!child->inherits("QQuickRectangle") || !child->childItems().isEmpty()
           || objectProperty(child,"gradient"))return false;
        const auto r=child->mapRectToItem(bg,child->boundingRect());
        const bool horizontal=r.height()<=3. && r.width()>=bounds.width()*.7
            && (qAbs(r.top()-bounds.top())<=3. || qAbs(r.bottom()-bounds.bottom())<=3.);
        const bool vertical=r.width()<=3. && r.height()>=bounds.height()*.7
            && (qAbs(r.left()-bounds.left())<=3. || qAbs(r.right()-bounds.right())<=3.);
        return horizontal || vertical;
    });
}
bool nativePageTitle(const QWidget *widget)
{
    // ModuleView::CustomTitle is the shared header for QWidget-based
    // KCMs, with its own KDE Header palette. It is not a KTitleWidget.
    return widget && (widget->inherits("KTitleWidget")
        || qmlType(widget,"CustomTitle")
        || widget->objectName()==QStringLiteral("KPageView::TitleWidget"));
}
bool unionBackground(const QQuickItem *item)
{
    return item && item->inherits("Union::Quick::StyledRectangle");
}
bool neutralControlBackground(const QQuickItem *item)
{
    return item && item->childItems().isEmpty() &&
        (desktopStyleBackground(item) || unionBackground(item) || shadowedRectangle(item) ||
         (item->inherits("QQuickRectangle") && !objectProperty(item,"gradient")));
}
QuickRegion controlKind(const QQuickItem *item)
{
    if(qmlType(item,"AbstractCard") || qmlType(item,"Card") || item->inherits("QQuickGroupBox"))
        return QuickRegion::Cards;
    if(item->inherits("QQuickTextField") || item->inherits("QQuickTextArea") || item->inherits("QQuickComboBox"))
        return QuickRegion::Inputs;
    if(item->inherits("QQuickItemDelegate"))return QuickRegion::Rows;
    return QuickRegion::Count;
}
class Backdrop final : public QQuickPaintedItem {
public:
    explicit Backdrop(QQuickItem *parent):QQuickPaintedItem(parent)
    {
        setObjectName(QStringLiteral("_abstract_quick_backdrop"));
        setZ(-1000000);
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptHoverEvents(false);
        setOpaquePainting(false);
        setFillColor(Qt::transparent);
    }
    void setLayers(QuickLayers next)
    {
        if(layers==next)return;
        layers=std::move(next);update();
    }
    void paint(QPainter *p) override {paintQuickLayers(p,layers);}
private:
    QuickLayers layers;
};
struct Suppressed {
    QPointer<QQuickItem> item;
    qreal opacity=1.;
    qreal applied=0.;
};
struct Tinted {
    QPointer<QQuickItem> item;
    QColor original;
    QColor applied;
};
struct WindowState {
    QPointer<QQuickWindow> window;
    QPointer<Backdrop> backdrop;
    QColor originalColor;
    std::vector<Suppressed> suppressed;
    std::vector<Tinted> tinted;
    QVector<QMetaObject::Connection> connections;
    QRegion blur;
    bool blurApplied=false;
    bool colored=false;
    int diagnosticTableRowsReported=0;
    bool diagnosticTableFound=false;
    bool diagnosticTableCellFound=false;
    int diagnosticCellDetails=0;
    int diagnosticChromeReported=0;
    std::vector<QPointer<QQuickItem>> diagnosticChromeItems;
    std::vector<QPointer<QQuickItem>> diagnosticBannerItems;
};
void disconnectWatches(WindowState &state)
{
    for(const auto &connection:state.connections)QObject::disconnect(connection);
    state.connections.clear();
}
void restoreBackgrounds(WindowState &state)
{
    for(auto &entry:state.suppressed)
        if(entry.item && qFuzzyCompare(1.+entry.item->opacity(),1.+entry.applied))entry.item->setOpacity(entry.opacity);
    state.suppressed.clear();
    for(auto &entry:state.tinted)
        if(entry.item && entry.item->property("color").value<QColor>()==entry.applied)
            entry.item->setProperty("color",QVariant::fromValue(entry.original));
    state.tinted.clear();
}
// QObject::setProperty leaves the existing QML binding intact; QQmlProperty::write
// would remove it. Only use this for the verified Rectangle color, not its children.
bool tintBanner(WindowState &state,QQuickItem *item,qreal alpha)
{
    const auto current=item->property("color").value<QColor>();
    if(!current.isValid())return false;
    auto it=std::find_if(state.tinted.begin(),state.tinted.end(),[item](const auto &entry){return entry.item==item;});
    if(it==state.tinted.end()) {
        if(current.alpha()!=255)return false;
        state.tinted.push_back({item,current,{}});
        it=std::prev(state.tinted.end());
    } else if(current!=it->applied) {
        // Refresh from a later icon/palette binding, retaining its RGB.
        if(current.alpha()!=255)return false;
        it->original=current;
    }
    auto next=it->original;
    next.setAlpha(qRound(alpha*255.));
    if(current!=next && !item->setProperty("color",QVariant::fromValue(next)))return false;
    it->applied=item->property("color").value<QColor>();
    return it->applied.alpha()==next.alpha();
}
void restore(WindowState &state,bool compositor)
{
    disconnectWatches(state);
    restoreBackgrounds(state);
    if(state.backdrop)delete state.backdrop.data();
    if(state.window) {
        if(state.colored && state.window->color().alpha()==0)state.window->setColor(state.originalColor);
        if(state.blurApplied && compositor && state.window->handle())
            KWindowEffects::enableBlurBehind(state.window,false);
    }
}
bool setBackgroundOpacity(WindowState &state,QQuickItem *item,qreal opacity)
{
    if(!item)return false;
    auto it=std::find_if(state.suppressed.begin(),state.suppressed.end(),
                         [item](const auto &entry){return entry.item==item;});
    if(it==state.suppressed.end()) {
        if(!qFuzzyCompare(item->opacity(),1.))return false;
        state.suppressed.push_back({item,item->opacity(),opacity});
    } else {
        if(!qFuzzyCompare(1.+item->opacity(),1.+it->applied) && !qFuzzyCompare(item->opacity(),1.))return false;
        it->applied=opacity;
    }
    if(!qFuzzyCompare(1.+item->opacity(),1.+opacity))item->setOpacity(opacity);
    return true;
}
// The System Settings host is a QWidget, not an ApplicationWindow.
// Enroll only its main window in this explicit diagnostic. Preserve the
// existing stacking order and never force a native handle for a QuickWidget.
struct WidgetBacking {
    QPointer<QWidget> widget;
    bool autoFill=false;
    bool opaque=false;
    QVariant originalNativeAlpha;
    int nativeAlpha=-1; // -1 means no marker; 0 means fully transparent.
    bool nativeFill=false;
    QVariant originalRows;
    bool rowsSet=false;
};
struct EmbeddedView {
    QPointer<QQuickWidget> widget;
    QSurfaceFormat originalFormat;
    WindowState scene;
    int reported=0;
    QMetaObject::Connection statusWatch;
};
struct SettingsHost {
    QPointer<QWidget> widget;
    bool translucent=false;
    bool noSystem=false;
    std::vector<WidgetBacking> backings;
    std::vector<std::unique_ptr<EmbeddedView>> views;
    QRegion holes;
    QRegion nativeArea;
    QRegion blur;
    int nativeReported=0;
    bool blurApplied=false;
};
void suppressWidgetBacking(SettingsHost &host,QWidget *widget,int nativeAlpha=-1,bool nativeFill=false,int rows=-1)
{
    auto found=std::find_if(host.backings.begin(),host.backings.end(),
                           [widget](const auto &entry){return entry.widget==widget;});
    if(found==host.backings.end()) {
        host.backings.push_back({widget,widget->autoFillBackground(),widget->testAttribute(Qt::WA_OpaquePaintEvent),
                                 widget->property(settingsNativeAlphaProperty)});
        found=std::prev(host.backings.end());
    }
    if(nativeAlpha>=0 && (found->nativeAlpha!=nativeAlpha || found->nativeFill!=nativeFill)) {
        found->nativeAlpha=nativeAlpha;
        found->nativeFill=nativeFill;
        widget->setProperty(settingsNativeAlphaProperty,nativeAlpha);
        widget->update();
    }
    if(rows>=0) {
        if(!found->rowsSet) {
            found->originalRows=widget->property(settingsNativeRowsProperty);
            found->rowsSet=true;
        }
        if(widget->property(settingsNativeRowsProperty).toInt()!=rows || !widget->property(settingsNativeRowsProperty).isValid())
            widget->setProperty(settingsNativeRowsProperty,rows);
    }
    if(widget->autoFillBackground())widget->setAutoFillBackground(false);
    if(widget->testAttribute(Qt::WA_OpaquePaintEvent))widget->setAttribute(Qt::WA_OpaquePaintEvent,false);
}
void restoreWidgetBacking(WidgetBacking &entry)
{
    if(!entry.widget)return;
    if(entry.nativeAlpha>=0)entry.widget->setProperty(settingsNativeAlphaProperty,entry.originalNativeAlpha);
    if(entry.rowsSet)entry.widget->setProperty(settingsNativeRowsProperty,entry.originalRows);
    entry.widget->setAutoFillBackground(entry.autoFill);
    entry.widget->setAttribute(Qt::WA_OpaquePaintEvent,entry.opaque);
    if(entry.nativeAlpha>=0)entry.widget->update();
}
void restoreEmbedded(EmbeddedView &view)
{
    QObject::disconnect(view.statusWatch);
    restoreBackgrounds(view.scene);
    disconnectWatches(view.scene);
    if(view.scene.backdrop)delete view.scene.backdrop.data();
    if(view.widget && view.scene.window && view.widget->quickWindow()==view.scene.window) {
        if(view.scene.window->color()==Qt::transparent)view.widget->setClearColor(view.scene.originalColor);
        if(!view.scene.window->isSceneGraphInitialized())view.widget->setFormat(view.originalFormat);
    }
}
void restoreSettingsHost(SettingsHost &host)
{
    for(auto &view:host.views)restoreEmbedded(*view);
    for(auto &entry:host.backings)restoreWidgetBacking(entry);
    if(host.widget) {
        if(host.blurApplied && host.widget->windowHandle() && compositorSupportsAlpha())
            KWindowEffects::enableBlurBehind(host.widget->windowHandle(),false);
        if(!host.widget->testAttribute(Qt::WA_WState_Created))
            host.widget->setAttribute(Qt::WA_TranslucentBackground,host.translucent);
        host.widget->setAttribute(Qt::WA_NoSystemBackground,host.noSystem);
        host.widget->update();
    }
}
QRegion embeddedRect(QWidget *view,QWidget *host)
{
    if(!view->isVisible() || view->window()!=host)return {};
    QRect rect(view->mapTo(host,QPoint()),view->size());
    for(auto *parent=view->parentWidget();parent && parent!=host;parent=parent->parentWidget())
        rect=rect.intersected(QRect(parent->mapTo(host,QPoint()),parent->size()));
    return QRegion(rect.intersected(host->rect()));
}
EmbeddedView *prepareSettingsView(SettingsHost &host,QQuickWidget *view,bool report)
{
    if(!host.widget || view->window()!=host.widget || !view->quickWindow())return nullptr;
    if(std::any_of(host.views.begin(),host.views.end(),[view](const auto &entry){return entry->widget==view;}))return nullptr;
    auto *scene=view->quickWindow();
    // setFormat is only safe before the scene graph is initialized.
    auto format=view->format();
    if(scene->isSceneGraphInitialized() && format.alphaBufferSize()<=0)return nullptr;
    auto state=std::make_unique<EmbeddedView>();
    state->widget=view;
    state->originalFormat=format;
    state->scene.window=scene;
    state->scene.originalColor=scene->color();
    if(!scene->isSceneGraphInitialized() && format.alphaBufferSize()<8) {
        format.setAlphaBufferSize(8);
        view->setFormat(format);
    }
    state->scene.window=view->quickWindow();
    view->setClearColor(Qt::transparent);
    for(auto *parent=static_cast<QWidget *>(view);parent;parent=parent->parentWidget()) {
        suppressWidgetBacking(host,parent);
        if(parent==host.widget)break;
    }
    if(report)qInfo()<<"Abstract Union diagnostic: settings embedded view"<<view->metaObject()->className()
           <<"alpha bits"<<view->format().alphaBufferSize();
    host.views.push_back(std::move(state));
    return host.views.back().get();
}
struct Surface {
    QQuickItem *owner=nullptr;
    QQuickItem *background=nullptr;
    QuickRegion region=QuickRegion::Page;
};
}

struct QuickGlass::Private {
    QApplication *app=nullptr;
    AlphaSupport supportsAlpha=nullptr;
    QTimer timer;
    QuickProfile profile{};
    bool changedDefaultAlpha=false;
    bool previousDefaultAlpha=false;
    QSurfaceFormat previousFormat;
    QSurfaceFormat requestedFormat;
    bool refreshing=false;
    int unionDiagnostic=0;
    bool settingsDiagnostic=false;
    bool managedSettings=false;
    bool automaticQuickStyle=false;
    QByteArray automaticUnionCss;
    std::vector<std::unique_ptr<SettingsHost>> settingsHosts;
    QuickApplication kind=QuickApplication::Unsupported;
    ProfileMode mode=ProfileMode::Dark;
    std::vector<std::unique_ptr<WindowState>> windows;
};

QuickGlass::QuickGlass(QObject *parent,AlphaSupport supportsAlpha):QObject(parent),d(std::make_unique<Private>())
{
    d->supportsAlpha=supportsAlpha?supportsAlpha:compositorSupportsAlpha;
    d->timer.setSingleShot(true);
    d->timer.setInterval(45);
    connect(&d->timer,&QTimer::timeout,this,[this]{refresh();});
}
QuickGlass::~QuickGlass()
{
    if(d->app && QCoreApplication::instance())stop(d->app);
}
bool QuickGlass::isApplicationWindow(const QQuickWindow *window)
{
    return window && window->isTopLevel() && !window->transientParent()
        && window->type()==Qt::Window && window->inherits("QQuickApplicationWindow")
        && window->property("pageStack").isValid();
}
bool QuickGlass::isSimpleBackground(const QQuickItem *background)
{
    if(!background || !background->childItems().isEmpty())return false;
    if(desktopStyleBackground(background) || unionBackground(background))return true;
    if(!background->inherits("QQuickRectangle") && !shadowedRectangle(background))return false;
    // Do not suppress custom gradients, rounded cards, images or transparent
    // animation surfaces. The opacity of a verified flat background is all
    // that can be changed; control/label/icon opacity is never changed.
    return background->property("radius").toReal()==0.
        && !objectProperty(background,"gradient")
        && background->property("color").value<QColor>().isValid();
}
void QuickGlass::start(QApplication *app)
{
    if(!app || d->app || !d->supportsAlpha())return;
    auto kind=quickApplication(app->applicationName());
    if(kind==QuickApplication::Unsupported)
        kind=quickApplication(QFileInfo(QCoreApplication::applicationFilePath()).fileName());
    const int diagnostic=qEnvironmentVariableIntValue("ABSTRACT_UNION_DIAGNOSTIC");
    if(kind==QuickApplication::Unsupported)return;
    d->kind=kind;
    d->mode=currentProfileMode();
    d->profile=readQuickValues(d->mode)[size_t(kind)];
    const bool settings=kind==QuickApplication::SystemSettings;
    const bool requestedDiagnostic=settings?(diagnostic>=5 && diagnostic<=8):(diagnostic>=1 && diagnostic<=5);
    const auto schemeId=selectedColorScheme();
    if(!requestedDiagnostic && !schemeId.isEmpty() && !abstractSchemeProfile(schemeId))return;
    d->managedSettings=settings && !requestedDiagnostic && quickEnabled(d->profile);
    d->settingsDiagnostic=settings && (requestedDiagnostic || d->managedSettings);
    d->unionDiagnostic=requestedDiagnostic?diagnostic:(d->managedSettings?8:0);
    // System Settings must prepare its QWidget/QuickWidget backing before
    // mapping. Normal opt-in uses the selected profile, not a debug flag.
    if(settings && !d->settingsDiagnostic)return;
    if(!d->unionDiagnostic && !quickEnabled(d->profile) && !quickEnabled(readQuickValues(d->mode==ProfileMode::Dark?ProfileMode::Light:ProfileMode::Dark)[size_t(kind)]))return;
    // QApplication loads its widget style at startup. Request an alpha
    // buffer before the first Quick window exists; don't recreate a window.
    if(!QGuiApplication::allWindows().isEmpty()) {
        if(requestedDiagnostic)qWarning()<<"Abstract Union diagnostic: too late to request alpha";
        return;
    }
    // Select the installed Union Quick backend only in the three tested
    // processes, before any QML is loaded. Never override an explicit style,
    // modify session environment, or depend on a locally installed test CSS.
    if(!requestedDiagnostic && (settings || kind==QuickApplication::Discover || kind==QuickApplication::SystemMonitor)
       && quickEnabled(d->profile) && qEnvironmentVariableIsEmpty(quickStyleEnvironment)
       && installedUnionQuickStyle()) {
        // Set the public Qt API as well as the process-local preference.
        // The API takes precedence over a platform default cached earlier;
        // the environment tells later KDE app-default code to leave it alone.
        QQuickStyle::setStyle(QString::fromLatin1(unionQuickStyle));
        if(QQuickStyle::name()==QString::fromLatin1(unionQuickStyle)) {
            d->automaticQuickStyle=qputenv(quickStyleEnvironment,unionQuickStyle);
            qInfo().noquote()<<"Abstract: Quick Controls style"<<QQuickStyle::name();
        } else {
            // Registration may already have occurred in an unusual host.
            // Never claim Union or advertise a different style to Kirigami
            // when the Qt backend was too late to change.
            qWarning().noquote()<<"Abstract: could not select Union; Quick Controls style is"<<QQuickStyle::name();
        }
    }
    // Structural backing still supplies window/page opacity and blur.
    // Let Union preserve its own borders, shapes and native control state
    // fills on shared card, drawer, header and scrollbar elements.
    // Settings continues to manage QWidget/QuickWidget backing separately;
    // its native Union controls can now get the same background-only CSS.
    if(!requestedDiagnostic &&
       (settings || kind==QuickApplication::Discover || kind==QuickApplication::SystemMonitor) &&
       quickEnabled(d->profile) && QQuickStyle::name()==QString::fromLatin1(unionQuickStyle) &&
       qEnvironmentVariableIsEmpty("UNION_STYLE_NAME")) {
        const auto id=UnionGlassCss::styleFor(kind,d->mode,d->profile);
        if(!id.isEmpty() && qputenv("UNION_STYLE_NAME",id.toUtf8())) {
            d->automaticUnionCss=id.toUtf8();
            qInfo().noquote()<<"Abstract: managed Union glass style"<<id;
        } else {
            qInfo()<<"Abstract: native Union glass CSS unavailable; using shared surface rules";
        }
    }
    d->previousDefaultAlpha=QQuickWindow::hasDefaultAlphaBuffer();
    QQuickWindow::setDefaultAlphaBuffer(true);
    d->previousFormat=QSurfaceFormat::defaultFormat();
    d->requestedFormat=d->previousFormat;
    d->requestedFormat.setAlphaBufferSize(qMax(8,d->previousFormat.alphaBufferSize()));
    QSurfaceFormat::setDefaultFormat(d->requestedFormat);
    d->changedDefaultAlpha=true;
    d->app=app;
    app->installEventFilter(this);
    if(requestedDiagnostic)qInfo()<<"Abstract Union diagnostic: alpha requested; native backing disabled; mode"<<d->unionDiagnostic;
    schedule();
    if(d->unionDiagnostic>=4 || kind==QuickApplication::SystemMonitor || kind==QuickApplication::Discover) {
        // Some faces are instantiated asynchronously by loaders after the
        // first mapped frame. Three bounded startup passes, no polling.
        for(int delay:{250,1000,2500})QTimer::singleShot(delay,this,[this]{if(d->app)schedule();});
    }
}
void QuickGlass::stop(QApplication *app)
{
    if(!d->app)return;
    d->timer.stop();
    d->refreshing=true;
    app->removeEventFilter(this);
    disconnect(app,nullptr,this,nullptr);
    for(auto &state:d->windows)restore(*state,compositorSupportsAlpha());
    d->windows.clear();
    for(auto &host:d->settingsHosts)restoreSettingsHost(*host);
    d->settingsHosts.clear();
    d->settingsDiagnostic=false;
    d->managedSettings=false;
    if(d->automaticQuickStyle && qgetenv(quickStyleEnvironment)==unionQuickStyle)
        qunsetenv(quickStyleEnvironment);
    d->automaticQuickStyle=false;
    if(!d->automaticUnionCss.isEmpty() && qgetenv("UNION_STYLE_NAME")==d->automaticUnionCss)
        qunsetenv("UNION_STYLE_NAME");
    d->automaticUnionCss.clear();
    if(d->changedDefaultAlpha) {
        QQuickWindow::setDefaultAlphaBuffer(d->previousDefaultAlpha);
        if(QSurfaceFormat::defaultFormat()==d->requestedFormat)QSurfaceFormat::setDefaultFormat(d->previousFormat);
    }
    d->changedDefaultAlpha=false;
    d->app=nullptr;
    d->unionDiagnostic=0;
    d->refreshing=false;
}
void QuickGlass::schedule()
{
    if(d->app && !d->refreshing && !d->timer.isActive())d->timer.start();
}
bool QuickGlass::eventFilter(QObject *object,QEvent *event)
{
    if(d->refreshing || !d->app)return false;
    if(d->settingsDiagnostic) {
        if(auto *widget=qobject_cast<QWidget *>(object)) {
            auto *main=qobject_cast<QMainWindow *>(widget->window());
            if(!main || main->windowType()!=Qt::Window || main->parentWidget())return false;
            auto found=std::find_if(d->settingsHosts.begin(),d->settingsHosts.end(),
                                    [main](const auto &entry){return entry->widget==main;});
            // Polish is before native creation. Do not attempt to convert a
            // mapped opaque main window or change decorations.
            if(found==d->settingsHosts.end() && (event->type()==QEvent::Polish
                || event->type()==QEvent::PolishRequest || event->type()==QEvent::Show)) {
                if(main->testAttribute(Qt::WA_WState_Created) && !main->testAttribute(Qt::WA_TranslucentBackground)) {
                    if(!main->property("_abstract_settings_alpha_missed").toBool()) {
                        main->setProperty("_abstract_settings_alpha_missed",true);
                        qWarning()<<"Abstract Union diagnostic: settings host alpha requested too late";
                    }
                    return false;
                }
                auto host=std::make_unique<SettingsHost>();
                host->widget=main;
                host->translucent=main->testAttribute(Qt::WA_TranslucentBackground);
                host->noSystem=main->testAttribute(Qt::WA_NoSystemBackground);
                main->setAttribute(Qt::WA_TranslucentBackground);
                suppressWidgetBacking(*host,main);
                d->settingsHosts.push_back(std::move(host));
                found=std::prev(d->settingsHosts.end());
                if(!d->managedSettings)qInfo()<<"Abstract Union diagnostic: settings host enrolled"<<main->metaObject()->className();
            }
            if(found!=d->settingsHosts.end()) {
                auto &host=**found;
                switch(event->type()) {
                case QEvent::Polish:case QEvent::PolishRequest:case QEvent::Show:case QEvent::ParentChange:
                    if(auto *view=qobject_cast<QQuickWidget *>(widget))
                        if(auto *embedded=prepareSettingsView(host,view,!d->managedSettings))
                            embedded->statusWatch=connect(view,&QQuickWidget::statusChanged,this,[this]{schedule();});
                    schedule();break;
                case QEvent::Hide:case QEvent::Move:case QEvent::Resize:case QEvent::LayoutRequest:
                case QEvent::ChildAdded:case QEvent::ChildRemoved:case QEvent::WindowActivate:
                case QEvent::WindowDeactivate:case QEvent::PaletteChange:case QEvent::WinIdChange:
                    schedule();break;
                case QEvent::Paint:
                    if(widget==main) {
                        QPainter p(main);
                        p.setCompositionMode(QPainter::CompositionMode_Source);
                        const auto group=main->isActiveWindow()?QPalette::Active:QPalette::Inactive;
                        auto ink=main->palette().color(group,QPalette::Window);
                        const auto window=d->profile[size_t(QuickRegion::Window)];
                        ink.setAlpha(d->managedSettings && window.translucent()?qRound(window.opacity*255./100.):255);
                        p.fillRect(main->rect(),ink);
                        // Native KCM backing: source replacement, not another
                        // semi-transparent overlay on the old opaque host.
                        const auto page=d->profile[size_t(QuickRegion::Page)];
                        ink.setAlphaF(d->managedSettings?(page.translucent()?page.opacity/100.:1.):.12);
                        for(const auto &rect:host.nativeArea)p.fillRect(rect,ink);
                        for(const auto &rect:host.holes)p.fillRect(rect,Qt::transparent);
                    } else if(d->unionDiagnostic>=6 && widget->property(settingsNativeAlphaProperty).isValid()) {
                        const auto backing=std::find_if(host.backings.begin(),host.backings.end(),
                            [widget](const auto &entry){return entry.widget==widget;});
                        if(backing!=host.backings.end() && backing->nativeFill) {
                            // Scroll-area viewport painting must refresh the
                            // actual alpha even on partial scroll/row damage.
                            const auto group=main->isActiveWindow()?QPalette::Active:QPalette::Inactive;
                            auto ink=widget->palette().color(group,widget->backgroundRole());
                            ink.setAlpha(qRound(backing->nativeAlpha*255./100.));
                            QPainter p(widget);
                            p.setCompositionMode(QPainter::CompositionMode_Source);
                            p.fillRect(widget->rect(),ink);
                        }
                    }
                    break;
                default:break;
                }
            }
        }
        // Loader/navigation events for embedded Quick scenes.
        if((event->type()==QEvent::ChildAdded || event->type()==QEvent::ChildRemoved)
            && qobject_cast<QQuickItem *>(object))schedule();
        return false;
    }
    if((d->unionDiagnostic>=4 || d->kind==QuickApplication::SystemMonitor || d->kind==QuickApplication::Discover) && (event->type()==QEvent::ChildAdded || event->type()==QEvent::ChildRemoved)
       && qobject_cast<QQuickItem *>(object))schedule();
    if(auto *window=qobject_cast<QQuickWindow *>(object);window && isApplicationWindow(window)) {
        switch(event->type()) {
        case QEvent::Show:case QEvent::Hide:case QEvent::Resize:case QEvent::Move:
        case QEvent::WindowActivate:case QEvent::WindowDeactivate:case QEvent::PlatformSurface:
        case QEvent::ChildAdded:case QEvent::ChildRemoved:schedule();break;
        default:break;
        }
    }
    if(event->type()==QEvent::ApplicationPaletteChange) {Palette::selected().reload();schedule();}
    return false;
}
void QuickGlass::refreshSettings()
{
    for(auto it=d->settingsHosts.begin();it!=d->settingsHosts.end();) {
        if(!(*it)->widget || !d->supportsAlpha()) {
            restoreSettingsHost(**it);
            it=d->settingsHosts.erase(it);
        } else ++it;
    }
    for(auto &entry:d->settingsHosts) {
        auto &host=*entry;
        auto *main=host.widget.data();
        for(auto *view:main->findChildren<QQuickWidget *>())
            if(auto *embedded=prepareSettingsView(host,view,!d->managedSettings))
                embedded->statusWatch=connect(view,&QQuickWidget::statusChanged,this,[this]{schedule();});
        QRegion holes,embeddedBlur;
        const auto opacity=[&](QuickRegion region) {
            const auto v=d->profile[size_t(region)];
            return v.translucent()?v.opacity:100;
        };
        const auto blurEnabled=[&](QuickRegion region) {
            const auto v=d->profile[size_t(region)];
            return v.translucent() && v.blur;
        };
        QSet<QWidget *> activeBackings;
        activeBackings.insert(main);
        for(auto it=host.views.begin();it!=host.views.end();) {
            auto &embedded=**it;
            auto *view=embedded.widget.data();
            if(!view || view->window()!=main || embedded.scene.window!=view->quickWindow()) {
                restoreEmbedded(embedded);
                it=host.views.erase(it);
                continue;
            }
            ++it;
            const auto hole=embeddedRect(view,main);
            if(hole.isEmpty()) {
                restoreBackgrounds(embedded.scene);
                if(embedded.scene.backdrop)delete embedded.scene.backdrop.data();
                continue;
            }
            holes+=hole;
            for(auto *parent=static_cast<QWidget *>(view);parent;parent=parent->parentWidget()) {
                activeBackings.insert(parent);
                suppressWidgetBacking(host,parent);
                if(parent==main)break;
            }
            auto &state=embedded.scene;
            auto *scene=state.window.data();
            if(scene->color()!=Qt::transparent) {
                state.originalColor=scene->color();
                view->setClearColor(Qt::transparent);
            }
            auto *root=view->rootObject();
            if(!root)continue;
            disconnectWatches(state);
            QSet<QQuickItem *> keep,tintKeep;
            const auto palette=main->palette();
            // The navigation root is the shared sidebar component, not a
            // module/page identifier. Unknown embedded views use Page.
            const bool headerRoot=toolbar(root) || qmlType(root,"PageHeader")
                || qmlType(root,"InlineViewHeader");
            const auto baseRegion=(qmlType(root,"Sidebar") || qmlType(root,"SidebarView")
                || view->source().fileName()=="Sidebar.qml")?QuickRegion::Navigation
                :headerRoot?QuickRegion::Toolbar:QuickRegion::Page;
            QuickLayers layers;
            const auto group=main->isActiveWindow()?QPalette::Active:QPalette::Inactive;
            const auto baseColor=palette.color(group,QPalette::Window);
            if(d->managedSettings) {
                if(!state.backdrop)state.backdrop=new Backdrop(scene->contentItem());
                state.backdrop->setWidth(scene->width());
                state.backdrop->setHeight(scene->height());
                layers.push_back({QRect(QPoint(),view->size()),baseColor,opacity(baseRegion),blurEnabled(baseRegion)});
            }
            const auto addHeader=[&](QQuickItem *bg) {
                if(!d->managedSettings)return;
                const auto rect=sceneRect(bg,scene);
                if(rect.isEmpty())return;
                const auto *scheme=Palette::match(palette);
                const auto ink=scheme?scheme->header(main->isActiveWindow()):palette.color(group,QPalette::Button);
                layers.push_back({rect,ink,opacity(QuickRegion::Toolbar),blurEnabled(QuickRegion::Toolbar)});
            };
            const auto neutral=[&](QColor ink) {
                if(!ink.isValid() || ink.alpha()!=255)return false;
                if(ink==state.originalColor)return true;
                for(auto group:{QPalette::Active,QPalette::Inactive})
                    for(auto role:{QPalette::Window,QPalette::Base,QPalette::AlternateBase,QPalette::Button})
                        if(ink==palette.color(group,role))return true;
                return false;
            };
            const auto watchProperty=[&](QObject *owner,const char *name) {
                const int index=owner->metaObject()->indexOfProperty(name);
                if(index<0)return;
                const auto prop=owner->metaObject()->property(index);
                if(prop.hasNotifySignal())state.connections.append(QObject::connect(owner,prop.notifySignal(),this,
                    metaObject()->method(metaObject()->indexOfSlot("schedule()"))));
            };
            // Only the root and structural page/view backgrounds. Leave
            // buttons, controls, color swatches, thumbnails and KCM content
            // intact. Never change a parent Item's effective opacity.
            // Mode 7 adds shared KCM framework surface roles, not per-page
            // selectors. A frame's fill may differ slightly from the host
            // palette (e.g. Kirigami's InlineViewHeader mixes in text color).
            const auto nearNeutral=[&](const QColor &ink) {
                if(!ink.isValid() || ink.alpha()!=255)return false;
                for(auto group:{QPalette::Active,QPalette::Inactive})
                    for(auto role:{QPalette::Window,QPalette::Base,QPalette::AlternateBase,QPalette::Button}) {
                        const auto base=palette.color(group,role);
                        if(qAbs(ink.red()-base.red())<=12 && qAbs(ink.green()-base.green())<=12
                           && qAbs(ink.blue()-base.blue())<=12)return true;
                    }
                return false;
            };
            const auto adjust=[&](QQuickItem *owner,QQuickItem *bg,bool sharedSurface=false,bool header=false,bool control=false,QuickRegion controlRegion=QuickRegion::Inputs) {
                if(!bg || !owner || (sharedSurface && !bg->isVisible()))return false;
                const auto r=bg->mapRectToItem(owner,bg->boundingRect());
                const auto b=owner->boundingRect();
                const qreal tolerance=control?6.:2.;
                if(b.width()<(control?30:80) || b.height()<((header || control)?16:40)
                   || qAbs(r.x()-b.x())>tolerance || qAbs(r.y()-b.y())>tolerance
                   || qAbs(r.width()-b.width())>(control?2*tolerance:tolerance)
                   || qAbs(r.height()-b.height())>(control?2*tolerance:tolerance))return false;
                const auto ink=bg->property("color").value<QColor>();
                const qreal fraction=d->managedSettings
                    ?(control?quickOverlayOpacity(opacity(baseRegion),opacity(controlRegion)):0.)
                    :(control?.18:header?.12:(d->unionDiagnostic>=6?.04:.10));
                if(d->managedSettings && control && opacity(controlRegion)==100)return false;
                if(d->managedSettings && control && !d->automaticUnionCss.isEmpty() && unionBackground(bg)
                   && (controlRegion==QuickRegion::Cards || controlRegion==QuickRegion::Inputs))return false;
                const bool plain=bg->inherits("QQuickRectangle") && !objectProperty(bg,"gradient")
                    && (control || bg->property("radius").toReal()==0.);
                const bool styled=qmlType(bg,"StyledRectangle") || desktopStyleBackground(bg);
                const bool recorded=std::any_of(state.tinted.begin(),state.tinted.end(),
                    [bg](const auto &entry){return entry.item==bg;});
                const bool ownTint=std::any_of(state.tinted.begin(),state.tinted.end(),
                    [bg,ink](const auto &entry){return entry.item==bg && entry.applied==ink;});
                if(plain && (neutral(ink) || (sharedSurface?(nearNeutral(ink) || ownTint):recorded))) {
                    watchProperty(bg,"color");
                    if(tintBanner(state,bg,fraction)) {
                        tintKeep.insert(bg);if(header)addHeader(bg);return true;
                    }
                } else if(bg!=owner && styled && bg->childItems().isEmpty()) {
                    if(setBackgroundOpacity(state,bg,d->managedSettings?fraction:(control?.18:header?.12:(d->unionDiagnostic>=6?.08:.15)))) {
                        keep.insert(bg);
                        if(header) {
                            addHeader(bg);
                            if(d->managedSettings) {
                                watchProperty(bg,"opacity");
                                watchProperty(bg,"visible");
                                watchProperty(bg,"x");watchProperty(bg,"y");
                                watchProperty(bg,"width");watchProperty(bg,"height");
                            }
                        }
                        return true;
                    }
                }
                return false;
            };
            const auto reportShared=[&](QQuickItem *bg,const char *role) {
                if(d->managedSettings || !bg || bg->property("_abstract_kcm_role_reported").toBool())return;
                bg->setProperty("_abstract_kcm_role_reported",true);
                qInfo()<<"Abstract Union diagnostic: settings shared KCM surface"<<role
                       <<bg->metaObject()->className()<<bg->mapRectToScene(bg->boundingRect());
            };
            int seen=0;
            const auto walk=[&](auto &&self,QQuickItem *item,int depth)->void {
                if(!item || item==state.backdrop || !item->isVisible() || depth>24 || ++seen>2500
                   || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay"))return;
                // Rendered content is not chrome. Protect the entire subtree,
                // including a renderer's own background and overlay controls.
                if(d->unionDiagnostic>=7 && (item->inherits("QQuickImage") || item->inherits("QQuickPaintedItem")
                   || item->inherits("QQuickFramebufferObject") || item->inherits("QQuickRhiItem")
                   || item->inherits("QDeclarativeGeoMap") || item->inherits("QQuickGeoMap")
                   || item->inherits("QQuickWebEngineView") || item->inherits("QQuick3DViewport")
                   || qmlType(item,"Map") || qmlType(item,"GridDelegate")))return;
                const bool structural=item==root || item->inherits("QQuickPage") || item->inherits("QQuickScrollView")
                    || item->inherits("QQuickStackView") || qmlType(item,"ScrollablePage")
                    || qmlType(item,"PageRow") || qmlType(item,"Sidebar");
                if(d->unionDiagnostic>=7) {
                    // KCMUtils.AbstractKCM puts an unframed View-color fill
                    // inside the Page's contentItem, not in Page.background.
                    // Both ScrollViewKCM and GridViewKCM inherit this contract.
                    // Match only the flat leaf backing, never the view/delegate.
                    if(qmlType(item,"AbstractKCM") || qmlType(item,"ScrollViewKCM")
                       || qmlType(item,"GridViewKCM")) {
                        watchProperty(item,"framedView");
                        watchProperty(item,"contentItem");
                        if(auto *content=itemProperty(item,"contentItem")) {
                            state.connections.append(connect(content,&QQuickItem::childrenChanged,this,[this]{schedule();}));
                            if(item->property("framedView").isValid() && !item->property("framedView").toBool()) {
                                const auto children=content->childItems();
                                // Match the flat, full-size rectangle preceding
                                // content in stacking order. Don't search inside
                                // the list/grid or any of its delegates.
                                auto *viewItem=itemProperty(item,"view");
                                while(viewItem && viewItem->parentItem()!=content)viewItem=viewItem->parentItem();
                                for(auto *bg:children) {
                                    if(bg==viewItem)break;
                                    if(!bg->isVisible())continue;
                                    if(!bg->inherits("QQuickRectangle") || !bg->childItems().isEmpty()) {
                                        if(viewItem)continue; // unrelated framework helper
                                        break; // no view contract: stop before actual content
                                    }
                                    if(adjust(content,bg,true)) {
                                        reportShared(bg,"view backing");
                                        // A KCM can add another full-content neutral
                                        // backing over the framework's own rectangle.
                                        // Continue through consecutive backing leaves,
                                        // but never into the actual foreground view.
                                        if(d->unionDiagnostic<8)break;
                                    }
                                }
                            }
                        }
                    }
                    // Shared framework scroll frames and inline list/grid
                    // headers. Change only the background, not the item.
                    if(item->inherits("QQuickScrollView") && item->property("framedView").isValid()
                       && itemProperty(item,"view")) {
                        auto *bg=itemProperty(item,"background");
                        if(adjust(item,bg,true))reportShared(bg,"scroll frame");
                    }
                    if(d->unionDiagnostic>=8) {
                        // Qt Quick scroll containers (including nested KCM
                        // grids and ordinary ScrollView/Loader forms) can be
                        // wrapped in a separate neutral Rectangle. Confirm
                        // the child covers the wrapper; tint only its color,
                        // never its opacity or delegate items.
                        if(item->inherits("QQuickScrollView")) {
                            auto *wrapper=item->parentItem();
                            if(wrapper && wrapper->inherits("QQuickRectangle")) {
                                const auto r=item->mapRectToItem(wrapper,item->boundingRect());
                                const auto b=wrapper->boundingRect();
                                if(qAbs(r.x()-b.x())<=2 && qAbs(r.y()-b.y())<=2
                                   && qAbs(r.width()-b.width())<=2 && qAbs(r.height()-b.height())<=2
                                   && adjust(wrapper,wrapper,true))reportShared(wrapper,"view wrapper");
                            }
                        }
                        // A plain Qt Quick Control may be used solely as a
                        // form container, with an explicit background and a
                        // layout as its contentItem. Pane/Frame/SwipeView
                        // are also structural controls. Exclude interactive
                        // controls and all delegates; modify the background
                        // only, without touching form fields or card content.
                        auto *content=itemProperty(item,"contentItem");
                        const bool layoutContent=content && (content->inherits("QQuickLayout")
                            || qmlType(content,"FormLayout"));
                        const bool container=item->inherits("QQuickPane") || item->inherits("QQuickSwipeView")
                            || (item->inherits("QQuickControl") && layoutContent);
                        if(container && !item->inherits("QQuickAbstractButton")
                           && !item->inherits("QQuickItemDelegate") && !item->inherits("QQuickComboBox")
                           && !item->inherits("QQuickTextField") && !item->inherits("QQuickTextArea")
                           && !item->inherits("QQuickSpinBox") && !item->inherits("QQuickSlider")
                           && !item->inherits("QQuickPopupItem") && controlKind(item)==QuickRegion::Count) {
                            watchProperty(item,"background");
                            watchProperty(item,"contentItem");
                            auto *bg=itemProperty(item,"background");
                            if(adjust(item,bg,true))reportShared(bg,"form/pane background");
                        }
                    }
                    if(toolbar(item) || qmlType(item,"InlineViewHeader")
                       || (d->unionDiagnostic>=8 && (qmlType(item,"AbstractPageHeader")
                           || qmlType(item,"ToolBarPageHeader") || qmlType(item,"PageRowGlobalToolBarUI")
                           || qmlType(item,"PageHeader")))) {
                        watchProperty(item,"background");
                        auto *bg=itemProperty(item,"background");
                        if(adjust(item,bg,true,true))reportShared(bg,"view/toolbar header");
                        // The common header may use a neutral Rectangle as
                        // its content wrapper instead of Control.background.
                        // Preserve all child labels, actions and separators.
                        if(item->inherits("QQuickRectangle") && adjust(item,item,true,true))
                            reportShared(item,"header backing");
                        for(auto *child:item->childItems()) {
                            if(child==bg || !child->inherits("QQuickRectangle"))continue;
                            if(adjust(item,child,true,true))reportShared(child,"header wrapper");
                        }
                    }
                    // Ordinary dropdown control fills. Only adjust the explicit
                    // background; preserve focus/selection, indicator and text.
                    // An in-scene popup can use the same rule. Never force a
                    // separate popup window or replace its rendering backend.
                    if(d->managedSettings) {
                        auto kind=controlKind(item);
                        // Standard spin boxes and ordinary action buttons
                        // follow Inputs; preview delegates, switches and
                        // other specialized controls stay native.
                        if(kind==QuickRegion::Count && (item->inherits("QQuickSpinBox")
                           || item->inherits("QQuickDoubleSpinBox") || item->inherits("QQuickButton")
                           || item->inherits("QQuickToolButton") || qmlType(item,"SearchField")))
                            kind=QuickRegion::Inputs;
                        if(kind!=QuickRegion::Count && !item->inherits("QQuickComboBox")) {
                            watchProperty(item,"background");
                            bool selected=false;
                            if(kind==QuickRegion::Rows) {
                                for(auto name:{"hovered","highlighted","checked","down"}) {
                                    watchProperty(item,name);
                                    selected|=item->property(name).toBool();
                                }
                            }
                            if(!selected && !qmlType(item,"GridDelegate"))
                                adjust(item,itemProperty(item,"background"),true,false,true,kind);
                        }
                    }
                    if(item->inherits("QQuickComboBox")) {
                        watchProperty(item,"background");
                        watchProperty(item,"popup");
                        auto *bg=itemProperty(item,"background");
                        if(adjust(item,bg,true,false,true))reportShared(bg,"combo field");
                        if(!d->managedSettings)if(auto *popup=objectProperty(item,"popup")) {
                            watchProperty(popup,"visible");
                            watchProperty(popup,"background");
                            if(popup->property("visible").toBool()) {
                                auto *popupBg=itemProperty(popup,"background");
                                auto *owner=popupBg?popupBg->parentItem():nullptr;
                                if(owner && owner->inherits("QQuickPopupItem") && owner->window()==scene
                                   && adjust(owner,popupBg,true,false,true))reportShared(popupBg,"combo popup");
                            }
                        }
                    }
                }
                if(structural) {
                    watchProperty(item,"background");
                    state.connections.append(connect(item,&QQuickItem::childrenChanged,this,[this]{schedule();}));
                    adjust(item,itemProperty(item,"background"));
                    if(item->inherits("QQuickRectangle"))adjust(item,item,item==root && headerRoot,item==root && headerRoot);
                    if(item==root)for(auto *child:item->childItems())
                        if(child!=itemProperty(item,"background") && child->inherits("QQuickRectangle")
                           && (headerRoot || child->childItems().isEmpty()))
                            adjust(item,child,headerRoot,headerRoot);
                }
                if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickTextInput")
                   || item->inherits("QQuickTextEdit") || item->inherits("QQuickImage")
                   || controlKind(item)!=QuickRegion::Count)return;
                // Bounded geometry-only trace for paints the semantic
                // checks cannot safely identify. No text/model contents.
                const auto ink=item->property("color").value<QColor>();
                if(!d->managedSettings && embedded.reported<35 && ink.isValid() && ink.alpha()==255
                   && item->inherits("QQuickRectangle") && item->width()>=root->width()*.65
                   && item->height()>=30 && !item->property("_abstract_settings_reported").toBool()) {
                    item->setProperty("_abstract_settings_reported",true);
                    ++embedded.reported;
                    qInfo()<<"Abstract Union diagnostic: settings remaining rectangle"<<item->metaObject()->className()
                           <<item->mapRectToScene(item->boundingRect())<<"color"<<ink<<"parent"
                           <<(item->parentItem()?item->parentItem()->metaObject()->className():"none");
                }
                for(auto *child:item->childItems())if(child!=itemProperty(item,"background"))self(self,child,depth+1);
            };
            walk(walk,root,0);
            for(auto it=state.suppressed.begin();it!=state.suppressed.end();) {
                if(!it->item || !keep.contains(it->item.data())) {
                    if(it->item && qFuzzyCompare(1.+it->item->opacity(),1.+it->applied))it->item->setOpacity(it->opacity);
                    it=state.suppressed.erase(it);
                } else ++it;
            }
            for(auto it=state.tinted.begin();it!=state.tinted.end();) {
                if(!it->item || !tintKeep.contains(it->item.data())) {
                    if(it->item && it->item->property("color").value<QColor>()==it->applied)
                        it->item->setProperty("color",QVariant::fromValue(it->original));
                    it=state.tinted.erase(it);
                } else ++it;
            }
            if(d->managedSettings && state.backdrop) {
                state.backdrop->setLayers(layers);
                auto region=quickBlurRegion(layers);
                region.translate(view->mapTo(main,QPoint()));
                embeddedBlur+=region.intersected(hole);
            }
        }
        QRegion nativeArea;
        QSet<QWidget *> activeNative;
        if(d->unionDiagnostic>=6) {
            auto *central=qobject_cast<QMainWindow *>(main)->centralWidget();
            if(central && central->isVisible()) {
                nativeArea=embeddedRect(central,main).subtracted(holes);
                const auto enroll=[&](QWidget *widget,int alpha=-1,bool fill=false,int rows=-1,bool titleOverlay=false) {
                    if(!widget || !widget->isVisible() || widget->window()!=main
                       || embeddedRect(widget,main).isEmpty()
                       || (!titleOverlay && !nativeArea.intersects(embeddedRect(widget,main))))return;
                    activeBackings.insert(widget);
                    if(alpha>=0)activeNative.insert(widget);
                    const bool first=std::none_of(host.backings.begin(),host.backings.end(),
                        [widget](const auto &entry){return entry.widget==widget && entry.nativeAlpha>=0;});
                    suppressWidgetBacking(host,widget,alpha,fill,rows);
                    if(!d->managedSettings && first && alpha>=0 && titleOverlay)
                        qInfo()<<"Abstract Union diagnostic: settings native title"
                               <<widget->metaObject()->className()<<widget->objectName()<<embeddedRect(widget,main).boundingRect()
                               <<"overlaps Quick"<<holes.intersects(embeddedRect(widget,main))<<"alpha"<<alpha;
                    else if(!d->managedSettings && first && alpha>=0 && fill)
                        qInfo()<<"Abstract Union diagnostic: settings native viewport"
                               <<widget->metaObject()->className()<<embeddedRect(widget,main).boundingRect()
                               <<"alpha"<<alpha;
                };
                // A wallpaper/image preview can have its own deliberate
                // palette. Do not clear custom-colored backgrounds or
                // stylesheet-owned surfaces.
                const auto neutral=[&](QWidget *widget) {
                    if(!widget)return false;
                    const auto role=widget->backgroundRole();
                    if(role!=QPalette::Window && role!=QPalette::Base && role!=QPalette::Button
                       && role!=QPalette::AlternateBase)return false;
                    for(auto group:{QPalette::Active,QPalette::Inactive}) {
                        const auto brush=widget->palette().brush(group,role);
                        if(brush.style()!=Qt::SolidPattern)return false;
                        bool match=false;
                        const auto ink=brush.color();
                        if(ink.alpha()!=255)return false;
                        for(auto reference:{QPalette::Window,QPalette::Base,QPalette::Button,QPalette::AlternateBase}) {
                            const auto base=main->palette().color(group,reference);
                            if(qAbs(ink.red()-base.red())<=10 && qAbs(ink.green()-base.green())<=10
                               && qAbs(ink.blue()-base.blue())<=10) {match=true;break;}
                        }
                        if(!match)return false;
                    }
                    return true;
                };
                int scanned=0;
                const auto walk=[&](auto &&self,QWidget *widget,int depth)->void {
                    if(!widget || depth>32 || ++scanned>5000 || !widget->isVisible() || widget->window()!=main
                       || qobject_cast<QQuickWidget *>(widget))return;
                    const auto area=embeddedRect(widget,main);
                    if(area.isEmpty())return;
                    const bool inNativeArea=nativeArea.intersects(area);
                    const bool title=nativePageTitle(widget);
                    // A mixed KCM can put a native title over the same
                    // strip as a Quick view. The hole is not proof that no
                    // native widget paints there. Only admit the framework
                    // title (and its ordinary title labels), not other
                    // overlaps such as previews or QuickWidget internals.
                    bool titleLabel=false;
                    if(auto *label=qobject_cast<QLabel *>(widget);label && label->pixmap().isNull() && !label->movie())
                        for(auto *parent=label->parentWidget();parent && parent!=central;parent=parent->parentWidget())
                            if(nativePageTitle(parent)){titleLabel=true;break;}
                    if(!inNativeArea && !title && !titleLabel) {
                        for(auto *child:widget->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly))
                            self(self,child,depth+1);
                        return;
                    }
                    const auto report=[&](const char *why) {
                        if(d->managedSettings || host.nativeReported>=40 || widget->width()<160 || widget->height()<32
                           || widget->property("_abstract_settings_native_reported").toBool())return;
                        widget->setProperty("_abstract_settings_native_reported",true);
                        ++host.nativeReported;
                        qInfo()<<"Abstract Union diagnostic: settings remaining native surface"
                               <<widget->metaObject()->className()<<embeddedRect(widget,main).boundingRect()<<why;
                    };
                    if(!widget->styleSheet().isEmpty() || widget->testAttribute(Qt::WA_StyleSheetTarget)) {
                        report("stylesheet");return;
                    }
                    const bool header=qobject_cast<QHeaderView *>(widget);
                    const bool items=qobject_cast<QTreeView *>(widget) || qobject_cast<QListView *>(widget)
                        || qobject_cast<QTableView *>(widget);
                    auto *scroll=qobject_cast<QAbstractScrollArea *>(widget);
                    // Do not enroll text editors, graphics/rendering views,
                    // complex custom item views or their child widgets.
                    if(scroll && !(header || items || qobject_cast<QScrollArea *>(widget))) {report("custom scroll area");return;}
                    const bool tabPane=d->unionDiagnostic>=8 && qobject_cast<QTabWidget *>(widget);
                    const bool chrome=qobject_cast<QToolBar *>(widget) || qobject_cast<QStatusBar *>(widget)
                        || qobject_cast<QTabBar *>(widget) || title;
                    const bool control=qobject_cast<QAbstractButton *>(widget) || qobject_cast<QLineEdit *>(widget)
                        || qobject_cast<QComboBox *>(widget) || qobject_cast<QAbstractSpinBox *>(widget)
                        || qobject_cast<QSlider *>(widget) || qobject_cast<QScrollBar *>(widget)
                        || qobject_cast<QProgressBar *>(widget);
                    // KCModule::widget() is commonly a plain QWidget with
                    // a layout; KPageView and stacked containers use the
                    // same ordinary widget backing mechanism.
                    const bool structural=widget==central || widget->layout()
                        || widget->metaObject()==&QWidget::staticMetaObject
                        || widget->inherits("KPageView") || qobject_cast<QGroupBox *>(widget);
                    // The framework title uses the Header color set, not
                    // necessarily the central widget's palette. Semantic
                    // title ownership is enough for its flat native fill.
                    if((neutral(widget) || title) && !activeNative.contains(widget)) {
                        if(items || header || chrome || control || tabPane) {
                            const auto region=header||chrome?QuickRegion::Toolbar:control?QuickRegion::Inputs:QuickRegion::Page;
                            const int alpha=d->managedSettings?opacity(region):((header||chrome||control)?15:12);
                            enroll(widget,alpha,title,
                                   d->managedSettings && items?opacity(QuickRegion::Rows):-1,title);
                        }
                        else if(structural || scroll) {
                            // PE_Widget sometimes paints a styled structural
                            // background; give that primitive the same alpha.
                            enroll(widget,widget->testAttribute(Qt::WA_StyledBackground)?(d->managedSettings?opacity(QuickRegion::Page):12):-1);
                        }
                    }
                    if(scroll && scroll->viewport() && scroll->viewport()->styleSheet().isEmpty()
                       && !scroll->viewport()->testAttribute(Qt::WA_StyleSheetTarget) && neutral(scroll->viewport()))
                        enroll(scroll->viewport(),d->managedSettings?opacity(header?QuickRegion::Toolbar:QuickRegion::Page):(header?15:12),true,
                               d->managedSettings && items?opacity(QuickRegion::Rows):-1);
                    if(widget->autoFillBackground() && !activeBackings.contains(widget))
                        report("unclassified or non-neutral background");
                    // Explicit page titles often contain a QLabel with an
                    // autofilled neutral background. Do not touch pixmaps.
                    if(auto *label=qobject_cast<QLabel *>(widget);label
                        && label->pixmap().isNull() && !label->movie()) {
                        const bool hadFill=label->autoFillBackground()
                            || std::any_of(host.backings.begin(),host.backings.end(),
                                [label](const auto &entry){return entry.widget==label && entry.autoFill;});
                        if(hadFill)for(auto *parent=label->parentWidget();parent && parent!=central;parent=parent->parentWidget()) {
                            if(!nativePageTitle(parent))continue;
                            if(d->managedSettings || neutral(label))
                                enroll(label,d->managedSettings?opacity(QuickRegion::Toolbar):15,d->managedSettings,-1,true);
                            break;
                        }
                    }
                    for(auto *child:widget->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly))
                        self(self,child,depth+1);
                };
                walk(walk,central,0);
            }
        }
        for(auto it=host.backings.begin();it!=host.backings.end();) {
            if(!it->widget || !activeBackings.contains(it->widget.data())) {
                restoreWidgetBacking(*it);
                it=host.backings.erase(it);
            } else {
                if(it->nativeAlpha>=0 && !activeNative.contains(it->widget.data())) {
                    it->widget->setProperty(settingsNativeAlphaProperty,it->originalNativeAlpha);
                    it->widget->update();
                    it->nativeAlpha=-1;it->nativeFill=false;
                    if(it->rowsSet) {it->widget->setProperty(settingsNativeRowsProperty,it->originalRows);it->rowsSet=false;}
                }
                ++it;
            }
        }
        const bool changed=holes!=host.holes || nativeArea!=host.nativeArea;
        host.holes=holes;
        host.nativeArea=nativeArea;
        if(changed)main->update();
        QRegion blur=d->managedSettings?embeddedBlur:holes;
        if(d->managedSettings && blurEnabled(QuickRegion::Window))
            blur+=QRegion(main->rect()).subtracted(nativeArea).subtracted(holes);
        if(!d->managedSettings || blurEnabled(QuickRegion::Page))blur+=nativeArea;
        if(d->managedSettings) {
            // Native header/toolbar blur follows the header switch, not the
            // page switch; never affect the non-client decoration.
            for(const auto &backing:host.backings)if(backing.widget && activeNative.contains(backing.widget.data())
                && (qobject_cast<QHeaderView *>(backing.widget.data()) || qobject_cast<QToolBar *>(backing.widget.data())
                    || qobject_cast<QTabBar *>(backing.widget.data()) || nativePageTitle(backing.widget.data()))) {
                const auto area=embeddedRect(backing.widget.data(),main);
                const auto rect=nativePageTitle(backing.widget.data())?area:area.intersected(nativeArea);
                if(blurEnabled(QuickRegion::Toolbar))blur+=rect;else blur-=rect;
            }
        }
        if(main->windowHandle() && compositorSupportsAlpha() && (changed || blur!=host.blur || !host.blurApplied)) {
            KWindowEffects::enableBlurBehind(main->windowHandle(),!blur.isEmpty(),blur);
            host.blurApplied=true;host.blur=blur;
        }
    }
}
void QuickGlass::refresh()
{
    if(!d->app || d->refreshing)return;
    d->refreshing=true;
    if(d->settingsDiagnostic) {
        refreshSettings();
        d->refreshing=false;
        return;
    }
    // Restore stale windows and refresh structure only on window/geometry
    // events, never on a frame tick or a chart's data update.
    for(auto it=d->windows.begin();it!=d->windows.end();) {
        if(!(*it)->window || !(*it)->window->isVisible() || !d->supportsAlpha()) {
            restore(**it,compositorSupportsAlpha());
            it=d->windows.erase(it);
        } else ++it;
    }
    if(!d->supportsAlpha()){d->refreshing=false;return;}
    // Shared verified application-detail/table rules. Diagnostics retain
    // their original low-alpha constants; normal use obeys the saved profile.
    const auto detailRules=[&](WindowState &state,QQuickWindow *window,bool managed,
                               QSet<QQuickItem *> &keep,QSet<QQuickItem *> &watch,
                               QSet<QQuickItem *> &cellWatch,QSet<QQuickItem *> &tintKeep,
                               const auto &watchProperty,const auto &clear,const auto &neutral) {
        const auto relative=[&](QuickRegion region) {
            const auto &page=d->profile[size_t(QuickRegion::Page)];
            const auto &value=d->profile[size_t(region)];
            return quickOverlayOpacity(page.translucent()?page.opacity:100,value.translucent()?value.opacity:100);
        };
        // The application information banner is created after the
        // initial window dump. Report only large, opaque rectangles
        // inside the known detail page, with their ancestor types.
        const auto reportBanner=[&](QQuickItem *page) {
            const QRect pageBounds=sceneRect(page,window);
            if(pageBounds.isEmpty())return;
            std::erase_if(state.diagnosticBannerItems,[](const auto &entry){return entry.isNull();});
            int seen=0;
            const auto visit=[&](auto &&self,QQuickItem *item,int depth)->void {
                if(!item || depth>16 || ++seen>1400 || !item->isVisible())return;
                if(depth<=4 || item->inherits("QQuickLoader"))watch.insert(item);
                if(item->inherits("QQuickRectangle") && item!=itemProperty(page,"background")) {
                    const QRect rect=sceneRect(item,window);
                    const auto ink=item->property("color").value<QColor>();
                    // Exact shape/ancestry from the real ApplicationPage
                    // trace: banner is at the top of the Flickable's
                    // content item, spans the page and has three children.
                    if((managed || d->unionDiagnostic>=4)) {
                        auto *content=item->parentItem();
                        auto *flick=content?content->parentItem():nullptr;
                        auto *scroll=flick?flick->parentItem():nullptr;
                        const bool banner=content && flick && scroll && scroll->parentItem()==page
                            && flick->inherits("QQuickFlickable")
                            && (scroll->inherits("QQuickScrollView") || qmlType(scroll,"ScrollView"))
                            && qAbs(item->x())<=2. && qAbs(item->y())<=2.
                            && item->width()>=page->width()*.7 && item->height()>=24 && item->height()<=320
                            && item->childItems().size()==3 && !objectProperty(item,"gradient");
                        if(banner && (!managed || d->profile[size_t(QuickRegion::Toolbar)].translucent())) {
                            watch.insert(item);
                            watchProperty(item,"color");
                            const bool first=std::none_of(state.tinted.begin(),state.tinted.end(),
                                [item](const auto &entry){return entry.item==item;});
                            if(tintBanner(state,item,managed?relative(QuickRegion::Toolbar):.12)) {
                                tintKeep.insert(item);
                                if(first && !managed)qInfo()<<"Abstract Union diagnostic: tinted detail banner (children unchanged)"
                                               <<item->metaObject()->className()<<rect;
                            }
                        }
                    }
                    if(!managed && rect.width()>=pageBounds.width()*.7 && rect.height()>=24
                       && ink.isValid() && ink.alpha()==255) {
                        const bool reported=std::any_of(state.diagnosticBannerItems.begin(),state.diagnosticBannerItems.end(),
                            [item](const auto &entry){return entry==item;});
                        if(!reported && state.diagnosticBannerItems.size()<60) {
                            state.diagnosticBannerItems.push_back(QPointer<QQuickItem>(item));
                            QByteArray ancestry;
                            for(auto *parent=item->parentItem();parent;parent=parent->parentItem()) {
                                if(!ancestry.isEmpty())ancestry+=" <- ";
                                ancestry+=parent->metaObject()->className();
                                if(parent==page || ancestry.size()>500)break;
                            }
                            if(!managed)qInfo()<<"Abstract Union diagnostic: detail rectangle"<<item->metaObject()->className()
                                   <<rect<<"color"<<ink<<"opacity"<<item->opacity()
                                   <<"children"<<item->childItems().size()<<"ancestors"<<ancestry;
                        }
                    }
                }
                if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickTextInput")
                   || item->inherits("QQuickTextEdit") || item->inherits("QQuickImage"))return;
                for(auto *child:item->childItems())self(self,child,depth+1);
            };
            visit(visit,page,0);
        };
        if(!managed)clear(window,QRect(QPoint(),window->size()));
        auto *stack=itemProperty(window,"pageStack");
        int visited=0;
        const auto findPages=[&](auto &&self,QQuickItem *item,int depth,bool inStack)->void {
            if(!item || depth>24 || ++visited>2500)return;
            inStack|=item==stack;
            const bool page=item->inherits("QQuickPage") || qmlType(item,"BrowsingPage");
            if(depth<=4 || item==stack || page || item->inherits("QQuickStackView") || qmlType(item,"PageRow"))watch.insert(item);
            if(!item->isVisible() || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay"))return;
            if(inStack && page) {
                watchProperty(item,"background");
                clear(item,sceneRect(item,window));
                if((managed || d->unionDiagnostic>=3) && d->kind==QuickApplication::Discover && qmlType(item,"ApplicationPage"))
                    reportBanner(item);
            }
            if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickTextInput")
               || item->inherits("QQuickTextEdit") || item->inherits("QQuickImage")
               || item->inherits("QQuickPaintedItem") || controlKind(item)!=QuickRegion::Count)return;
            for(auto *child:item->childItems()) {
                if(child==itemProperty(item,"background"))continue;
                self(self,child,depth+1,inStack);
            }
        };
        findPages(findPages,window->contentItem(),0,false);
        if((managed || d->unionDiagnostic>=3) && d->kind==QuickApplication::SystemMonitor) {
            // Verified ksysguard QML: BaseTableView creates a plain
            // ScrollView background. BaseCellDelegate creates a
            // rectangle with an optional 0.3-opacity hover rectangle.
            // Leave selection and hover at native opacity; never
            // fade the delegate itself or change its color binding.
            int tableVisited=0;
            std::vector<QQuickItem *> tables;
            const auto scan=[&](auto &&self,QQuickItem *item,int depth,bool inTable)->void {
                if(!item || depth>((managed || d->unionDiagnostic>=4)?64:32) || ++tableVisited>((managed || d->unionDiagnostic>=4)?12000:4000) || !item->isVisible()
                   || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay"))return;
                const bool expanded=(managed || d->unionDiagnostic>=4);
                auto *tableView=itemProperty(item,"view");
                const bool table=qmlType(item,"BaseTableView") || (expanded && tableView
                    && item->property("columnWidths").isValid() && item->property("headerHeight").isValid()
                    && item->property("selection").isValid());
                inTable|=table;
                if(table && expanded) {
                    tables.push_back(item);
                    if(!state.diagnosticTableFound) {
                        state.diagnosticTableFound=true;
                        if(!managed)qInfo()<<"Abstract Union diagnostic: located table"<<item->metaObject()->className()
                               <<sceneRect(item,window);
                    }
                    // The face containing the table can itself have a
                    // direct neutral opaque backing. Only clear verified
                    // structural background properties, never content.
                    for(auto *owner=item->parentItem();owner;owner=owner->parentItem()) {
                        if(owner->inherits("QQuickPage"))break;
                        if(itemProperty(owner,"background") && (!managed || controlKind(owner)!=QuickRegion::Cards))clear(owner,sceneRect(owner,window));
                    }
                    // The view property is an explicit alias from the
                    // installed BaseTableView. Find its actual ScrollView.
                    for(auto *owner=tableView;owner && owner!=item;owner=owner->parentItem()) {
                        if(owner->inherits("QQuickScrollView") || qmlType(owner,"ScrollView")) {
                            clear(owner,sceneRect(owner,window),true);
                            watch.insert(owner);
                            break;
                        }
                    }
                }
                const bool customCell=qmlType(item,"BaseCellDelegate") || (expanded
                    && item->property("rowHovered").isValid() && item->property("selected").isValid()
                    && item->property("row").isValid() && itemProperty(item,"background"));
                if(customCell) {
                    if(expanded && !state.diagnosticTableCellFound) {
                        state.diagnosticTableCellFound=true;
                        if(!managed)qInfo()<<"Abstract Union diagnostic: located cell"<<item->metaObject()->className()
                               <<"background"<<(itemProperty(item,"background")?itemProperty(item,"background")->metaObject()->className():"none");
                    }
                    cellWatch.insert(item);
                    for(auto name:{"row","selected","rowHovered","background"})watchProperty(item,name);
                    auto *bg=itemProperty(item,"background");
                    if(!managed && expanded && bg && state.diagnosticCellDetails<3) {
                        ++state.diagnosticCellDetails;
                        if(!managed)qInfo()<<"Abstract Union diagnostic: cell properties"<<item->metaObject()->className()
                               <<"row"<<item->property("row")<<"selected"<<item->property("selected")
                               <<"hover"<<item->property("rowHovered")<<"background"<<bg->metaObject()->className()
                               <<"children"<<bg->childItems().size()<<"color"<<bg->property("color")
                               <<"geometry"<<bg->mapRectToItem(item,bg->boundingRect())<<item->boundingRect();
                    }
                    if(!bg || !bg->inherits("QQuickRectangle") || bg->property("radius").toReal()!=0.
                       || objectProperty(bg,"gradient"))return;
                    const auto ink=bg->property("color").value<QColor>();
                    if(!ink.isValid() || ink.alpha()!=255)return;
                    const auto children=bg->childItems();
                    // Accept only the known optional empty hover fill.
                    if(children.size()>1 || (!children.isEmpty() &&
                       (!children.constFirst()->inherits("QQuickRectangle") || !children.constFirst()->childItems().isEmpty()
                        || qAbs(children.constFirst()->opacity()-.3)>.001)))return;
                    const auto actual=bg->mapRectToItem(item,bg->boundingRect());
                    const auto expected=item->boundingRect();
                    if(expanded) {
                        if(qAbs(actual.x()-expected.x())>2 || qAbs(actual.y()-expected.y())>2
                           || qAbs(actual.width()-expected.width())>2 || qAbs(actual.height()-expected.height())>2)return;
                    } else if(actual.toAlignedRect()!=expected.toAlignedRect())return;
                    cellWatch.insert(bg);
                    bool validRow=false;
                    const int row=item->property("row").toInt(&validRow);
                    if(!validRow || row<0 || !item->property("selected").isValid()
                       || !item->property("rowHovered").isValid() || item->property("selected").toBool()
                       || item->property("rowHovered").toBool())return;
                    // Allow virtualized cells outside the clipped
                    // viewport so scrolling does not require polling.
                    const qreal fraction=managed?(row%2?relative(QuickRegion::Rows):0.):(row%2?.18:.08);
                    if(managed && !d->profile[size_t(QuickRegion::Rows)].translucent())return;
                    if(setBackgroundOpacity(state,bg,fraction)) {
                        keep.insert(bg);
                        if(state.diagnosticTableRowsReported<8) {
                            ++state.diagnosticTableRowsReported;
                            if(!managed)qInfo()<<"Abstract Union diagnostic: adjusted table cell background"<<item->metaObject()->className()
                                   <<"row"<<row<<"alpha"<<fraction;
                        }
                    }
                    return;
                }
                if(table || (inTable && (item->inherits("QQuickScrollView") || qmlType(item,"ScrollView")))) {
                    watch.insert(item);
                    watchProperty(item,"background");
                    if(!table)clear(item,sceneRect(item,window),true);
                }
                if(inTable && (item->inherits("QQuickTableView") || item->inherits("QQuickTreeView"))) {
                    watch.insert(item);
                    if(auto *content=itemProperty(item,"contentItem"))cellWatch.insert(content);
                }
                if(expanded) {
                    // Faces may be inside controls or custom items, so
                    // traverse their visual children too. Only watch
                    // loaders and structural nodes, not sensor values.
                    if(item->inherits("QQuickLoader")) {
                        cellWatch.insert(item);
                        watchProperty(item,"item");
                        watchProperty(item,"status");
                    }
                    if(item->inherits("QQuickTableView") || item->inherits("QQuickTreeView")) {
                        if(auto *content=itemProperty(item,"contentItem"))cellWatch.insert(content);
                    }
                } else if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickTextInput")
                   || item->inherits("QQuickTextEdit") || item->inherits("QQuickImage")
                   || item->inherits("QQuickPaintedItem"))return;
                for(auto *child:item->childItems()) {
                    if(child==itemProperty(item,"background"))continue;
                    self(self,child,depth+1,inTable);
                }
            };
            scan(scan,window->contentItem(),0,false);
            if((managed || d->unionDiagnostic>=5)) {
                std::erase_if(state.diagnosticChromeItems,[](const auto &entry){return entry.isNull();});
                // Only table chrome: the named ksysguard header and
                // its delegates, plus the toolbar belonging to the
                // same face. Use the background, never the control.
                const auto chrome=[&](QQuickItem *owner,QQuickItem *bg) {
                    if(!bg || !owner || !bg->isVisible() || (managed && !d->profile[size_t(QuickRegion::Toolbar)].translucent()))return;
                    if(managed && (keep.contains(bg) || tintKeep.contains(bg)))return;
                    if(managed && !d->automaticUnionCss.isEmpty() && unionBackground(bg))return;
                    // Hovering over a toolbar is not an interactive state
                    // of its background. Preserve hover only on individual
                    // controls/delegates, not the structural toolbar fill.
                    if(!toolbar(owner)
                       && (owner->property("pressed").toBool() || owner->property("hovered").toBool())) {
                        watchProperty(owner,"pressed");watchProperty(owner,"hovered");
                        return;
                    }
                    watchProperty(owner,"pressed");watchProperty(owner,"hovered");
                    watchProperty(owner,"background");
                    const bool plain=bg->inherits("QQuickRectangle") && !objectProperty(bg,"gradient");
                    const bool styled=qmlType(bg,"StyledRectangle") || desktopStyleBackground(bg);
                    if(!plain && !styled)return;
                    if(bg!=owner && !flatToolbarFill(owner,bg)) {
                        const auto r=bg->mapRectToItem(owner,bg->boundingRect());
                        const auto b=owner->boundingRect();
                        if(qAbs(r.x()-b.x())>2 || qAbs(r.y()-b.y())>2
                           || qAbs(r.width()-b.width())>2 || qAbs(r.height()-b.height())>2)return;
                    }
                    watch.insert(bg);
                    watch.insert(owner);
                    const bool first=std::none_of(state.suppressed.begin(),state.suppressed.end(),
                        [bg](const auto &entry){return entry.item==bg;})
                        && std::none_of(state.tinted.begin(),state.tinted.end(),
                        [bg](const auto &entry){return entry.item==bg;});
                    bool changed=false;
                    if(bg!=owner && bg->childItems().isEmpty()) {
                        if(setBackgroundOpacity(state,bg,managed?relative(QuickRegion::Toolbar):.15)) {keep.insert(bg);changed=true;}
                    } else if(plain) {
                        watchProperty(bg,"color");
                        if(tintBanner(state,bg,managed?relative(QuickRegion::Toolbar):.15)) {tintKeep.insert(bg);changed=true;}
                    }
                    if(!managed && first && changed && state.diagnosticChromeReported++<24)
                        if(!managed)qInfo()<<"Abstract Union diagnostic: adjusted table chrome"<<owner->metaObject()->className()
                               <<bg->metaObject()->className()<<sceneRect(bg,window);
                };
                for(auto *table:tables) {
                    const QRect bounds=sceneRect(table,window);
                    if(bounds.isEmpty())continue;
                    // The table's toolbar is a sibling in a ColumnLayout,
                    // not part of BaseTableView. An ancestor may have a
                    // large un-clipped height or width, so the bounded face
                    // search below can stop before it ever visits that
                    // sibling. Match the explicit adjacent toolbar first.
                    auto *branch=table;
                    for(auto *parent=table->parentItem();parent;branch=parent,parent=parent->parentItem()) {
                        for(auto *sibling:parent->childItems()) {
                            if(sibling==branch || !toolbar(sibling) || !sibling->isVisible())continue;
                            const auto r=sceneRect(sibling,window);
                            if(r.isEmpty() || r.height()<16 || r.height()>112
                               || qAbs(r.left()-bounds.left())>8 || qAbs(r.right()-bounds.right())>8
                               || qAbs(r.bottom()+1-bounds.top())>8)continue;
                            if(auto *bg=itemProperty(sibling,"background"))chrome(sibling,bg);
                        }
                        if(parent->inherits("QQuickPage"))break;
                    }
                    // Include the enclosing face, but not the page
                    // header or unrelated controls on the dashboard.
                    QQuickItem *face=table;
                    for(auto *parent=table->parentItem();parent;parent=parent->parentItem()) {
                        if(parent->inherits("QQuickPage"))break;
                        const auto r=sceneRect(parent,window);
                        if(r.width()>bounds.width()+40 || r.height()>bounds.height()+160)break;
                        face=parent;
                    }
                    int seen=0;
                    const auto visit=[&](auto &&self,QQuickItem *item,int depth,bool header)->void {
                        if(!item || !item->isVisible() || depth>32 || ++seen>4000
                           || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay"))return;
                        const auto r=sceneRect(item,window);
                        const bool headerOwner=qmlType(item,"TableViewHeader") || qmlType(item,"HeaderViewDelegate") || item->inherits("QQuickHeaderViewDelegate")
                            || item->inherits("QQuickHorizontalHeaderView") || item->inherits("QQuickVerticalHeaderView") || qmlType(item,"TableHeader")
                            || qmlType(item,"HorizontalHeaderViewDelegate") || qmlType(item,"VerticalHeaderViewDelegate")
                            || (header && (qmlType(item,"HeaderDelegate")
                                || (item->property("column").isValid() && itemProperty(item,"background"))));
                        const bool toolbarOwner=item->inherits("QQuickToolBar") || qmlType(item,"ToolBar")
                            || qmlType(item,"TableToolBar") || qmlType(item,"TableToolbar")
                            || qmlType(item,"ActionToolBar") || qmlType(item,"FaceHeader");
                        // The face toolbar immediately precedes the
                        // table. No buttons or arbitrary nearby cards.
                        const bool nearTop=!r.isEmpty() && r.height()>=16 && r.height()<=112
                            && r.top()>=bounds.top()-112 && r.top()<=bounds.top()+96
                            && r.left()>=bounds.left()-8 && r.right()<=bounds.right()+8;
                        if((headerOwner && nearTop) || (toolbarOwner && nearTop && r.width()>=bounds.width()*.7)) {
                            if(auto *bg=itemProperty(item,"background"))chrome(item,bg);
                            if(item->inherits("QQuickRectangle"))chrome(item,item);
                            // A named header may be an Item with a
                            // separate, full-size rectangle as its fill.
                            if(headerOwner || toolbarOwner)for(auto *child:item->childItems()) {
                                if(child!=itemProperty(item,"background") && child->inherits("QQuickRectangle")) {
                                    const auto ink=child->property("color").value<QColor>();
                                    if(neutral(ink) || std::any_of(state.suppressed.begin(),state.suppressed.end(),
                                        [child](const auto &entry){return entry.item==child;})
                                        || std::any_of(state.tinted.begin(),state.tinted.end(),
                                            [child](const auto &entry){return entry.item==child;}))chrome(item,child);
                                }
                            }
                        }
                        // Report unidentified nearby backgrounds for
                        // the next on-device check; do not modify them.
                        auto *candidate=itemProperty(item,"background");
                        if(!candidate && item->inherits("QQuickRectangle"))candidate=item;
                        if(!managed && candidate && nearTop && r.width()>=bounds.width()*.6
                           && !keep.contains(candidate) && !tintKeep.contains(candidate)
                           && state.diagnosticChromeItems.size()<24
                           && std::none_of(state.diagnosticChromeItems.begin(),state.diagnosticChromeItems.end(),
                               [candidate](const auto &entry){return entry==candidate;})) {
                            state.diagnosticChromeItems.push_back(QPointer<QQuickItem>(candidate));
                            if(!managed)qInfo()<<"Abstract Union diagnostic: remaining table chrome"<<item->metaObject()->className()
                                   <<candidate->metaObject()->className()<<r<<"color"<<candidate->property("color").value<QColor>();
                        }
                        if(qmlType(item,"BaseCellDelegate") || item->inherits("QQuickTextInput")
                           || item->inherits("QQuickTextEdit") || item->inherits("QQuickImage"))return;
                        if(item->inherits("QQuickAbstractButton") && !headerOwner)return;
                        for(auto *child:item->childItems())
                            if(child!=itemProperty(item,"background"))self(self,child,depth+1,header||headerOwner);
                    };
                    visit(visit,face,0,false);
                }
            }
        }
    };
    const auto windows=QGuiApplication::topLevelWindows();
    for(auto *candidate:windows) {
        auto *window=qobject_cast<QQuickWindow *>(candidate);
        if(!isApplicationWindow(window) || !window->isVisible() || !window->contentItem()
           || window->format().alphaBufferSize()<=0)continue;
        auto found=std::find_if(d->windows.begin(),d->windows.end(),[window](const auto &s){return s->window==window;});
        const bool existing=found!=d->windows.end();
        if(d->unionDiagnostic) {
            if(!existing) {
                auto state=std::make_unique<WindowState>();
                state->window=window;
                state->originalColor=window->color();
                state->connections.append(connect(window,&QQuickWindow::colorChanged,this,[this]{schedule();}));
                d->windows.push_back(std::move(state));
                found=std::prev(d->windows.end());
                qInfo()<<"Abstract Union diagnostic: window"<<window->metaObject()->className()
                       <<"alpha bits"<<window->format().alphaBufferSize()<<"original color"<<window->color();
                // Report geometry and painting properties only, never labels,
                // text fields, model data or arbitrary QObject properties.
                int visited=0,reported=0;
                const auto report=[&](const char *role,const QQuickItem *item) {
                    if(!item || reported>=100)return;
                    const QRect rect=sceneRect(item,window);
                    if(rect.isEmpty())return;
                    ++reported;
                    qInfo()<<"Abstract Union diagnostic:"<<role<<item->metaObject()->className()
                           <<rect<<"opacity"<<item->opacity()
                           <<"color"<<item->property("color").value<QColor>();
                };
                report("window background",itemProperty(window,"background"));
                for(auto name:{"globalDrawer","contextDrawer"}) {
                    auto *drawer=objectProperty(window,name);
                    if(drawer)qInfo()<<"Abstract Union diagnostic:"<<name<<drawer->metaObject()->className();
                    report(name,itemProperty(drawer,"background"));
                }
                const auto walk=[&](auto &&self,QQuickItem *item,int depth)->void {
                    if(!item || !item->isVisible() || depth>16 || ++visited>1200 || reported>=100)return;
                    auto *background=itemProperty(item,"background");
                    const auto rect=sceneRect(item,window);
                    if(rect.width()>=100 && rect.height()>=24) {
                        if(background) {
                            report("owner",item);
                            report("background",background);
                        } else if(item->property("color").value<QColor>().isValid())report("colored item",item);
                    }
                    if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickTextInput")
                       || item->inherits("QQuickTextEdit"))return;
                    for(auto *child:item->childItems())self(self,child,depth+1);
                };
                walk(walk,window->contentItem(),0);
            }
            auto &state=**found;
            if(d->unionDiagnostic>=2) {
                // Discover's BrowsingPage draws a full-size, opaque plain
                // QQuickRectangle even when Union's CSS is transparent.
                // Only clear direct structural backgrounds: never inspect
                // arbitrary content rectangles or Union::Quick::StyledRectangle.
                disconnectWatches(state);
                QSet<QQuickItem *> keep,watch,cellWatch,tintKeep;
                const auto palette=QApplication::palette();
                const auto neutral=[&](QColor ink) {
                    if(!ink.isValid() || ink.alpha()!=255)return false;
                    if(ink==state.originalColor)return true;
                    for(auto group:{QPalette::Active,QPalette::Inactive})
                        for(auto role:{QPalette::Window,QPalette::Base,QPalette::AlternateBase,QPalette::Button})
                            if(ink==palette.color(group,role))return true;
                    return false;
                };
                const auto watchProperty=[&](QObject *owner,const char *name) {
                    if(!owner)return;
                    const int index=owner->metaObject()->indexOfProperty(name);
                    if(index<0)return;
                    const auto property=owner->metaObject()->property(index);
                    if(property.hasNotifySignal())
                        state.connections.append(QObject::connect(owner,property.notifySignal(),this,
                            metaObject()->method(metaObject()->indexOfSlot("schedule()"))));
                };
                for(auto name:{"color","background","pageStack"})watchProperty(window,name);
                const auto clear=[&](QObject *owner,const QRect &bounds,bool knownTable=false) {
                    auto *background=itemProperty(owner,"background");
                    if(!background || !background->inherits("QQuickRectangle"))return;
                    watch.insert(background);
                    watchProperty(background,"color");
                    const auto ink=background->property("color").value<QColor>();
                    if(bounds.isEmpty() || sceneRect(background,window)!=bounds
                       || !isSimpleBackground(background)
                       || (!neutral(ink) && !(knownTable && ink.isValid() && ink.alpha()==255)))return;
                    const bool first=std::none_of(state.suppressed.begin(),state.suppressed.end(),
                        [background](const auto &entry){return entry.item==background;});
                    if(setBackgroundOpacity(state,background,0.)) {
                        keep.insert(background);
                        if(first)qInfo()<<"Abstract Union diagnostic: cleared direct neutral background"
                                        <<owner->metaObject()->className()<<background->metaObject()->className()<<bounds;
                    }
                };
                detailRules(state,window,false,keep,watch,cellWatch,tintKeep,watchProperty,clear,neutral);
                for(auto it=state.suppressed.begin();it!=state.suppressed.end();) {
                    if(!it->item || !keep.contains(it->item.data())) {
                        if(it->item && qFuzzyCompare(1.+it->item->opacity(),1.+it->applied))it->item->setOpacity(it->opacity);
                        it=state.suppressed.erase(it);
                    } else ++it;
                }
                for(auto it=state.tinted.begin();it!=state.tinted.end();) {
                    if(!it->item || !tintKeep.contains(it->item.data())) {
                        if(it->item && it->item->property("color").value<QColor>()==it->applied)
                            it->item->setProperty("color",QVariant::fromValue(it->original));
                        it=state.tinted.erase(it);
                    } else ++it;
                }
                // Update on navigation/geometry/background changes, never on
                // render frames. Restore rectangles when the page is replaced.
                for(auto *item:watch) {
                    const auto queued=[this]{schedule();};
                    state.connections.append(connect(item,&QQuickItem::childrenChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::visibleChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::widthChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::heightChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::xChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::yChanged,this,queued));
                    if(keep.contains(item))state.connections.append(connect(item,&QQuickItem::opacityChanged,this,queued));
                    state.connections.append(connect(item,&QObject::destroyed,this,queued));
                }
                // Cell re-use/selection updates only, not every scroll-frame
                // geometry change or sensor value update.
                for(auto *item:cellWatch)if(!watch.contains(item)) {
                    const auto queued=[this]{schedule();};
                    state.connections.append(connect(item,&QQuickItem::childrenChanged,this,queued));
                    state.connections.append(connect(item,&QQuickItem::visibleChanged,this,queued));
                    if(keep.contains(item))state.connections.append(connect(item,&QQuickItem::opacityChanged,this,queued));
                    state.connections.append(connect(item,&QObject::destroyed,this,queued));
                }
            }
            if(window->color().alpha()!=0)state.originalColor=window->color();
            if(window->color()!=Qt::transparent)window->setColor(Qt::transparent);
            state.colored=true;
            const QRegion blur(QRect(QPoint(),window->size()));
            // Deliberately request full client blur for this diagnostic. The
            // final implementation will retain per-region blur settings.
            if(compositorSupportsAlpha() && window->handle() && (blur!=state.blur || !state.blurApplied)) {
                KWindowEffects::enableBlurBehind(window,!blur.isEmpty(),blur);
                state.blur=blur;state.blurApplied=true;
            }
            continue;
        }
        auto *rootBackground=itemProperty(window,"background");
        // Never take over an already translucent or custom-rendered window.
        // A missing background is normal for ApplicationWindow.
        const bool opaqueRoot=rootBackground && (unionBackground(rootBackground) || rootBackground->property("color").value<QColor>().alpha()==255)
            && qFuzzyCompare(rootBackground->opacity(),1.)
            && sceneRect(rootBackground,window).contains(QRect(QPoint(),window->size()));
        if((rootBackground && (!isSimpleBackground(rootBackground) || desktopStyleBackground(rootBackground)))
           || (!existing && window->color().alpha()!=255 && !opaqueRoot)) {
            if(existing){restore(**found,compositorSupportsAlpha());d->windows.erase(found);}
            continue;
        }
        // Only use our palettes with our style, not application-specific
        // colors. Re-read the current palette on native mode switches.
        QPalette palette=QApplication::palette();
        const auto *scheme=Palette::match(palette);
        if(!scheme) {
            if(existing){restore(**found,compositorSupportsAlpha());d->windows.erase(found);}
            continue;
        }
        const auto desiredMode=scheme->mode;
        if(desiredMode!=d->mode) {
            d->mode=desiredMode;
            d->profile=readQuickValues(d->mode)[size_t(d->kind)];
        }
        if(!quickEnabled(d->profile)) {
            if(existing){restore(**found,compositorSupportsAlpha());d->windows.erase(found);}
            continue;
        }
        Palette::applyInactive(palette,*scheme);
        const auto group=window->isActive()?QPalette::Active:QPalette::Inactive;
        // Preserve deliberately colored or already translucent rectangles.
        // Our backgrounds are neutral across both activation states.
        const auto standardColor=[&](const QQuickItem *background) {
            if(!background || desktopStyleBackground(background) || unionBackground(background))return true;
            const auto ink=background->property("color").value<QColor>();
            if(!ink.isValid() || ink.alpha()!=255)return false;
            for(auto cg:{QPalette::Active,QPalette::Inactive})
                for(auto role:{QPalette::Window,QPalette::Base,QPalette::AlternateBase,QPalette::Button}) {
                    const auto color=palette.color(cg,role);
                    if(qAbs(color.red()-ink.red())<=12 && qAbs(color.green()-ink.green())<=12
                       && qAbs(color.blue()-ink.blue())<=12)return true;
                }
            return false;
        };
        if(!standardColor(rootBackground)) {
            if(existing){restore(**found,compositorSupportsAlpha());d->windows.erase(found);}
            continue;
        }
        if(!existing) {
            auto state=std::make_unique<WindowState>();
            state->window=window;
            state->originalColor=window->color();
            state->backdrop=new Backdrop(window->contentItem());
            d->windows.push_back(std::move(state));
            found=std::prev(d->windows.end());
        }
        auto &state=**found;
        disconnectWatches(state);
        if(window->color().alpha()==255)state.originalColor=window->color();
        const auto watchProperty=[&](QObject *object,const char *name) {
            if(!object)return;
            const int index=object->metaObject()->indexOfProperty(name);
            if(index<0)return;
            const auto property=object->metaObject()->property(index);
            if(property.hasNotifySignal())
                state.connections.append(QObject::connect(object,property.notifySignal(),this,
                    metaObject()->method(metaObject()->indexOfSlot("schedule()"))));
        };
        for(auto name:{"color","active","background","pageStack","globalDrawer","contextDrawer"})
            watchProperty(window,name);
        // Keep suppressed backgrounds at zero across layout updates; no
        // restore/repaint cycle while a window is dragging or traversing pages.
        QSet<QQuickItem *> keep;
        QSet<QQuickItem *> watch;
        std::vector<Surface> pages, bars, navigation, controls;
        int visited=0;
        auto *root=window->contentItem();
        auto *stack=itemProperty(window,"pageStack");
        auto walk=[&](auto &&self,QQuickItem *item,int depth,bool inStack)->void {
            if(!item || item==state.backdrop || depth>32 || ++visited>2500)return;
            if(item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit")) {
                if(controlKind(item)==QuickRegion::Count)return;
            }
            inStack|=item==stack;
            if(depth<=4 || item==stack || item->inherits("QQuickPage") || toolbar(item)
               || item->inherits("QQuickFlickable") || controlKind(item)!=QuickRegion::Count)watch.insert(item);
            // Hidden pages can become visible later; modal popup chrome is
            // not part of the window backing (drawers are handled separately).
            if(!item->isVisible() || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay"))return;
            const auto kind=controlKind(item);
            if(kind!=QuickRegion::Count) {
                watchProperty(item,"background");
                if(kind==QuickRegion::Rows) {
                    for(auto prop:{"hovered","highlighted","checked","down"})watchProperty(item,prop);
                    if(item->property("hovered").toBool() || item->property("highlighted").toBool()
                       || item->property("checked").toBool() || item->property("down").toBool())return;
                }
                if(auto *background=itemProperty(item,"background"))controls.push_back({item,background,kind});
                // Nested card content may contain an input, but do not traverse
                // row/delegate content, charts, canvases or text editors.
                if(kind!=QuickRegion::Cards)return;
            }
            if(toolbar(item)) {
                watchProperty(item,"background");
                bars.push_back({item,itemProperty(item,"background"),QuickRegion::Toolbar});
                if(auto *content=itemProperty(item,"contentItem"))self(self,content,depth+1,false);
                return;
            }
            if(inStack && (item->inherits("QQuickPage") || item->inherits("QQuickStackView")
                           || item->inherits("QQuickScrollView") || qmlType(item,"PageRow"))) {
                for(auto name:{"background","header","footer"})watchProperty(item,name);
                pages.push_back({item,itemProperty(item,"background"),QuickRegion::Page});
                for(auto name:{"header","footer"})
                    if(auto *header=itemProperty(item,name))self(self,header,depth+1,false);
                if(auto *content=itemProperty(item,"contentItem"))self(self,content,depth+1,true);
                else for(auto *child:item->childItems())if(child!=itemProperty(item,"background"))self(self,child,depth+1,true);
                return;
            }
            if(item->inherits("QQuickAbstractButton") || item->inherits("QQuickImage")
               || item->inherits("QQuickPaintedItem"))return;
            // Do not scan offscreen delegates. The view/container is watched
            // for creation/destruction; only currently visible backgrounds are altered.
            for(auto *child:item->childItems()) {
                if(child==itemProperty(item,"background"))continue;
                if(child->width()>0 && child->height()>0 && sceneRect(child,window).isEmpty())continue;
                self(self,child,depth+1,inStack);
            }
        };
        walk(walk,root,0,false);
        for(auto name:{"globalDrawer","contextDrawer"}) {
            auto *drawer=objectProperty(window,name);
            if(!drawer)continue;
            for(auto prop:{"background","visible","modal"})watchProperty(drawer,prop);
            if(!drawer->property("visible").toBool())continue;
            auto *background=itemProperty(drawer,"background");
            auto *content=itemProperty(drawer,"contentItem");
            const auto drawerBounds=sceneRect(background?background:content,window);
            const auto pageBounds=sceneRect(stack,window);
            // A persistent rail may be represented as a popup by Kirigami.
            // Admit it only when docked alongside (not over) the page;
            // this also handles modal flags used by adaptive drawer layouts.
            const bool docked=!drawerBounds.isEmpty() && !pageBounds.isEmpty()
                && drawerBounds.height()>=window->height()*.65
                && (drawerBounds.left()<=2 || drawerBounds.right()>=window->width()-3)
                && drawerBounds.intersected(pageBounds).width()<=2;
            if(drawer->property("modal").toBool() && !docked)continue;
            if(background)navigation.push_back({background,background,QuickRegion::Navigation});
            if(content)walk(walk,content,0,false);
        }
        QuickLayers layers;
        const QRect bounds(QPoint(),window->size());
        const auto add=[&](QRect rect,QuickRegion region,bool usable) {
            if(rect.isEmpty())return;
            const auto v=d->profile[size_t(region)];
            const QColor color=region==QuickRegion::Toolbar?scheme->header(window->isActive())
                :palette.color(group,QPalette::Window);
            layers.push_back({rect,color,usable && v.translucent()?v.opacity:100,
                              usable && v.translucent() && v.blur});
        };
        const auto useBackground=[&](QQuickItem *background) {
            if(!background)return true;
            watch.insert(background);
            if(!isSimpleBackground(background) || !standardColor(background))return false;
            if(!setBackgroundOpacity(state,background,0.))return false;
            keep.insert(background);
            return true;
        };
        if(!useBackground(rootBackground)) {
            restore(state,compositorSupportsAlpha());
            d->windows.erase(found);
            continue;
        }
        add(bounds,QuickRegion::Window,true);
        QSet<QQuickItem *> cellWatch,tintKeep;
        const auto addSurface=[&](const Surface &surface) {
            auto *geometry=surface.background?surface.background:surface.owner;
            const auto rect=sceneRect(geometry,window);
            if(rect.isEmpty())return;
            watch.insert(geometry);
            // Opaque/custom surface backgrounds remain owned by the app.
            const auto &value=d->profile[size_t(surface.region)];
            bool usable=value.translucent() && useBackground(surface.background);
            if(!usable && value.translucent() && surface.region==QuickRegion::Toolbar
               && flatToolbarFill(surface.owner,surface.background)) {
                auto *bg=surface.background;
                const bool ownTint=std::any_of(state.tinted.begin(),state.tinted.end(),[bg](const auto &entry){
                    return entry.item==bg && bg->property("color").value<QColor>()==entry.applied;
                });
                const auto ink=bg->property("color").value<QColor>();
                const bool neutralInk=ink.isValid() && ink.alpha()==255
                    && std::max({ink.red(),ink.green(),ink.blue()})-
                       std::min({ink.red(),ink.green(),ink.blue()})<=16;
                if((standardColor(bg)||neutralInk||ownTint) && tintBanner(state,bg,0.)) {
                    // The native fill is replaced by the corresponding
                    // backdrop layer. Its separator is a separate child
                    // and retains its exact opacity and color.
                    tintKeep.insert(bg);watchProperty(bg,"color");usable=true;
                }
            }
            // An unrecognized toolbar background owns its own fill. Never
            // manufacture an opaque layer beneath it: the shared table-face
            // pass or Union CSS may already make that very fill translucent.
            if(!usable && value.translucent() && surface.background
               && surface.region==QuickRegion::Toolbar)return;
            if(!usable && value.translucent() && !d->automaticUnionCss.isEmpty()
               && unionBackground(surface.background) && surface.region==QuickRegion::Navigation)return;
            add(rect,surface.region,usable);
        };
        for(const auto &page:pages)addSurface(page);
        for(const auto &drawer:navigation)addSurface(drawer);
        for(const auto &bar:bars)addSurface(bar);
        for(const auto &control:controls) {
            auto *bg=control.background;
            const auto v=d->profile[size_t(control.region)];
            const bool previouslyTinted=std::any_of(state.tinted.begin(),state.tinted.end(),[bg](const auto &entry){
                return entry.item==bg && bg->property("color").value<QColor>()==entry.applied;
            });
            if(!v.translucent() || !neutralControlBackground(bg) || (!standardColor(bg) && !previouslyTinted))continue;
            // Union CSS paints the card fill separately from its outline
            // and hover/pressed states; suppressing the entire item loses
            // all of those, particularly when card and page alpha match.
            if(!d->automaticUnionCss.isEmpty() && unionBackground(bg)
               && (control.region==QuickRegion::Cards ||
                   (control.region==QuickRegion::Inputs
                    && (control.owner->inherits("QQuickTextField") || control.owner->inherits("QQuickTextArea")
                        || qmlType(control.owner,"SearchField")))))continue;
            const auto rect=sceneRect(bg,window);
            if(rect.isEmpty())continue;
            // A rounded/shadowed control retains its own shape. Compute
            // SourceOver alpha relative to its structural backing, rather
            // than applying the target opacity a second time.
            int backing=100;
            for(auto it=layers.rbegin();it!=layers.rend();++it) {
                if(!it->rect.intersects(rect))continue;
                if(it->rect.contains(rect))backing=it->opacity;
                break;
            }
            if(backing>=100)continue;
            const qreal fraction=quickOverlayOpacity(backing,v.opacity);
            if(control.region==QuickRegion::Cards && bg->inherits("QQuickRectangle")) {
                if(tintBanner(state,bg,fraction)) {
                    tintKeep.insert(bg);watch.insert(bg);watchProperty(bg,"color");
                }
                continue;
            }
            if(setBackgroundOpacity(state,bg,fraction)) {
                keep.insert(bg);
                watch.insert(bg);
            }
        }
        if(d->kind==QuickApplication::Discover || d->kind==QuickApplication::SystemMonitor) {
            const auto neutral=[&](const QColor &ink) {
                if(!ink.isValid() || ink.alpha()!=255)return false;
                for(auto cg:{QPalette::Active,QPalette::Inactive})
                    for(auto role:{QPalette::Window,QPalette::Base,QPalette::AlternateBase,QPalette::Button})
                        if(ink==palette.color(cg,role))return true;
                return false;
            };
            const auto clear=[&](QObject *owner,const QRect &bounds,bool knownTable=false) {
                if(!d->profile[size_t(QuickRegion::Page)].translucent())return;
                auto *bg=itemProperty(owner,"background");
                if(!bg || bounds.isEmpty() || sceneRect(bg,window)!=bounds || !isSimpleBackground(bg))return;
                if(!standardColor(bg) && !(knownTable && bg->inherits("QQuickRectangle")
                    && neutral(bg->property("color").value<QColor>())))return;
                if(setBackgroundOpacity(state,bg,0.)) {keep.insert(bg);watch.insert(bg);watchProperty(bg,"color");}
            };
            detailRules(state,window,true,keep,watch,cellWatch,tintKeep,watchProperty,clear,neutral);
        }
        for(auto it=state.tinted.begin();it!=state.tinted.end();) {
            if(!it->item || !tintKeep.contains(it->item.data())) {
                if(it->item && it->item->property("color").value<QColor>()==it->applied)
                    it->item->setProperty("color",QVariant::fromValue(it->original));
                it=state.tinted.erase(it);
            } else ++it;
        }
        for(auto *item:cellWatch)if(!watch.contains(item)) {
            const auto queued=[this]{schedule();};
            state.connections.append(connect(item,&QQuickItem::childrenChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::visibleChanged,this,queued));
            if(keep.contains(item))state.connections.append(connect(item,&QQuickItem::opacityChanged,this,queued));
            state.connections.append(connect(item,&QObject::destroyed,this,queued));
        }
        for(auto it=state.suppressed.begin();it!=state.suppressed.end();) {
            if(!it->item || !keep.contains(it->item.data())) {
                if(it->item && qFuzzyCompare(1.+it->item->opacity(),1.+it->applied))it->item->setOpacity(it->opacity);
                it=state.suppressed.erase(it);
            } else ++it;
        }
        if(state.backdrop) {
            state.backdrop->setWidth(bounds.width());
            state.backdrop->setHeight(bounds.height());
            state.backdrop->setLayers(layers);
        }
        if(window->color()!=Qt::transparent)window->setColor(Qt::transparent);
        state.colored=true;
        const auto blur=quickBlurRegion(layers);
        if(compositorSupportsAlpha() && window->handle() && (blur!=state.blur || !state.blurApplied)) {
            KWindowEffects::enableBlurBehind(window,!blur.isEmpty(),blur);
            state.blur=blur;state.blurApplied=true;
        }
        // Watch only structural nodes, not list/grid delegates or chart data.
        for(auto *item:watch) {
            auto queued=[this]{schedule();};
            state.connections.append(connect(item,&QQuickItem::xChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::yChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::widthChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::heightChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::visibleChanged,this,queued));
            state.connections.append(connect(item,&QQuickItem::childrenChanged,this,queued));
            if(keep.contains(item)) {
                state.connections.append(connect(item,&QQuickItem::opacityChanged,this,queued));
                watchProperty(item,"color");
            }
            state.connections.append(connect(item,&QObject::destroyed,this,queued));
        }
    }
    d->refreshing=false;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "widgetglass.h"
#include "abstractstyle.h"
#include <QCommonStyle>
#include <QDebug>
#include <QStyleOption>
#include <QApplication>
#include <QCheckBox>
#include <QDockWidget>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsWidget>
#include <QImage>
#include <QListView>
#include <QLineEdit>
#include <QComboBox>
#include <QSettings>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QScrollBar>
#include "../common/scrollbarpaint.h"
#include "../common/adaptivebutton.h"
#include <QTemporaryDir>
#include <QToolBar>

class KItemListContainer : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};

class KUrlNavigator : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};

namespace Search {
class Bar : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
}
class FilterBar : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
namespace SelectionMode {
class TopBar : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
class BottomBar : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
}
namespace {
int fail(int code, const char *description)
{
    qCritical().noquote() << "abstract-dolphin-smoke:" << code << description;
    return code;
}
}

int main(int argc, char **argv)
{
    QTemporaryDir config;
    if (!config.isValid()) return fail(1, "Could not create temporary configuration directory");
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    QApplication app(argc, argv);
    using namespace Abstract;
    auto values = readDolphinValues();
    for (const auto &v : values)
        if (v.translucent() || !v.blur) return fail(2, "Unexpected default regional transparency settings");
    values[size_t(DolphinSurface::Files)] = {true, false, 60};
    if (!writeDolphinValues(values) || readDolphinValues() != values) return fail(3, "Regional transparency settings round trip failed");
    // An existing 0.3.6 config has no keys for the new independent bars.
    {
        QSettings prefs(dolphinConfigPath(),QSettings::IniFormat);
        for(auto kind:{DolphinSurface::SearchBar,DolphinSurface::FilterBar,DolphinSurface::SelectionBar})
            prefs.remove(profilePrefix(currentProfileMode())+QString::fromLatin1(dolphinKeys[size_t(kind)]));
        prefs.sync();
        const auto migrated=readDolphinValues();
        for(auto kind:{DolphinSurface::SearchBar,DolphinSurface::FilterBar,DolphinSurface::SelectionBar})
            if(migrated[size_t(kind)]!=values[size_t(DolphinSurface::Files)])
                return fail(30,"New region failed to inherit existing Files preferences");
        auto independent=migrated;
        independent[size_t(DolphinSurface::FilterBar)]={false,true,75};
        independent[size_t(DolphinSurface::SearchBar)]={true,true,45};
        if(!writeDolphinValues(independent) || readDolphinValues()!=independent)
            return fail(31,"New region cannot override inherited settings");
    }
    QMainWindow main;
    main.setObjectName("Dolphin#1");
    auto *toolbar = main.addToolBar("Toolbar");
    auto *dock = new QDockWidget("Places", &main);
    dock->setObjectName("placesDock");
    auto *places = new QListView;
    dock->setWidget(places);
    main.addDockWidget(Qt::LeftDockWidgetArea, dock);
    auto *container = new KItemListContainer(&main);
    main.setCentralWidget(container);
    auto *graphics = new QGraphicsView(container);
    QTabBar tabs(container);
    KUrlNavigator navigator(toolbar);
    QMenu menu(&main);
    Search::Bar search(container);
    FilterBar filter(container);
    SelectionMode::TopBar selectionTop(container);
    SelectionMode::BottomBar selectionBottom(container);
    QLineEdit searchEdit(&search);
    QComboBox filterCombo(&filter);
    QWidget popupChild(&menu);
    if(WidgetGlass::surface(&search)!=DolphinSurface::SearchBar
       || WidgetGlass::surface(&filter)!=DolphinSurface::FilterBar
       || WidgetGlass::surface(&selectionTop)!=DolphinSurface::SelectionBar
       || WidgetGlass::surface(&selectionBottom)!=DolphinSurface::SelectionBar
       || WidgetGlass::surface(&searchEdit)!=DolphinSurface::None
       || WidgetGlass::controlRegion(&searchEdit)!=&search
       || WidgetGlass::controlRegion(&filterCombo)!=&filter
       || WidgetGlass::controlRegion(&popupChild)!=&menu
       || WidgetGlass::controlRegion(&navigator)!=&navigator)
        return fail(32,"Independent bar root or nested control classification incorrect");
    if (WidgetGlass::surface(toolbar) != DolphinSurface::ToolBar
        || WidgetGlass::surface(main.menuBar()) != DolphinSurface::MenuBar
        || WidgetGlass::surface(main.statusBar()) != DolphinSurface::StatusBar
        || WidgetGlass::surface(places->viewport()) != DolphinSurface::Sidebar
        || WidgetGlass::surface(graphics->viewport()) != DolphinSurface::Files
        || WidgetGlass::surface(&tabs) != DolphinSurface::Tabs
        || WidgetGlass::surface(&navigator) != DolphinSurface::AddressBar
        || WidgetGlass::surface(&menu) != DolphinSurface::Popup) return fail(4, "Dolphin surface classification failed");
    QMainWindow other;
    if (WidgetGlass::surface(other.addToolBar("Other")) != DolphinSurface::None) return fail(5, "Non-Dolphin window incorrectly classified");
    QImage backing(20, 20, QImage::Format_ARGB32_Premultiplied);
    backing.fill(Qt::white);
    {
        QPainter p(&backing);
        WidgetGlass::sourceFill(&p, QRect(0,0,10,20), QColor("#353535"), 60);
        WidgetGlass::sourceFill(&p, QRect(0,0,10,20), QColor("#353535"), 60);
    }
    // Source composition must replace, not accumulate, alpha over an opaque
    // parent and across repeated paints. Unselected regions remain opaque.
    if (backing.pixelColor(5,5).alpha() != 153 || backing.pixelColor(15,5).alpha() != 255) return fail(6, "Source fill did not replace alpha");
    // A real Places viewport can publish a transparent background brush.
    // File view and selected tab must use the parent Window color instead.
    QPalette palette = main.palette();
    palette.setColor(QPalette::Active, QPalette::Window, QColor("#252525"));
    palette.setColor(QPalette::Inactive, QPalette::Window, QColor("#454545"));
    palette.setColor(QPalette::Active, QPalette::Base, QColor("#1c1c1c"));
    palette.setColor(QPalette::Inactive, QPalette::Base, QColor("#3c3c3c"));
    palette.setColor(QPalette::Active, QPalette::WindowText, QColor("#ededed"));
    palette.setColor(QPalette::Inactive, QPalette::WindowText, QColor("#b8b8b8"));
    main.setPalette(palette);
    auto placesPalette=places->viewport()->palette();
    placesPalette.setColor(places->viewport()->backgroundRole(),Qt::transparent);
    places->viewport()->setPalette(placesPalette);
    const auto pane=WidgetGlass::paneColor(places->viewport());
    const auto expected=palette.color(main.isActiveWindow()?QPalette::Active:QPalette::Inactive,QPalette::Window);
    if(pane!=expected || WidgetGlass::paneColor(graphics->viewport())!=pane
       || WidgetGlass::paneColor(&tabs)!=pane
       || WidgetGlass::dividerColor(&main).lightness()>=pane.lightness()) return fail(7, "Pane color or darker separator invariant failed");
    // Adaptive tint must retain the translucent backing, even on hover.
    const auto normal=WidgetGlass::adaptiveButtonTint(palette,true,QStyle::State_Enabled);
    const auto hover=WidgetGlass::adaptiveButtonTint(palette,true,QStyle::State_Enabled|QStyle::State_MouseOver);
    const auto pressed=WidgetGlass::adaptiveButtonTint(palette,true,QStyle::State_Enabled|QStyle::State_Sunken);
    const auto checked=WidgetGlass::adaptiveButtonTint(palette,true,QStyle::State_Enabled|QStyle::State_On);
    const auto disabled=WidgetGlass::adaptiveButtonTint(palette,true,QStyle::State_None);
    if(!(disabled.alpha()<normal.alpha() && normal.alpha()<hover.alpha()
         && hover.alpha()<pressed.alpha() && pressed.alpha()<checked.alpha()
         && checked.alpha()<80)) return fail(8, "Adaptive tint state ordering or maximum alpha failed");
    backing.fill(Qt::transparent);
    {
        QPainter p(&backing);
        WidgetGlass::sourceFill(&p,backing.rect(),QColor("#353535"),65);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.fillRect(QRect(0,0,10,20),normal);
    }
    if(backing.pixelColor(5,5).alpha()<=backing.pixelColor(15,5).alpha()
       || backing.pixelColor(5,5).alpha()>=190) return fail(9, "Adaptive tint did not retain translucent backing");

    // Exercise the real style painting paths with an offscreen image.
    Style style(new QCommonStyle);
    QImage tabImage(100,30,QImage::Format_ARGB32_Premultiplied);
    tabImage.fill(Qt::transparent);
    QStyleOptionTab tabOption;
    tabOption.initFrom(&tabs);
    tabOption.rect=tabImage.rect();
    tabOption.shape=QTabBar::RoundedNorth;
    tabOption.state|=QStyle::State_Selected;
    {
        QPainter p(&tabImage);
        style.drawControl(QStyle::CE_TabBarTabShape,&tabOption,&p,&tabs);
    }
    // QImage stores 8 bits per channel; QColor can retain 16-bit channel
    // precision internally. Compare exact rendered 8-bit RGBA values.
    if(tabImage.pixelColor(50,15).rgba()!=pane.rgba()) {
        qCritical() << "Selected tab: actual" << tabImage.pixelColor(50,15).name(QColor::HexArgb)
                    << "expected" << pane.name(QColor::HexArgb);
        return fail(10, "Selected tab did not match pane color");
    }
    if(style.pixelMetric(QStyle::PM_DockWidgetSeparatorExtent,nullptr,&main)!=1) return fail(11, "Dock separator extent is not one logical pixel");
    QImage divider(20,30,QImage::Format_ARGB32_Premultiplied);
    divider.fill(pane);
    QStyleOption sep;
    sep.initFrom(&main);
    sep.rect=QRect(8,0,1,30);
    {
        QPainter p(&divider);
        style.drawPrimitive(QStyle::PE_IndicatorDockWidgetResizeHandle,&sep,&p,&main);
    }
    const auto expectedDivider=WidgetGlass::dividerColor(&main);
    // QColor::darker() can retain fractional 8-bit channel values. Direct
    // QColor equality compares more precision than this image can represent.
    if(divider.pixelColor(8,15).rgba()!=expectedDivider.rgba()
       || divider.pixelColor(7,15).rgba()!=pane.rgba()
       || divider.pixelColor(9,15).rgba()!=pane.rgba()) {
        qCritical() << "Dock separator: actual" << divider.pixelColor(8,15).name(QColor::HexArgb)
                    << "expected" << expectedDivider.name(QColor::HexArgb)
                    << "neighbors" << divider.pixelColor(7,15).name(QColor::HexArgb)
                    << divider.pixelColor(9,15).name(QColor::HexArgb)
                    << "expected neighbors" << pane.name(QColor::HexArgb);
        return fail(12, "Dock separator color or one-pixel extent did not match");
    }
    // The full pane-facing tab edge must match the pane, not the dock
    // separator or the slightly darker strip, including outside selection.
    QStyleOptionTabBarBase base;
    base.initFrom(&tabs);
    base.rect=QRect(0,0,100,4);
    base.selectedTabRect=QRect(20,0,40,4);
    base.shape=QTabBar::RoundedNorth;
    QImage seam(100,4,QImage::Format_ARGB32_Premultiplied);
    seam.fill(Qt::transparent);
    {
        QPainter p(&seam);
        style.drawPrimitive(QStyle::PE_FrameTabBarBase,&base,&p,&tabs);
    }
    for(int x=0;x<seam.width();++x)
        if(seam.pixelColor(x,3).rgba()!=pane.rgba())
            return fail(13,"Dolphin tab-to-pane edge is not seamless");
    if(seam.pixelColor(5,1).rgba()!=WidgetGlass::tabStripColor(&tabs).rgba()
       || seam.pixelColor(40,1).rgba()!=pane.rgba())
        return fail(14,"Tab strip contrast or selected pane color changed");
    const auto oldDivider=pane.darker(pane.lightness()<128?145:120);
    if(expectedDivider.lightness()<=oldDivider.lightness()
       || expectedDivider.lightness()>=pane.lightness())
        return fail(15,"Sidebar divider contrast was not reduced");
    // Check layout geometry, not just the tab base primitive: Breeze's
    // document-mode contents margin is outside that painted area.
    QTabWidget tabWidget(container);
    tabWidget.setDocumentMode(true);
    QStyleOptionTabWidgetFrame widgetOption;
    widgetOption.initFrom(&tabWidget);
    widgetOption.rect=QRect(0,0,320,240);
    widgetOption.tabBarSize=QSize(320,30);
    widgetOption.shape=QTabBar::RoundedNorth;
    widgetOption.lineWidth=0;
    const QRect bar=style.subElementRect(QStyle::SE_TabWidgetTabBar,&widgetOption,&tabWidget);
    const QRect contents=style.subElementRect(QStyle::SE_TabWidgetTabContents,&widgetOption,&tabWidget);
    const QRect paneRect=style.subElementRect(QStyle::SE_TabWidgetTabPane,&widgetOption,&tabWidget);
    if(bar.isEmpty() || contents.top()!=bar.bottom()+1 || contents!=paneRect
       || contents.width()!=widgetOption.rect.width())
        return fail(16,"Dolphin tab widget retains a margin at the pane edge");
    if(WidgetGlass::blendDividerOpacity(50,50)!=50
       || WidgetGlass::blendDividerOpacity(100,50)!=75
       || WidgetGlass::blendDividerOpacity(100,100)!=100)
        return fail(17,"Divider opacity does not follow its adjacent panes");
    QImage glassDivider(3,3,QImage::Format_ARGB32_Premultiplied);
    glassDivider.fill(pane);
    {
        QPainter p(&glassDivider);
        WidgetGlass::sourceFill(&p,QRect(1,0,1,3),expectedDivider,WidgetGlass::blendDividerOpacity(50,50));
    }
    if(glassDivider.pixelColor(1,1).alpha()!=128 || glassDivider.pixelColor(0,1).alpha()!=255)
        return fail(18,"Glass divider has incorrect alpha or width");
    // The titlebar and toolbar share the same tint function; its output
    // must not flatten a translucent titlebar even after hover.
    const auto titleTint=adaptiveTint(QColor("#ededed"),true,false,false,true);
    if(titleTint.alpha()!=hover.alpha())return fail(19,"Title and toolbar tint differ");
    // Qt allocates separate scrollbar gutters outside the viewport. Both
    // orientations and their containers must belong to the same glass pane.
    for(auto *bar:{places->verticalScrollBar(),places->horizontalScrollBar()})
        if(WidgetGlass::surface(bar)!=DolphinSurface::Sidebar
           || WidgetGlass::surface(bar->parentWidget())!=DolphinSurface::Sidebar)
            return fail(20,"Sidebar scrollbar or gutter not enrolled");
    for(auto *bar:{graphics->verticalScrollBar(),graphics->horizontalScrollBar()})
        if(WidgetGlass::surface(bar)!=DolphinSurface::Files
           || WidgetGlass::surface(bar->parentWidget())!=DolphinSurface::Files)
            return fail(21,"File scrollbar or gutter not enrolled");
    // Real style complex control must fill the entire track in the pane
    // color, without an extra inset or rounded track box.
    QStyleOptionSlider scroll;
    auto *fileScrollBar=graphics->verticalScrollBar();
    scroll.initFrom(fileScrollBar);scroll.rect=QRect(0,0,12,120);
    scroll.orientation=Qt::Vertical;scroll.minimum=0;scroll.maximum=100;
    scroll.pageStep=30;scroll.sliderPosition=50;scroll.sliderValue=50;
    scroll.subControls=QStyle::SC_All;scroll.state|=QStyle::State_Enabled;
    QImage scrollImage(12,120,QImage::Format_ARGB32_Premultiplied);
    scrollImage.fill(Qt::transparent);
    {
        QPainter p(&scrollImage);
        style.drawComplexControl(QStyle::CC_ScrollBar,&scroll,&p,fileScrollBar);
    }
    if(scrollImage.pixelColor(6,5).rgba()!=pane.rgba()
       || scrollImage.pixelColor(0,5).rgba()!=pane.rgba()
       || scrollImage.pixelColor(6,60).rgba()==pane.rgba())
        return fail(22,"Scrollbar has a separate track tint or no visible thumb");
    // A non-Dolphin view must use its viewport color, not Abstract's Window
    // palette: the same flat scrollbar treatment applies globally.
    QListView plain(&other);
    auto plainPalette=plain.viewport()->palette();
    plainPalette.setColor(plain.viewport()->backgroundRole(),QColor("#303840"));
    plain.viewport()->setPalette(plainPalette);
    scroll.initFrom(plain.verticalScrollBar());scroll.rect=scrollImage.rect();
    scroll.orientation=Qt::Vertical;scroll.minimum=0;scroll.maximum=100;
    scroll.pageStep=30;scroll.sliderPosition=50;scroll.sliderValue=50;
    scroll.subControls=QStyle::SC_All;scroll.state|=QStyle::State_Enabled;
    scrollImage.fill(Qt::transparent);
    {
        QPainter p(&scrollImage);
        style.drawComplexControl(QStyle::CC_ScrollBar,&scroll,&p,plain.verticalScrollBar());
    }
    if(scrollImage.pixelColor(0,5).rgba()!=QColor("#303840").rgba()
       || scrollImage.pixelColor(6,5).rgba()!=QColor("#303840").rgba())
        return fail(23,"Ordinary app scrollbar does not match the viewport");
    // Shared paint routine: both the track and thumb remain translucent, and
    // repeated painting replaces track alpha rather than accumulating it.
    int lastAlpha=0;
    for(int state=0;state<3;++state) {
        QImage img(12,120,QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter p(&img);
        for(int pass=0;pass<2;++pass)
            paintScrollbar(&p,img.rect(),QRect(2,40,8,40),pane,QColor("#ededed"),50,true,state==1,state==2);
        p.end();
        const int thumbAlpha=img.pixelColor(6,60).alpha();
        if(img.pixelColor(0,5).alpha()!=128 || img.pixelColor(6,5).alpha()!=128
           || thumbAlpha<=128 || thumbAlpha>=255 || thumbAlpha<=lastAlpha)
            return fail(24,"Glass scrollbar opacity or hover/drag feedback incorrect");
        lastAlpha=thumbAlpha;
    }
    // Old Dolphin versions read the scene item palette; newer versions
    // read the graphics view palette. The same low-alpha AlternateBase must
    // be available through both paths and restore cleanly.
    QGraphicsScene detailScene;
    graphics->setScene(&detailScene);
    auto *detailItem=new QGraphicsWidget;
    detailScene.addItem(detailItem);
    const auto originalViewAlternate=graphics->palette().color(QPalette::Active,QPalette::AlternateBase);
    const auto originalSceneAlternate=detailScene.palette().color(QPalette::Active,QPalette::AlternateBase);
    const auto originalDetailText=graphics->palette().color(QPalette::Active,QPalette::Text);
    const auto originalHighlight=graphics->palette().color(QPalette::Active,QPalette::Highlight);
    const auto originalHighlightedText=graphics->palette().color(QPalette::Active,QPalette::HighlightedText);
    const auto sceneHighlight=detailScene.palette().color(QPalette::Active,QPalette::Highlight);
    WidgetGlass::setDetailRowPalette(graphics,50);
    const auto alternate=graphics->palette().color(QPalette::Active,QPalette::AlternateBase);
    if(alternate.alpha()<1 || alternate.alpha()>16
       || detailScene.palette().color(QPalette::Active,QPalette::AlternateBase).rgba()!=alternate.rgba()
       || detailItem->palette().color(QPalette::Active,QPalette::AlternateBase).rgba()!=alternate.rgba())
        return fail(25,"Detail row overlay was not propagated to view and scene");
    if(graphics->palette().color(QPalette::Active,QPalette::Text).rgba()!=originalDetailText.rgba())
        return fail(26,"Detail row palette unexpectedly changed text");
    if(!WidgetGlass::hasGlassItemPalette(graphics->palette())
       || !WidgetGlass::hasGlassItemPalette(detailScene.palette())
       || graphics->palette().color(QPalette::Active,QPalette::HighlightedText).rgba()!=originalDetailText.rgba())
        return fail(33,"Selection palette not propagated or selected text unreadable");
    // All item states stay translucent; active/inactive tints use the
    // appropriate foreground / accent, never a fixed grey rectangle.
    for(bool active:{false,true}) {
        const auto group=active?QPalette::Active:QPalette::Inactive;
        const auto normal=WidgetGlass::itemTint(palette,active,QStyle::State_Enabled);
        const auto hover=WidgetGlass::itemTint(palette,active,QStyle::State_Enabled|QStyle::State_MouseOver);
        const auto selected=WidgetGlass::itemTint(palette,active,QStyle::State_Enabled|QStyle::State_Selected);
        const auto both=WidgetGlass::itemTint(palette,active,QStyle::State_Enabled|QStyle::State_Selected|QStyle::State_MouseOver);
        auto expectedInk=palette.color(group,QPalette::WindowText);
        expectedInk.setAlpha(hover.alpha());
        if(normal.alpha()!=0 || hover.rgba()!=expectedInk.rgba()
           || !(hover.alpha()<selected.alpha() && selected.alpha()<both.alpha() && both.alpha()<128))
            return fail(34,"Adaptive hover/selection color or alpha incorrect");
        QImage selection(60,20,QImage::Format_ARGB32_Premultiplied);
        {
            QPainter p(&selection);
            WidgetGlass::sourceFill(&p,selection.rect(),pane,50);
            p.fillRect(QRect(0,0,20,20),hover);
            p.fillRect(QRect(20,0,20,20),selected);
        }
        if(!(selection.pixelColor(40,10).alpha()==128
             && selection.pixelColor(0,10).alpha()>128
             && selection.pixelColor(0,10).alpha()<selection.pixelColor(20,10).alpha()
             && selection.pixelColor(20,10).alpha()<190))
            return fail(35,"Selection or hover covers the glass");
    }
    QImage rowImage(100,30,QImage::Format_ARGB32_Premultiplied);
    rowImage.fill(Qt::transparent);
    {
        QPainter p(&rowImage);
        WidgetGlass::sourceFill(&p,rowImage.rect(),pane,50);
        p.fillRect(QRect(0,0,50,30),alternate);
    }
    if(rowImage.pixelColor(75,15).alpha()!=128 || rowImage.pixelColor(25,15).alpha()<=128
       || rowImage.pixelColor(25,15).alpha()>145)
        return fail(27,"Alternate detail row obscures the glass background");
    WidgetGlass::setDetailRowPalette(graphics,75,80);
    if(qAbs(graphics->palette().color(QPalette::Active,QPalette::AlternateBase).alphaF()-.20)>0.01)
        return fail(38,"Independent alternate row target did not compensate backing opacity");
    WidgetGlass::setDetailRowPalette(graphics,100);
    if(graphics->palette().color(QPalette::Active,QPalette::AlternateBase).rgba()!=originalViewAlternate.rgba()
       || detailScene.palette().color(QPalette::Active,QPalette::AlternateBase).rgba()!=originalSceneAlternate.rgba())
        return fail(28,"Detail row palette did not restore");
    if(WidgetGlass::hasGlassItemPalette(graphics->palette())
       || graphics->palette().color(QPalette::Active,QPalette::Highlight).rgba()!=originalHighlight.rgba()
       || graphics->palette().color(QPalette::Active,QPalette::HighlightedText).rgba()!=originalHighlightedText.rgba()
       || detailScene.palette().color(QPalette::Active,QPalette::Highlight).rgba()!=sceneHighlight.rgba())
        return fail(36,"Glass selection palette did not restore");
    // Normal and empty padding sections must use identical glass alpha and
    // color. Hover only changes the neutral tint, not the opacity.
    QImage headerImage(100,20,QImage::Format_ARGB32_Premultiplied);
    headerImage.fill(Qt::white);
    {
        QPainter p(&headerImage);
        const auto ink=QColor("#ededed");
        WidgetGlass::paintDetailHeader(&p,QRect(0,0,20,20),pane,ink,50,QStyle::State_None);
        WidgetGlass::paintDetailHeader(&p,QRect(20,0,40,20),pane,ink,50,QStyle::State_Enabled);
        WidgetGlass::paintDetailHeader(&p,QRect(60,0,40,20),pane,ink,50,QStyle::State_MouseOver);
    }
    if(headerImage.pixelColor(10,10).rgba()!=headerImage.pixelColor(40,10).rgba()
       || headerImage.pixelColor(40,10).alpha()!=128 || headerImage.pixelColor(80,10).alpha()!=128
       || headerImage.pixelColor(40,19).alpha()!=128 || headerImage.pixelColor(80,10).rgba()==headerImage.pixelColor(40,10).rgba())
        return fail(29,"Detail header or padding has incorrect glass tint or alpha");
    // Qt allocates a masked child widget when the separator extent is 1.
    // Test the actual Qt dock layout and ensure blur covers its painted
    // pixel, but not the larger hit geometry extending into the panes.
    app.setApplicationName(QStringLiteral("dolphin"));
    DolphinValues dividerValues{};
    dividerValues[size_t(DolphinSurface::Sidebar)]={true,true,50};
    dividerValues[size_t(DolphinSurface::Files)]={true,true,70};
    if(!writeDolphinValues(dividerValues))return fail(37,"Cannot configure divider glass test");
    WidgetGlass dividerGlass(nullptr, []{return true;});
    dividerGlass.start(&app);
    {
        QMainWindow dockWindow;
        dockWindow.setObjectName("Dolphin#divider-test");
        dockWindow.setStyle(&style);
        dockWindow.setPalette(palette);
        auto *side=new QDockWidget("Places",&dockWindow);
        side->setObjectName("placesDock");
        side->setWidget(new QListView);
        dockWindow.addDockWidget(Qt::LeftDockWidgetArea,side);
        dockWindow.setCentralWidget(new KItemListContainer(&dockWindow));
        dockWindow.resize(600,400);
        dockWindow.show();
        app.processEvents();
        const auto handles=dockWindow.findChildren<QWidget *>(QStringLiteral("qt_qmainwindow_extended_splitter"));
        QWidget *handle=nullptr;
        for(auto *candidate:handles)
            if(candidate->isVisibleTo(&dockWindow) && !WidgetGlass::dockSeparatorMask(candidate).isEmpty()) {
                handle=candidate;break;
            }
        if(!handle)return fail(38,"Qt did not create its masked dock separator");
        const auto mask=WidgetGlass::dockSeparatorMask(handle);
        const auto line=mask.boundingRect();
        if(line.width()!=1 || handle->width()<=1
           || dividerGlass.dividerOpacity(handle)!=60)
            return fail(39,"Unexpected masked line width, hit area or blended opacity");
        const auto windowMask=mask.translated(handle->mapTo(&dockWindow,QPoint()));
        if(!windowMask.subtracted(dividerGlass.blurRegion(&dockWindow)).isEmpty())
            return fail(40,"The actual divider pixel is missing from the blur region");
        QImage dividerPaint(handle->size(),QImage::Format_ARGB32_Premultiplied);
        dividerPaint.fill(Qt::transparent);
        {
            QPainter p(&dividerPaint);
            WidgetGlass::paintDockSeparator(&p,mask,WidgetGlass::dividerColor(handle),60);
            WidgetGlass::paintDockSeparator(&p,mask,WidgetGlass::dividerColor(handle),60);
        }
        for(int y=0;y<dividerPaint.height();++y)
            for(int x=0;x<dividerPaint.width();++x)
                if(dividerPaint.pixelColor(x,y).alpha()!=(mask.contains(QPoint(x,y))?153:0))
                    return fail(41,"Mask paint leaves a clear gap or paints the invisible hit area");
        dockWindow.resize(700,470);
        app.processEvents();
        const auto movedMask=WidgetGlass::dockSeparatorMask(handle).translated(handle->mapTo(&dockWindow,QPoint()));
        if(movedMask.isEmpty() || !movedMask.subtracted(dividerGlass.blurRegion(&dockWindow)).isEmpty())
            return fail(42,"Divider blur does not follow dock geometry after resizing");
    }
    dividerGlass.stop(&app);
    if(!WidgetGlass::dividerWantsBlur({true,true,50},{true,false,70})
       || WidgetGlass::dividerWantsBlur({true,false,50},{true,false,70})
       || WidgetGlass::dividerWantsBlur({false,true,50},{true,true,100}))
        return fail(43,"Divider blur doesn't respect adjacent surface options");
    return 0;
}

#include "dolphinsmoke.moc"

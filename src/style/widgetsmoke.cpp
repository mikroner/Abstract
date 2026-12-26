// SPDX-License-Identifier: GPL-3.0-or-later
#include "widgetglass.h"
#include "abstractstyle.h"
#include "quickglass.h"
#include <QApplication>
#include <QCommonStyle>
#include <QDebug>
#include <QDockWidget>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyleOption>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QHeaderView>

namespace Konsole {
class IncrementalSearchBar : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
class TerminalDisplay : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
}
namespace {
int fail(int code,const char *detail)
{
    qCritical().noquote()<<"abstract-widgets-smoke:"<<code<<detail;
    return code;
}
}
int main(int argc,char **argv)
{
    using namespace Abstract;
    QTemporaryDir config;
    if(!config.isValid())return fail(1,"Could not create temporary config");
    qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
    QApplication app(argc,argv);
    if(widgetApplication("org.kde.konsole")!=WidgetApplication::Konsole
       || widgetApplication("Kate")!=WidgetApplication::Standard
       || widgetApplication("dolphin")!=WidgetApplication::Dolphin
       || widgetApplication("systemsettings")!=WidgetApplication::Unsupported
       || widgetApplication("plasma-systemmonitor")!=WidgetApplication::Unsupported
       || widgetApplication("discover")!=WidgetApplication::Unsupported)
        return fail(2,"Application scope is incorrect");
    if(ownsClientBlur(WidgetApplication::Konsole)
       || !ownsClientBlur(WidgetApplication::Dolphin)
       || !ownsClientBlur(WidgetApplication::Standard))
        return fail(3,"Native Konsole blur must not be overwritten");

    auto values=readWidgetValues();
    if(values!=widgetDefaults(currentProfileMode()))return fail(4,"New regions must be opaque by default");
    {
        app.setApplicationName("ark");
        WidgetGlass glass(nullptr,[](){return true;});
        glass.start(&app);
        QMainWindow untouched;
        untouched.ensurePolished();
        if(untouched.testAttribute(Qt::WA_TranslucentBackground) || glass.opacity(untouched.menuBar())!=100)
            return fail(19,"Opaque defaults should not select a native alpha surface");
        glass.stop(&app);
    }
    const auto menu=size_t(DolphinSurface::MenuBar),tool=size_t(DolphinSurface::ToolBar),
               tabs=size_t(DolphinSurface::Tabs),side=size_t(DolphinSurface::Sidebar),
               popup=size_t(DolphinSurface::Popup),search=size_t(DolphinSurface::SearchBar);
    values.global[menu]={true,true,55};
    values.global[tabs]={true,true,60};
    values.global[side]={true,false,65};
    values.global[popup]={true,true,50};
    values.konsole[tool]={true,false,48};
    values.konsole[search]={true,false,58};
    values.konsole[popup]={true,true,70};
    if(!writeWidgetValues(values) || readWidgetValues()!=values
       || readWidgetValues().effective(WidgetApplication::Konsole)[menu]!=values.global[menu])
        return fail(5,"Global values or inherited settings did not round trip");
    // Confirm explicit Dolphin settings are independent.
    auto dolphin=readDolphinValues();
    dolphin[size_t(DolphinSurface::Files)]={true,true,42};
    if(!writeDolphinValues(dolphin) || readDolphinValues()!=dolphin
       || readWidgetValues()!=values)
        return fail(6,"Dolphin configuration collided with global widgets config");
    values.overrideKonsole=true;
    if(!writeWidgetValues(values) || readWidgetValues().effective(WidgetApplication::Konsole)!=values.konsole
       || readWidgetValues().effective(WidgetApplication::Standard)!=values.global)
        return fail(7,"Konsole override is not isolated from global values");

    // Force alpha availability offscreen, but never call native blur effects
    // on the offscreen platform. The factory default still uses KWindowSystem.
    const auto alpha=[](){return true;};
    {
        app.setApplicationName("discover");
        WidgetGlass glass(nullptr,alpha);
        glass.start(&app);
        QMainWindow unsupported;
        unsupported.ensurePolished();
        if(unsupported.testAttribute(Qt::WA_TranslucentBackground)
           || WidgetGlass::surface(unsupported.menuBar())!=DolphinSurface::None
           || glass.opacity(unsupported.menuBar())!=100)
            return fail(8,"Unsupported application was enrolled");
        glass.stop(&app);
    }
    {
        app.setApplicationName("kate");
        QMainWindow existingAlpha;
        existingAlpha.setAttribute(Qt::WA_TranslucentBackground);
        existingAlpha.setAttribute(Qt::WA_NoSystemBackground,false);
        WidgetGlass glass(nullptr,alpha);
        glass.start(&app);
        existingAlpha.ensurePolished();
        if(glass.opacity(existingAlpha.menuBar())!=100)
            return fail(9,"Existing native alpha owner was unexpectedly enrolled");

        QMainWindow main;
        auto *bar=main.menuBar();
        auto *toolbar=main.addToolBar("Toolbar");
        auto *view=new QTextEdit(&main);
        main.setCentralWidget(view);
        auto *dock=new QDockWidget("Standard dock",&main);
        auto *list=new QListView(dock);
        dock->setWidget(list);
        main.addDockWidget(Qt::LeftDockWidgetArea,dock);
        auto *tab=new QTabBar(&main);
        tab->addTab("One");
        auto *dockButton=new QToolButton(list->viewport());
        QMenu context(&main);
        QMenu unrelated;
        main.ensurePolished();
        context.ensurePolished();
        unrelated.ensurePolished();
        if(!main.testAttribute(Qt::WA_TranslucentBackground)
           || glass.opacity(bar)!=55 || glass.opacity(toolbar)!=100
           || glass.opacity(tab)!=60
           || WidgetGlass::surface(list->viewport())!=DolphinSurface::Sidebar
           || glass.opacity(list->viewport())!=65
           || glass.controlOpacity(dockButton)!=65
           || WidgetGlass::surface(view->viewport())!=DolphinSurface::None
           || glass.controlOpacity(view)!=100
           || glass.opacity(&context)!=50
           || glass.opacity(&unrelated)!=100)
            return fail(10,"Shared region classification or actual opacity incorrect");
        QImage img(20,20,QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        {
            QPainter p(&img);
            if(!glass.fill(&p,img.rect(),QColor("#313131"),bar))
                return fail(11,"Shared glass paint path did not run");
        }
        if(img.pixelColor(10,10).alpha()!=qRound(.55*255.))
            return fail(12,"Shared glass paint did not replace backing alpha");
        const bool mapped=main.testAttribute(Qt::WA_WState_Created);
        glass.stop(&app);
        if(glass.opacity(bar)!=100 || (!mapped && main.testAttribute(Qt::WA_TranslucentBackground))
           || !existingAlpha.testAttribute(Qt::WA_TranslucentBackground))
            return fail(13,"Shared region did not restore or altered native owner");
    }
    {
        app.setApplicationName("konsole");
        QMainWindow main;
        main.setAttribute(Qt::WA_TranslucentBackground);
        main.setAttribute(Qt::WA_NoSystemBackground,false);
        auto *container=new QWidget(&main);
        main.setCentralWidget(container);
        Konsole::TerminalDisplay terminal(container);
        QScrollBar scroll(&terminal);
        Konsole::IncrementalSearchBar find(&terminal);
        QLineEdit edit(&find);
        auto *toolbar=main.addToolBar("Toolbar");
        QToolButton action(toolbar);
        auto *bar=main.menuBar();
        QMenu context(&main);
        // Use the real style painting implementation, not just the isolated
        // engine, to verify that toolbar and field alpha remain non-opaque.
        Style style(new QCommonStyle,alpha);
        style.polish(&app);
        main.show();
        app.processEvents();
        context.ensurePolished();
        if(WidgetGlass::surface(&find)!=DolphinSurface::SearchBar
           || WidgetGlass::controlRegion(&edit)!=&find
           || WidgetGlass::surface(&terminal)!=DolphinSurface::None
           || WidgetGlass::controlRegion(&scroll)!=nullptr
           || main.testAttribute(Qt::WA_NoSystemBackground))
            return fail(14,"Konsole terminal ownership or search isolation incorrect");
        QImage image(100,30,QImage::Format_ARGB32_Premultiplied);
        QStyleOption option;
        const auto paint=[&](QStyle::PrimitiveElement element,QWidget *w) {
            image.fill(Qt::white);
            option.initFrom(w);option.rect=image.rect();
            option.state|=QStyle::State_Enabled;
            QPainter p(&image);
            style.drawPrimitive(element,&option,&p,w);
        };
        paint(QStyle::PE_PanelToolBar,toolbar);
        if(image.pixelColor(50,15).alpha()!=qRound(.48*255.))
            return fail(15,"Konsole toolbar did not use independent alpha");
        paint(QStyle::PE_PanelMenuBar,bar);
        if(image.pixelColor(50,15).alpha()!=255)
            return fail(16,"Konsole menu should remain independently opaque");
        // Adaptive nested control draws over a translucent backing.
        image.fill(Qt::transparent);
        option.initFrom(&action);option.rect=image.rect();option.state|=QStyle::State_Enabled;
        {
            QPainter p(&image);
            WidgetGlass::sourceFill(&p,image.rect(),QColor("#313131"),48);
            style.drawPrimitive(QStyle::PE_PanelButtonTool,&option,&p,&action);
        }
        if(image.pixelColor(50,15).alpha()<=qRound(.48*255.)
           || image.pixelColor(50,15).alpha()>=160)
            return fail(17,"Konsole control was not adaptively tinted");
        style.unpolish(&app);
        if(!main.testAttribute(Qt::WA_TranslucentBackground)
           || main.testAttribute(Qt::WA_NoSystemBackground))
            return fail(18,"Konsole native alpha attributes were changed by style cleanup");
    }
    {
        app.setApplicationName("systemsettings");
        QMainWindow main;
        main.setAttribute(Qt::WA_TranslucentBackground);
        QTreeWidget tree(&main);
        tree.setColumnCount(2);
        tree.setProperty(settingsNativeAlphaProperty,12);
        tree.viewport()->setProperty(settingsNativeAlphaProperty,12);
        tree.header()->setProperty(settingsNativeAlphaProperty,15);
        Style style(new QCommonStyle,alpha);
        QImage image(100,30,QImage::Format_ARGB32_Premultiplied);
        QStyleOptionHeader header;
        header.initFrom(tree.header());header.rect=image.rect();
        header.state|=QStyle::State_Enabled;
        image.fill(Qt::white);
        {
            QPainter p(&image);
            style.drawControl(QStyle::CE_HeaderSection,&header,&p,tree.header());
        }
        if(image.pixelColor(50,15).alpha()!=qRound(.15*255.))
            return fail(20,"Native table header alpha");
        QStyleOptionViewItem item;
        item.initFrom(&tree);item.rect=image.rect();
        item.state=QStyle::State_Enabled|QStyle::State_Active;
        item.backgroundBrush=QBrush(item.palette.color(QPalette::Active,QPalette::Base));
        image.fill(Qt::transparent);
        {
            QPainter p(&image);
            style.drawPrimitive(QStyle::PE_PanelItemViewItem,&item,&p,&tree);
        }
        if(qAbs(image.pixelColor(50,15).alpha()-qRound(.10*255.))>1)
            return fail(21,"Native neutral row background alpha");
        item.backgroundBrush=QBrush(QColor(Qt::red));
        image.fill(Qt::transparent);
        {
            QPainter p(&image);
            style.drawPrimitive(QStyle::PE_PanelItemViewItem,&item,&p,&tree);
        }
        if(image.pixelColor(50,15)!=QColor(Qt::red))
            return fail(22,"Native custom item color must remain opaque");
        QTabWidget tabs(&main);
        tabs.setProperty(settingsNativeAlphaProperty,12);
        QStyleOptionTabWidgetFrame pane;
        pane.initFrom(&tabs);pane.rect=image.rect();
        image.fill(Qt::white);
        {
            QPainter p(&image);
            style.drawPrimitive(QStyle::PE_FrameTabWidget,&pane,&p,&tabs);
        }
        if(image.pixelColor(50,15).alpha()!=qRound(.12*255.))
            return fail(23,"Native tab pane frame must replace opaque backing alpha");
        // An explicitly configured zero is not the absence of a native
        // opacity setting. Background painting must clear the backing.
        tree.header()->setProperty(settingsNativeAlphaProperty,0);
        image.fill(Qt::white);
        {
            QPainter p(&image);
            style.drawControl(QStyle::CE_HeaderSection,&header,&p,tree.header());
        }
        if(image.pixelColor(50,15).alpha()!=0)
            return fail(24,"Fully transparent native header alpha");
        QSpinBox spin(&main);
        spin.setProperty(settingsNativeAlphaProperty,30);
        QStyleOptionSpinBox box;
        box.initFrom(&spin);box.rect=image.rect();
        box.frame=true;
        box.subControls=QStyle::SC_SpinBoxFrame|QStyle::SC_SpinBoxUp|QStyle::SC_SpinBoxDown;
        box.stepEnabled=QAbstractSpinBox::StepUpEnabled|QAbstractSpinBox::StepDownEnabled;
        box.buttonSymbols=QAbstractSpinBox::UpDownArrows;
        image.fill(Qt::transparent);
        {
            QPainter p(&image);
            style.drawComplexControl(QStyle::CC_SpinBox,&box,&p,&spin);
        }
        if(image.pixelColor(20,15).alpha()==0 || image.pixelColor(20,15).alpha()==255)
            return fail(25,"Native spin box must use a translucent field fill");
    }
    return 0;
}
#include "widgetsmoke.moc"

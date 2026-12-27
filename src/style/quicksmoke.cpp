// SPDX-License-Identifier: GPL-3.0-or-later
#include "quicksmoketitle.h"
#include "quickglass.h"
#include "palettefixture.h"
#include "../common/abstractpalette.h"
#include "unionglasscss.h"
#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QQuickWidget>
#include <QMainWindow>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTreeWidget>
#include <QHeaderView>
#include <QTextEdit>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QThread>
#include <memory>
#include <cstdio>

namespace {
int fail(int code,const char *message)
{
    // RPM build environments can suppress Qt logging. Keep failures visible.
    std::fprintf(stderr,"abstract-quick-smoke[%d]: %s\n",code,message);
    return code;
}
QQuickItem *item(QObject *owner,const char *key)
{
    return qobject_cast<QQuickItem *>(owner->property(key).value<QObject *>());
}
void settle()
{
    QElapsedTimer timer;timer.start();
    while(timer.elapsed()<250){QCoreApplication::processEvents();QThread::msleep(5);}
}
}
int main(int argc,char **argv)
{
    using namespace Abstract;
    const QByteArray argument=argc>1?QByteArray(argv[1]):QByteArray();
    if(argument=="--union-css") {
        QuickProfile profile{};
        for(auto &value:profile)value={true,true,30};
        profile[size_t(QuickRegion::Toolbar)].opacity=50;
        const QString original=QStringLiteral(R"CSS(
/* Test a comment with { and ; } and a quoted selector. */
card {
    background-color: var(--card-background-color);
    border: 1px solid var(--card-border-color);
    &:hovered { background-color: var(--card-hover-color); }
}
toolbar {
    background-color: var(--window-active-background-color);
    .inactive & { background-color: var(--window-inactive-background-color); }
    & > separator { background-color: var(--line); }
}
overlaydrawer {
    background-color: var(--view-background-color);
    &.modal { background-color: var(--window-background-color); }
    &[colorset="window"] { background-color: var(--window-background-color); }
}
headerview { & > headerviewdelegate { background-color: var(--base); } }
headerviewdelegate { background-color: mix(var(--base), var(--foreground), 0.1); }
scrollbar {
    & > handle {
        background-color: var(--bar-active-background-color);
        &:pressed { background-color: var(--bar-pressed-background-color); }
    }
}
inlinemessage { background-color: var(--warning); }
)CSS");
        const auto modified=UnionGlassCss::rewrite(original,profile);
        for(const auto &line:{
            "modify-color(var(--card-background-color) set-alpha 0.0000)",
            "modify-color(var(--window-active-background-color) set-alpha 0.2857)",
            "modify-color(var(--window-inactive-background-color) set-alpha 0.2857)",
            "modify-color(var(--view-background-color) set-alpha 0.0000)",
            "modify-color(mix(var(--base), var(--foreground), 0.1) set-alpha 0.2857)",
            "modify-color(var(--base) set-alpha 0.2857)",
            "overlaydrawer.modal[colorset=\"window\"] { background-color: var(--window-background-color); }",
            "modify-color(var(--bar-active-background-color) set-alpha 0.3000)",
            "border: 1px solid var(--card-border-color)",
            "background-color: var(--card-hover-color)",
            "background-color: var(--line)",
            "background-color: var(--window-background-color)",
            "background-color: var(--bar-pressed-background-color)",
            "background-color: var(--warning)"})
            if(!modified.contains(QString::fromLatin1(line)))return fail(72,line);
        auto disabled=profile;
        for(auto &v:disabled)v.enabled=false;
        if(UnionGlassCss::rewrite(original,disabled)!=original)return fail(73,"Disabled profile changed CSS");
        const QString controls=QStringLiteral(R"CSS(
button, combobox { background-color: var(--button); &:disabled { background-color: var(--disabled); }
    &:hovered { background-color: var(--hover); } }
spinbox { background-color: var(--spin); &.negative { background-color: var(--error); } }
frame, textfield, textarea { &[shape="panel"] { background-color: var(--panel); } }
searchfield { background-color: var(--search); }
textfield:active-focus { background-color: var(--focus); border: 1px solid var(--focus-border); }
button, toolbutton { &:checked { background-color: var(--on); } }
checkbox:checked { background-color: var(--check); }
popup.combobox { background-color: var(--popup); }
)CSS");
        const auto settings=UnionGlassCss::rewrite(controls,profile,QuickApplication::SystemSettings);
        for(const auto &line:{
            "modify-color(var(--button) set-alpha 0.0000)",
            "modify-color(var(--disabled) set-alpha 0.0000)",
            "modify-color(var(--spin) set-alpha 0.0000)",
            "textfield, textarea { &[shape=\"panel\"] { background-color: modify-color(var(--panel) set-alpha 0.0000);",
            "frame, textfield, textarea { &[shape=\"panel\"] { background-color: var(--panel);",
            "modify-color(var(--search) set-alpha 0.0000)",
            "background-color: var(--hover)",
            "background-color: var(--error)",
            "popup.combobox { background-color: var(--popup); }"})
            if(!settings.contains(QString::fromLatin1(line)))return fail(80,line);
        for(auto kind:{QuickApplication::Discover,QuickApplication::SystemMonitor,QuickApplication::SystemSettings}) {
            if(UnionGlassCss::rewrite(controls,disabled,kind)!=controls)
                return fail(81,"Disabled profile changed CSS");
            const auto styled=UnionGlassCss::rewrite(controls,profile,kind);
            if(!styled.contains("modify-color(var(--search) set-alpha 0.0000)") ||
               !styled.contains("modify-color(var(--focus) set-alpha 0.0000)") ||
               !styled.contains("toolbutton { &:checked { background-color: modify-color(var(--on) set-alpha 0.3500);") ||
               !styled.contains("border: 1px solid var(--focus-border)") ||
               !styled.contains("checkbox:checked { background-color: var(--check); }"))
                return fail(84,"Shared search/checked tool-button rule must preserve native state indicators");
            if(kind!=QuickApplication::SystemSettings &&
               (styled.contains("modify-color(var(--button)") || styled.contains("modify-color(var(--spin)")))
                return fail(82,"Shared text-field rule must not restyle ordinary buttons");
        }
        const QString indicators=QStringLiteral(R"CSS(
checkbox, checkdelegate, menuitem, radiobutton, radiodelegate {
    & > indicator { background-color: var(--unchecked); border: 1px solid var(--outline); }
    &:checked > indicator { background-color: var(--checked); background-image: url("checkmark.svg") mask var(--ink); }
    &:disabled { & > indicator { background-color: var(--disabled-indicator); } }
}
slider, rangeslider, dial {
    background-color: var(--track);
    & > handle { background-color: var(--handle); }
    & > fill { background-color: var(--fill); }
    & > tickmark { background-color: var(--tick); }
}
switch, switchdelegate { & > indicator { background-color: var(--switch-track);
    & > handle { background-color: var(--switch-grip); } } }
checkbox.changed { indicator { background-color: var(--changed-background); } }
)CSS");
        for(auto kind:{QuickApplication::Discover,QuickApplication::SystemMonitor,QuickApplication::SystemSettings}) {
            const auto styled=UnionGlassCss::rewrite(indicators,profile,kind);
            for(const auto &line:{
                "checkbox, radiobutton { & > indicator { background-color: modify-color(var(--unchecked) set-alpha 0.0000);",
                "checkbox, radiobutton { &:checked > indicator { background-color: modify-color(var(--checked) set-alpha 0.3500);",
                "checkbox, radiobutton { &:disabled { & > indicator { background-color: modify-color(var(--disabled-indicator) set-alpha 0.0000);",
                "slider, rangeslider { background-color: modify-color(var(--track) set-alpha 0.0000);",
                "slider, rangeslider { & > handle { background-color: modify-color(var(--handle) set-alpha 0.3500);",
                "switch { & > indicator { & > handle { background-color: modify-color(var(--switch-grip) set-alpha 0.3500);",
                "background-image: url(\"checkmark.svg\") mask var(--ink)",
                "border: 1px solid var(--outline)",
                "background-color: var(--fill)",
                "background-color: var(--tick)",
                "checkbox.changed { indicator { background-color: var(--changed-background); } }"})
                if(!styled.contains(QString::fromLatin1(line)))return fail(87,line);
            if(styled.contains("modify-color(var(--fill)") || styled.contains("modify-color(var(--tick)")
               || styled.contains("modify-color(var(--changed-background)")
               || UnionGlassCss::rewrite(indicators,disabled,kind)!=indicators)
                return fail(88,"Control fills must preserve native marks, state colors and disabled profiles");
        }
        // Exercise the actual on-disk style builder and cache, including
        // images and metadata, using an isolated data location.
        QTemporaryDir directory;
        if(!directory.isValid())return fail(74,"Union CSS test data directory");
        qputenv("XDG_DATA_HOME",directory.path().toUtf8());
        qputenv("XDG_DATA_DIRS",directory.path().toUtf8());
        QApplication app(argc,argv);
        QDir origin(directory.path()+"/union/styles/breeze");
        if(!origin.mkpath("contents/css") || !origin.mkpath("contents/images"))return fail(75,"Style fixture directories");
        const auto write=[&](const QString &file,const QByteArray &data) {
            QFile f(origin.filePath(file));
            return f.open(QIODevice::WriteOnly) && f.write(data)==data.size();
        };
        if(!write("metadata.json",R"JSON({"KPlugin":{"Name":"Breeze","Id":"breeze"}})JSON") ||
           !write("contents/css/style.css",original.toUtf8()) ||
           !write("contents/images/asset.txt","unmodified asset"))return fail(76,"Style fixture files");
        const auto id=UnionGlassCss::styleFor(QuickApplication::Discover,ProfileMode::Dark,profile);
        if(id.isEmpty() || id!=UnionGlassCss::styleFor(QuickApplication::Discover,ProfileMode::Dark,profile))
            return fail(77,"Generated style cache");
        const QDir output(directory.path()+"/union/styles/"+id);
        QFile css(output.filePath("contents/css/style.css"));
        QFile asset(output.filePath("contents/images/asset.txt"));
        if(!css.open(QIODevice::ReadOnly) || css.readAll()!=modified.toUtf8()
           || !asset.open(QIODevice::ReadOnly) || asset.readAll()!="unmodified asset")
            return fail(78,"Generated style contents");
        if(UnionGlassCss::styleFor(QuickApplication::Discover,ProfileMode::Dark,disabled)!="")
            return fail(79,"Disabled profile created a style");
        return 0;
    }
    const bool backendAuto=argument=="--backend-auto";
    const bool backendExplicit=argument=="--backend-explicit";
    const bool backendDisabled=argument=="--backend-disabled";
    if(backendAuto || backendExplicit || backendDisabled) {
        // Simulate an installed Union module without a dependency on Union
        // in the RPM build root. The fixture provides one distinguishable
        // real Controls type so the test verifies the imported backend.
        QTemporaryDir config;
        if(!config.isValid())return fail(60,"Backend test temporary directory");
        qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
        qputenv("QML_IMPORT_PATH",config.path().toUtf8());
        qunsetenv("ABSTRACT_UNION_DIAGNOSTIC");
        if(backendExplicit)qputenv("QT_QUICK_CONTROLS_STYLE","Basic");
        else qunsetenv("QT_QUICK_CONTROLS_STYLE");
        QDir root(config.path());
        if(!root.mkpath("org/kde/union"))return fail(61,"Backend fixture path");
        QFile qmldir(root.filePath("org/kde/union/qmldir"));
        if(!qmldir.open(QIODevice::WriteOnly))return fail(62,"Backend fixture qmldir");
        qmldir.write("module org.kde.union\nButton 6.0 Button.qml\n");qmldir.close();
        QFile button(root.filePath("org/kde/union/Button.qml"));
        if(!button.open(QIODevice::WriteOnly))return fail(63,"Backend fixture Button");
        button.write("import QtQuick.Templates as T\nT.Button { property bool abstractBackendMarker: true }\n");
        button.close();
        QApplication app(argc,argv);
        app.setApplicationName("plasma-systemmonitor");
        auto values=readQuickValues();
        if(!backendDisabled)values[size_t(QuickApplication::SystemMonitor)][size_t(QuickRegion::Page)]={true,true,50};
        if(!writeQuickValues(values))return fail(64,"Backend fixture profile");
        // Like the KDE platform theme, establish a default before Abstract's
        // application polish. An environment-only change cannot override it.
        QQuickStyle::setStyle("Basic");
        QuickGlass glass(nullptr,[]{return true;});
        glass.start(&app);
        const auto expected=backendAuto?QStringLiteral("org.kde.union"):QStringLiteral("Basic");
        if(QQuickStyle::name()!=expected)return fail(65,"Backend API selection");
        if(backendAuto && qgetenv("QT_QUICK_CONTROLS_STYLE")!="org.kde.union")
            return fail(66,"Backend preference for subsequent KDE defaults");
        if(backendExplicit && qgetenv("QT_QUICK_CONTROLS_STYLE")!="Basic")
            return fail(67,"Explicit backend preference overwritten");
        if(backendDisabled && !qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
            return fail(68,"Disabled glass changed backend preference");
        QQmlEngine engine;
        engine.addImportPath(config.path());
        QQmlComponent component(&engine);
        component.setData("import QtQuick.Controls\nButton {}",QUrl());
        std::unique_ptr<QObject> control(component.create());
        if(!control) {
            qWarning()<<component.errors();
            return fail(69,"Backend fixture failed to instantiate");
        }
        if(control->property("abstractBackendMarker").toBool()!=backendAuto)
            return fail(70,"Wrong Qt Quick Controls backend actually imported");
        control.reset();
        glass.stop(&app);
        if(backendAuto && !qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
            return fail(71,"Automatic process-local preference not restored");
        return 0;
    }
    const bool customLight=argument=="--scheme-light-monitor";
    const bool customScheme=customLight || argument=="--scheme-dark";
    const bool zeroSettings=argc>1 && QByteArray(argv[1])=="--managed-settings-zero";
    const bool managedSettings=zeroSettings || (argc>1 && QByteArray(argv[1])=="--managed-settings");
    const bool managedMonitor=argc>1 && QByteArray(argv[1])=="--managed-monitor";
    const bool containerRules=managedSettings || (argc>1 && QByteArray(argv[1])=="--union-container-rules");
    const bool kcmLists=containerRules || (argc>1 && QByteArray(argv[1])=="--union-kcm-lists");
    const bool nativeSettings=kcmLists || (argc>1 && QByteArray(argv[1])=="--union-native-settings");
    const bool settingsMode=nativeSettings || (argc>1 && QByteArray(argv[1])=="--union-settings");
    const bool chromeMode=managedMonitor || (argc>1 && QByteArray(argv[1])=="--union-chrome");
    const bool expanded=chromeMode || (argc>1 && QByteArray(argv[1])=="--union-surfaces");
    const bool tableMode=expanded || (argc>1 && QByteArray(argv[1])=="--union-table");
    const bool hybrid=tableMode || (argc>1 && QByteArray(argv[1])=="--union-hybrid");
    const bool diagnostic=!managedMonitor && (hybrid || (argc>1 && QByteArray(argv[1])=="--union-diagnostic"));
    if(diagnostic || (settingsMode && !managedSettings))qputenv("ABSTRACT_UNION_DIAGNOSTIC",containerRules?"8":kcmLists?"7":nativeSettings?"6":(chromeMode || settingsMode)?"5":expanded?"4":tableMode?"3":hybrid?"2":"1");
    else qunsetenv("ABSTRACT_UNION_DIAGNOSTIC");
    QTemporaryDir config;
    if(!config.isValid())return fail(1,"Temporary config unavailable");
    qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
    if(customScheme) {
        qputenv("XDG_DATA_HOME",(config.path()+"/data").toUtf8());
        if(!Test::installScheme(config.path(),customLight?"AbstractCustomRoseLight":"AbstractCustomWineDark",customLight))
            return fail(92,"Custom scheme fixture");
    }
    QApplication app(argc,argv);
    app.setApplicationName(settingsMode?"systemsettings":(tableMode||customLight)?"plasma-systemmonitor":"plasma-discover");
    if(settingsMode) {
        if(managedSettings) {
            // No environment switches; exercise the normal persistent profile.
            auto values=readQuickValues();
            auto &profile=values[size_t(QuickApplication::SystemSettings)];
            // Distinct fixture values exercise independent region handling,
            // regardless of the user-facing defaults.
            for(auto &value:profile)value={true,true,85};
            for(auto region:{QuickRegion::Window,QuickRegion::Page})profile[size_t(region)].opacity=75;
            for(auto region:{QuickRegion::Navigation,QuickRegion::Rows})profile[size_t(region)].opacity=80;
            if(zeroSettings) {
                profile[size_t(QuickRegion::Page)].opacity=0;
                profile[size_t(QuickRegion::Toolbar)].opacity=10;
            }
            if(!writeQuickValues(values))return fail(45,"Save managed Settings profile");
        }
        const int expectedPage=zeroSettings?0:managedSettings?75:12;
        const int expectedHeader=zeroSettings?10:managedSettings?85:15;
        const qreal fillAlpha=managedSettings?0.:.04;
        const qreal headerAlpha=managedSettings?0.:.12;
        QuickGlass glass(nullptr,[]{return true;});
        glass.start(&app);
        QMainWindow host;
        auto *view=new QQuickWidget(&host);
        QStackedWidget *pages=nullptr;
        QWidget *nativePage=nullptr,*otherPage=nullptr;
        QTreeWidget *tree=nullptr;
        QTextEdit *preview=nullptr;
        QTabWidget *tabs=nullptr;
        QWidget *nativeTitle=nullptr;
        if(nativeSettings) {
            auto *central=new QWidget(&host);
            auto *layout=new QHBoxLayout(central);
            layout->addWidget(view);
            pages=new QStackedWidget(central);
            layout->addWidget(pages);
            nativePage=new QWidget;
            nativePage->setAutoFillBackground(true);
            auto *column=new QVBoxLayout(nativePage);
            if(managedSettings) {
                // A shared page title can use a separate Header color set
                // which does not match the main palette's Window/Base roles.
                nativeTitle=new CustomTitle(nativePage);
                // No objectName fallback: exercise the native title class.
                auto titlePalette=nativePage->palette();
                titlePalette.setColor(QPalette::Window,QColor("#777777"));
                nativeTitle->setPalette(titlePalette);
                nativeTitle->setAutoFillBackground(true);
                auto *titleLayout=new QHBoxLayout(nativeTitle);
                titleLayout->addWidget(new QLabel("Page title",nativeTitle));
                column->addWidget(nativeTitle);
            }
            tree=new QTreeWidget(nativePage);
            tree->setColumnCount(2);
            tree->setHeaderLabels({"Name","Type"});
            tree->setAlternatingRowColors(true);
            new QTreeWidgetItem(tree,QStringList{"Example","Device"});
            tree->viewport()->setAutoFillBackground(true);
            column->addWidget(tree);
            preview=new QTextEdit(nativePage);
            preview->setPlainText("Protected content");
            preview->viewport()->setAutoFillBackground(true);
            column->addWidget(preview);
            if(containerRules) {
                tabs=new QTabWidget(nativePage);
                tabs->addTab(new QWidget(tabs),"Test pane");
                column->addWidget(tabs);
            }
            pages->addWidget(nativePage);
            otherPage=new QWidget;
            pages->addWidget(otherPage);
            host.setCentralWidget(central);
        } else host.setCentralWidget(view);
        view->setResizeMode(QQuickWidget::SizeRootObjectToView);
        // Independently model the public KCM framework contract. A Page's
        // contentItem owns a full-size neutral rectangle, separately from
        // Page.background. The list/grid delegates must keep their colors.
        if(kcmLists) {
            const auto writeFixture=[&](const QString &name,const QByteArray &contents) {
                QFile file(config.path()+"/"+name+".qml");
                return file.open(QIODevice::WriteOnly) && file.write(contents)==contents.size();
            };
            if(!writeFixture("AbstractKCM",R"QML(
import QtQuick
import QtQuick.Controls
Page {
    id: page
    property bool framedView: false
    property alias viewFill: backing
    header: Item { height: 30 }
    Rectangle {
        id: backing
        anchors.fill: parent
        color: "#1c1c1c"
        visible: !page.framedView
    }
}
)QML") || !writeFixture("InlineViewHeader",R"QML(
import QtQuick
import QtQuick.Controls
ToolBar {
    height: 32
    property alias foreground: title
    background: Rectangle {
        color: "#303030"
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "gray" }
    }
    contentItem: Text { id: title; text: "Heading"; color: "white" }
}
)QML") || !writeFixture("Map",R"QML(
import QtQuick
import QtQuick.Controls
Item {
    property alias field: combo
    ComboBox {
        id: combo
        width: 90; height: 26; model: ["Region"]
        background: Rectangle { color: "#252525"; radius: 3 }
    }
}
)QML"))return fail(34,"Shared KCM fixtures");
        }
        QFile qml(config.path()+"/SettingsFixture.qml");
        if(!qml.open(QIODevice::WriteOnly))return fail(21,"Settings fixture file");
        if(kcmLists)qml.write(R"QML(
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    width: 400; height: 400; color: "#252525"
    property alias foreground: label
    property alias listPage: listPage
    property alias gridPage: gridPage
    property alias listView: list
    property alias gridView: grid
    property alias comboField: combo
    property alias mapView: protectedMap
    property alias extraFill: additionalBacking
    property alias gridWrapper: wrapper
    property alias formPane: formPane
    property alias formLabel: formLabel
    Text { id: label; x: 110; text: "Foreground"; color: "white" }
    ComboBox {
        id: combo; width: 100; height: 26; model: ["Option"]
        background: Rectangle { color: "#252525"; radius: 3 }
    }
    Map { id: protectedMap; x: parent.width - 90; width: 90; height: 30 }
    Control {
        id: formPane
        y: 30; width: parent.width; height: 60
        background: Rectangle { color: "#252525" }
        contentItem: ColumnLayout {
            Text { id: formLabel; text: "Form"; color: "white" }
        }
    }
    AbstractKCM {
        id: listPage
        property alias view: list
        x: 0; y: 90; width: parent.width / 2; height: parent.height - 90
        ListView {
            id: list
            anchors.fill: parent
            model: 1
            header: InlineViewHeader { width: list.width }
            delegate: Rectangle { width: list.width; height: 32; color: "#1c1c1c" }
        }
    }
    AbstractKCM {
        id: gridPage
        property alias view: grid
        x: parent.width / 2; y: 90; width: parent.width / 2; height: parent.height - 90
        Rectangle {
            id: additionalBacking
            anchors.fill: parent
            color: "#252525"
            visible: !gridPage.framedView
        }
        Rectangle {
            id: wrapper
            anchors.fill: parent; color: "#1c1c1c"
            ScrollView {
                anchors.fill: parent
                background: Rectangle { color: "#1c1c1c"; visible: false }
                GridView {
                    id: grid
                    model: 1; currentIndex: 0; cellWidth: 96; cellHeight: 80
                    delegate: Rectangle {
                        width: grid.cellWidth; height: grid.cellHeight
                        color: "#252525"
                        Text { text: "Preview"; color: "white" }
                    }
                }
            }
        }
    }
}
)QML");
        else qml.write(R"QML(
import QtQuick
Rectangle {
    width: 320; height: 240; color: "#252525"
    property alias foreground: label
    Text { id: label; text: "Foreground"; color: "white" }
}
)QML");
        qml.close();
        QPalette palette=app.palette();
        palette.setColor(QPalette::Window,QColor("#252525"));
        if(kcmLists)palette.setColor(QPalette::Base,QColor("#1c1c1c"));
        app.setPalette(palette);
        view->setSource(QUrl::fromLocalFile(qml.fileName()));
        host.resize(nativeSettings?800:320,nativeSettings?480:240);
        host.ensurePolished();
        view->ensurePolished();
        if(!host.testAttribute(Qt::WA_TranslucentBackground))
            return fail(22,"Settings main window must request alpha before mapping");
        host.show();
        settle();settle();
        if(view->status()!=QQuickWidget::Ready || !view->rootObject())
            return fail(23,"Embedded QML fixture did not load");
        if(nativeSettings) {
            if(!tree->viewport()->property(settingsNativeAlphaProperty).isValid()
               || tree->viewport()->property(settingsNativeAlphaProperty).toInt()!=expectedPage
               || tree->header()->property(settingsNativeAlphaProperty).toInt()!=expectedHeader
               || tree->viewport()->autoFillBackground() || nativePage->autoFillBackground()
               || preview->viewport()->property(settingsNativeAlphaProperty).isValid()
               || !preview->viewport()->autoFillBackground())
                return fail(30,"Native page/viewport enrollment or protected editor");
            if(managedSettings && (!nativeTitle->property(settingsNativeAlphaProperty).isValid()
                || nativeTitle->property(settingsNativeAlphaProperty).toInt()!=expectedHeader
                || nativeTitle->autoFillBackground()))
                return fail(85,"Native title with independent header palette must use toolbar opacity");
            if(managedSettings) {
                // A native title can occupy the same geometry as the Quick
                // view. The embedded-view hole must not exclude this role.
                auto *overlappingTitle=new QWidget(view->parentWidget());
                overlappingTitle->setObjectName("KPageView::TitleWidget");
                overlappingTitle->setAutoFillBackground(true);
                overlappingTitle->setGeometry(QRect(view->geometry().topLeft(),QSize(view->width(),30)));
                overlappingTitle->show();
                overlappingTitle->raise();
                settle();settle();
                if(!overlappingTitle->property(settingsNativeAlphaProperty).isValid()
                   || overlappingTitle->property(settingsNativeAlphaProperty).toInt()!=expectedHeader
                   || overlappingTitle->autoFillBackground())
                    return fail(89,"Overlapping native title must use toolbar opacity");
                overlappingTitle->hide();
                settle();
                if(overlappingTitle->property(settingsNativeAlphaProperty).isValid()
                   || !overlappingTitle->autoFillBackground())
                    return fail(90,"Overlapping native title must restore when hidden");
                delete overlappingTitle;
            }
            if(managedSettings && tree->property(settingsNativeRowsProperty).toInt()!=80)
                return fail(46,"Native managed row profile");
            if(containerRules && (!tabs->property(settingsNativeAlphaProperty).isValid()
                || tabs->property(settingsNativeAlphaProperty).toInt()!=expectedPage))
                return fail(41,"Native tab pane enrollment");
            pages->setCurrentWidget(otherPage);
            settle();
            if(managedSettings && (nativeTitle->property(settingsNativeAlphaProperty).isValid()
                || !nativeTitle->autoFillBackground()))
                return fail(86,"Native title must restore original backing on page switch");
            if(containerRules && tabs->property(settingsNativeAlphaProperty).isValid())
                return fail(42,"Native tab pane backing restoration");
            if(tree->viewport()->property(settingsNativeAlphaProperty).isValid()
               || tree->property(settingsNativeRowsProperty).isValid()
               || !tree->viewport()->autoFillBackground() || !nativePage->autoFillBackground())
                return fail(31,"Native page switch must restore its backing");
            pages->setCurrentWidget(nativePage);
            settle();
            if(!tree->viewport()->property(settingsNativeAlphaProperty).isValid()
               || tree->viewport()->property(settingsNativeAlphaProperty).toInt()!=expectedPage)
                return fail(32,"Native page re-enrollment");
        }
        if(view->format().alphaBufferSize()>0) {
            if(view->quickWindow()->color().alpha()!=0 || view->testAttribute(Qt::WA_AlwaysStackOnTop))
                return fail(24,"Embedded alpha or stacking order");
            auto *root=view->rootObject();
            auto *label=item(root,"foreground");
            if(root->opacity()!=1. || !label || label->opacity()!=1.)
                return fail(25,"Do not fade embedded foreground");
            if(qAbs(root->property("color").value<QColor>().alphaF()-(nativeSettings?fillAlpha:.10))>.01)
                return fail(26,"Embedded neutral root fill");
            QQuickItem *listFill=nullptr,*gridFill=nullptr,*headerBg=nullptr;
            QQuickItem *extraFill=nullptr,*wrapperFill=nullptr,*formBg=nullptr;
            if(kcmLists) {
                auto *listPage=item(root,"listPage");
                auto *gridPage=item(root,"gridPage");
                auto *list=item(root,"listView");
                auto *grid=item(root,"gridView");
                if(!listPage || !gridPage || !list || !grid)
                    return fail(35,"Shared page/view objects");
                listFill=item(listPage,"viewFill");
                gridFill=item(gridPage,"viewFill");
                auto *header=item(list,"headerItem");
                auto *previewTile=item(grid,"currentItem");
                headerBg=header?item(header,"background"):nullptr;
                auto *heading=header?item(header,"foreground"):nullptr;
                auto *combo=item(root,"comboField");
                auto *mapView=item(root,"mapView");
                auto *mapCombo=mapView?item(mapView,"field"):nullptr;
                auto *comboBg=combo?item(combo,"background"):nullptr;
                auto *mapBg=mapCombo?item(mapCombo,"background"):nullptr;
                if(!comboBg || !mapBg || combo->opacity()!=1.
                   || qAbs(comboBg->property("color").value<QColor>().alphaF()-(zeroSettings?.85:managedSettings?.4:.18))>.01
                   || mapBg->property("color").value<QColor>().alpha()!=255)
                    return fail(40,"Shared combo background or protected map content");
                if(!listFill || !gridFill || !headerBg || !heading || !previewTile
                   || qAbs(listFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                   || qAbs(gridFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                   || qAbs(headerBg->property("color").value<QColor>().alphaF()-headerAlpha)>.01
                   || heading->opacity()!=1. || header->opacity()!=1.
                   || previewTile->opacity()!=1. || previewTile->property("color").value<QColor>().alpha()!=255)
                    return fail(36,"Shared view/header fill or protected preview");
                if(containerRules) {
                    extraFill=item(root,"extraFill");
                    wrapperFill=item(root,"gridWrapper");
                    auto *formPane=item(root,"formPane");
                    formBg=formPane?item(formPane,"background"):nullptr;
                    auto *formLabel=item(root,"formLabel");
                    if(!extraFill || !wrapperFill || !formBg || !formLabel
                       || qAbs(extraFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                       || qAbs(wrapperFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                       || qAbs(formBg->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                       || wrapperFill->opacity()!=1. || formLabel->opacity()!=1.)
                        return fail(43,"Layered, wrapped or form container backing");
                }
                gridPage->setProperty("framedView",true);
                settle();
                if(gridFill->property("color").value<QColor>().alpha()!=255
                   || (containerRules && extraFill->property("color").value<QColor>().alpha()!=255))
                    return fail(37,"Framed page must restore unframed backing");
                gridPage->setProperty("framedView",false);
                settle();
                if(qAbs(gridFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01
                   || (containerRules && qAbs(extraFill->property("color").value<QColor>().alphaF()-fillAlpha)>.01))
                    return fail(38,"Unframed page must re-enroll backing");
            }
            glass.stop(&app);
            if(kcmLists && (listFill->property("color").value<QColor>().alpha()!=255
               || gridFill->property("color").value<QColor>().alpha()!=255
               || headerBg->property("color").value<QColor>().alpha()!=255))
                return fail(39,"Restore shared KCM fills");
            if(containerRules && (extraFill->property("color").value<QColor>().alpha()!=255
               || wrapperFill->property("color").value<QColor>().alpha()!=255
               || formBg->property("color").value<QColor>().alpha()!=255))
                return fail(44,"Restore layered/wrapped/form backgrounds");
            if(root->property("color").value<QColor>().alpha()!=255)
                return fail(27,"Restore original embedded fill");
        } else glass.stop(&app);
        if(nativeSettings && (tree->viewport()->property(settingsNativeAlphaProperty).isValid()
           || !tree->viewport()->autoFillBackground() || !nativePage->autoFillBackground()))
            return fail(33,"Native settings unpolish must restore backing");
        return 0;
    }
    if(quickApplication("org.kde.discover")!=QuickApplication::Discover ||
       quickApplication("plasma-systemmonitor")!=QuickApplication::SystemMonitor ||
       quickApplication("systemsettings")!=QuickApplication::SystemSettings ||
       quickApplication("plasmashell")!=QuickApplication::Unsupported)
        return fail(2,"Kirigami app allowlist");
    auto values=readQuickValues();
    for(const auto &profile:values)
        if(quickEnabled(profile))return fail(3,"Glass must be opt-in");
    if(!diagnostic) {
        auto &profile=values[size_t((managedMonitor||customLight)?QuickApplication::SystemMonitor:QuickApplication::Discover)];
        profile[size_t(QuickRegion::Window)]={true,true,65};
        profile[size_t(QuickRegion::Page)]={true,true,55};
        profile[size_t(QuickRegion::Toolbar)]={true,false,80};
        profile[size_t(QuickRegion::Inputs)]={true,true,85};
        if(managedMonitor)profile[size_t(QuickRegion::Rows)]={true,true,80};
    }
    values[1][size_t(QuickRegion::Navigation)]={true,true,75};
    if(!writeQuickValues(values) || readQuickValues()!=values)return fail(4,"Settings round trip");
    if(qAbs(quickOverlayOpacity(75,85)-.4)>0.001 || qAbs(quickOverlayOpacity(90,95)-.5)>0.001
       || quickOverlayOpacity(95,90)!=0. || quickOverlayOpacity(100,90)!=1.)return fail(13,"Overlay alpha compensation");
    // Layer overlap replaces alpha, rather than compositing it repeatedly.
    QuickLayers layers{
        {QRect(0,0,100,100),QColor("#252525"),65,true},
        {QRect(10,20,90,80),QColor("#252525"),55,true},
        {QRect(0,0,100,20),QColor("#353535"),80,false},
        {QRect(0,20,10,80),QColor("#454545"),100,false}
    };
    QImage image(100,100,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    {
        QPainter p(&image);
        paintQuickLayers(&p,layers);
        paintQuickLayers(&p,layers);
    }
    if(image.pixelColor(30,60).alpha()!=140 || image.pixelColor(30,10).alpha()!=204
       || image.pixelColor(5,60).alpha()!=255)
        return fail(5,"Layer opacity is accumulated or wrong");
    const auto blur=quickBlurRegion(layers);
    if(blur.contains(QPoint(5,60)) || blur.contains(QPoint(30,10)) || !blur.contains(QPoint(30,60)))
        return fail(6,"Blur ignores explicit region settings");
    // Build a real Qt Quick Controls scene; no private Qt or Kirigami
    // implementation headers are required by the production module.
    QPalette palette=app.palette();
    palette.setColor(QPalette::Active,QPalette::Window,QColor("#252525"));
    palette.setColor(QPalette::Active,QPalette::Base,QColor("#1c1c1c"));
    palette.setColor(QPalette::Active,QPalette::Button,QColor("#353535"));
    palette.setColor(QPalette::Active,QPalette::WindowText,QColor("#ededed"));
    if(customScheme) {
        palette=Test::tintedPalette(palette,customLight);
        const auto *scheme=Palette::match(palette);
        if(!scheme || scheme->mode!=(customLight?ProfileMode::Light:ProfileMode::Dark)) {
            std::fprintf(stderr,"Selected scheme: %s; cache populated: %s\n",
                         qPrintable(selectedColorScheme()),Palette::selected().colors?"yes":"no");
            return fail(93,"Custom palette was not recognized before QuickGlass startup");
        }
    }
    app.setPalette(palette);
    QuickGlass glass(nullptr,[]{return true;});
    glass.start(&app);
    if(!QQuickWindow::hasDefaultAlphaBuffer())return fail(7,"Alpha was not requested before QML window creation");
    // Local named QML types reproduce the public structure of the real
    // ksysguard components without requiring that package in the test root.
    if(tableMode) {
        const auto writeFixture=[&](const QString &name,const QByteArray &data){
            QFile file(config.path()+"/"+name);
            return file.open(QIODevice::WriteOnly) && file.write(data)==data.size();
        };
        if(!writeFixture("BaseCellDelegate.qml",R"QML(
import QtQuick
import QtQuick.Controls as QQC2
QQC2.Control {
    id: cell
    property int row: 0
    property bool selected: false
    property bool rowHovered: false
    background: Rectangle {
        color: cell.row % 2 == 0 ? "#1c1c1c" : "#252525"
        Rectangle { anchors.fill: parent; opacity: 0.3; color: "blue"; visible: cell.rowHovered }
    }
}
)QML") || !writeFixture("TableViewHeader.qml",R"QML(
import QtQuick
import QtQuick.Controls as QQC2
QQC2.Control {}
)QML") || !writeFixture("BaseTableView.qml",QByteArray(R"QML(
import QtQuick
import QtQuick.Controls as QQC2
Item {
    property alias scrollBackground: view.background
    property alias evenCell: evenRow
    property alias oddCell: oddRow
    property alias selectedCell: selectedRow
    property alias tableHeaderFill: columnHeader.background
    property alias tableToolbarFill: tableToolbar.background
    property alias tableHeading: heading
    QQC2.ToolBar {
        id: tableToolbar
        hoverEnabled: false
        width: parent.width; height: 24
        z: 2
        background: Rectangle { color: "#353535"; /*SEPARATOR*/ }
        Text { id: heading; text: "Applications"; color: "white" }
    }
    TableViewHeader {
        id: columnHeader
        hoverEnabled: false
        width: parent.width; height: 24; y: 24; z: 2
        background: Rectangle { color: "#353535" }
    }
    QQC2.ScrollView {
        id: view
        anchors.fill: parent
        background: Rectangle { color: "#1c1c1c" }
        Flickable {
            contentWidth: width; contentHeight: 72
            BaseCellDelegate { id: evenRow; width: 120; height: 24; row: 0 }
            BaseCellDelegate { id: oddRow; width: 120; height: 24; row: 1; y: 24 }
            BaseCellDelegate { id: selectedRow; width: 120; height: 24; row: 2; y: 48; selected: true }
        }
    }
}
)QML").replace("/*SEPARATOR*/",managedMonitor?
        "Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: \"#555555\" }":"")))
        return fail(15,"Table fixture files unavailable");
    }
    QQmlEngine engine;
    QQmlComponent component(&engine);
    QByteArray fixture=R"QML(
import QtQuick
import QtQuick.Controls as QQC2
QQC2.ApplicationWindow {
    id: win
    width: 360
    height: 240
    color: "#252525"
    background: Rectangle { color: "#252525" }
    property alias pageStack: page
    property alias pageFill: page.background
    property alias protectedFill: coloredPage.background
    property alias barFill: top.background
    property alias pageText: foreground
    property alias cardFill: card
    property alias fieldFill: field.background
    /*TABLE_ALIAS*/
    header: QQC2.ToolBar {
        id: top
        height: 40
        background: Rectangle { color: "#353535" }
    }
    QQC2.Page {
        id: page
        anchors.fill: parent
        background: Rectangle { color: "#252525" }
        Text { id: foreground; text: "Foreground"; color: "white" }
        QQC2.TextField { id: field; x: 10; y: 30; width: 100; height: 24; background: Rectangle { color: "#353535"; radius: 3 } }
        Rectangle { id: card; width: 60; height: 40; x: 80; y: 80; radius: 5; color: "red" }
        /*TABLE_VIEW*/
        QQC2.Page {
            id: coloredPage
            width: 100; height: 60; x: 210; y: 80
            background: Rectangle { color: "red" }
        }
    }
}
)QML";
    if(expanded) {
        fixture.replace("/*TABLE_ALIAS*/","property alias tableFixture: tableLoader.item; property alias tableLoading: tableLoader.active");
        fixture.replace("/*TABLE_VIEW*/","Loader { id: tableLoader; x: 80; y: 110; width: 150; height: 80; active: false; source: \"BaseTableView.qml\" }");
    } else if(tableMode) {
        fixture.replace("/*TABLE_ALIAS*/","property alias tableFixture: testTable");
        fixture.replace("/*TABLE_VIEW*/","BaseTableView { id: testTable; x: 80; y: 110; width: 150; height: 80 }");
    }
    if(managedMonitor) {
        fixture.replace("property alias tableLoading: tableLoader.active",
            "property alias tableLoading: tableLoader.active; property alias siblingToolbarFill: siblingToolbar.background");
        fixture.replace("Loader { id: tableLoader;",R"QML(
        QQC2.ToolBar {
            id: siblingToolbar
            visible: tableLoader.active
            x: 80; y: 86; width: 150; height: 24
            background: Rectangle {
                color: "#353535"
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#555555" }
            }
        }
        Loader { id: tableLoader;)QML");
    }
    if(customScheme) {
        fixture.replace("#252525",palette.color(QPalette::Active,QPalette::Window).name().toUtf8());
        fixture.replace("#353535",palette.color(QPalette::Active,QPalette::Button).name().toUtf8());
    }
    component.setData(fixture,QUrl::fromLocalFile(config.path()+"/Fixture.qml"));
    std::unique_ptr<QObject> object(component.create());
    if(!object){qCritical()<<component.errors();return fail(8,"QML fixture creation");}
    auto *window=qobject_cast<QQuickWindow *>(object.get());
    if(!QuickGlass::isApplicationWindow(window))return fail(9,"ApplicationWindow classification");
    auto *page=item(window,"pageFill");
    auto *bar=item(window,"barFill");
    auto *text=item(window,"pageText");
    auto *card=item(window,"cardFill");
    auto *field=item(window,"fieldFill");
    auto *rootFill=item(window,"background");
    auto *protectedFill=item(window,"protectedFill");
    if(!QuickGlass::isSimpleBackground(page) || !QuickGlass::isSimpleBackground(bar)
       || QuickGlass::isSimpleBackground(card) || QuickGlass::isSimpleBackground(text))
        return fail(10,"Background eligibility");
    // Some CI offscreen backends cannot supply an actual native alpha
    // surface. Request it explicitly for the integration test; the real
    // module checks the native format and never recreates a mapped window.
    auto format=window->requestedFormat();
    format.setAlphaBufferSize(8);
    window->setFormat(format);
    window->show();
    settle();
    if(window->format().alphaBufferSize()>0) {
        if(diagnostic) {
            const qreal expected=hybrid?0.:1.;
            if(window->color().alpha()!=0 || page->opacity()!=expected || bar->opacity()!=1.
               || text->opacity()!=1. || card->opacity()!=1. || !field || field->opacity()!=1.
               || !rootFill || rootFill->opacity()!=expected || !protectedFill || protectedFill->opacity()!=1.
               || window->contentItem()->findChild<QQuickItem *>(QStringLiteral("_abstract_quick_backdrop")))
                return fail(14,"Hybrid must clear only direct neutral page/window backgrounds without a native backing");
        } else if(window->color().alpha()!=0 || page->opacity()!=0. || bar->opacity()!=0.
           || text->opacity()!=1. || card->opacity()!=1. || !protectedFill || protectedFill->opacity()!=1.
           || !field || qAbs(field->opacity()-2./3.)>0.02)
            return fail(11,"Window/background glass or foreground isolation");
        if(tableMode) {
            if(expanded) {
                window->setProperty("tableLoading",true);
                settle();
                settle();
            }
            auto *table=item(window,"tableFixture");
            auto *viewBg=table?item(table,"scrollBackground"):nullptr;
            auto *even=table?item(table,"evenCell"):nullptr;
            auto *odd=table?item(table,"oddCell"):nullptr;
            auto *selected=table?item(table,"selectedCell"):nullptr;
            auto *evenBg=even?item(even,"background"):nullptr;
            auto *oddBg=odd?item(odd,"background"):nullptr;
            auto *selectedBg=selected?item(selected,"background"):nullptr;
            if(!viewBg || !evenBg || !oddBg || !selectedBg || viewBg->opacity()!=0.
               || qAbs(evenBg->opacity()-(managedMonitor?0.:.08))>.001 || qAbs(oddBg->opacity()-(managedMonitor?25./45.:.18))>.001
               || selectedBg->opacity()!=1. || even->opacity()!=1. || odd->opacity()!=1.)
                return fail(16,"Table backing and alternate/cell opacity");
            even->setProperty("rowHovered",true);
            settle();
            if(evenBg->opacity()!=1.)return fail(17,"Hover must restore native background");
            even->setProperty("rowHovered",false);
            even->setProperty("selected",true);
            settle();
            if(evenBg->opacity()!=1.)return fail(18,"Selection must restore native background");
            even->setProperty("selected",false);
            settle();
            if(qAbs(evenBg->opacity()-(managedMonitor?0.:.08))>.001)return fail(19,"Reused unselected cell must regain alpha");
            auto *headerFill=item(table,"tableHeaderFill");
            auto *toolbarFill=item(table,"tableToolbarFill");
            auto *heading=item(table,"tableHeading");
            if(!headerFill || !toolbarFill || !heading || heading->opacity()!=1.
               || qAbs(headerFill->opacity()-(managedMonitor?25./45.:chromeMode?.15:1.))>.001
               || (managedMonitor ? (toolbarFill->opacity()!=1. || toolbarFill->property("color").value<QColor>().alpha()!=0)
                                  : qAbs(toolbarFill->opacity()-(chromeMode?.15:1.))>.001))
                return fail(28,"Table chrome must be isolated to mode 5 backgrounds");
            if(managedMonitor) {
                auto *separator=toolbarFill->childItems().isEmpty()?nullptr:toolbarFill->childItems().constFirst();
                if(!separator || separator->opacity()!=1.)return fail(83,"Toolbar separator lost its native opacity");
                auto *siblingFill=item(window,"siblingToolbarFill");
                if(!siblingFill || siblingFill->opacity()!=1.
                   || siblingFill->property("color").value<QColor>().alpha()!=0
                   || siblingFill->childItems().isEmpty() || siblingFill->childItems().constFirst()->opacity()!=1.)
                    return fail(91,"Adjacent table toolbar must tint only its background");
            }
            glass.stop(&app);
            if(headerFill->opacity()!=1. || toolbarFill->opacity()!=1. ||
               (managedMonitor && toolbarFill->property("color").value<QColor>().alpha()!=255))
                return fail(29,"Restore table chrome");
            if(viewBg->opacity()!=1. || evenBg->opacity()!=1. || oddBg->opacity()!=1.)
                return fail(20,"Stop must restore table backgrounds");
        } else glass.stop(&app);
        if(window->color().alpha()!=255 || page->opacity()!=1. || bar->opacity()!=1. || field->opacity()!=1.
           || !rootFill || rootFill->opacity()!=1.)
            return fail(12,"Unpolish must restore background state");
    } else {
        qInfo()<<"Offscreen platform lacks alpha; layer/blur policy and QML classification tested.";
        glass.stop(&app);
    }
    return 0;
}

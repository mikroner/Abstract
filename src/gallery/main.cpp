// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtWidgets>
#include <QCommandLineParser>
#include <QPainter>
#include <QImage>
#include <QPixmap>
#include <QStyleOption>
#include <memory>

static QPalette palette(bool dark)
{
    QPalette p;
    const QColor window(dark?"#252525":"#ededed"),base(dark?"#1c1c1c":"#ffffff"),button(dark?"#353535":"#dedede");
    const QColor text(dark?"#ededed":"#262626"),muted(dark?"#b5b5b5":"#626262"),accent(dark?"#3daee9":"#247cb3");
    for(auto g:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}) {
        p.setColor(g,QPalette::Window,window);p.setColor(g,QPalette::Base,base);p.setColor(g,QPalette::AlternateBase,QColor(dark?"#222222":"#f7f7f7"));
        p.setColor(g,QPalette::Button,button);p.setColor(g,QPalette::WindowText,g==QPalette::Disabled?muted:text);p.setColor(g,QPalette::Text,g==QPalette::Disabled?muted:text);
        p.setColor(g,QPalette::ButtonText,g==QPalette::Disabled?muted:text);p.setColor(g,QPalette::Highlight,accent);
        p.setColor(g,QPalette::HighlightedText,QColor(dark?"#171717":"#ffffff"));p.setColor(g,QPalette::ToolTipBase,button);p.setColor(g,QPalette::ToolTipText,text);
        p.setColor(g,QPalette::PlaceholderText,muted);
    } return p;
}
static QWidget *sample()
{
    auto *page=new QWidget;auto *layout=new QVBoxLayout(page);layout->setContentsMargins(8,8,8,8);layout->setSpacing(8);
    auto *bar=new QMenuBar;auto *file=bar->addMenu("File");file->addAction(QIcon::fromTheme("document-new"),"New",QKeySequence::New);
    file->addAction("Open",QKeySequence::Open);file->addSeparator();file->addAction("Unavailable")->setEnabled(false);
    auto *view=bar->addMenu("View");auto *hidden=view->addAction("Show hidden files");hidden->setCheckable(true);hidden->setChecked(true);view->addMenu("Sort by")->addAction("Name");
    bar->addMenu("Help")->addAction("About");layout->addWidget(bar);
    auto *tools=new QToolBar;tools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    for(auto item:{std::pair{"go-previous","Back"}, {"go-next","Forward"},{"go-up","Up"}})tools->addAction(QIcon::fromTheme(item.first),item.second);
    tools->addSeparator();auto *detail=tools->addAction(QIcon::fromTheme("view-list-details"),"Details");detail->setCheckable(true);detail->setChecked(true);
    tools->addAction(QIcon::fromTheme("view-list-icons"),"Icons");
    auto *splitButton=new QToolButton;splitButton->setIcon(QIcon::fromTheme("go-previous"));
    auto *history=new QMenu(splitButton);history->addAction("Home");history->addAction("Documents");
    splitButton->setMenu(history);splitButton->setPopupMode(QToolButton::MenuButtonPopup);
    tools->addWidget(splitButton);
    auto *instant=new QToolButton;instant->setIcon(QIcon::fromTheme("view-list-icons"));
    auto *modes=new QMenu(instant);modes->addAction("Icons");modes->addAction("Details");
    instant->setMenu(modes);instant->setPopupMode(QToolButton::InstantPopup);tools->addWidget(instant);
    layout->addWidget(tools);
    auto *input=new QHBoxLayout;auto *search=new QLineEdit;search->setPlaceholderText("Search documents…");search->setClearButtonEnabled(true);input->addWidget(search,2);
    auto *cb=new QComboBox;cb->addItems({"All files","Documents","Images"});input->addWidget(cb,1);layout->addLayout(input);
    auto *location=new QComboBox;location->setEditable(true);
    location->addItem(QIcon::fromTheme("folder"),"/home/example/Documents");
    location->addItem(QIcon::fromTheme("folder"),"/home/example/Downloads");
    location->lineEdit()->setClearButtonEnabled(true);layout->addWidget(location);
    auto *tabs=new QTabWidget;tabs->setDocumentMode(true);tabs->setTabsClosable(true);auto *files=new QWidget; auto *fl=new QVBoxLayout(files);
    auto *split=new QSplitter;auto *tree=new QTreeWidget;tree->setHeaderHidden(true);tree->setIndentation(12);tree->setMinimumWidth(85);
    for(auto name:{"Home","Documents","Downloads","Pictures"}){auto *x=new QTreeWidgetItem(tree,{name});if(name==QString("Documents"))tree->setCurrentItem(x);}
    auto *table=new QTableWidget(16,3);table->setHorizontalHeaderLabels({"Name","Size","Type"});table->setAlternatingRowColors(true);table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSortingEnabled(false);table->verticalHeader()->hide();table->horizontalHeader()->setStretchLastSection(true);table->horizontalHeader()->setSectionsClickable(true);
    const QStringList names={"Projects","report.txt","image.png","data.csv","notes.md","backup.zip"};
    for(int row=0;row<16;++row){table->setItem(row,0,new QTableWidgetItem(QIcon::fromTheme(row==0?"folder":"text-x-generic"),names[row%names.size()]));table->setItem(row,1,new QTableWidgetItem(QString::number((row+1)*12)+" KiB"));table->setItem(row,2,new QTableWidgetItem(row==0?"Folder":"File"));}
    table->setSortingEnabled(true);table->sortItems(0);table->selectRow(2);
    split->addWidget(tree);split->addWidget(table);split->setStretchFactor(1,1);fl->addWidget(split);
    tabs->addTab(files,"Documents");auto *settings=new QWidget;auto *form=new QFormLayout(settings);
    auto *ed=new QLineEdit("Editable");form->addRow("Name",ed);auto *editCombo=new QComboBox;editCombo->setEditable(true);editCombo->addItems({"Editable combo","Other"});form->addRow("Type",editCombo);
    auto *ro=new QLineEdit("Read only");ro->setReadOnly(true);form->addRow("Read only",ro);tabs->addTab(settings,"Settings");
    tabs->addTab(new QWidget,QIcon::fromTheme("folder"),"Home");
    layout->addWidget(tabs,1);
    auto *checks=new QHBoxLayout;auto *check=new QCheckBox("Enabled");check->setChecked(true);checks->addWidget(check);
    auto *partial=new QCheckBox("Partial");partial->setTristate(true);partial->setCheckState(Qt::PartiallyChecked);checks->addWidget(partial);
    auto *radio=new QRadioButton("Selected");radio->setChecked(true);checks->addWidget(radio);auto *other=new QRadioButton("Other");checks->addWidget(other);layout->addLayout(checks);
    auto *slider=new QSlider(Qt::Horizontal);slider->setRange(0,100);slider->setValue(65);slider->setTickPosition(QSlider::TicksBelow);slider->setTickInterval(20);
    auto *progress=new QProgressBar;progress->setRange(0,100);progress->setValue(65);progress->setTextVisible(false);layout->addWidget(slider);layout->addWidget(progress);
    QObject::connect(slider,&QSlider::valueChanged,progress,&QProgressBar::setValue);
    auto *buttons=new QHBoxLayout;for(auto label:{"Apply","Cancel","Disabled"}){auto *b=new QPushButton(label);b->setToolTip(QString("Example: ")+label);if(label==QString("Disabled"))b->setEnabled(false);buttons->addWidget(b);}layout->addLayout(buttons);
    return page;
}
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setApplicationName("Abstract Gallery");
    if (QFileInfo(QCoreApplication::applicationFilePath()).absolutePath().contains(QStringLiteral("/src/gallery")))
        QCoreApplication::addLibraryPath(QStringLiteral(ABSTRACT_PLUGIN_DIR));
    QCommandLineParser parser;parser.addHelpOption();parser.addOption({"smoke","Render both styles offscreen and exit"});parser.addOption({"dark","Start in dark mode"});parser.process(app);
    std::unique_ptr<QStyle> breeze(QStyleFactory::create("Breeze")),abstract(QStyleFactory::create("Abstract"));
    if(!breeze||!abstract){qCritical("Breeze or Abstract style is unavailable. Check Qt plugin paths and install Breeze.");return 2;}
    QWidget window;window.setWindowTitle("Abstract 0.5.0 — Breeze comparison");auto *layout=new QVBoxLayout(&window);auto *switchMode=new QComboBox;switchMode->addItems({"Abstract Light palette","Abstract Dark palette"});layout->addWidget(switchMode);
    auto *panels=new QHBoxLayout;layout->addLayout(panels,1);QWidget *pages[2]={sample(),sample()};QStyle *styles[2]={breeze.get(),abstract.get()};
    for(int i=0;i<2;++i){auto *col=new QVBoxLayout;col->addWidget(new QLabel(i==0?"Breeze":"Abstract"));col->addWidget(pages[i],1);panels->addLayout(col,1);}
    auto change=[&](int i){auto p=palette(i==1);abstract->polish(p);window.setPalette(p);for(int j=0;j<2;++j){pages[j]->setStyle(styles[j]);pages[j]->setPalette(p);for(auto *child:pages[j]->findChildren<QWidget *>()){child->setStyle(styles[j]);child->setPalette(p);}}};
    QObject::connect(switchMode,&QComboBox::currentIndexChanged,&window,change);switchMode->setCurrentIndex(parser.isSet("dark")?1:0);change(switchMode->currentIndex());
    window.resize(1150,660);window.show();
    if(parser.isSet("smoke")){
        for(bool dark:{false,true}) {
            auto p=palette(dark);
            const auto activeWindow=p.color(QPalette::Active,QPalette::Window);
            abstract->polish(p);
            if(p.color(QPalette::Active,QPalette::Window)!=activeWindow)return 3;
            const QColor expectedInk(dark?"#b8b8b8":"#a0a0a0"),expectedHeader(dark?"#555555":"#d2d2d2");
            for(auto role:{QPalette::WindowText,QPalette::Text,QPalette::ButtonText,
                           QPalette::ToolTipText,QPalette::PlaceholderText,QPalette::HighlightedText,
                           QPalette::BrightText,QPalette::Link,QPalette::LinkVisited}) {
                if(p.color(QPalette::Inactive,role)!=expectedInk){qCritical("Inactive text role %d failed",int(role));return 3;}
            }
            if(p.color(QPalette::Inactive,QPalette::Window)!=QColor(dark?"#454545":"#e1e1e1") ||
               p.color(QPalette::Inactive,QPalette::Base)!=QColor(dark?"#3c3c3c":"#f3f3f3") ||
               p.color(QPalette::Inactive,QPalette::AlternateBase)!=QColor(dark?"#424242":"#ebebeb") ||
               p.color(QPalette::Inactive,QPalette::Button)!=expectedHeader)return 3;
            // QMenuBar may omit State_Active even when the owner is active.
            // Test real widgets with the opposite (stale) option state.
            QWidget activeOwner, inactiveOwner;
            QMenuBar activeBar(&activeOwner), inactiveBar(&inactiveOwner);
            activeOwner.show();inactiveOwner.show();
            // Explicit activation is deterministic in the offscreen smoke test.
            // This deprecated Qt helper is used only to simulate activation,
            // never in the installed style's production rendering code.
            QApplication::setActiveWindow(&activeOwner);
            if(!activeBar.isActiveWindow()||inactiveBar.isActiveWindow()) {
                qCritical("Unable to establish menu bar focus test states");return 4;
            }
            for(auto *bar:{&activeBar,&inactiveBar}) {
                const bool active=bar->window()->isActiveWindow();
                const auto group=active?QPalette::Active:QPalette::Inactive;
                for(bool enabled:{true,false}) {
                    QStyleOptionMenuItem actual;
                    actual.rect=QRect(0,0,100,30);actual.palette=p;
                    actual.font=bar->font();actual.text=QStringLiteral("File");
                    actual.state=QStyle::State_None;
                    actual.state.setFlag(QStyle::State_Enabled,enabled);
                    actual.state.setFlag(QStyle::State_Active,active);
                    auto stale=actual;
                    stale.state.setFlag(QStyle::State_Active,!active);
                    QImage panel(100,30,QImage::Format_ARGB32_Premultiplied);
                    panel.fill(Qt::transparent);
                    {QPainter paint(&panel);abstract->drawPrimitive(QStyle::PE_PanelMenuBar,&stale,&paint,bar);}
                    if(panel.pixelColor(50,15)!=p.color(group,QPalette::Button))return 4;
                    for(auto element:{QStyle::CE_MenuBarEmptyArea,QStyle::CE_MenuBarItem}) {
                        QImage intended(100,30,QImage::Format_ARGB32_Premultiplied),rendered(intended.size(),intended.format());
                        intended.fill(Qt::transparent);rendered.fill(Qt::transparent);
                        // No widget: the option's correct state is the reference.
                        {QPainter paint(&intended);abstract->drawControl(element,&actual,&paint);}
                        {QPainter paint(&rendered);abstract->drawControl(element,&stale,&paint,bar);}
                        if(rendered.pixelColor(1,1)!=p.color(group,QPalette::Button)||rendered!=intended) {
                            qCritical("Menu bar did not respect owner focus or item enabled state");return 4;
                        }
                    }
                }
            }
            // Konsole-specific regression: the menu may have a local palette
            // inconsistent with the main toolbar even with correct focus.
            // Exercise a complete real QMenuBar paint, not only primitives.
            const auto priorName=app.applicationName();
            app.setApplicationName(QStringLiteral("konsole"));
            {
                QMainWindow konsole;
                konsole.setStyle(abstract.get());
                konsole.setPalette(p);
                auto *bar=konsole.menuBar();
                auto *tools=konsole.addToolBar(QStringLiteral("Main"));
                bar->setStyle(abstract.get());tools->setStyle(abstract.get());
                bar->setNativeMenuBar(false);
                auto *file=bar->addMenu(QStringLiteral("File"));
                file->addAction(QStringLiteral("New"));
                tools->addAction(QStringLiteral("New"));
                tools->setPalette(p);
                QPalette stale=p;
                stale.setColor(QPalette::Active,QPalette::Base,QColor("#707070"));
                stale.setColor(QPalette::Active,QPalette::Button,expectedHeader);
                stale.setColor(QPalette::Active,QPalette::WindowText,expectedInk);
                bar->setPalette(stale);
                konsole.resize(500,200);konsole.show();
                app.processEvents();
                for(bool active:{false,true,false,true}) {
                    QApplication::setActiveWindow(active?static_cast<QWidget *>(&konsole):&inactiveOwner);
                    if(konsole.isActiveWindow()!=active){qCritical("Konsole focus simulation failed");return 9;}
                    QImage rendered(bar->size(),QImage::Format_ARGB32_Premultiplied);
                    rendered.fill(Qt::transparent);
                    bar->render(&rendered);
                    const auto group=active?QPalette::Active:QPalette::Inactive;
                    const auto expected=p.color(group,QPalette::Button).rgba();
                    const QRect action=bar->actionGeometry(file->menuAction());
                    if(rendered.pixelColor(rendered.width()-4,rendered.height()/2).rgba()!=expected
                       || rendered.pixelColor(action.left()+1,action.top()+1).rgba()!=expected) {
                        qCritical("Konsole menubar background did not match the toolbar (active=%d)",int(active));
                        return 9;
                    }
                }
            }
            app.setApplicationName(priorName);
            QApplication::setActiveWindow(&window);
            // Directly render both header controls in each focus state. They
            // must be the same solid color as the corresponding titlebar.
            for(auto group:{QPalette::Active,QPalette::Inactive}) {
                QStyleOptionToolBar toolbar;toolbar.rect=QRect(0,0,80,30);
                toolbar.palette=p;toolbar.state=QStyle::State_Enabled;
                if(group==QPalette::Active)toolbar.state|=QStyle::State_Active;
                QStyleOptionMenuItem menu;menu.rect=toolbar.rect;menu.palette=p;menu.state=toolbar.state;
                QImage a(80,30,QImage::Format_ARGB32_Premultiplied),b(a.size(),a.format());
                a.fill(Qt::transparent);b.fill(Qt::transparent);
                {QPainter paint(&a);abstract->drawControl(QStyle::CE_ToolBar,&toolbar,&paint);}
                {QPainter paint(&b);abstract->drawControl(QStyle::CE_MenuBarEmptyArea,&menu,&paint);}
                const QColor expected=p.color(group,QPalette::Button);
                if(a.pixelColor(40,15)!=expected||b.pixelColor(40,15)!=expected)return 4;
                // Connected tab geometry: an unselected tab must not make a
                // rounded button, while selected tabs reach the pane edge.
                QStyleOptionTab tab;tab.rect=QRect(0,0,96,28);tab.palette=p;tab.state=toolbar.state;
                QImage flat(96,28,QImage::Format_ARGB32_Premultiplied);
                const QColor strip=p.color(group,QPalette::Window);
                flat.fill(strip);const QImage before=flat.copy();
                {QPainter paint(&flat);abstract->drawControl(QStyle::CE_TabBarTabShape,&tab,&paint);}
                if(flat!=before){qCritical("Unselected tab painted an individual surface");return 5;}
                tab.state|=QStyle::State_Selected;
                for(auto shape:{QTabBar::RoundedNorth,QTabBar::RoundedSouth,
                               QTabBar::RoundedWest,QTabBar::RoundedEast}) {
                    tab.shape=shape;
                    flat.fill(strip);
                    {QPainter paint(&flat);abstract->drawControl(QStyle::CE_TabBarTabShape,&tab,&paint);}
                    QPoint edge(48,27);
                    if(shape==QTabBar::RoundedSouth)edge=QPoint(48,0);
                    if(shape==QTabBar::RoundedWest)edge=QPoint(95,14);
                    if(shape==QTabBar::RoundedEast)edge=QPoint(0,14);
                    if(flat.pixelColor(edge)!=p.color(group,QPalette::Base)) {
                        qCritical("Selected tab fails to reach pane edge");return 5;
                    }
                }
                // A composed combo is responsible for both child and icon.
                QComboBox combo;combo.setEditable(true);combo.setStyle(abstract.get());combo.setPalette(p);
                QStyleOptionFrame child;child.palette=p;child.state=toolbar.state;child.rect=QRect(0,0,120,28);
                QImage field(120,28,QImage::Format_ARGB32_Premultiplied);field.fill(expected);
                const QImage original=field.copy();
                {QPainter paint(&field);abstract->drawPrimitive(QStyle::PE_PanelLineEdit,&child,&paint,combo.lineEdit());}
                if(field!=original){qCritical("Embedded editor repainted parent surface");return 6;}
                QStyleOptionComboBox box;box.palette=p;box.rect=child.rect;box.state=toolbar.state;
                box.editable=true;box.iconSize=QSize(16,16);
                box.currentText="Path";QPixmap transparent(16,16);transparent.fill(Qt::transparent);
                box.currentIcon=QIcon(transparent);
                {QPainter paint(&field);abstract->drawControl(QStyle::CE_ComboBoxLabel,&box,&paint,&combo);}
                if(field!=original){qCritical("Editable combo label painted an icon background");return 6;}

            }
            change(dark?1:0);app.processEvents();if(window.grab().isNull())return 1;
        }
        return 0;
    }
    return app.exec();
}

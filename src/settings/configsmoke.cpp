// SPDX-License-Identifier: GPL-3.0-or-later
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QPluginLoader>
#include <QSettings>
#include <QLineEdit>
#include <QKeyEvent>
#include <QClipboard>
#include <QFocusEvent>
#include <QTemporaryDir>
#include <QWidget>
#include <memory>

namespace {
int number(const QLineEdit *field) { return field->text().toInt(); }
bool typeNumber(QLineEdit *edit,const QString &text)
{
    if(!edit || !edit->isEnabled())return false;
    edit->selectAll();
    for(const QChar ch:text) {
        QKeyEvent press(QEvent::KeyPress,Qt::Key_0+ch.digitValue(),Qt::NoModifier,QString(ch));
        QCoreApplication::sendEvent(edit,&press);
        QKeyEvent release(QEvent::KeyRelease,Qt::Key_0+ch.digitValue(),Qt::NoModifier,QString(ch));
        QCoreApplication::sendEvent(edit,&release);
    }
    return edit->text()==text;
}
}
int main(int argc, char **argv)
{
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    qputenv("XDG_CONFIG_HOME", temp.path().toUtf8());
    qunsetenv("XDG_CURRENT_DESKTOP");
    QApplication app(argc, argv);
    if (argc != 2) return 2;
    QCoreApplication::addLibraryPath(QString::fromLocal8Bit(argv[1]));
    // Locate and load exactly as Plasma's Application Style KCM does.
    QLibrary library(QPluginLoader("kstyle_config/abstractstyleconfig").fileName());
    if (!library.load()) return 3;
    auto factory = reinterpret_cast<QWidget *(*)(QWidget *)>(library.resolve("allocate_kstyle_config"));
    if (!factory) return 4;
    const auto path = temp.filePath("abstractdecorationrc");
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        if (!config || config->metaObject()->indexOfSignal("changed(bool)") < 0
            || config->metaObject()->indexOfSlot("defaults()") < 0
            || config->metaObject()->indexOfSlot("save()") < 0) return 5;
        // Both profiles expose the new defaults, including the bulk editors.
        auto *profile=config->findChild<QComboBox *>("ClientProfile");
        if(!profile)return 76;
        for(int mode=0;mode<2;++mode) {
            profile->setCurrentIndex(mode);
            for(auto *field:config->findChildren<QLineEdit *>()) {
                const auto name=field->objectName();
                if(name.endsWith("Opacity") && number(field)!=(name.endsWith("panelOpacity")?25:45))return 77;
                if(name.endsWith("BlurStrength") && number(field)!=65)return 78;
            }
        }
        profile->setCurrentIndex(0);
        auto *transparent = config->findChild<QCheckBox *>("transparentTitlebar");
        if (!transparent || transparent->isChecked()) return 6;
        transparent->setChecked(true);
        // Closing without save must discard edits.
        if (QFileInfo::exists(path)) return 7;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *transparent = config->findChild<QCheckBox *>("transparentTitlebar");
        if (!transparent || transparent->isChecked()) return 8;
        transparent->setChecked(true);
        if (!QMetaObject::invokeMethod(config.get(), "save")) return 9;
        QSettings prefs(path, QSettings::IniFormat);
        if (!prefs.value("Decoration/DarkTransparent").toBool()) return 10;
        // Restore defaults must only change the pending UI.
        if (!QMetaObject::invokeMethod(config.get(), "defaults") || transparent->isChecked()) return 11;
        if (!prefs.value("Decoration/DarkTransparent").toBool()) return 12;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *transparent = config->findChild<QCheckBox *>("transparentTitlebar");
        if (!transparent || !transparent->isChecked()) return 13;
        if (!QMetaObject::invokeMethod(config.get(), "defaults")
            || !QMetaObject::invokeMethod(config.get(), "save")) return 14;
        QSettings prefs(path, QSettings::IniFormat);
        if (prefs.value("Decoration/DarkTransparent", true).toBool()) return 15;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *files = config->findChild<QCheckBox *>("FilesTransparent");
        if (!files || files->isChecked()) return 17;
        auto *search=config->findChild<QCheckBox *>("SearchBarTransparent");
        auto *filter=config->findChild<QCheckBox *>("FilterBarTransparent");
        auto *selection=config->findChild<QCheckBox *>("SelectionBarTransparent");
        if (!search || !filter || !selection || search->isChecked() || filter->isChecked() || selection->isChecked()) return 21;
        files->setChecked(true);
        search->setChecked(true);
        selection->setChecked(true);
        if (!QMetaObject::invokeMethod(config.get(), "save")) return 18;
        QSettings prefs(temp.filePath("Abstract/dolphin.ini"), QSettings::IniFormat);
        if (!prefs.value("Dark/Files/Transparent").toBool()) return 19;
        if (prefs.value("Dark/ToolBar/Transparent").toBool()) return 20;
        if (!prefs.value("Dark/SearchBar/Transparent").toBool()
            || prefs.value("Dark/FilterBar/Transparent").toBool()
            || !prefs.value("Dark/SelectionBar/Transparent").toBool()) return 22;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *menu=config->findChild<QCheckBox *>("GlobalMenuBarTransparent");
        auto *menuOpacity=config->findChild<QLineEdit *>("GlobalMenuBarOpacity");
        auto *custom=config->findChild<QCheckBox *>("KonsoleOverride");
        auto *toolbar=config->findChild<QCheckBox *>("KonsoleToolBarTransparent");
        auto *toolbarOpacity=config->findChild<QLineEdit *>("KonsoleToolBarOpacity");
        auto *toolbarBlur=config->findChild<QCheckBox *>("KonsoleToolBarBlur");
        auto *popupBlur=config->findChild<QCheckBox *>("KonsolePopupBlur");
        if(!menu || !menuOpacity || !custom || !toolbar || !toolbarOpacity || !toolbarBlur
           || !popupBlur || menu->isChecked() || custom->isChecked() || toolbar->isEnabled()
           || toolbarOpacity->isEnabled())return 23;
        menu->setChecked(true);
        menuOpacity->setText(QStringLiteral("61"));
        custom->setChecked(true);
        toolbar->setChecked(true);
        toolbarOpacity->setText(QStringLiteral("47"));
        if(!toolbar->isEnabled() || !toolbarOpacity->isEnabled() || toolbarBlur->isEnabled())return 24;
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 25;
        QSettings prefs(temp.filePath("Abstract/widgets.ini"),QSettings::IniFormat);
        if(!prefs.value("Dark/Global/MenuBar/Transparent").toBool()
           || prefs.value("Dark/Global/MenuBar/Opacity").toInt()!=61
           || !prefs.value("Dark/Konsole/Override").toBool()
           || !prefs.value("Dark/Konsole/ToolBar/Transparent").toBool()
           || prefs.value("Dark/Konsole/ToolBar/Opacity").toInt()!=47
           || prefs.value("Dark/Global/ToolBar/Transparent").toBool())return 26;
        if(!QMetaObject::invokeMethod(config.get(),"defaults")
           || menu->isChecked() || custom->isChecked())return 27;
        // Pending reset should still leave persisted settings unchanged.
        if(!prefs.value("Dark/Global/MenuBar/Transparent").toBool())return 28;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *menu=config->findChild<QCheckBox *>("GlobalMenuBarTransparent");
        auto *custom=config->findChild<QCheckBox *>("KonsoleOverride");
        auto *toolbar=config->findChild<QCheckBox *>("KonsoleToolBarTransparent");
        auto *files=config->findChild<QCheckBox *>("FilesTransparent");
        if(!menu || !menu->isChecked() || !custom || !custom->isChecked()
           || !toolbar || !toolbar->isChecked() || !files || !files->isChecked())return 29;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *page=config->findChild<QCheckBox *>("DiscoverPageTransparent");
        auto *opacity=config->findChild<QLineEdit *>("DiscoverPageOpacity");
        auto *blur=config->findChild<QCheckBox *>("DiscoverPageBlur");
        auto *monitor=config->findChild<QCheckBox *>("SystemMonitorPageTransparent");
        auto *systemSettings=config->findChild<QCheckBox *>("SystemSettingsPageTransparent");
        if(!page || !opacity || !blur || !monitor || !systemSettings || systemSettings->isChecked() || page->isChecked() || monitor->isChecked()
           || !opacity->isEnabled() || blur->isEnabled())return 30;
        page->setChecked(true);
        opacity->setText(QStringLiteral("57"));
        blur->setChecked(false);
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 31;
        QSettings prefs(temp.filePath("Abstract/kirigami.ini"),QSettings::IniFormat);
        if(!prefs.value("Dark/Discover/Page/Transparent").toBool()
           || prefs.value("Dark/Discover/Page/Opacity").toInt()!=57
           || prefs.value("Dark/Discover/Page/Blur").toBool()
           || prefs.value("Dark/SystemMonitor/Page/Transparent").toBool())return 32;
        if(!QMetaObject::invokeMethod(config.get(),"defaults") || page->isChecked())return 33;
        if(!prefs.value("Dark/Discover/Page/Transparent").toBool())return 34;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *page=config->findChild<QCheckBox *>("DiscoverPageTransparent");
        auto *opacity=config->findChild<QLineEdit *>("DiscoverPageOpacity");
        if(!page || !page->isChecked() || !opacity || number(opacity)!=57)return 35;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *mode=config->findChild<QComboBox *>("ClientProfile");
        auto *opacity=config->findChild<QLineEdit *>("DiscoverPageOpacity");
        auto *page=config->findChild<QCheckBox *>("DiscoverPageTransparent");
        if(!mode || !opacity || !page || mode->currentIndex()!=0 || number(opacity)!=57)return 36;
        mode->setCurrentIndex(1);
        if(number(opacity)!=45 || page->isChecked())return 37;
        page->setChecked(true);opacity->setText(QStringLiteral("91"));
        mode->setCurrentIndex(0);
        if(number(opacity)!=57 || !page->isChecked())return 38;
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 39;
        QSettings prefs(temp.filePath("Abstract/kirigami.ini"),QSettings::IniFormat);
        if(prefs.value("Light/Discover/Page/Opacity").toInt()!=91 ||
           prefs.value("Dark/Discover/Page/Opacity").toInt()!=57)return 40;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *profile=config->findChild<QComboBox *>("ClientProfile");
        auto *master=config->findChild<QCheckBox *>("DiscoverEnableAll");
        auto *bulk=config->findChild<QLineEdit *>("DiscoverOverrideOpacity");
        auto *overrideAll=config->findChild<QPushButton *>("DiscoverOverrideAll");
        auto *page=config->findChild<QLineEdit *>("DiscoverPageOpacity");
        auto *sidebar=config->findChild<QLineEdit *>("DiscoverNavigationOpacity");
        auto *window=config->findChild<QCheckBox *>("DiscoverWindowTransparent");
        auto *pageEnabled=config->findChild<QCheckBox *>("DiscoverPageTransparent");
        auto *pageBlur=config->findChild<QCheckBox *>("DiscoverPageBlur");
        auto *monitor=config->findChild<QLineEdit *>("SystemMonitorPageOpacity");
        if(!profile || !master || !bulk || !overrideAll || !page || !sidebar || !window
           || !pageEnabled || !pageBlur || !monitor)return 41;
        // A mixed page must become all-enabled on the first click and all
        // disabled on the next, without resetting opacity or blur.
        if(master->checkState()!=Qt::PartiallyChecked)return 42;
        master->click();
        if(master->checkState()!=Qt::Checked || !window->isChecked() || !pageEnabled->isChecked())return 43;
        master->click();
        if(master->checkState()!=Qt::Unchecked || window->isChecked() || pageEnabled->isChecked()
           || number(page)!=57 || pageBlur->isChecked())return 44;
        // Actual keyboard editing, not setText(). Verify that Apply is
        // enabled before focus-out, including for single digit opacities.
        QPushButton apply;
        apply.setEnabled(false);
        if(!QObject::connect(config.get(),SIGNAL(changed(bool)),&apply,SLOT(setEnabled(bool))))return 45;
        // Restore the persisted baseline before testing dirty tracking.
        if(!QMetaObject::invokeMethod(config.get(),"load") || apply.isEnabled())return 46;
        if(!typeNumber(page,"6") || !apply.isEnabled() || number(page)!=6)return 47;
        // Typed override transfers all region values, even currently disabled
        // ones. Other app scopes and blur selections remain untouched.
        const int monitorBefore=number(monitor);
        if(!typeNumber(bulk,"12"))return 48;
        QFocusEvent leave(QEvent::FocusOut,Qt::MouseFocusReason);
        QCoreApplication::sendEvent(bulk,&leave);
        if(bulk->text()!="12")return 75;
        overrideAll->click();
        if(number(page)!=12 || number(sidebar)!=12 || pageBlur->isChecked()
           || number(monitor)!=monitorBefore || window->isChecked())return 49;
        if(!typeNumber(page,"19"))return 50;
        profile->setCurrentIndex(1);
        if(number(page)!=91 || number(bulk)!=45)return 51;
        QApplication::clipboard()->setText("0");
        bulk->selectAll();
        bulk->paste();
        if(bulk->text()!="0")return 52;
        QCoreApplication::sendEvent(bulk,&leave);
        overrideAll->click();
        master->click();
        if(number(page)!=0 || number(sidebar)!=0 || master->checkState()!=Qt::Checked)return 53;
        profile->setCurrentIndex(0);
        if(number(page)!=19 || number(sidebar)!=12 || number(bulk)!=12
           || master->checkState()!=Qt::PartiallyChecked)return 54;
        // Also check a typed, pending value supplied by an editor rather than
        // the cached value property. Save must read it even without focus-out.
        page->setText("8");
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 55;
        QSettings prefs(temp.filePath("Abstract/kirigami.ini"),QSettings::IniFormat);
        QSettings overrides(temp.filePath("Abstract/opacity-overrides.ini"),QSettings::IniFormat);
        if(prefs.value("Dark/Discover/Page/Opacity").toInt()!=8
           || prefs.value("Dark/Discover/Navigation/Opacity").toInt()!=12
           || prefs.value("Light/Discover/Page/Opacity").toInt()!=0
           || prefs.value("Dark/Discover/Window/Transparent").toBool()
           || !prefs.value("Light/Discover/Window/Transparent").toBool()
           || overrides.value("Dark/Discover").toInt()!=12 || overrides.value("Light/Discover").toInt()!=0)return 56;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *profile=config->findChild<QComboBox *>("ClientProfile");
        auto *page=config->findChild<QLineEdit *>("DiscoverPageOpacity");
        auto *bulk=config->findChild<QLineEdit *>("DiscoverOverrideOpacity");
        auto *dolphinMaster=config->findChild<QCheckBox *>("DolphinEnableAll");
        auto *dolphinBulk=config->findChild<QLineEdit *>("DolphinOverrideOpacity");
        auto *dolphinOverride=config->findChild<QPushButton *>("DolphinOverrideAll");
        auto *files=config->findChild<QLineEdit *>("FilesOpacity");
        auto *menu=config->findChild<QLineEdit *>("MenuBarOpacity");
        auto *global=config->findChild<QPushButton *>("GlobalWidgetsOverrideAll");
        auto *globalBulk=config->findChild<QLineEdit *>("GlobalWidgetsOverrideOpacity");
        auto *globalMenu=config->findChild<QLineEdit *>("GlobalMenuBarOpacity");
        auto *konsoleOverride=config->findChild<QPushButton *>("KonsoleOverrideAll");
        auto *konsoleBulk=config->findChild<QLineEdit *>("KonsoleOverrideOpacity");
        auto *konsoleMenu=config->findChild<QLineEdit *>("KonsoleMenuBarOpacity");
        if(!profile || !page || !bulk || !dolphinMaster || !dolphinBulk || !dolphinOverride || !files
           || !menu || !global || !globalBulk || !globalMenu || !konsoleOverride || !konsoleBulk || !konsoleMenu)return 57;
        if(number(page)!=8 || number(bulk)!=12)return 58;
        profile->setCurrentIndex(1);
        if(number(page)!=0 || number(bulk)!=0)return 59;
        profile->setCurrentIndex(0);
        // Same shared implementation covers Dolphin and each Qt Widgets
        // scope. Konsole's independent global inheritance flag stays intact.
        if(!typeNumber(dolphinBulk,"67"))return 60;
        dolphinOverride->click();
        if(number(files)!=67 || number(menu)!=67 || number(page)!=8)return 61;
        dolphinMaster->click();
        if(dolphinMaster->checkState()!=Qt::Checked)return 62;
        if(!typeNumber(globalBulk,"74"))return 63;
        global->click();
        if(!typeNumber(konsoleBulk,"77"))return 64;
        konsoleOverride->click();
        if(number(globalMenu)!=74 || number(konsoleMenu)!=77 || number(files)!=67)return 65;
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 66;
    }
    {
        std::unique_ptr<QWidget> config(factory(nullptr));
        auto *dark=config->findChild<QCheckBox *>("transparentTitlebar");
        auto *light=config->findChild<QCheckBox *>("LightTransparentTitlebar");
        auto *darkOpacity=config->findChild<QLineEdit *>("DarkTitlebarOpacity");
        auto *lightOpacity=config->findChild<QLineEdit *>("LightTitlebarOpacity");
        auto *lightBulk=config->findChild<QLineEdit *>("LightDecorationOverrideOpacity");
        auto *lightOverride=config->findChild<QPushButton *>("LightDecorationOverrideAll");
        auto *plasmaBulk=config->findChild<QLineEdit *>("DarkPlasmaOverrideOpacity");
        auto *plasmaOverride=config->findChild<QPushButton *>("DarkPlasmaOverrideAll");
        auto *plasmaPanel=config->findChild<QLineEdit *>("DarkpanelOpacity");
        auto *plasmaLightPanel=config->findChild<QLineEdit *>("LightpanelOpacity");
        auto *strength=config->findChild<QLineEdit *>("DarkBlurStrength");
        auto *plasmaMaster=config->findChild<QCheckBox *>("DarkPlasmaEnableAll");
        if(!dark || !light || !darkOpacity || !lightOpacity || !lightBulk || !lightOverride
           || !plasmaBulk || !plasmaOverride || !plasmaPanel || !plasmaLightPanel || !strength || !plasmaMaster)return 67;
        dark->setChecked(true);light->setChecked(false);
        if(!typeNumber(darkOpacity,"82") || !typeNumber(lightBulk,"96"))return 68;
        lightOverride->click();
        if(number(lightOpacity)!=96 || number(darkOpacity)!=82)return 69;
        if(!QMetaObject::invokeMethod(config.get(),"save"))return 70;
        QSettings prefs(path,QSettings::IniFormat);
        if(!prefs.value("Decoration/DarkTransparent").toBool()
           || prefs.value("Decoration/LightTransparent",false).toBool()
           || prefs.value("Decoration/DarkOpacity").toInt()!=82
           || prefs.value("Decoration/LightOpacity").toInt()!=96)return 71;
        // Exercise Plasma's UI separately, without invoking the installed
        // theme generator from an uninstalled build tree.
        const int other=number(plasmaLightPanel),blurBefore=number(strength);
        if(!typeNumber(plasmaBulk,"64"))return 72;
        plasmaOverride->click();
        if(number(plasmaPanel)!=64 || number(plasmaLightPanel)!=other || number(strength)!=blurBefore)return 73;
        plasmaMaster->click();
        if(plasmaMaster->checkState()!=Qt::Checked)return 74;
    }
    // Decoration and client glass changes must not generate a Plasma style.
    if (QFileInfo::exists(temp.filePath("Abstract/transparency.ini"))) return 16;
    return 0;
}

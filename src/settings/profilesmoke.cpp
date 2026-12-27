// SPDX-License-Identifier: GPL-3.0-or-later
#include "../common/widgetsettings.h"
#include "../common/quicksettings.h"
#include "../common/decorationsettings.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <utility>

int main(int argc,char **argv)
{
    using namespace Abstract;
    QTemporaryDir tmp;
    if(!tmp.isValid())return 1;
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    QCoreApplication app(argc,argv);
    auto dark=readDolphinValues(ProfileMode::Dark), light=readDolphinValues(ProfileMode::Light);
    const auto files=size_t(DolphinSurface::Files), menu=size_t(DolphinSurface::MenuBar);
    for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
        if(titlebarDefaults(mode)!=TitlebarValue{false,false,45})return 2;
        for(const auto &value:readDolphinValues(mode))
            if(value.opacity!=45 || value.enabled || !value.blur)return 2;
        const auto widgets=readWidgetValues(mode);
        if(widgets.overrideKonsole)return 2;
        for(auto region:widgetRegions) {
            for(const auto *values:{&widgets.global,&widgets.konsole}) {
                const auto &value=(*values)[size_t(region)];
                if(value.opacity!=45 || value.enabled || !value.blur)return 2;
            }
        }
        for(const auto &profile:readQuickValues(mode))
            for(const auto &value:profile)
                if(value.opacity!=45 || value.enabled || !value.blur)return 2;
    }
    {
        QSettings legacy(dolphinConfigPath(),QSettings::IniFormat);
        legacy.setValue("Files/Transparent",true);legacy.setValue("Files/Opacity",62);
        legacy.sync();
    }
    dark=readDolphinValues(ProfileMode::Dark);light=readDolphinValues(ProfileMode::Light);
    if(!dark[files].enabled || !light[files].enabled || dark[files].opacity!=62 || light[files].opacity!=62)return 3;
    dark[files].opacity=71;light[files].opacity=93;
    if(!writeDolphinValues(dark,ProfileMode::Dark) || !writeDolphinValues(light,ProfileMode::Light))return 4;
    if(readDolphinValues(ProfileMode::Dark)!=dark || readDolphinValues(ProfileMode::Light)!=light)return 5;
    auto widgets=readWidgetValues(ProfileMode::Light);widgets.global[menu]={true,false,84};
    if(!writeWidgetValues(widgets,ProfileMode::Light) || readWidgetValues(ProfileMode::Dark).global[menu].opacity!=45
       || readWidgetValues(ProfileMode::Light)!=widgets)return 6;
    auto quick=readQuickValues(ProfileMode::Dark);
    quick[0][size_t(QuickRegion::Cards)]={true,true,12};
    quick[size_t(QuickApplication::SystemSettings)][size_t(QuickRegion::Page)]={true,true,0};
    if(!writeQuickValues(quick,ProfileMode::Dark) || readQuickValues(ProfileMode::Dark)!=quick
       || readQuickValues(ProfileMode::Light)[0][size_t(QuickRegion::Cards)].opacity!=45
       || quickEnabled(readQuickValues(ProfileMode::Light)[size_t(QuickApplication::SystemSettings)]))return 7;
    // Low values must round-trip in both profiles without changing the
    // existing 30% floor for the independent Qt Widgets/Dolphin settings.
    auto lightQuick=readQuickValues(ProfileMode::Light);
    lightQuick[0][size_t(QuickRegion::Cards)]={true,true,9};
    if(!writeQuickValues(lightQuick,ProfileMode::Light) || readQuickValues(ProfileMode::Light)!=lightQuick
       || readQuickValues(ProfileMode::Dark)!=quick)return 12;
    QSettings globals(tmp.filePath("kdeglobals"),QSettings::IniFormat);
    globals.setValue("General/ColorScheme","AbstractLight");globals.sync();
    if(currentProfileMode()!=ProfileMode::Light || readDolphinValues()!=light)return 8;
    globals.setValue("General/ColorScheme","AbstractDark");globals.sync();
    if(currentProfileMode()!=ProfileMode::Dark || readDolphinValues()!=dark)return 9;
    // KDE writes a literal [General] group, not QSettings' [%General].
    for(const auto &[id,mode]:{std::pair{"AbstractCustomRoseLight",ProfileMode::Light},
                              std::pair{"AbstractCustomWineDark",ProfileMode::Dark}}) {
        QFile kdeglobals(tmp.filePath("kdeglobals"));
        if(!kdeglobals.open(QIODevice::WriteOnly|QIODevice::Truncate)
           || kdeglobals.write(QByteArray("[General]\nColorScheme=")+id+"\n")<0)return 13;
        kdeglobals.close();
        if(currentProfileMode()!=mode || abstractSchemeProfile(id)!=mode ||
           readDolphinValues()!=(mode==ProfileMode::Light?light:dark))return 14;
    }
    if(abstractSchemeProfile("UnrelatedLight") || abstractSchemeProfile("AbstractRed"))return 15;
    // Existing global titlebar flags migrate by fallback, with no change to
    // either profile until that profile is explicitly saved.
    QSettings decoration(tmp.filePath("abstractdecorationrc"),QSettings::IniFormat);
    decoration.beginGroup("Decoration");
    decoration.setValue("Transparent",true);decoration.setValue("Blur",true);
    decoration.setValue("DarkOpacity",83);decoration.setValue("LightOpacity",96);
    if(readTitlebarValue(decoration,ProfileMode::Dark)!=TitlebarValue{true,true,83}
       || readTitlebarValue(decoration,ProfileMode::Light)!=TitlebarValue{true,true,96})return 10;
    writeTitlebarValue(decoration,ProfileMode::Dark,{false,false,79});
    if(readTitlebarValue(decoration,ProfileMode::Dark)!=TitlebarValue{false,false,79}
       || readTitlebarValue(decoration,ProfileMode::Light)!=TitlebarValue{true,true,96}
       || !decoration.value("Transparent").toBool())return 11;
    return 0;
}

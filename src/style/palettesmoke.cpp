// SPDX-License-Identifier: GPL-3.0-or-later
#include "../common/abstractpalette.h"
#include "palettefixture.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDebug>

int main(int argc,char **argv)
{
    using namespace Abstract;
    QTemporaryDir tmp;
    if(!tmp.isValid())return 1;
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    qputenv("XDG_DATA_HOME",(tmp.path()+"/data").toUtf8());
    QGuiApplication app(argc,argv);
    for(bool light:{false,true}) {
        // Deliberately use invented IDs to prove there is no red whitelist.
        const QString id=light?"AbstractCustomRoseLight":"AbstractCustomWineDark";
        if(!Test::installScheme(tmp.path(),id,light))return 2;
        Palette::selected().reload();
        auto p=Test::tintedPalette(QPalette(),light);
        const auto *scheme=Palette::match(p);
        if(!scheme || scheme->mode!=(light?ProfileMode::Light:ProfileMode::Dark)
           || currentProfileMode()!=scheme->mode || selectedColorScheme()!=id)return 3;
        if(scheme->header(true)!=p.color(QPalette::Active,QPalette::Button)
           || scheme->header(false)!=QColor(light?"#d7bbc2":"#60434c")
           || scheme->text(true)!=p.color(QPalette::Active,QPalette::WindowText)
           || Palette::matchHeader(scheme->header(true),scheme->text(true))!=scheme)return 4;
        const auto original=p;
        Palette::applyInactive(p);
        if(p.color(QPalette::Inactive,QPalette::Window)!=QColor(light?"#e7d6d9":"#5b454b")
           || p.color(QPalette::Inactive,QPalette::Base)!=QColor(light?"#f3e6e8":"#4e3c42")
           || p.color(QPalette::Inactive,QPalette::AlternateBase)!=QColor(light?"#ecdce0":"#544148")
           || p.color(QPalette::Inactive,QPalette::Highlight)!=QColor(light?"#dfbcc6":"#674b54")
           || p.color(QPalette::Inactive,QPalette::Button)!=scheme->header(false)
           || p.color(QPalette::Inactive,QPalette::Text)!=QColor(light?"#a0a0a0":"#b8b8b8"))return 5;
        for(int i=0;i<QPalette::NColorRoles;++i)
            if(p.color(QPalette::Active,QPalette::ColorRole(i))!=original.color(QPalette::Active,QPalette::ColorRole(i)))return 6;
        // A custom application with different view/background colors is
        // not enrolled merely because an Abstract scheme is selected.
        p.setColor(QPalette::Active,QPalette::Base,QColor("#123456"));
        if(Palette::match(p))return 7;
        const auto untouched=p;
        Palette::applyInactive(p);
        if(p!=untouched)return 8;
    }
    // Same RGB values under a foreign scheme name must not opt in.
    if(!Test::installScheme(tmp.path(),"ForeignRoseLight",true))return 9;
    Palette::selected().reload();
    if(abstractSchemeProfile("ForeignRoseLight") || abstractSchemeProfile("../AbstractDark")
       || abstractSchemeProfile("AbstractDark.extra") || Palette::match(Test::tintedPalette(QPalette(),true)))return 10;
    // The original neutral palettes retain their inactive colors.
    for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
        const auto &legacy=Palette::legacy(mode);
        QPalette p;
        p.setColor(QPalette::Active,QPalette::Base,legacy.base);
        p.setColor(QPalette::Active,QPalette::Window,legacy.window);
        p.setColor(QPalette::Active,QPalette::Button,legacy.button);
        if(Palette::match(p)!=&legacy)return 11;
        Palette::applyInactive(p);
        if(p.color(QPalette::Inactive,QPalette::Button)!=legacy.inactiveHeader)return 12;
    }
    return 0;
}

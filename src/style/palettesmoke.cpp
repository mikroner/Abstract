// SPDX-License-Identifier: GPL-3.0-or-later
#include "../common/abstractpalette.h"
#include "palettefixture.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdio>

namespace {
int fail(int code,const char *message)
{
    std::fprintf(stderr,"abstract-palette-smoke[%d]: %s\n",code,message);
    return code;
}
}
int main(int argc,char **argv)
{
    using namespace Abstract;
    QTemporaryDir tmp;
    if(!tmp.isValid())return fail(1,"Temporary test directory unavailable");
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    qputenv("XDG_DATA_HOME",(tmp.path()+"/data").toUtf8());
    QGuiApplication app(argc,argv);
    // Exercise literal color decoding independently of scheme lookup and
    // verify that invalid colors select the supplied fallback.
    const QColor fallback("#123456");
    if(Palette::parseColor("59,37,43")!=QColor("#3b252b")
       || Palette::parseColor(" 59, 37, 43, 128 ")!=QColor(59,37,43,128)
       || Palette::parseColor("#60434c")!=QColor("#60434c")
       || Palette::parseColor("256,37,43",fallback)!=fallback
       || Palette::parseColor("59,x,43",fallback)!=fallback
       || Palette::parseColor("59,37",fallback)!=fallback
       || Palette::parseColor("",fallback)!=fallback
       || Palette::parseColor("not a color").isValid())
        return fail(13,"KDE RGB/RGBA decoding or malformed-color fallback");
    for(bool light:{false,true}) {
        // Deliberately use invented IDs to prove there is no red whitelist.
        const QString id=light?"AbstractCustomRoseLight":"AbstractCustomWineDark";
        if(!Test::installScheme(tmp.path(),id,light))return fail(2,"Could not create fixture");
        const auto mode=light?ProfileMode::Light:ProfileMode::Dark;
        const auto path=tmp.path()+"/data/color-schemes/"+id+".colors";
        const auto direct=Palette::readScheme(path,mode);
        if(!direct) {
            std::fprintf(stderr,"Scheme file: %s\n",qPrintable(path));
            return fail(14,"Could not decode required palette groups from the fixture");
        }
        const auto located=QStandardPaths::locate(QStandardPaths::GenericDataLocation,"color-schemes/"+id+".colors");
        if(located!=path) {
            std::fprintf(stderr,"Expected: %s; located: %s\n",qPrintable(path),qPrintable(located));
            return fail(15,"Scheme discovery returned a different path");
        }
        Palette::selected().reload();
        auto p=Test::tintedPalette(QPalette(),light);
        const auto *scheme=Palette::match(p);
        if(!direct->matches(p))return fail(16,"Decoded active palette differs from the fixture");
        if(!scheme || scheme->mode!=mode || currentProfileMode()!=scheme->mode || selectedColorScheme()!=id) {
            std::fprintf(stderr,"Expected ID: %s; selected ID: %s; cache populated: %s\n",
                         qPrintable(id),qPrintable(selectedColorScheme()),Palette::selected().colors?"yes":"no");
            return fail(3,"Selected scheme or profile does not match the fixture");
        }
        if(scheme->header(true)!=p.color(QPalette::Active,QPalette::Button)
           || scheme->header(false)!=QColor(light?"#d7bbc2":"#60434c")
           || scheme->text(true)!=p.color(QPalette::Active,QPalette::WindowText)
           || Palette::matchHeader(scheme->header(true),scheme->text(true))!=scheme)return fail(4,"Header colors, text colors or compositor match");
        const auto original=p;
        Palette::applyInactive(p);
        if(p.color(QPalette::Inactive,QPalette::Window)!=QColor(light?"#e7d6d9":"#5b454b")
           || p.color(QPalette::Inactive,QPalette::Base)!=QColor(light?"#f3e6e8":"#4e3c42")
           || p.color(QPalette::Inactive,QPalette::AlternateBase)!=QColor(light?"#ecdce0":"#544148")
           || p.color(QPalette::Inactive,QPalette::Highlight)!=QColor(light?"#dfbcc6":"#674b54")
           || p.color(QPalette::Inactive,QPalette::Button)!=scheme->header(false)
           || p.color(QPalette::Inactive,QPalette::Text)!=QColor(light?"#a0a0a0":"#b8b8b8"))return fail(5,"Inactive palette roles do not match the scheme");
        for(int i=0;i<QPalette::NColorRoles;++i)
            if(p.color(QPalette::Active,QPalette::ColorRole(i))!=original.color(QPalette::Active,QPalette::ColorRole(i)))return fail(6,"Inactive recoloring altered an active palette role");
        // A custom application with different view/background colors is
        // not enrolled merely because an Abstract scheme is selected.
        p.setColor(QPalette::Active,QPalette::Base,QColor("#123456"));
        if(Palette::match(p))return fail(7,"A custom application palette was incorrectly recognized");
        const auto untouched=p;
        Palette::applyInactive(p);
        if(p!=untouched)return fail(8,"An unmatched palette was changed");
    }
    // Same RGB values under a foreign scheme name must not opt in.
    if(!Test::installScheme(tmp.path(),"ForeignRoseLight",true))return fail(9,"Could not create foreign-scheme fixture");
    Palette::selected().reload();
    if(abstractSchemeProfile("ForeignRoseLight") || abstractSchemeProfile("../AbstractDark")
       || abstractSchemeProfile("AbstractDark.extra") || Palette::match(Test::tintedPalette(QPalette(),true)))return fail(10,"Foreign scheme or invalid ID was recognized");
    // The original neutral palettes retain their inactive colors.
    for(auto mode:{ProfileMode::Dark,ProfileMode::Light}) {
        const auto &legacy=Palette::legacy(mode);
        QPalette p;
        p.setColor(QPalette::Active,QPalette::Base,legacy.base);
        p.setColor(QPalette::Active,QPalette::Window,legacy.window);
        p.setColor(QPalette::Active,QPalette::Button,legacy.button);
        if(Palette::match(p)!=&legacy)return fail(11,"Original neutral palette fallback was not recognized");
        Palette::applyInactive(p);
        if(p.color(QPalette::Inactive,QPalette::Button)!=legacy.inactiveHeader)return fail(12,"Original neutral inactive header color changed");
    }
    return 0;
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QPalette>
#include <QColor>

namespace Abstract::Palette {
enum class Mode { Other, Light, Dark };
inline Mode mode(const QPalette &p)
{
    const QColor win=p.color(QPalette::Active,QPalette::Window);
    const QColor base=p.color(QPalette::Active,QPalette::Base);
    const QColor button=p.color(QPalette::Active,QPalette::Button);
    if(base==QColor("#1c1c1c") && (win==QColor("#252525") || button==QColor("#353535")))
        return Mode::Dark;
    if(base==QColor("#ffffff") && (win==QColor("#ededed") || button==QColor("#dedede")))
        return Mode::Light;
    return Mode::Other;
}
inline QColor header(Mode m,bool active)
{
    return QColor(m==Mode::Dark?(active?"#353535":"#555555"):(active?"#dedede":"#d2d2d2"));
}
inline QColor text(Mode m,bool active)
{
    return QColor(m==Mode::Dark?(active?"#ededed":"#b8b8b8"):(active?"#262626":"#a0a0a0"));
}
inline void applyInactive(QPalette &p)
{
    const auto m=mode(p);
    if(m==Mode::Other)return;
    const bool dark=m==Mode::Dark;
    const auto set=[&](QPalette::ColorRole role,const QColor &c) {p.setColor(QPalette::Inactive,role,c);};
    set(QPalette::Window,QColor(dark?"#454545":"#e1e1e1"));
    set(QPalette::Base,QColor(dark?"#3c3c3c":"#f3f3f3"));
    set(QPalette::AlternateBase,QColor(dark?"#424242":"#ebebeb"));
    set(QPalette::Button,header(m,false));
    set(QPalette::ToolTipBase,header(m,false));
    set(QPalette::Highlight,QColor(dark?"#49616f":"#d5e4ed"));
    for(auto role:{QPalette::WindowText,QPalette::Text,QPalette::ButtonText,
                   QPalette::ToolTipText,QPalette::PlaceholderText,QPalette::HighlightedText,
                   QPalette::BrightText,QPalette::Link,QPalette::LinkVisited})
        set(role,text(m,false));
}
}

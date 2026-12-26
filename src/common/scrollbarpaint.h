// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QPainter>
#include <QColor>
#include <algorithm>

namespace Abstract {
// The track is the surrounding pane, not a second rounded button. Replace
// its alpha so an opaque parent or repeated paint cannot accumulate tint.
inline void paintScrollbar(QPainter *p,const QRect &track,const QRect &thumb,
                           QColor background,QColor ink,int opacity,
                           bool enabled,bool hovered,bool pressed)
{
    p->save();
    p->setCompositionMode(QPainter::CompositionMode_Source);
    background.setAlphaF(std::clamp(opacity,0,100)/100.);
    p->fillRect(track,background);
    if(!thumb.isEmpty()) {
        p->setCompositionMode(QPainter::CompositionMode_SourceOver);
        p->setRenderHint(QPainter::Antialiasing);
        ink.setAlphaF(!enabled?.15:pressed?.48:hovered?.38:.28);
        p->setPen(Qt::NoPen);p->setBrush(ink);
        const qreal radius=qMin(thumb.width(),thumb.height())/2.;
        p->drawRoundedRect(QRectF(thumb),radius,radius);
    }
    p->restore();
}
}

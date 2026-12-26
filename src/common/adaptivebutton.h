// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
namespace Abstract {
inline QColor adaptiveTint(QColor ink,bool enabled,bool pressed,bool checked,bool hovered)
{
    ink.setAlphaF(!enabled?.015:pressed?.22:checked?.25:hovered?.15:.045);
    return ink;
}
}

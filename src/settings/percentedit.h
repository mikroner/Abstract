// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QIntValidator>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <algorithm>

namespace Abstract {
// A normal text field, not a spin box. In particular, never setText() in
// response to typing: doing so can reset the selection/caret or invalidate a
// partially entered number. The displayed text is the source of truth.
class PercentEdit final : public QLineEdit {
public:
    explicit PercentEdit(int minimum,QWidget *parent=nullptr)
        :QLineEdit(parent),m_minimum(minimum),m_lastValue(minimum)
    {
        auto *validator=new QIntValidator(minimum,100,this);
        auto locale=QLocale::c();
        locale.setNumberOptions(QLocale::RejectGroupSeparator);
        validator->setLocale(locale);
        setValidator(validator);
        setAlignment(Qt::AlignRight);
        setMaximumWidth(96);
        setText(QString::number(minimum));
        connect(this,&QLineEdit::textChanged,this,[this](const QString &text) {
            bool ok=false;
            const int v=text.toInt(&ok);
            if(ok && v>=m_minimum && v<=100)m_lastValue=v;
        });
    }

    int value() const
    {
        bool ok=false;
        const int v=text().toInt(&ok);
        return ok?std::clamp(v,m_minimum,100):m_lastValue;
    }

    void setValue(int value)
    {
        m_lastValue=std::clamp(value,m_minimum,100);
        setText(QString::number(m_lastValue));
    }

    void commit() { setValue(value()); }

protected:
    void focusOutEvent(QFocusEvent *event) override
    {
        commit();
        QLineEdit::focusOutEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if(event->key()==Qt::Key_Return || event->key()==Qt::Key_Enter) {
            commit();
            event->accept();
            return;
        }
        // Retain convenient one-percent keyboard steps without forcing
        // users to click tiny arrow buttons.
        if(event->modifiers()==Qt::NoModifier &&
           (event->key()==Qt::Key_Up || event->key()==Qt::Key_Down)) {
            setValue(value()+(event->key()==Qt::Key_Up?1:-1));
            event->accept();
            return;
        }
        QLineEdit::keyPressEvent(event);
    }

private:
    int m_minimum;
    int m_lastValue;
};
}

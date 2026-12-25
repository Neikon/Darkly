//////////////////////////////////////////////////////////////////////////////
// darklystackedwidgetdata.cpp
// data container for QStackedWidget transition
// -------------------
//
// Copyright (c) 2009 Hugo Pereira Da Costa <hugo.pereira@free.fr>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to
// deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
// sell copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
// IN THE SOFTWARE.
//////////////////////////////////////////////////////////////////////////////

#include "darklystackedwidgetdata.h"

namespace Darkly
{

//______________________________________________________
StackedWidgetData::StackedWidgetData(QObject *parent, QStackedWidget *target, int duration)
    : TransitionData(parent, target, duration)
    , _target(target)
    , _index(target->currentIndex())
{
    // configure transition
    connect(_target.data(), &QObject::destroyed, this, &StackedWidgetData::targetDestroyed);
    connect(_target.data(), SIGNAL(currentChanged(int)), SLOT(animate()));

    // disable focus
    transition().data()->setAttribute(Qt::WA_TransparentForMouseEvents);

    setMaxRenderTime(50);
}

//___________________________________________________________________
bool StackedWidgetData::initializeAnimation()
{
    if (!_target)
        return false;

    const int previous = _index;
    _index = _target->currentIndex();
    if (previous == _index)
        return false;

    auto overlay = transition().data();
    const auto incoming = _target->currentWidget();
    const auto outgoing = _target->widget(previous);
    overlay->endAnimation();
    overlay->hide();

    if (!enabled() || !_target->isVisible() || !incoming || !outgoing)
        return false;

    startClock();
    overlay->setOpacity(0);
    overlay->setGeometry(incoming->geometry());
    overlay->setStartPixmap(overlay->grab(outgoing));
    overlay->setEndPixmap(overlay->grab(incoming));
    const bool forward = _index > previous;
    const bool rtl = _target->layoutDirection() == Qt::RightToLeft;
    overlay->setDirection(forward != rtl ? 1 : -1);
    return !slow() && !overlay->startPixmap().isNull() && !overlay->endPixmap().isNull();
}

//___________________________________________________________________
bool StackedWidgetData::animate()
{
    // initialize animation
    if (!initializeAnimation())
        return false;

    // show transition widget
    transition().data()->show();
    transition().data()->raise();
    transition().data()->animate();
    return true;
}

//___________________________________________________________________
void StackedWidgetData::finishAnimation()
{
    // disable updates on currentWidget
    if (_target && _target.data()->currentWidget()) {
        _target.data()->currentWidget()->setUpdatesEnabled(false);
    }

    // hide transition
    transition().data()->hide();

    // reenable updates and repaint
    if (_target && _target.data()->currentWidget()) {
        _target.data()->currentWidget()->setUpdatesEnabled(true);
        _target.data()->currentWidget()->repaint();
    }

    // invalidate start widget
    transition().data()->resetStartPixmap();
    transition().data()->resetEndPixmap();
}

//___________________________________________________________________
void StackedWidgetData::targetDestroyed()
{
    setEnabled(false);
    _target.clear();
}

}

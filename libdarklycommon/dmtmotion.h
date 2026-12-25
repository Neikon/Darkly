// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KConfigGroup>
#include <KSharedConfig>
#include <QtGlobal>

#include <cmath>

namespace Darkly
{
inline int desktopAnimationDuration(int duration)
{
    const KConfigGroup desktop(KSharedConfig::openConfig(QStringLiteral("kdeglobals")), QStringLiteral("KDE"));
    const auto factor = qBound(0.0, desktop.readEntry("AnimationDurationFactor", 1.0), 10.0);
    return qRound(duration * factor);
}

inline qreal springProgress(qreal time)
{
    constexpr qreal rate = 6.63835;
    return qBound<qreal>(0, (1 - (1 + rate * time) * std::exp(-rate * time)) / 0.99, 1);
}
}

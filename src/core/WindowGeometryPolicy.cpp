// SPDX-License-Identifier: GPL-3.0-or-later
#include "WindowGeometryPolicy.h"

WindowGeometryState fitWindowGeometry(const WindowGeometryState &stored, QSize minimum, QSize fallback,
                                      const QRect &available)
{
    WindowGeometryState fitted = stored;
    QSize size = stored.size.isValid() && !stored.size.isEmpty() ? stored.size : fallback;
    if (available.isValid()) {
        size = size.boundedTo(available.size());
    }
    fitted.size = size.expandedTo(minimum);

    if (fitted.position && available.isValid() && !available.contains(*fitted.position)) {
        fitted.position.reset();
    }
    return fitted;
}

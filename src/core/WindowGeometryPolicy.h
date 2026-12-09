// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPoint>
#include <QRect>
#include <QSize>

#include <optional>

// Stored main window geometry (ADR-003: QSettings group "window"). No position = let the window manager place it
// (always the case on Wayland, where clients cannot read or set their position).
struct WindowGeometryState
{
    QSize size;
    std::optional<QPoint> position;
    bool maximized = false;

    friend bool operator==(const WindowGeometryState &, const WindowGeometryState &) = default;
};

// Geometry to apply at start-up (NFR-14: minimum 1024x640):
// - an invalid (missing) stored size falls back to `fallback`;
// - the size is shrunk to the available screen area if a valid one is given, but never below `minimum`;
// - a stored position is kept only if it lies inside the available area (a disconnected monitor would otherwise
//   leave the window off screen).
[[nodiscard]] WindowGeometryState fitWindowGeometry(const WindowGeometryState &stored, QSize minimum, QSize fallback,
                                                    const QRect &available);

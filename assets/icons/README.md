<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# UI icons

Subset of [Lucide](https://lucide.dev) 1.8.0 (ISC, see `LICENSE-lucide.txt`; some shapes derive from Feather, MIT,
listed in the same file). File name = Lucide icon name.

Changes from upstream (docs/03-design.md, "QML'e aktarım kuralları" 6):
- `stroke-width` 1.8 instead of 2.
- `stroke` is white (`#FFFFFF`) instead of `currentColor`: `qml/components/AppIcon.qml` tints the icon with
  `MultiEffect` colorization, which needs a white source.

Add an icon: copy its node list from Lucide's `icons/<name>.js` (or the SVG) with the same attributes, then list the
file in `qml/CMakeLists.txt` (`makara_icons` resources).

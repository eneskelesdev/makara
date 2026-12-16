<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Third-party components

Makara is licensed under **GPL-3.0-or-later** (see `LICENSE`). It uses the following components, all taken
from Ubuntu 26.04 packages at build/run time (nothing is vendored, ADR-001). The About screen (US-025) shows this list.

| Component | Version | License | Use |
|---|---|---|---|
| Qt (Core, Gui, Qml, Quick, Quick Controls, SQL, Network, DBus, Svg) | 6.10 | LGPL-3.0-only / GPL-2.0-or-later / GPL-3.0-only | Application framework, UI, database, HTTP |
| libmpv (mpv) | 0.41 | GPL-2.0-or-later (Ubuntu build links GPL FFmpeg components) | Video playback |
| FFmpeg (via libmpv) | 8.0 | GPL-2.0-or-later (Ubuntu build) | Decoding |
| MpvQt | 1.1.1 | LGPL-2.1-only or LGPL-3.0-only (KDE e.V. accepted) | libmpv integration with Qt Quick |
| QtKeychain | 0.15 | BSD-3-Clause | Secret storage (GNOME Keyring) |
| libudev (systemd) | 259 | LGPL-2.1-or-later | Disk identity (filesystem UUID) |
| SQLite (via Qt SQL) | 3.x | Public domain | Local database |
| Lucide icons | 1.8.0 | ISC (`assets/icons/LICENSE-lucide.txt`) | UI icons |
| Ubuntu Sans font | — | Ubuntu Font Licence 1.0 | UI font, used from the system (not embedded) |

## Data and logo attribution
- **TMDB:** "This product uses the TMDB API but is not endorsed or certified by TMDB." The TMDB logo is used under
  TMDB's terms of use (attribution requirement, non-commercial use); it is not covered by the licenses above.
  `assets/tmdb/tmdb-logo.svg` is "Primary short (blue)" from <https://www.themoviedb.org/about/logos-attribution>,
  downloaded 2026-12-16 and unchanged.

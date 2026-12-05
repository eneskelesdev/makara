# ADR-009: Lisans: GPL-3.0-or-later

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
NFR-15: Açık kaynak, GPL uyumlu lisans; kesin karar architect'te. Bağımlılıkların lisansları (Ubuntu paketleri):
- libmpv 0.41 (Ubuntu derlemesi): GPLv2+ (FFmpeg GPL bileşenleriyle, x264/x265 dahil derlendiği için pratikte GPL).
- MpvQt 1.1.1: LGPL-2.1-only veya LGPL-3.0-only (KDE kabul edilmiş LGPL).
- Qt 6.10: LGPL-3.0 / GPL (açık kaynak sürüm).
- QtKeychain: BSD-3-Clause. libudev: LGPL-2.1+. SQLite: public domain.
- Lucide ikonları: ISC. Ubuntu Sans yazı tipi: sistemden kullanılır (Ubuntu Font Licence), gömülmez.
- TMDB logosu: TMDB'nin kullanım kurallarına tabi (lisans değil, atıf şartı; US-025).

## Karar
Uygulama **GPL-3.0-or-later** ile lisanslanır. Repo kökünde `LICENSE` (GPL-3.0 tam metni), her kaynak dosyada
`SPDX-License-Identifier: GPL-3.0-or-later` başlığı, `THIRD_PARTY.md` dosyasında bileşen ve lisans listesi (Hakkında
ekranı US-025 bu listeyi gösterir). Lucide SVG'leri `assets/icons/LICENSE-lucide.txt` ile birlikte kopyalanır.

## Değerlendirilen alternatifler
- **GPL-2.0-or-later:** Uyumlu ama LGPL-3.0-only (Qt, MpvQt seçeneği) ile GPLv2-only kombinasyonu sorunlu olabilir; GPLv3 daha temiz.
- **MIT/BSD (izin verici):** Dağıtılan ikili libmpv (GPL) ile bağlandığından bütün eser GPL koşullarına tabi olur; yanıltıcı olur.
- **LGPL mpv derlemesi + izin verici lisans:** Kendi FFmpeg/mpv derlemesi gerekir; kişisel proje için gereksiz yük.

## Sonuçlar (artı/eksi)
- Artı: Tüm bağımlılıklarla uyumlu; Flathub yayını ileride sorun çıkarmaz.
- Eksi: Kapalı kaynak/ticari kullanım kapalı (kapsam dışı zaten).
- TMDB şartları ayrıca geçerlidir: ticari olmayan kullanım + atıf.

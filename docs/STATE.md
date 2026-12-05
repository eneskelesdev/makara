# Proje Durumu: Masaüstü Video Player

```yaml
phase: research          # idea | research | product | design | architecture | build | done
status: awaiting_approval # in_progress | awaiting_approval | needs_revision | approved
has_ui: unknown          # yes | no | unknown (G2'de netleşir)
current_batch: null      # build aşamasında: 1, 2, ...
```

## Kapılar

| Kapı | Doküman | Durum | Tarih | Not |
|---|---|---|---|---|
| G1 Research | docs/01-research.md | bekliyor | | |
| G2 Product | docs/02-product.md | bekliyor | | |
| G3 Design | docs/03-design.md | bekliyor | | |
| G4 Architecture | docs/04-architecture.md | bekliyor | | |

## Batch'ler

| Batch | Görevler | Durum | Dal | Rapor |
|---|---|---|---|---|

## Açık sorular (kullanıcı için)

- Stack: Önerilen Qt6/QML + libmpv (C++) kabul mü, yoksa Rust/GTK4 veya Flutter tercihi var mı?
- Görsel yön: masaüstü ortamının yerel görünümü mü (libadwaita/Breeze), Infuse benzeri özel/sinematik görünüm mü?
- Altyazı indirme (OpenSubtitles) MVP'ye girsin mi? (öneri: v0.2)
- TMDB API anahtarı: uygulamaya gömülü mü, kullanıcı kendi anahtarını mı girsin?
- Arşiv nerede: yerel disk mi, NAS/ağ paylaşımı mı?
- Dağıtım hedefi: sadece kendi makinen mi, ileride Flathub mı?

## Karar günlüğü

- 2026-12-05: Proje başlatıldı. Motivasyon: modern arayüz + kütüphane yönetimi + altyazı/izleme araçları. Platform: Linux öncelikli.
- 2026-12-05: Geliştirme ortamı tespit edildi: Ubuntu GNOME, Wayland; hibrit GPU (Intel UHD + NVIDIA RTX 2070 Super Mobile). Donanım hızlandırma testi bu kombinasyonda yapılmalı.
- 2026-12-05: Araştırma tamamlandı, öneri DEVAM (Qt6/QML + libmpv). G1 onayı bekleniyor.

# Proje Durumu: Masaüstü Video Player

```yaml
phase: product           # idea | research | product | design | architecture | build | done
status: awaiting_approval # in_progress | awaiting_approval | needs_revision | approved
has_ui: yes              # yes | no | unknown (G2'de netleşir)
current_batch: null      # build aşamasında: 1, 2, ...
```

## Kapılar

| Kapı | Doküman | Durum | Tarih | Not |
|---|---|---|---|---|
| G1 Research | docs/01-research.md | onaylandı | 2026-12-05 | Qt6/QML + C++; poster ağırlıklı görünüm; altyazı indirme dahil; arşiv harici disk |
| G2 Product | docs/02-product.md | bekliyor | | |
| G3 Design | docs/03-design.md | bekliyor | | |
| G4 Architecture | docs/04-architecture.md | bekliyor | | |

## Batch'ler

| Batch | Görevler | Durum | Dal | Rapor |
|---|---|---|---|---|

## Açık sorular (kullanıcı için)

- Harici disk farklı bir yola bağlanırsa klasör çevrimdışı görünür. Disk UUID ile tanınması MVP'ye girsin mi?
- İndirilen altyazılar uygulama veri dizininde mi kalsın (öneri), video yanına `Film.tr.srt` olarak mı yazılsın?
- OpenSubtitles Should mı kalsın, Must mı olsun?
- %90 izlendi eşiği ayarlanabilir olsun mu?
- Sonraki bölümü otomatik oynatma (US-031) Could'dan Should'a çıksın mı?
- Arayüz dili: sadece Türkçe mi, İngilizce de mi?
- Dağıtım hedefi cevaplanmadı; sadece kendi makinen varsayıldı.

## Karar günlüğü

- 2026-12-05: Proje başlatıldı. Motivasyon: modern arayüz + kütüphane yönetimi + altyazı/izleme araçları. Platform: Linux öncelikli.
- 2026-12-05: Geliştirme ortamı tespit edildi: Ubuntu GNOME, Wayland; hibrit GPU (Intel UHD + NVIDIA RTX 2070 Super Mobile). Donanım hızlandırma testi bu kombinasyonda yapılmalı.
- 2026-12-05: Araştırma tamamlandı, öneri DEVAM (Qt6/QML + libmpv). G1 onayı bekleniyor.
- 2026-12-05: G1 Research onaylandı. Kullanıcı kararları:
  - Stack: Qt6/QML + C++ (libmpv).
  - Görsel yön: poster ağırlıklı, Netflix benzeri yayın platformu hissi (marka/logo/renk kopyalanmadan).
  - Altyazı: kullanıcının OpenSubtitles hesabı var → altyazı indirme kapsama alınabilir. Kimlik bilgileri uygulama ayarlarından girilir, repoya yazılmaz.
  - TMDB: kişisel kullanım, tek API anahtarı (kullanıcının kendi anahtarı; repoya yazılmaz, ayar/ortam değişkeniyle verilir).
  - Arşiv: harici hard disk (bağlı olmadığı zamanlar olacak).
  - Ortam: GNOME (Wayland), NVIDIA GPU.
  - Dağıtım: cevaplanmadı, sadece kendi makinesi varsayıldı.
- 2026-12-05: PRD tamamlandı: 32 story (25 Must, 5 Should, 2 Could), 8 flow. G2 onayı bekleniyor.

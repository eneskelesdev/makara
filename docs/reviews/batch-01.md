# Batch 01 Raporu

- **Dal:** batch-01
- **Tarih:** 2026-12-07 (başlangıç 2026-12-05; 2026-12-05'te kullanıcı tarafından duraklatıldı, 2026-12-07'de devam edildi)
- **Sonuç:** 5/5 görev tamam, 0 blocked

## Bu batch'te ne geldi (kullanıcı gözünden)
- Makara artık açılıyor: koyu temalı bir pencere, "Dosya aç" butonu.
- Bir video dosyasını (buton, ya da komut satırından `makara <video>`) açıp QML penceresinde oynatabiliyorsun.
- **Ctrl+Shift+D** ile teşhis paneli: donanım hızlandırma (istenen / etkin), çizen GPU, kodek, çözünürlük, düşen kareler, ilk kare süresi.
- Arayüz Türkçe/İngilizce, uygulama yeniden başlamadan değişiyor (`--lang=tr|en`).
- `--diag-run=N` ile N saniyelik otomatik ölçüm, sonuç JSON olarak çıkıyor.
- Bu henüz kütüphane, poster rafı veya tam oynatıcı kontrolleri içermiyor (Batch 2+).

## Elle nasıl denerim
```bash
cmake --preset dev && cmake --build --preset dev
```
```bash
./build/dev/makara
```
```bash
./build/dev/makara build/dev/fixtures/hevc10_4k_60s.mkv
```
```bash
tools/run-nvidia.sh ./build/dev/makara build/dev/fixtures/hevc10_4k_60s.mkv
```
> Not: test videolarında 60 sn'lik bir test tonu var; sesi kısık tut.

1. Argümansız aç → "Dosya aç" → **sistem dosya seçicisi** açılmalı, seçtiğin video oynamalı.
2. 4K dosyayı **pencere önde, 60 sn gözle izle**: takılma olmamalı. Ctrl+Shift+D → hwdec etkin `vaapi`, düşen kare ≈ 0.
3. Aynı dosyayı `run-nvidia.sh` ile aç: panelde GL vendor "NVIDIA Corporation", hwdec `nvdec`, akıcı mı?
4. Pencereyi büyüt/küçült, **F** veya çift tık ile tam ekran, Esc ile çık: görüntü bozulmamalı.
5. `build/dev/fixtures/broken.mkv` aç: "Bu dosya oynatılamıyor" görünmeli, Geri ile "Dosya aç"a dönülmeli.

## Görevler
| Görev | Durum | Test | Review | Commit |
|---|---|---|---|---|
| T-001 Proje iskeleti | done | QA PASS (6/6) | APPROVE | ef3f1f2 |
| T-002 Test altyapısı | done | QA PASS (15/15) | APPROVE | 03fe0ab |
| T-003 i18n altyapısı | done | QA PASS (22/22) | APPROVE | d68b106 |
| T-004 mpv oynatma motoru | done (1 düzeltme turu) | QA FAIL → PASS (29/29, asan 29/29) | CHANGES_REQUESTED → APPROVE | af968e2 |
| T-005 Spike arayüz + teşhis | done | QA PASS (32/32, gpu 4/4) | APPROVE | c27a29d |

## Dikkatini istediğim noktalar
1. **Varsayılan GPU kararı elle testine bağlı.** Spike (docs/spikes/S-001-hwdec.md) 24 ölçüm yaptı. Öneri: Intel'de çizim + `auto-safe` (= vaapi). İkinci turda 4K/1080p %0 düşen kare. **Ama** ilk turda tüm modlarda (Intel dahil) açıklanamayan %46–97 kare düşüşü görüldü (muhtemelen pencere görünmezdi). NVIDIA yolu 6 ölçümün 2'sinde %70–82 düşürdü, bu yüzden sadece teşhis aracı. Yukarıdaki 2. ve 3. adımda takılma görürsen söyle; ADR-002 yeniden açılır.
2. **T-004'te gerçek bir hata yakalandı ve düzeltildi:** Bilgisayar yoğunken sona sarınca sağlam dosya "oynatılamıyor" gösteriyordu (mpv'nin konum ve dosya-sonu olaylarının sıra yarışı). "En ileri bilinen konum" kuralıyla düzeltildi; 500 ms gecikmede bile test geçiyor.
3. **Bilinen sınırlar:**
   - Ortadan kesilmiş bir filmde hata ancak kesik noktaya gelince çıkar; sona yakın sarınca hata yerine "normal bitiş" görülebilir (T-026'ya "izlendi sayma" notu eklendi).
   - Klasör yolu açılırsa mpv içindekileri sırayla oynatıyor; T-044'te engellenecek (not eklendi).
4. **Planda yapılan değişiklik (onayını istiyorum): yeni görev T-046** Batch 2'nin başına eklendi. Sebep: T-001'den sonra benim (orkestratör) eklediğim "QML'e açılan sınıflar makara_qml'e" kuralı katmanlamayı bozuyordu; T-003 review'ı bunu yakaladı. T-046: LanguageManager/Fmt'yi `QML_FOREIGN` desenine taşır, çeviri kontrolünün (i18n_check) kaçırdığı kalıpları kapatır. T-004/T-005 zaten yeni desenle yazıldı. T-006 artık T-046'ya bağlı.
5. **Sonraki görevlere aktarılan review notları:**
   - T-006: test izolasyonu (doğrudan çalıştırılan test gerçek profile yazmasın), CTest zaman aşımı sinyali, LogCapture iç içe kullanımda çökme, fixture üretiminde atomik taşıma.
   - T-022/T-023: "render hazır değilken load()" koruması motora taşınmalı; VideoSurface render sırasında senkron silinmemeli.
   - T-003, T-006, T-008: QSettings açık yol + IniFormat ile kurulmalı.
6. **Üçüncü taraf sorunu:** MpvQt 1.1.1 her async çağrıda küçük bellek sızdırıyor. ASan testlerinde `tools/lsan.supp` ile yalnızca bu fonksiyonlar susturuldu (QA, kendi kodumuzdaki kasıtlı sızıntıların hâlâ yakalandığını doğruladı). Upstream'e (KDE mpvqt) bildirilmesi önerilir; bu senin kararın.
7. **Mimari dokümanı güncel değil:** `docs/04-architecture.md` T-004/T-005'teki arayüz eklerini (diagnostics(), firstFrameMs, hwdecRequested/glVendor, weak client, PlayerPageModel, makara_app) yansıtmıyor. Batch 2 başında architect güncellemesi önerilir.
8. **Tasarım sapması:** `Theme.qml`'de tokens.css karşılığı olmayan birkaç oynatıcı ölçüsü/rengi var ("QML-only" bölümü). Designer'ın tokenlaştırması gerekecek.
9. **Doğrulanamayan not:** CLAUDE.md "MpvQt `~/.config/mpvqt/mpvqt.conf` okur" diyor; developer kütüphanede bu dizeyi bulamadı.
10. **Yeni bağımlılık:** yok (MpvQt zaten planlıydı).

## Test özeti
- `ctest --preset dev` → 32/32 geçti (~40 sn).
- `ctest --test-dir build/dev -L gpu` → 4/4 geçti (Wayland oturumu).
- `ctest --preset asan` → 29/29 (T-004 sonunda; T-005 sonrası asan yeniden koşulmadı).
- `tools/lint.sh` temiz, dev build `-Werror` ile uyarısız.

## Diff'e bakmak için
```bash
git diff main...batch-01 --stat
```
(123 dosya, ~15.200 satır eklendi; büyük kısmı testler, çeviri dosyaları ve pipeline dokümanları.)

## Sonraki batch önizleme
**Batch 2: kalıcılık, kabuk, disk kimliği, ayarlar** (T-046, T-006–T-010). Sonunda: üst gezinmeli uygulama kabuğu açılır, dil ayarlardan değişir, Ayarlar > Kütüphane'de klasör eklenip kaldırılır; disk adı, yol, durum ve UUID görünür; disk takılıp çıkarılınca veya başka yola bağlanınca durum en geç 5 sn'de güncellenir.

## Süreç notu
Batch 1 toplam ~19 ajan çalıştırması sürdü. QA ajanı başta çok uzun sürüyordu (temiz kopyada yeniden derleme, 5 tekrar, ASan); 2026-12-07'den itibaren QA'ya daha odaklı talimat verildi. İstersen bunu `~/.claude/agents/qa.md`'ye kalıcı kural olarak yazabilirim.

# ADR-005: Test çerçevesi: Qt Test + Qt Quick Test + CTest, etiketler ve fixture üretimi

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
Kabul kriterlerinin büyük kısmı otomatik test edilmeli (developer ve QA ajanları ekran göremez). Kod Qt olay döngüsü,
sinyaller ve QML ile iç içe. Bazı kriterler GPU, gerçek disk takma/çıkarma veya insan algısı (ses perdesi, akıcılık) ister.

## Karar
- **C++ birim + entegrasyon:** **Qt Test** (`QTEST_GUILESS_MAIN` / `QTEST_MAIN`, data-driven testler, `QSignalSpy`,
  `QTRY_COMPARE_WITH_TIMEOUT`). Her test dosyası ayrı yürütülebilir, CTest'e `add_test` ile eklenir.
- **QML bileşen/ekran testleri:** **Qt Quick Test** (`qml6-module-qttest`, `TestCase`, `SignalSpy`, `mouseClick`,
  `keyClick`, `tryCompare`), `QUICK_TEST_MAIN_WITH_SETUP` ile C++ kurulumunda sahte servisler (FakePlayerEngine,
  FakeVolumeSource, InMemorySecretStore, sahte HTTP sunucu adresi, geçici DB) QML'e enjekte edilir.
  `QT_QPA_PLATFORM=offscreen` ile ekransız çalışır. Gerçek `VideoSurface` UI testlerinde kullanılmaz.
- **Gerçek libmpv entegrasyonu:** `MpvEngine` testleri ekransız (`vo=null`, `ao=null`) gerçek libmpv ile çalışır
  (süre, konum, iz listesi, A-B, gecikme, harici altyazı, hata/EOF). Görüntü gerektiren (hwdec, kare düşmesi) ölçümler
  `--diag-run` komut satırı modu ile yapılır (etiket `gpu`).
- **CTest etiketleri:**
  - `unit` (hızlı, saf mantık) · `integration` (DB, libmpv headless, sahte HTTP) · `qml` (Qt Quick Test, offscreen)
  - `perf` (2.000/5.000 öğe ölçümleri; varsayılan çalıştırmaya dahil, eşikler gevşek değil, makinede ölçülür)
  - `gpu` (gerçek Wayland oturumu ve GPU ister; varsayılan çalıştırmada HARİÇ: `ctest -L gpu` ile elle)
  - `live` (gerçek TMDB/OpenSubtitles; HARİÇ; anahtar ister)
  - Varsayılan: `ctest --preset dev` = `-LE "gpu|live"`.
- **Medya fixture'ları:** Repoya video konmaz. `tools/make_fixtures.sh` ffmpeg ile deterministik küçük dosyalar üretir
  (`build/fixtures/`): 10 sn 320x240 H.264 + 2 ses izi + gömülü altyazı, bozuk dosya, 0 bayt, metin dosyası `.mkv`,
  Windows-1254 `.srt`, yan altyazı (`X.tr.srt`), 60 sn 4K HEVC 10-bit (yalnızca `gpu` için, isteğe bağlı).
  CTest `FIXTURES_SETUP` ile otomatik çağrılır; ffmpeg yoksa ilgili testler `SKIP` olur (sessizce geçmez).
- **Elle doğrulama:** Otomatikleştirilemeyen kriterler (ses perdesi, ≥50 FPS gözle akıcılık, gerçek disk tak/çıkar, GNOME
  ekran kararmaması) görev dosyasında "Elle doğrulama" maddesi olarak yazılır; QA ilgili adımları ve beklenen sonucu
  rapora koyar, kullanıcı G5'te dener.
- **Test destek kodu:** `tests/support/` (FakePlayerEngine, FakeVolumeSource, FakeTmdbServer, FakeOpenSubtitlesServer,
  InMemorySecretStore, TempDataDir, LogCapture).

## Değerlendirilen alternatifler
- **Catch2 v3 / GoogleTest 1.17** (ikisi de apt'te): Daha zengin assertion'lar, ama Qt olay döngüsü, `QSignalSpy`,
  `QTRY_*` ve QML testleri için yine Qt Test gerekir. İki çerçeve yerine tek çerçeve daha sade.
- **Squish / Spix (UI otomasyonu):** Squish ticari; Spix ek bağımlılık. Qt Quick Test + enjekte edilmiş sahte servisler yeterli.
- **Xvfb:** offscreen QPA yeterli; X11'e bağımlılık gereksiz.

## Sonuçlar (artı/eksi)
- Artı: Tek test aracı, tek komut (`ctest`); QML ekranları sahte servislerle deterministik test edilir.
- Eksi: Qt Test assertion mesajları sade; yardımcı makrolar `tests/support`'ta tutulur.
- Eksi: GPU ve gerçek disk senaryoları otomatik CI'da koşmaz; elle doğrulama listesine bağlıdır.

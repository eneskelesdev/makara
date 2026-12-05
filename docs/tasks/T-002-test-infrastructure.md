# T-002: Test altyapısı: Qt Test, Qt Quick Test, CTest etiketleri, fixture üretimi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** ADR-005 (altyapı; tüm story'lerin otomatik testleri buna dayanır)
- **Bağımlılık:** T-001

## Hedef
Developer ve QA'nın kabul kriterlerini otomatik test edebileceği zemini kur: C++ birim/entegrasyon testleri (Qt Test),
QML testleri (Qt Quick Test, offscreen), CTest etiketleri, ffmpeg ile deterministik medya fixture üretimi ve ortak test destek kodu.

## Kabul kriterleri
- [ ] `tests/CMakeLists.txt` bir `makara_add_test(NAME tst_x SOURCES ... LABELS unit|integration|perf|gpu|live LIBS ...)` yardımcı fonksiyonu sağlar; her test ayrı yürütülebilir dosyadır ve `QT_QPA_PLATFORM=offscreen`, `MAKARA_DATA_DIR`/`MAKARA_CONFIG_DIR` (test başına geçici dizin) ortamıyla çalışır.
- [ ] Örnek birim testi `tests/unit/tst_smoke.cpp` (`makara_core`'a bağlı, `unit` etiketi) ve örnek QML testi `tests/qml/tst_Theme.qml` (`Theme.colorBgBase === "#0b0d12"` doğrular, `qml` etiketi) `ctest --preset dev` ile geçer.
- [ ] QML test ana dosyası `tests/qml/qml_test_main.cpp` `QUICK_TEST_MAIN_WITH_SETUP` kullanır; `qmlEngineAvailable()` içinde `Makara` QML modülü import yoluna eklenir ve ileride sahte servislerin enjekte edileceği `TestAppContext` kancası bulunur.
- [ ] `ctest --preset dev -L unit`, `-L qml`, `-L integration` etiket filtreleri çalışır; `gpu` ve `live` etiketli bir örnek test varsayılan çalıştırmada koşmaz, `ctest --test-dir build/dev -L gpu` ile koşar.
- [ ] `tools/make_fixtures.sh <çıktı-dizini>` ffmpeg ile şu dosyaları deterministik üretir ve zaten varsa yeniden üretmez: `basic_h264_2audio_sub.mkv` (10 sn, 320x240, H.264, iki ses izi `tur`/`eng` başlıklı, gömülü `tur` ve `eng` SRT altyazı), `short_5s.mp4`, `broken.mkv` (geçerli başlık + kesik gövde), `empty.mkv` (0 bayt), `not_video.mkv` (metin içerik), `sub_cp1254.srt` (Windows-1254, `çğıİöşü` içerir), `sub_utf8.srt`, `Film.mkv` + `Film.tr.srt` (yan altyazı çifti); `--with-4k` bayrağıyla ek olarak `hevc10_4k_60s.mkv` (3840x2160, HEVC Main10, 60 sn, 24 fps).
- [ ] CTest'te `fixtures_media` adlı `FIXTURES_SETUP` testi `tools/make_fixtures.sh build/dev/fixtures` çalıştırır; medya isteyen testler `FIXTURES_REQUIRED fixtures_media` kullanır. ffmpeg yoksa kurulum testi uyarı yazar ve medya isteyen testler `QSKIP("ffmpeg yok")` ile atlanır (FAIL değil, PASS da sayılmaz; çıktıda `Skipped` görünür).
- [ ] `tests/support/` altında `TempDataDir` (geçici veri/ayar dizini, test sonunda silinir), `LogCapture` (Qt mesaj yakalayıcı; `contains(QString)` ile log içinde metin arar) yardımcıları ve bunları kullanan birer küçük birim testi bulunur.
- [ ] `CLAUDE.md`'deki test komutları bu altyapıyla birebir çalışır (QA her komutu dener).

## Teknik notlar
- ADR-005. Qt Test: `QTEST_GUILESS_MAIN` (core/data), `QTEST_MAIN` (GUI gerekirse). Qt Quick Test modülü: `Qt6::QuickTest`, paket `qml6-module-qttest`.
- Fixture üretimi için örnek ffmpeg komutları: `-f lavfi -i testsrc2=size=320x240:rate=24:duration=10`, `-f lavfi -i sine=frequency=440:duration=10` (iki farklı frekans iki ses izi), `-metadata:s:a:0 language=tur -metadata:s:a:0 title="Türkçe"`. Altyazılar `printf` ile oluşturulup `-c:s srt` ile gömülür. Windows-1254 dosyası `iconv -f UTF-8 -t CP1254` ile.
- Deterministik: `-fflags +bitexact -flags:v +bitexact -flags:a +bitexact`, sabit `-map_metadata -1`.
- `tests/fixtures/` (repoda) yalnızca küçük metin fixture'larını tutar (JSON, mountinfo, srt); üretilen medya `build/dev/fixtures/` altında.
- Kapsam ölçümü opsiyonel: `coverage` preset'i (gcovr) eklenebilir, zorunlu değil.

## Muhtemel dosyalar
- `tests/CMakeLists.txt`
- `tests/unit/tst_smoke.cpp`
- `tests/qml/qml_test_main.cpp`
- `tests/qml/tst_Theme.qml`
- `tests/support/TempDataDir.{h,cpp}`
- `tests/support/LogCapture.{h,cpp}`
- `tools/make_fixtures.sh`
- `CMakePresets.json`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

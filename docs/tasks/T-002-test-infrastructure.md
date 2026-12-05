# T-002: Test altyapısı: Qt Test, Qt Quick Test, CTest etiketleri, fixture üretimi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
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
**Ne yapıldı**
- `tests/CMakeLists.txt` yeniden yazıldı. `makara_add_test(NAME tst_x SOURCES ...|COMMAND ... LABELS ... [LIBS] [DEFINES] [ENV] [FIXTURES] [TIMEOUT])`:
  `SOURCES` → ayrı yürütülebilir `build/dev/tests/<NAME>` (`makara_test_support` + `Qt6::Test` + LIBS); `COMMAND` → betik testi (.py/.sh).
  Ad `tst_` ile başlamalı, etiket zorunlu ve `unit|integration|qml|perf|gpu|live` dışındakiler configure'da hata verir. Ortam:
  `QT_QPA_PLATFORM=offscreen` + `QT_QUICK_BACKEND=software` (`gpu` etiketinde yok), varsayılan TIMEOUT 300 sn,
  `SKIP_REGULAR_EXPRESSION` = `initTestCase()` içindeki QSKIP → CTest'te `Skipped`.
- `tests/support/run_isolated.sh`: her test bu başlatıcıyla koşar; her çalıştırmada yeni `mktemp -d` (`/tmp/makara-<test>.XXXXXX`) altında
  `MAKARA_DATA_DIR`, `MAKARA_CONFIG_DIR`, `XDG_{DATA,CONFIG,CACHE,STATE}_HOME`, `TMPDIR` ayarlanır, test bitince dizin silinir
  (`MAKARA_KEEP_TEST_DIRS=1` ile kalır). Çıkış kodu aynen döner; SIGTERM çocuğa iletilir.
- `makara_add_qml_test(NAME tst_X QML_FILE qml/tst_X.qml)`: `tests/qml/qml_test_main.cpp`'den (QUICK_TEST_MAIN_WITH_SETUP) her QML dosyası
  için ayrı yürütülebilir; `QUICK_TEST_SOURCE_DIR` = o dosya (`-input` ile değiştirilebilir), `qml` etiketi otomatik.
  `qmlEngineAvailable()` build ağacındaki `qml/` dizinini import yoluna ekler (modül ayrıca `makara_qmlplugin` ile statik bağlı,
  `Q_IMPORT_QML_PLUGIN(MakaraPlugin)`) ve motor başına bir `TestAppContext` kurar.
- `tests/support/`: `TempDataDir` (geçici kök + data/config, ömrü boyunca `MAKARA_DATA_DIR`/`MAKARA_CONFIG_DIR`, sonra eski değerleri geri
  koyar/unset eder, ağacı siler), `LogCapture` (`qInstallMessageHandler`; tür + kategori + metin; `contains(text)`, `contains(text, type)`,
  `count`, `messages`, `clear`; iç içe kullanım, thread-safe, isteğe bağlı `PassThrough::Yes`), `MediaFixtures`
  (`directory()/path()/status()` + `MAKARA_REQUIRE_MEDIA_FIXTURES()` → ffmpeg yoksa `QSKIP("ffmpeg yok")`, hiç üretilmemişse QFAIL),
  `TestAppContext` (QML kancası: şimdilik TempDataDir sahibi; AppContext gelince sahte servis grafiği burada kurulacak, sınıf yorumunda yazılı).
  Kütüphaneler: `makara_test_support` (Core+Test), `makara_qml_test_support` (+Qml).
- `tools/make_fixtures.sh [--with-4k] <dizin>`: görevdeki 9 dosya (+ `--with-4k` ile `hevc10_4k_60s.mkv`: 3840x2160 HEVC Main10 yuv420p10le,
  60 sn, 24 fps; ~58 sn, ~90 MB). Var olan dosya yeniden üretilmez ("exists"); dosyalar geçici yola yazılıp `mv` ile atomik konur.
  `-fflags/-flags:v/-flags:a +bitexact`, `-map_metadata -1`, x264 `-threads 1`, x265 `frame-threads=1`. ffmpeg yoksa metin fixture'ları
  yine yazılır, stderr'e WARNING, `.ffmpeg-missing` işareti, çıkış 0; başarıda `.complete` işareti.
- CTest `fixtures_media` (etiket `fixtures`, `FIXTURES_SETUP`) → `tools/make_fixtures.sh build/dev/fixtures`; `-L integration` vb. filtrelerde
  CTest kurulum testini otomatik ekler.
- T-001 testleri `makara_add_test()`'e taşındı (tst_app_info, tst_main_window, tst_theme_tokens) ve QA'nın testleri korundu
  (tst_theme_scrims, tst_project_config.py, tst_lint_tools.sh; COMMAND biçimiyle, artık onlar da izole çalışır).
- `tools/lint.sh`: build dizini yoksa `cmake --preset dev -B "$MAKARA_BUILD_DIR"` (Review T-001 nit'i: önceden `MAKARA_BUILD_DIR` başka bir
  dizini gösterince yanlış dizini yapılandırıyordu). Elle denendi: `MAKARA_BUILD_DIR=<scratch>/lintbuild tools/lint.sh` → o dizini kurdu, passed.

**Testler** (yeni)
- `tests/unit/tst_smoke.cpp` (`unit`, `makara_core`): Qt Core çalışıyor; ctest altında offscreen; data/config dizinleri var, yazılabilir,
  test adını taşıyor, gerçek profil değil; XDG ve TMPDIR sandbox içinde. Doğrudan çalıştırmada (ctest dışı) izolasyon slotları QSKIP.
- `tests/unit/tst_temp_data_dir.cpp`, `tests/unit/tst_log_capture.cpp` (`unit`): yardımcıların tüm davranışları (geri yükleme, silme,
  iç içe, thread, pass-through).
- `tests/qml/tst_Theme.qml` (`qml`): `String(Theme.colorBgBase) === "#0b0d12"` (QML `color` değeri dizeyle `===` karşılaştırılamaz, String'e
  çevrildi) + `Qt.colorEqual` + pencere asgari boyutu. Değer bozulunca test düşüyor ve çıkış ≠0 (elle denendi).
- `tests/integration/tst_media_fixtures.cpp` (`integration`, `FIXTURES fixtures_media`): ffprobe ile iz düzeni (h264 320x240, 10 sn, aac
  tur/eng "Türkçe"/"English", subrip tur/eng), mp4 5 sn, Film.mkv + Film.tr.srt, broken.mkv EBML başlığı + paketler <4 sn'de bitiyor,
  empty 0 bayt, not_video ffprobe'da hata, CP1254 baytları (UTF-8 değil, çözülünce sub_utf8 ile aynı), ikinci çalıştırmada mtime değişmiyor,
  boş dizine yeniden üretim SHA-256 olarak birebir aynı, `FFMPEG=/nonexistent` ile uyarı + işaret + `status()==FfmpegMissing`, hatalı kullanım → 2.
- `tests/integration/tst_gpu_opengl_context.cpp` (`gpu`): gerçek oturumda donanım OpenGL bağlamı (llvmpipe değil); ekran yoksa SKIP.
- `tests/integration/tst_live_example.cpp` (`live`): `MAKARA_TMDB_API_KEY` yoksa SKIP; varsa sahte anahtar olmadığını doğrular (ağ isteği yok).

**Sonuçlar**
- `cmake --preset dev && cmake --build --preset dev`: uyarısız. `ctest --preset dev`: 12/12 geçti. `-L unit` 4/4, `-L qml` 1/1,
  `-L integration` 7/7 (fixtures_media dahil), `-L perf` "No tests were found" çıkış 0. `ctest --test-dir build/dev -L gpu` 1/1 (Intel Mesa);
  ekransız `env -u WAYLAND_DISPLAY -u DISPLAY` → Skipped. `-L live` → Skipped (anahtar yok).
- ffmpeg yok senaryosu: `build/dev/fixtures` kenara alınıp `FFMPEG=/nonexistent ctest --preset dev -R "media|fixtures"` → fixtures_media Passed +
  WARNING, tst_media_fixtures `***Skipped` (`SKIP : ... ffmpeg yok`), "0 failed".
- `cmake --preset asan && cmake --build --preset asan && ctest --preset asan`: uyarısız, 12/12. `tools/lint.sh`: passed.
- Testlerden sonra `/tmp/makara-*` kalıntısı yok.

**Sapmalar**
- QML testleri tek bir koşucu yerine dosya başına ayrı yürütülebilir (kriter "her test ayrı yürütülebilir"; `./build/dev/tests/tst_Theme -v2` çalışır).
- ADR-005 fixture dizini `build/fixtures/` diyor; görev ve CLAUDE.md'ye uygun olarak `build/<preset>/fixtures` kullanıldı.
- gpu/live örnek testleri ayrı klasör açmamak için `tests/integration/` altında (CLAUDE.md klasör yapısı).
- Tüm test yürütülebilirlerinde `QT_QML_MODULE_NO_IMPORT_SCAN TRUE` (Qt Quick Test hedefleri "quickwindowplugin ... does not exist" configure
  uyarısı veriyordu; `makara` hedefindeki T-001 gerekçesiyle aynı).
- `--with-4k` HEVC çıktısı aynı makinede her çalıştırmada birebir aynı (iki çalıştırma SHA-256 eşit), tamamen tek thread'e göre farklı;
  tek thread ~3 dk 47 sn sürdüğü için yalnızca `frame-threads=1` seçildi. 4K üretimi otomatik testte koşmuyor (süre); elle doğrulandı (ffprobe:
  hevc Main 10, 3840x2160, yuv420p10le, 24/1, 60.02 sn).
- Kapsam (coverage) preset'i eklenmedi (opsiyonel).

**Eklenen bağımlılıklar:** yok (Qt6::QuickTest, `qml6-module-qttest` zaten CLAUDE.md kurulum listesinde; ffprobe ffmpeg paketiyle gelir).

**Önerilen takip işleri**
- CLAUDE.md "Test" bölümüne: `makara_add_test()`/`makara_add_qml_test()` kullanımı, `.py`/`.sh` betik testlerinin `COMMAND` ile kabulü
  (T-001 review nit'i), `MAKARA_KEEP_TEST_DIRS=1`, tüm testi atlamak için QSKIP'in `initTestCase()`'te olması gerektiği. (CLAUDE.md'ye dokunmadım.)
- ADR-005'teki `build/fixtures/` yolu `build/<preset>/fixtures` olarak güncellenebilir.
- T-001 review nit'i (tst_project_config.py'deki main.cpp metin aramalarının davranışsal teste dönüşmesi) bu görevde yapılmadı; uygulama
  `--version` gibi bir komut satırı seçeneği kazanınca (CommandLine) yapılabilir.

## QA sonucu
**Sonuç:** PASS
**Komut:** `build/` olmadan kopyada `cmake --preset dev && cmake --build --preset dev` (0 uyarı) → `ctest --preset dev` → 15/15
(12 developer + 3 QA; Skipped yok). Gerçek checkout'ta aynı: 15/15. `ctest --preset asan` 15/15 (asan derlemesi 0 uyarı).
`ctest --test-dir build/dev -L gpu` 1/1 (Wayland oturumu, gerçekten koştu). `-L live` 1 Skipped (anahtar yok).
`-L unit` 5/5, `-L qml` 1/1, `-L integration` 9/9 (+fixtures_media), `-L perf` "No tests were found", çıkış 0.
`tools/lint.sh` passed; `tools/lint.sh --tidy` passed.

| Kriter | Sonuç | Test |
|---|---|---|
| `makara_add_test()` (NAME/SOURCES/LABELS/LIBS), ayrı yürütülebilir, offscreen, test başına geçici `MAKARA_DATA_DIR`/`MAKARA_CONFIG_DIR` | PASS | `tst_smoke`, QA: `tst_test_registry` (ctest JSON: tüm testler `run_isolated.sh` ile, etiketler izinli kümede, gpu hariç offscreen, sabit DATA/CONFIG yolu yok; hatalı ad/etiket/SOURCES+COMMAND/eksik etiket/bilinmeyen argüman configure'da hata), QA: `tst_run_isolated` (her çalıştırmada ayrı dizin, başarı/başarısızlık/SIGTERM sonrası silinir, çıkış kodu aynen, `MAKARA_KEEP_TEST_DIRS`) |
| `tst_smoke` (`makara_core`, unit) ve `tst_Theme.qml` (`colorBgBase` `#0b0d12`, qml) geçer | PASS | `tst_smoke`, `tst_Theme`; negatif: `tst_Theme -input <yanlış renk bekleyen qml>` → FAIL, çıkış 1 (elle) |
| `qml_test_main.cpp` `QUICK_TEST_MAIN_WITH_SETUP`, import yolu, `TestAppContext` kancası | PASS | kod incelemesi + `tst_Theme` (`import Makara` çözülüyor), QA: `tst_test_app_context` (current/engine, izole profil, reset sonrası eski işaretçi kalmıyor, iç içe geri yükleme) |
| Etiket filtreleri; gpu/live varsayılanda koşmaz, `-L gpu` ile koşar | PASS | elle komutlar (yukarıda) + `tst_test_registry.test_default_preset_excludes_gpu_and_live` |
| `make_fixtures.sh` 9 dosya, deterministik, varsa yeniden üretmez; `--with-4k` | PASS | `tst_media_fixtures` (ffprobe iz düzeni, CP1254, broken/empty/not_video, idempotens, SHA-256 eşitliği); `--with-4k` elle: 54 sn, ffprobe `hevc Main 10 3840x2160 yuv420p10le 24/1 60.02 sn` |
| `fixtures_media` FIXTURES_SETUP; ffmpeg yoksa uyarı + `QSKIP("ffmpeg yok")` → `Skipped` | PASS | `tst_test_registry.test_media_fixture_setup`; elle: ffmpeg **ve ffprobe** PATH'ten çıkarılıp temiz fixtures dizini ile `ctest --preset dev` → fixtures_media Passed + 2 satır WARNING, `tst_media_fixtures ***Skipped` (`SKIP : initTestCase() ffmpeg yok`), 0 failed; ffmpeg geri gelince `.ffmpeg-missing` → `.complete`, test Passed |
| `TempDataDir`, `LogCapture` + birim testleri | PASS | `tst_temp_data_dir`, `tst_log_capture` |
| CLAUDE.md test komutları birebir çalışır | PASS | `ctest --preset dev`, `-L unit/integration/qml/perf`, `-R tst_smoke`, `./build/dev/tests/tst_smoke -v2`, `ctest --test-dir build/dev -L gpu`, `tools/make_fixtures.sh build/dev/fixtures`, `tools/lint.sh [--tidy]`, asan üçlüsü (hepsi denendi). `tst_media_name_parser` henüz yok (T-011) |
| İzolasyon: gerçek `~/.local/share`, `~/.config`'e yazmama | PASS (ctest altında) | ctest koşuları öncesi/sonrası `find ~/.local/share ~/.config ~/.cache -newer` → test kaynaklı dosya yok; `/tmp/makara-*` kalıntısı yok |

**Elle doğrulama gerekli:** `tst_gpu_opengl_context` bu makinede (Intel Mesa, Wayland) geçti; NVIDIA PRIME altında (`tools/run-nvidia.sh`) ve `-L live` gerçek anahtarla kullanıcı tarafından denenmeli.

**Bulunan hatalar:** Kabul kriterini bozan hata yok. Düşük öncelikli gözlemler:
1. Test ikilisi ctest dışında doğrudan çalıştırılınca (CLAUDE.md'deki `./build/dev/tests/<test> -v2` biçimi) `run_isolated.sh` devreye girmiyor:
   `./build/dev/tests/tst_Theme -v2` gerçek `~/.cache/tst_Theme/qmlcache/*.qmlc` oluşturdu; `MAKARA_DATA_DIR` de ayarlı değil. Şimdilik zararsız
   (henüz profil yazan kod yok) ama AppContext/DB geldiğinde doğrudan çalıştırma gerçek profile yazabilir. Öneri: `TestAppContext`/test main'de
   `MAKARA_TEST_ISOLATED` yoksa `TempDataDir` + `XDG_CACHE_HOME` kurmak ya da CLAUDE.md'de doğrudan çalıştırmayı `run_isolated.sh` ile göstermek.
2. `run_isolated.sh` SIGTERM'i yalnızca doğrudan çocuğa iletir, süreç grubuna değil; torun süreçler (ör. betik testlerinin başlattığı ffmpeg) yetim kalıp
   CTest çıktı borusunu açık tutabilir. QA testinin ilk sürümünde arka plandaki `sleep 60` testi 60 sn bekletti (test düzeltildi, launcher'a dokunulmadı).
3. `initTestCase()` dışındaki QSKIP CTest'te `Passed` görünür (developer notlarında belgeli; CLAUDE.md'ye eklenmesi önerilir).

**QA'nın eklediği testler:** `tests/unit/tst_test_app_context.cpp`, `tests/integration/tst_run_isolated.sh`, `tests/integration/tst_test_registry.py`
(`tests/CMakeLists.txt` sonunda "QA (T-002)" bölümüyle kayıtlı). Mutasyonla doğrulandı: `run_isolated.sh` temizliği kapatılınca `tst_run_isolated`,
bir testin ENVIRONMENT'ı boşaltılınca `tst_test_registry` düşüyor.

## Review sonucu
**Sonuç:** APPROVE (blocker 0, major 0)
**Bulgular:**
- [minor] tests/support/LogCapture.cpp:44-49: iç içe kullanımda içteki capture `PassThrough::Yes` ise `m_previous`
  dıştaki capture'ın kurduğu `&LogCapture::handle` olur; `forward(...)` yine `handle`'ı çağırır, `s_active` hâlâ içteki
  olduğu için mesaj tekrar eklenir ve tekrar iletilir → sonsuz özyineleme. Elle doğrulandı: `LogCapture outer; { LogCapture
  inner(PassThrough::Yes); qInfo("x"); }` → Segmentation fault. Sınıf yorumu hem "iç içe" hem "pass-through"u vaat ediyor, ama
  ikisinin birlikte kullanımı test edilmemiş. → `forward == &LogCapture::handle` ise mesajı `m_outer`'a (onun pass-through
  zinciriyle) ilet ya da iletmeyi orada kes; `tst_log_capture`'a iç içe + PassThrough testi ekle.
- [minor] tests/support/run_isolated.sh:38-41 + tests/CMakeLists.txt:89-94: Yorumda "CTest timeout (SIGTERM) is forwarded" yazıyor,
  ama `TIMEOUT_SIGNAL_NAME` ayarlanmadığında CTest zaman aşımında SIGKILL gönderir; trap'ler çalışmaz ve geçici dizin `/tmp`'de
  kalır. Elle doğrulandı (CMake 4.2.3, TIMEOUT 2 sn → `makara-tst_to.XXXXXX` kaldı). QA'nın `tst_run_isolated` "SIGTERM (CTest
  timeout)" adımı, CTest'in varsayılan olarak kullanmadığı bir yolu doğruluyor. → `makara_add_test()` içinde
  `TIMEOUT_SIGNAL_NAME SIGTERM` + `TIMEOUT_SIGNAL_GRACE_PERIOD` (ör. 5 sn) ayarla (CMake ≥3.27, preset minimumu 3.28) ya da
  yorumu düzelt.
- [minor] tests/support/run_isolated.sh:41 (QA gözlemi 2): TERM/INT yalnızca doğrudan çocuğa iletiliyor. SIGTERM ile denendiğinde
  (`TIMEOUT_SIGNAL_NAME SIGTERM`) dizin silindi ama torun süreç (`sleep 30`) yetim kaldı ve CTest süre dolana kadar bekledi.
  Varsayılan SIGKILL yolunda CTest süreç ağacını öldürdüğü için yetim kalmadı. Bu yüzden önem derecesi bir önceki maddeye bağlı;
  ikisi birlikte düzeltilmeli. → Çocuğu kendi süreç grubunda başlat (`setsid` ya da `set -m`) ve `kill -TERM -- -"$child"` ile
  grubu öldür.
- [minor] Doğrudan çalıştırmada izolasyon yok (QA gözlemi 1; tests/qml/qml_test_main.cpp, test main'leri): CLAUDE.md'nin önerdiği
  `./build/dev/tests/<test> -v2`, `run_isolated.sh`'i atlıyor (`tst_Theme` gerçek `~/.cache` içine qmlcache yazdı). Bugün zararsız,
  çünkü henüz profile yazan kod yok. AppContext/DB/QSettings gelince doğrudan çalıştırma gerçek `~/.local/share/makara`'ya yazabilir;
  bu da NFR-08'e yakın bir veri riski demek. Bu görevde zorunlu değil, ama **AppContext görevinden önce** kapatılmalı. → Ortak
  bir test main yardımcısı: `MAKARA_TEST_ISOLATED` yoksa `TempDataDir` + `XDG_*_HOME`/`TMPDIR` kur (ya da süreci kendini
  `run_isolated.sh` ile yeniden başlatsın). Alternatif olarak CLAUDE.md'deki doğrudan çalıştırma örneğini
  `bash tests/support/run_isolated.sh tst_x ./build/dev/tests/tst_x -v2` yap.
- [minor] tools/make_fixtures.sh:46,146: `work` `mktemp -d` ile sistem `/tmp`'de, hedef ise build dizininde. `/tmp` tmpfs ya da başka
  bir dosya sistemindeyse `mv` atomik değildir, kopyala+sil olur (developer notu "atomik" diyor). Kopya sırasında yarıda kesilirse
  kalan kısmi dosya "exists" kuralı yüzünden bir daha hiç yeniden üretilmez ve testler belirsiz biçimde düşer. →
  `work="$(mktemp -d "$out/.work.XXXXXX")"` (aynı dosya sistemi, `rename` atomik).
- [nit] tests/CMakeLists.txt:93: `SKIP_REGULAR_EXPRESSION` eşleşince CTest çıkış kodundan bağımsız olarak `Skipped` der. Bugünkü
  kullanımda sorun yok, ama başka testlerin çıktısını aktaran bir betik testi (COMMAND) bu satırı yazdırırsa gerçek hata gizlenebilir.
  Yardımcının yorumuna not düşülebilir.
- [nit] QA gözlemi 3 (`initTestCase()` dışındaki QSKIP CTest'te `Passed` görünür) ve developer'ın önerdiği CLAUDE.md "Test" bölümü
  eklemeleri (`makara_add_test`/`makara_add_qml_test`, COMMAND betik testleri, `MAKARA_KEEP_TEST_DIRS`) takip işi olarak kalsın.
- [nit] ADR-005 fixture yolu (`build/fixtures/`) uygulamayla (`build/<preset>/fixtures`) uyuşmuyor; ADR güncellenmeli.

Olumlu: `rm -rf` güvenli. `root` yalnızca başarılı bir `mktemp -d` dönüşünden geliyor, trap ondan sonra kuruluyor, değişkenler
tırnaklı. `rm -rf` sembolik bağları izlemez; test adı `^tst_` ile doğrulanıyor. Boş ya da yanlış bir dizini silme yolu yok.
Etiket, ad, SOURCES/COMMAND doğrulaması configure'da yapılıyor. Fixture testleri idempotensi ve SHA-256 determinizmini gerçekten
ölçüyor, `tst_Theme` negatif durumda düşüyor. QA testleri mutasyonla doğrulanmış. Kapsam görevle uyumlu, `lint.sh` değişikliği
T-001 nit'inin düzeltmesi.

**Kullanıcının dikkatine:**
- Yeni bağımlılık yok (Qt6::QuickTest, `qml6-module-qttest` ve ffprobe zaten kurulum listesinde).
- Tasarımdan sapmalar (gerekçeli, kabul edilebilir): QML testleri dosya başına ayrı yürütülebilir; fixture'lar `build/<preset>/fixtures`
  altında (ADR-005 güncellenmeli); gpu/live örnekleri `tests/integration/` altında; tüm test hedeflerinde `QT_QML_MODULE_NO_IMPORT_SCAN`;
  coverage preset'i eklenmedi (opsiyoneldi).
- Teknik borç / takip: (1) doğrudan çalıştırmada izolasyon yokluğu AppContext/DB görevinden önce çözülmeli; (2) timeout sinyali
  (SIGKILL) ve süreç grubu iletimi; (3) CLAUDE.md "Test" bölümünün güncellenmesi (developer CLAUDE.md'ye dokunmadı).
- Elle doğrulama: `tst_gpu_opengl_context` NVIDIA PRIME altında (`tools/run-nvidia.sh`), `-L live` gerçek TMDB anahtarıyla.
  `--with-4k` üretimi otomatik testte koşmuyor (~1 dk, ~90 MB).

# T-004: PlayerEngine arayüzü + MpvEngine (MpvQt) + headless libmpv testleri

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** US-009, US-010, NFR-02 (temel; ADR-002)
- **Bağımlılık:** T-002

## Hedef
Oynatıcının mpv'ye bağımlılığını tek bir arayüzün arkasına al: `PlayerEngine` arayüzünü, MpvQt üzerine kurulu gerçek
uygulamasını (`MpvEngine` + QML `VideoSurface`) ve testler için `FakePlayerEngine`'i yaz. Gerçek libmpv'nin ekransız
(`vo=null`) testlerde süre, konum, iz listesi, EOF ve hata bildirdiğini kanıtla.

## Kabul kriterleri
- [ ] `src/player/PlayerEngine.h` docs/04-architecture.md'deki sözleşmeyi içerir (`load(path, startSeconds)`, `setPaused`, `seek`, `setSpeed`, `setVolume`, `setMuted`, `setAbLoop`, `setSubDelay`, `selectAudioTrack`, `selectSubtitleTrack(0=kapalı)`, `addExternalSubtitle`, `stop`; sinyaller `positionChanged`, `durationChanged`, `pausedChanged`, `tracksChanged(QList<TrackInfo>)`, `fileLoaded`, `endOfFile(EndReason, QString)`, `diagnosticsChanged(PlaybackDiagnostics)`).
- [ ] `MpvVideoItem : MpvAbstractItem` QML'e `VideoSurface` adıyla açılır ve bir `MpvEngine` (PlayerEngine) örneği sunar; başlangıç seçenekleri ADR-002 listesindeki değerlerle ayarlanır (`hwdec`, `keep-open=no`, `audio-pitch-correction=yes`, `sub-auto=exact`, `sub-codepage=cp1254`, `subs-fallback=no`, `input-default-bindings=no`, `osc=no`, `ytdl=no`, `load-scripts=no`).
- [ ] hwdec değeri öncelik sırasıyla `--hwdec=` komut satırı, `MAKARA_HWDEC` ortam değişkeni, varsayılan `auto-safe`'ten gelir (birim test: çözümleme fonksiyonu).
- [ ] `PlaybackDiagnostics` mpv'den `hwdec-current`, `hwdec-interop` (varsa), `video-codec`, `width/height` (`video-params`), `container-fps`/`estimated-vf-fps`, `frame-drop-count`, `decoder-frame-drop-count` gözlemleyerek doldurulur; GL renderer/vendor bilgisi `QOpenGLContext::currentContext()->functions()->glGetString(GL_RENDERER/GL_VENDOR)` ile render thread'inde bir kez okunur.
- [ ] Entegrasyon testi `tst_mpv_engine_headless` (gerçek libmpv, `vo=null`, `ao=null`, `integration` etiketi, `FIXTURES_REQUIRED fixtures_media`): `basic_h264_2audio_sub.mkv` yüklenince ≤3 sn içinde `fileLoaded`, `durationChanged(≈10.0 ±0.1)`; `tracksChanged` 2 ses ve 2 altyazı izi (dil `tur`/`eng`) içerir; `seek(5)` sonrası `positionChanged` 5±0,5; dosya sonunda `endOfFile(Eof)`.
- [ ] Aynı testte: `broken.mkv`, `empty.mkv`, `not_video.mkv` için ≤5 sn içinde `endOfFile(Error, <mesaj>)` gelir ve süreç çökmez (US-010 temeli).
- [ ] Aynı testte: `setSpeed(1.5)`, `setSubDelay(0.3)`, `setAbLoop(2, 4)` mpv özelliklerine (`speed`, `sub-delay`, `ab-loop-a/b`) yansır (`getProperty` ile okunarak doğrulanır).
- [ ] `tests/support/FakePlayerEngine` tüm arayüzü uygular, çağrıları kaydeder (`calls()`), sinyalleri testten tetiklemeye izin verir (`emitPosition(…)`, `emitEof()`, `setTracks(…)`); kendi birim testi vardır.
- [ ] `MpvEngine` sinyalleri ana thread'de yayılır (MpvQt controller thread'inden `Qt::QueuedConnection`); test `QThread::currentThread() == qApp->thread()` doğrular.

## Teknik notlar
- ADR-002. `find_package(MpvQt REQUIRED)`, hedef `MpvQt::MpvQt`; libmpv başlıkları `mpv/client.h`. Örnek: `/usr/share/doc/libmpvqt-dev/examples/video-player/` (kurulumdan sonra).
- MpvQt API: `setPropertyAsync`, `getProperty`, `commandAsync`, `observeProperty(name, mpv_format)`; controller sinyalleri `propertyChanged`, `fileLoaded`, `endFile(reason)`, `videoReconfig`.
- Headless test için MpvQt'nin `MpvAbstractItem`'ı render context ister; ekransız testte doğrudan `MpvController` (QObject, `init()` slotu) kullanmak ya da `mpv_handle` üzerinde aynı `MpvEngine` mantığını kuran küçük bir `HeadlessMpvSession` yazmak serbest. Amaç: özellik/komut/olay eşlemesini gerçek libmpv ile doğrulamak. Seçilen yöntemi Developer notlarına yaz.
- `EndReason`: mpv `end-file` olayının `reason` alanı (`eof`, `stop`, `error`, `quit`) ve `file_error` metni.
- `TrackInfo` doldurma: `track-list` özelliği (MPV_FORMAT_NODE) → id, type, lang, title, codec, `demux-channel-count`, `external`, `default`, `external-filename`.

## Muhtemel dosyalar
- `src/player/PlayerEngine.h`
- `src/player/MpvEngine.{h,cpp}`
- `src/player/MpvVideoItem.{h,cpp}`
- `src/player/HwdecConfig.{h,cpp}`
- `tests/support/FakePlayerEngine.{h,cpp}`
- `tests/integration/tst_mpv_engine_headless.cpp`
- `tests/unit/tst_fake_player_engine.cpp`
- `tests/unit/tst_hwdec_config.cpp`

---
## Developer notları
**Ne yapıldı**
- `src/player/PlayerEngine.h`: arayüz + `TrackInfo`, `PlaybackDiagnostics` (Q_GADGET, `operator==`), `PlayerEngine::SeekMode {Absolute, Relative}`, `PlayerEngine::EndReason {Eof, Stopped, Error}` (Q_ENUM). Tüm istekler asenkron; sonuçlar sinyalle gelir.
- `src/player/MpvEngine.{h,cpp}`: `MpvController*` üzerine kurulu `PlayerEngine`. `time-pos, duration, pause, track-list, hwdec-current, hwdec-interop, video-codec, video-params, container-fps, estimated-vf-fps, frame-drop-count, decoder-frame-drop-count` gözlenir; controller sinyalleri `Qt::QueuedConnection` ile ana thread'e taşınır. İstekler `setPropertyAsync`/`commandAsync` (UI'ı bloklamaz). `load(path, start)` → `loadfile <path> replace -1 start=<s>` (dosyaya özel seçenek). `selectSubtitleTrack(0)` → `sid=no`; `setAbLoop(nullopt)` → `ab-loop-x=no`. Saf parçalar statik: `startupOptions(hwdec)`, `tracksFromNode()`, `isPrematureEof()`.
- `src/player/MpvVideoItem.{h,cpp}`: `MpvAbstractItem` alt sınıfı; `engine` (CONSTANT, CppOwnership) özelliği; yapıcıda ADR-002 seçenekleri `HwdecConfig::effective()` ile uygulanır. `createRenderer()` render thread'inde (GL bağlamı geçerliyken) `GL_RENDERER/GL_VENDOR`'ı bir kez okur, `QueuedConnection` ile motora iletir.
- `src/player/HwdecConfig.{h,cpp}`: `resolve(cmdline, env)` (ilk boş olmayan, kırpılmış değer; yoksa `auto-safe`), süreç geneli `setCommandLineValue()`, `effective()`.
- `src/player/PlayerLog.{h,cpp}`: `lcPlayer` = `makara.player`.
- QML kaydı (T-046 deseni): sınıflar `makara_services`'te; `qml/registration/PlayerRegistration.h`'ta yalnızca `QML_FOREIGN` struct'ları: `VideoSurface` (MpvVideoItem), `PlayerEngine` (uncreatable), `MpvAbstractItem` (anonim). `src/CMakeLists.txt`'te `qt_extract_metatypes(makara_services)`; MpvQt metatypes dağıtmadığı için `mpvabstractitem.h` için moc JSON'u özel komutla üretilip `MANUAL_MOC_JSON_FILES` ile eklenir (yoksa qmltyperegistrar "MpvAbstractItem is used as base type but cannot be found" uyarısı verir ve QML VideoSurface'in QQuickItem özelliklerini bilmez).
- `--hwdec=<değer>` `CommandLine`'a eklendi, `main.cpp` `HwdecConfig::setCommandLineValue()` çağırır (kabul kriterindeki öncelik sırası uçtan uca çalışsın diye; T-005 yalnızca `--diag-run` ekleyecek).
- `tests/support/FakePlayerEngine.{h,cpp}` (yeni `makara_test_fakes` kitaplığı; `makara_test_support` + `makara_services`): `calls()` / `callNames()` / `lastCall()` / `clearCalls()`, `emitPosition/Duration/Paused/FileLoaded/Eof/Stopped/Error`, `setTracks`, `setDiagnostics`. Kendiliğinden sinyal yaymaz.

**Headless test yöntemi:** `tst_mpv_engine_headless`, MpvAbstractItem'ın yaptığı gibi `MpvController`'ı ayrı `QThread`'e taşıyıp `init()`'i çağırır ve aynı `MpvEngine`'i ona bağlar (`vo=null`, `ao=null`, `hwdec=no`). Ayrı bir "HeadlessMpvSession" yazılmadı; üretimdeki eşleme kodu birebir test edilir. Kapanış sırası `~MpvAbstractItem` (MpvQt 1.1.1) ile aynıdır: motor → wakeup callback kaldır → thread durdur → `mpv_terminate_destroy`. (Controller'ı kendi thread'inde silmek, terminate sırasında gelen wakeup callback yüzünden çöküyordu.)

**Sapmalar / kararlar (review için)**
1. **End-of-file kaynağı:** MpvQt 1.1.1 `endFile(QString)` yalnızca `"eof"`/`"error"` yayar, hata kodunu ve `stop` nedenini vermez (ikili incelemesiyle doğrulandı). Bu yüzden `MpvEngine` aynı çekirdeğe bir **weak libmpv client** (`mpv_create_weak_client`) açar; bu istemcide yalnızca `MPV_EVENT_END_FILE` etkin, wakeup → `QueuedConnection` ile ana thread'de boşaltılır. Böylece `Eof/Stopped/Error` ayrımı ve `mpv_error_string` metni ("unrecognized file format") gelir. Özellik sinyalleri ve `fileLoaded` yine controller thread'inden queued gelir. Weak client `~MpvEngine`'de, controller'dan önce yok edilir (`mpv_terminate_destroy` tüm istemcileri bekler); `MpvVideoItem` motoru `unique_ptr` üyesi olarak tutar, böylece temel sınıf yıkıcısından önce silinir.
2. **broken.mkv (kesik dosya):** mpv kesik gövdeli dosyayı ~2 sn oynatıp normal `eof` ile bitirir (mpv CLI ile de doğrulandı: "Exiting... (End of file)"). US-010 kesik dosyayı hata sayar; bu yüzden EOF, başlıktaki süreden **≥2 sn önce VE %90'dan önce** gelirse `EndReason::Error` ("file ended at 2.0 s of 5.0 s (truncated?)") raporlanır (`MpvEngine::isPrematureEof`, birim testli). Bilerek muhafazakâr: yanlış pozitif biten bir filmi hataya çevirirdi. Bu kural PlayerController'a da taşınabilirdi; kabul kriteri motor seviyesinde `endOfFile(Error)` istediği için motorda.
3. **`load()` başka dosyanın yerine geçerse** eski dosya için `endOfFile(Stopped)` gelir (mpv `end-file reason=stop`). T-022 bunu dikkate almalı.
4. **Mimari dokümandaki struct'lara ek alanlar:** `PlaybackDiagnostics.hwdecRequested` ve `.glVendor` (T-005 teşhis paneli/`--diag-run` istiyor). Enum'lar üst seviye yerine `PlayerEngine::EndReason` / `PlayerEngine::SeekMode` (Q_ENUM, QML/QSignalSpy için).
5. **Seçenekler `mpv_initialize`'dan sonra uygulanır:** MpvQt `init()` içinde `mpv_create`+`mpv_initialize`'ı kendisi çağırır, araya girme API'si yok. Tüm ADR-002 seçenekleri çalışma anında ayarlanabildiği için kabul edilir ve `getProperty` ile doğrulanır; ancak `load-scripts=no` başlangıçta zaten yüklenmiş yerleşik Lua betiklerini (stats/console) etkilemez (headless testte `lua/stats` thread'i görüldü). Zararsız (tuş bağları kapalı, `osc=no`), "Önerilen takip işi"ne yazıldı.
6. mpv bazı yes/no seçimlerini bayrak olarak döndürür (`keep-open=no` → `false`, `sid=no` → `false`); `hwdec` 0.41'de string listesi. Testler bunu normalize eder. `video-codec` kısa ad değil açıklama verir ("H.264 / AVC / ...").

**Eklenen bağımlılık:** `find_package(MpvQt 1.1 REQUIRED)` (ADR-002/CLAUDE.md'de zaten öngörülen `libmpvqt-dev`), `makara_services` → `MpvQt::MpvQt` (+ `Libmpv::Libmpv`), `Qt6::Gui`. Yeni paket yok.

**Değişen/eklenen dosyalar**
- Yeni: `src/player/{PlayerEngine.h,PlayerEngine.cpp,MpvEngine.h,MpvEngine.cpp,MpvVideoItem.h,MpvVideoItem.cpp,HwdecConfig.h,HwdecConfig.cpp,PlayerLog.h,PlayerLog.cpp}`, `qml/registration/PlayerRegistration.h`, `tests/support/FakePlayerEngine.{h,cpp}`, `tests/unit/{tst_hwdec_config,tst_mpv_engine_mapping,tst_fake_player_engine}.cpp`, `tests/integration/{tst_mpv_engine_headless,tst_video_surface}.cpp`
- Değişen: `CMakeLists.txt` (find_package MpvQt), `src/CMakeLists.txt`, `qml/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/app/CommandLine.{h,cpp}`, `src/app/main.cpp`, `tests/unit/tst_command_line.cpp`

**Testler (kriter → test)**
- Arayüz sözleşmesi / Fake: `tst_fake_player_engine` (tüm çağrılar argümanlarıyla, sinyal tetikleme, setTracks/setDiagnostics).
- VideoSurface + başlangıç seçenekleri: `tst_video_surface` (QML'den `VideoSurface`, `engine` özelliği, CppOwnership, seçenekler, `PlayerEngine` QML'de oluşturulamaz), `tst_mpv_engine_headless::startupOptionsAreApplied`, `tst_mpv_engine_mapping::startupOptionsFollowAdr002`.
- hwdec önceliği: `tst_hwdec_config` (çözümleme tablosu + effective), `tst_video_surface::hwdecFollowsEnvironmentThenCommandLine`, `tst_command_line::hwdecOption`.
- Teşhis: `tst_mpv_engine_headless::diagnosticsDescribeTheStream` (320x240, 24 fps, H.264, hwdec-current=no, hwdecRequested). GL renderer/vendor yalnızca gerçek GL render'da okunur → **elle doğrulama (T-005 teşhis paneli / `tst_diag_run_gpu`)**.
- Headless: `loadReportsDurationAndTracks` (≤3 sn fileLoaded, 10,0±0,1, tur/eng ×2), `seekMovesThePosition` (5±0,5; göreli seek), `playsToEndOfFile` (start=8,5 + Eof), `stopEndsWithStopped`, `unplayableFilesEndWithError` (broken/empty/not_video ≤5 sn Error + mesaj, ardından aynı motor iyi dosyayı açar), `settersReachMpvProperties` (speed, sub-delay, ab-loop-a/b, volume, mute, aid, sid; temizleme), `externalSubtitleIsAdded`, `signalsArriveOnTheMainThread`.
- Sonuç: `ctest --preset dev` → 27/27 geçti; `tst_mpv_engine_headless` 5 ardışık çalıştırmada kararlı (≈5,7 sn). `cmake --build --preset dev` uyarısız; `tools/lint.sh` temiz.

**Önerilen takip işi**
- Yerleşik mpv Lua betiklerinin (stats/console/ytdl_hook) yüklenmesini engellemek için `mpv_initialize` öncesi seçenek gerekir; MpvQt 1.1 bunu yalnızca `~/.config/mpvqt/mpvqt.conf` ile sağlıyor. Gerekirse ADR-002 geri dönüş planı (kendi `MpvController` muadili) değerlendirilsin.
- `docs/04-architecture.md` "C++ arayüzleri" bölümü: `glVendor`, `hwdecRequested`, nested enum'lar ve weak client notu ile güncellenebilir (architect).

### Düzeltme turu 1
**Review blocker (QA hata 1), kesik dosya kararı yarışı:**
- `MpvEngine`'e `m_furthestPosition` eklendi = max(gözlenen `time-pos`, `load()` `startSeconds`, `seek()` hedefi).
  Absolute seek hedefi = `seconds`; Relative = `m_lastPosition + seconds` (gecikmeli `m_lastPosition` hedefi yalnızca
  küçümser). `load()` bunu `max(0, startSeconds)` ile sıfırlar. `drainEndFileEvents` artık
  `isPrematureEof(m_furthestPosition, m_duration)` çağırıyor; hata metnindeki konum da bu değer.
  Böylece Sapma 2'deki kural gözlenen son konuma (iki sırasız kuyruk + libmpv property coalescing + sona sarmada
  `time-pos` hiç yayınlanmayabilir) bağlı değil.
- `MpvEngine.h`'taki `isPrematureEof` yorumu güncellendi; **kalan risk**: doğal oynatmada controller thread'i ≥2 sn VE
  dosyanın %10'undan fazla geride kalırsa (yalnız <20 sn klipler, yüksek hız, takılmış makine) yanlış `Error` mümkün; kabul.
- Bilinen yan etki (review minor, bu turda kod değişmedi): `load()` sonrası önceki dosyanın gecikmiş `time-pos`'u
  `m_furthestPosition`'ı büyütebilir → yeni dosyada kesik tespiti kaçabilir (yalnız yanlış negatif, güvenli yön).
- Testler (`tst_mpv_engine_qa`): `seekToTheEndWhileTimePosLagsIsANormalEnd` 0 / 50 ms artık QEXPECT_FAIL'siz geçiyor
  (3/3); gecikmeden bağımsızlığı göstermek için **500 ms** satırı eklendi. Yeni `seekToTheMiddleOfATruncatedFileIsAnError`:
  `broken.mkv` yüklenir, süre (5,0) gelince %50'ye (2,5 sn) absolute seek → `Error` + "truncated" ("file ended at 2.5 s
  of 5.0 s"). Mevcut `truncatedFileFromAResumePositionIsAnError`, `unplayableInputsEndWithError(truncated)` yine geçiyor.
- `MpvEngine.cpp` REDIRECT yorumu: "Makara playlist oynatmaz; T-044 girişte engeller" bilgisiyle güncellendi (davranış aynı).

**Review major (QA hata 2), ASan preset'i kırmızı:**
- Yeni `tools/lsan.supp` (başında neden + upstream bildirimi notu). MpvQt için fonksiyon düzeyi kalıplar yeterli oldu
  (modül düzeyi `libMpvQt.so.2` gerekmedi): `leak:MpvController::commandAsync`, `::setPropertyAsync`, `::setProperty`,
  `::init`. Sonra kalan iki sızıntı ailesi ayrı, yorumlu satırlarla: `leak:libfontconfig.so` (libmpv → libass
  `ass_set_fonts` → `FcConfigSetDefaultSubstitute`, süreç ömürlü yapılandırma) ve `leak:libdbus-1.so` (hwdec yoklamasında
  libcuda'nın `dbus_bus_register`'ı; `unusableHwdecStillPlays`). Başka satır yok; `detect_leaks=1` korunuyor.
- `CMakePresets.json` asan test preset'ine `"LSAN_OPTIONS": "suppressions=${sourceDir}/tools/lsan.supp:print_suppressions=0"`.
- ASan/UBSan bellek hatası ya da `runtime error` yok (preset `abort_on_error=1`/`halt_on_error=1` ile çalışıyor).

**Review minor, `PlayerEngine.h` notu (T-022 için):** `load()` yorumuna eklendi: `load()` sonrası önceki dosyanın gecikmiş
`positionChanged`/`durationChanged` sinyalleri ve değiştirilen dosya için `endOfFile(Stopped)` gelebilir; konum/süre yeni
dosyanın `fileLoaded`'ına kadar yok sayılmalı, bu `Stopped` yeni oturumun sonu sanılmamalı.

**Dokunulmayanlar:** klasör/playlist bulgusu (T-044'e ertelendi; QEXPECT_FAIL olduğu gibi), nit'ler (`isPrematureEof`'un
`core/`'a taşınması, `Q_ASSERT` → erken dönüş) bu turda yapılmadı.

**Değişen dosyalar (bu tur):** `src/player/MpvEngine.{h,cpp}`, `src/player/PlayerEngine.h`,
`tests/integration/tst_mpv_engine_qa.cpp`, `CMakePresets.json`, yeni `tools/lsan.supp`, bu görev dosyası.

**Sonuç:** `cmake --build --preset dev` uyarısız · `ctest --preset dev` 29/29 (`tst_mpv_engine_qa` 38 geçti, 1 XFAIL
klasör bulgusu) · `ctest --preset asan` 29/29 · `tools/lint.sh` temiz.

## QA sonucu
**Sonuç:** FAIL
**Komut:** `ctest --preset dev` → 28/29 (başarısız: `tst_mpv_engine_qa`, 36 alt testten 1'i; 1 XFAIL kapsam dışı bulgu).
mpv entegrasyon testleri 3 kez tekrarlandı (`ctest --preset dev -R "tst_mpv_engine_headless|tst_mpv_engine_qa|tst_video_surface"`):
3/3 aynı sonuç, aynı tek hata (deterministik), başka flaky yok. `ctest --preset asan` → 25/29 (aşağıda, MpvQt sızıntısı).
`cmake --build --preset dev` uyarısız, `tools/lint.sh` temiz.

Süreler (dev): tam set 39,6 sn · `tst_mpv_engine_qa` 13,9 sn (önceki QA denemesinde 58,9 sn) · `tst_mpv_engine_headless` 5,9 sn ·
`tst_video_surface_teardown` 0,7 sn · `tst_video_surface` 0,1 sn. ASan: `tst_mpv_engine_qa` 32 sn, `headless` 6,3 sn.

| Kriter | Sonuç | Test |
|---|---|---|
| PlayerEngine sözleşmesi | PASS | `tst_fake_player_engine`, kod incelemesi (`PlayerEngine.h`) |
| VideoSurface + ADR-002 başlangıç seçenekleri | PASS | `tst_video_surface`, `tst_mpv_engine_headless::startupOptionsAreApplied`, `tst_mpv_engine_mapping` |
| hwdec önceliği `--hwdec` > `MAKARA_HWDEC` > `auto-safe` | PASS | `tst_hwdec_config` (tablo + boş/boşluk düşer), `tst_video_surface::hwdecFollowsEnvironmentThenCommandLine`, `tst_command_line::hwdecOption/rejectsEmptyHwdec`; elle: `makara --hwdec=` → çıkış 2 + mesaj |
| PlaybackDiagnostics (GL hariç) | PASS | `tst_mpv_engine_headless::diagnosticsDescribeTheStream` |
| GL renderer/vendor | Elle doğrulama | T-005 (`tst_diag_run_gpu` / teşhis paneli) |
| Headless: fileLoaded ≤3 sn, süre, izler, seek, Eof | PASS | `tst_mpv_engine_headless` |
| broken/empty/not_video ≤5 sn `Error` + mesaj, çökme yok | PASS | `tst_mpv_engine_headless::unplayableFilesEndWithError`, `tst_mpv_engine_qa::unplayableInputsEndWithError` (+ olmayan yol "loading failed", yalnız-altyazı mkv "desteklenmeyen"); mesajlar ayrışıyor: kesik → "file ended at 2.0 s of 5.0 s (truncated?)", 0 bayt/metin → "unrecognized file format" |
| speed / sub-delay / ab-loop getProperty | PASS | `tst_mpv_engine_headless::settersReachMpvProperties` |
| FakePlayerEngine | PASS | `tst_fake_player_engine` |
| Sinyaller ana thread'de | PASS | `tst_mpv_engine_headless::signalsArriveOnTheMainThread` |
| isPrematureEof yanlış pozitif vermez (US-009/US-010) | **FAIL** | `tst_mpv_engine_qa::seekToTheEndWhileTimePosLagsIsANormalEnd(controller thread 50 ms behind)`. Geçenler: kısa sağlam klipler (0,5/1/3/5/10 sn, 1x-16x), süresi bilinmeyen akışlar (pipe mkv/ts, ham h264), sona sarma (gecikmesiz), sona yakın/ötesi devam, uzun dosyadan sonra kısa dosya |
| Kapanışta kilitlenme/çökme yok | PASS | `tst_mpv_engine_qa::destroyWhilePlaying/destroyRightAfterLoadAndDuringError/pendingEndFileWakeupAfterDestructionIsHarmless`, yeni `tst_video_surface_teardown` (gerçek QML VideoSurface: oynarken, yüklemenin hemen ardından, hata end-file'ı beklerken, pencere içinde; her biri ≤3 sn) |
| NFR-02 hwdec geri düşüş (vaapi/nvdec/auto-safe/bilinmeyen değer oynar) | PASS | `tst_mpv_engine_qa::unusableHwdecStillPlays` |

**QA'nın eklediği/değiştirdiği testler:** `tests/integration/tst_mpv_engine_qa.cpp` (önceki denemeden devralındı; oynatma 4x-16x'e
çıkarıldı, sabit beklemeler kısaltıldı, gözlem testi `resumeBeyondTheEnd` doğrulamaya çevrildi, yalnız-altyazı mkv satırı ve
yarış testi eklendi; 1x gerçek zamanlı kalanlar: 0,5 sn klip, kesik dosyanın ≤5 sn ölçümü, 9,5+ sn devam), yeni
`tests/integration/tst_video_surface_teardown.cpp`, `tests/CMakeLists.txt` (kayıt; `tst_mpv_engine_qa` TIMEOUT 300 → 120).

**Bulunan hatalar:**
1. **[Yüksek] Sona sarma, controller thread'i biraz gerideyse "oynatılamıyor" hatasına dönüşüyor (isPrematureEof yarışı).**
   `MpvEngine` `time-pos`/`duration`'ı MpvController thread'inden (queued), `end-file`'ı ise kendi weak client'ından (wakeup →
   doğrudan GUI thread'ine queued) alıyor; iki kuyruk arasında sıra garantisi yok. `drainEndFileEvents` EOF anında eski
   `m_lastPosition`'ı görüyor.
   Yeniden üretme: `basic_h264_2audio_sub.mkv`'yi `load(path, 1.0)` ile aç, `durationChanged` + `positionChanged` gelsin;
   controller thread'ine 50 ms'lik iş koy (`QMetaObject::invokeMethod(controller, []{ QThread::msleep(50); })`);
   `seek(10.0, Absolute)`.
   Beklenen: `endOfFile(Eof, "")`. Gerçekleşen: `endOfFile(Error, "file ended at 1.0 s of 10.0 s (truncated?)")`.
   50 ms'de 3/3 tekrarda, 20 ms'de ara sıra, ASan'da da aynı. Kullanıcıya etkisi: ilerleme çubuğunu sona sürüklemek ya da sona
   yakın Shift+→ (US-009) yükteki makinede (HDD uyanışı, tarama) düzgün biten dosyada "Bu dosya oynatılamıyor" gösterir (US-010
   ekranı). Düzeltme yönü (developer kararı): EOF değerlendirmesinde gözlenen değer yerine o anki `time-pos`/`duration` okunması
   ya da end-file'ın property olaylarıyla aynı sıraya alınması.
2. **[Orta, altyapı] `ctest --preset asan` kırmızı: LeakSanitizer, MpvQt 1.1.1 sızıntıları.** `tst_mpv_engine_headless`,
   `tst_mpv_engine_qa`, `tst_video_surface`, `tst_video_surface_teardown` LSan nedeniyle başarısız. Bütün sızıntı stack'leri
   `libMpvQt.so.2` içinde, QVariant → `mpv_node` dönüşümündeki `qstrdup`/node listeleri (`MpvController::commandAsync`,
   `setProperty`, `setPropertyAsync`, MpvQt'nin kendi `init()`'i dahil); ek olarak fontconfig/dbus. Uygulama kodunda
   sızıntı yok; AddressSanitizer bellek hatası (use-after-free, taşma) ve UBSan `runtime error` yok, kapanış sırası temiz.
   Gerçek etkisi: her load/seek/setter çağrısı birkaç on bayt sızdırıyor (uzun oturumda küçük ama sınırsız). Gereken: LSan
   suppression dosyası (`leak:libMpvQt.so`) asan preset'ine eklenmeli (architect/developer; QA yapılandırmaya dokunmadı) ve
   upstream'e bildirilmeli.
3. **[Düşük, T-004 kapsamı dışında; T-044/T-005 için not] Klasör yolu oynatma listesi olarak oynatılıyor.** `load(<klasör>)`
   → mpv klasördeki dosyaları sırayla açıyor (`fileLoaded`), `Error` gelmiyor. Sürükle-bırak/komut satırı bir klasör verirse
   hata ekranı yerine rastgele bir dosya oynar. `tst_mpv_engine_qa::directoryPathIsNotPlayedAsAPlaylist` (QEXPECT_FAIL, seti
   kırmaz).

**Elle doğrulama (G5):** GL renderer/vendor okuması gerçek Wayland GL oturumunda (T-005 `--diag-run` / teşhis paneli).

### Yeniden QA (tur 1)
**Sonuç:** PASS
**Komut:** `ctest --preset dev` → 29/29 (`tst_mpv_engine_qa` 50 geçti, 1'i kapsam dışı XFAIL klasör bulgusu) ·
`ctest --preset asan` → 29/29 · mpv entegrasyon testleri (`-R "tst_mpv_engine_headless|tst_mpv_engine_qa|tst_video_surface"`)
2 tekrar → 5/5, 5/5 · `cmake --build --preset dev` uyarısız · `tools/lint.sh` temiz.
Süreler: dev tam set 60,5 sn (`tst_mpv_engine_qa` 33 sn, yeni kesik dosya satırları dahil) · asan tam set 85 sn
(`tst_mpv_engine_qa` 54 sn; TIMEOUT 120).

| Kontrol | Sonuç | Test / kanıt |
|---|---|---|
| Önceki hata 1: sona sarma + controller gecikmesi → `Eof` | PASS | `seekToTheEndWhileTimePosLagsIsANormalEnd` (0 / 50 / 500 ms): dev'de 3 ayrı çalıştırma + 2 ctest tekrarı + asan, hepsi geçti; QEXPECT_FAIL yok |
| Önceki hata 2: `ctest --preset asan` yeşil | PASS | 29/29; ASan bellek hatası / UBSan `runtime error` yok |
| Kesik dosya hâlâ `Error` (`m_furthestPosition` yanlış negatif üretmiyor) | PASS | Yeni `truncatedFileWithSeeksIsAnError` (9 satır): `broken.mkv` relative +1, 1,2 sn'de relative −1, absolute 1,5 → geri 0,2; 20 sn'lik %40 kesik klip (veri ~7,9 sn'ye kadar): baştan 4x, absolute 6 → geri 1, relative +5 → −5, kesik noktanın ötesine absolute 15 (%75), 15'ten devam, 5'ten devam → geri 0. Mevcut `seekToTheMiddleOfATruncatedFileIsAnError`, `truncatedFileFromAResumePositionIsAnError`, `unplayableInputsEndWithError(truncated)` geçiyor |
| Geriye seek sonrası kesik noktaya ulaşma (furthest geri gitmiyor) | PASS (değerlendirme aşağıda) | Yukarıdaki "geri" satırları: ileri seek hedefi %90'ın altında kaldığı sürece `Error` |
| Bilinen yanlış negatifler kayıt altında | Bilgi | Yeni `truncatedFileFalseNegativesAreKnown` (3 satır, gözlenen davranışı `Eof` olarak sabitler): kesik klipte 19/20'den devam, 19'a seek, 19'a seek + hemen 1'e geri → üçü de `Eof` |
| `lsan.supp` dar kapsamlı, uygulama sızıntısını gizlemiyor | PASS | Geçici sonda (asan, sonra silindi; ağaçta iz yok, `tests/CMakeLists.txt` sha256 ile geri doğrulandı): load/setSpeed/setSubDelay/seek ile MpvQt sızıntılarını tetikleyip 3 kasıtlı sızıntı eklendi: (1) test kodunda `malloc(1111)`, (2) `MpvEngine::onPropertyChanged` yığınından çağrılan `positionChanged` slotunda `new char[2222]`, (3) MpvController thread'inde `new char[3333]`. Suppression ile: tam olarak bu 3 sızıntı raporlandı (6666 bayt / 3 tahsis), test FAIL. Suppression'sız: 7135 bayt / 28 tahsis (fark = 25 MpvQt/fontconfig/dbus tahsisi, 469 bayt). Kalıplar sembol/modül adına bağlı (`MpvController::…`, `libfontconfig.so`, `libdbus-1.so`); `MpvEngine::` kalıplarla eşleşmiyor |

**Değerlendirme: furthest geri gitmiyor, sorun mu?** Hayır (bloklayıcı değil). Kesik bir dosyada hedefi kesik noktanın ötesinde
olan seek mpv'de hemen EOF'a gider; bu yüzden "ileri seek + geri dön + kesik noktaya oynat" ancak ileri hedef verinin içindeyse
mümkün, o durumda hedef < kesik nokta ve karar değişmiyor (testlerle doğrulandı). Yanlış negatif yalnızca hedef ≥ %90 (veya süreye
≤2 sn) olduğunda oluşuyor: (a) kesik dosyada sona yakın devam/seek → normal bitiş gibi `Eof` (bu durumda dosyanın sonu zaten
"izlendi" sayılır; kabul), (b) sona seek'in EOF'u işlenmeden hemen geri seek (ilerleme çubuğunu sona sürükleyip anında geri
çekmek) → kesik noktada `Eof`. Her ikisi güvenli yönde (kullanıcı "oynatılamıyor" yerine normal bitiş görür) ve nadir. İsteğe
bağlı ileride iyileştirme: furthest'i gözlenen `time-pos`'u değil yalnızca "erişilmiş" seek'leri (ör. `playback-restart` sonrası)
saymak; T-004 için gerekmez. Review'daki "load sonrası eski dosyanın gecikmiş time-pos'u" yan etkisi de aynı güvenli yönde.

**QA'nın eklediği/değiştirdiği testler (bu tur):** `tests/integration/tst_mpv_engine_qa.cpp`: `truncatedLongClip()` yardımcısı
(20 sn mkv'nin ilk %40'ı, geçici dizinde), `truncatedFileWithSeeksIsAnError` (9 satır), `truncatedFileFalseNegativesAreKnown`
(3 satır). Not: ilk asan koşusunda kendi yeni satırım ("relative +5 then −5", 4x) zamanlamadan düştü (ikinci bekleme noktası
oynatarak ulaşılan 6,0 idi, kesik nokta önce geldi); bekleme 5,0'a (seek'in hemen ardından ulaşılan konum) çekildi, asan'da 3/3 +
tam set geçti. Uygulama koduna dokunulmadı.

**Bulunan hatalar:** Yok (bu turda). Klasör/playlist bulgusu (önceki hata 3) T-044'e ertelenmiş haliyle XFAIL.

## Review sonucu
**Sonuç:** CHANGES_REQUESTED (1 blocker, 1 major)

**Genel değerlendirme:** Arayüz, Fake, hwdec çözümleme, QML_FOREIGN kaydı, kapanış sırası ve thread modeli doğru ve iyi
belgelenmiş. Weak client yaklaşımı **korunmalı** (gerekçe aşağıda). Geri gönderme nedeni yalnızca kesik dosya kuralının
yarışı ve kırmızı ASan preset'i.

**Bulgular:**
- [blocker] `src/player/MpvEngine.cpp:460` (+ `:363`, `:246`): Sona sarma "oynatılamıyor" hatasına dönüşüyor (QA hata 1).
  **Kök neden üç katmanlı; QA'nın önerdiği iki düzeltme de tek başına yetmez:**
  (a) `m_lastPosition` controller thread'i üzerinden (gecikebilen kuyruk) beslenirken END_FILE weak client'tan doğrudan
  (mpv çekirdek thread'inden anında post edilen) gelir; iki kuyruk arasında sıra yok.
  (b) Aynı kuyruk da çözmez: `mpv/client.h` (`mpv_observe_property`): *"Property changes are coalesced: the change events
  are returned only once the event queue becomes empty"*. Yani tek bir istemcide bile END_FILE, bekleyen son `time-pos`
  olayından **önce** teslim edilir; END_FILE'ı controller kuyruğundan almak ya da weak client'ta `time-pos` gözlemek
  sırayı garanti etmez.
  (c) END_FILE anında senkron `time-pos`/`duration` okumak da çalışmaz: olay işlendiğinde dosya kapatılmıştır (özellik
  "unavailable") ya da `load()` sonrası çekirdek sıradaki dosyadadır. Ayrıca sona sarmada mpv sona yakın hiç `time-pos`
  yayınlamadan EOF'a gidebilir; "son gözlenen konum" ilkesel olarak eksik bir veri.
  → **Düzeltme:** kararı gözlenen konuma bağlı olmaktan çıkar; motorun kendisinin bildiği "en ileri bilinen konum"u kullan:
  `m_furthestPosition = max(gözlenen time-pos, load() startSeconds, seek() hedefi)`. Absolute seek hedefi = `seconds`;
  Relative = `m_lastPosition + seconds` (gecikmeli `m_lastPosition` hedefi yalnızca küçümser, sona yakın seek yine eşiği
  geçer). `load()` bunu sıfırlar. `drainEndFileEvents` `isPrematureEof(m_furthestPosition, m_duration)` çağırır.
  Böylece QA'nın `seekToTheEndWhileTimePosLagsIsANormalEnd` satırı gecikmeden bağımsız deterministik geçer; kesik dosya
  (seek yok, konum ~2 sn) ve "kesik noktanın ötesine ama %90'ın gerisine seek" yine `Error` verir. Kalan risk yalnızca
  doğal oynatmada controller gecikmesi ≥2 sn **ve** dosyanın %10'undan büyük olduğunda (yalnız <20 sn klipler, yüksek
  hızda) — kabul edilebilir; `MpvEngine.h:44` yorumuna ve Developer notlarına yaz. Birim test: `isPrematureEof`
  tablosuna ek olarak "seek hedefi sayılır" davranışı için `tst_mpv_engine_qa` yarış satırının QEXPECT_FAIL'siz geçmesi,
  + "kesik dosyada %50'ye seek → Error" satırı ekle.
- [major] `CMakePresets.json:60-62` (asan test preset'i): `ctest --preset asan` 4 testte kırmızı (MpvQt 1.1.1 sızıntıları,
  QA hata 2). Bu görev MpvQt'yi getirdiği için burada kapanmalı. LSan suppression **doğru çözüm** (üçüncü taraf kitaplık,
  uygulama kodunda sızıntı yok, `detect_leaks=0` gibi geniş kapatma kabul edilmez). → Repoya `tools/lsan.supp` ekle; asan
  test preset'inin `environment`'ına `"LSAN_OPTIONS": "suppressions=${sourceDir}/tools/lsan.supp:print_suppressions=0"`.
  Kapsam: önce fonksiyon düzeyi dene (sızıntı stack'indeki MpvQt sembolleri, ör. `leak:MpvController::setPropertyAsync`,
  `leak:MpvController::commandAsync`, `leak:MpvController::setProperty`, `init()` içindeki); sembol adları kararsızsa
  `leak:libMpvQt.so.2` (modül) kabul. fontconfig/dbus sızıntıları testi düşürüyorsa her biri ayrı satır + yorumla
  (`leak:libfontconfig.so`, `leak:libdbus-1.so`); başka hiçbir şey. Dosyanın başına neden + upstream bildirimi notu.
  Kabul: `ctest --preset asan` yeşil ve `tst_mpv_engine_qa`'nın ASan altında use-after-free/UBSan bulgusu yok (şu an yok).
- [minor] `src/player/MpvEngine.cpp:480` (REDIRECT yok sayılıyor): klasör / `.m3u`/`.pls`/`.edl` yolu oynatma listesi olarak
  açılıyor (QA hata 3). **T-004'te düzeltilmesi gerekmez, ertelenebilir:** kabul kriterlerinde yok; kütüphane yalnızca
  taramadan gelen dosyaları oynatır; klasör girebilecek tek giriş noktaları komut satırı/sürükle-bırak (T-044). `load()`
  içinde `QFileInfo` ile senkron stat önerilmez (uyuyan harici HDD'de GUI thread'i saniyelerce bloklayabilir) ve
  `directory-mode=ignore` üst düzey klasörü engellemiyor (mpv 0.41 ile denendi: klasördeki dosyaları yine oynatıyor).
  → T-044 görev dosyasına "giriş yolu normal dosya mı" kontrolü notu eklensin (orkestratör/architect); motor düzeyinde
  savunma istenirse ileride REDIRECT → `Error` + `stop` (playlist'i de temizler) yapılabilir. Bu turda yalnızca
  `:480`'deki yorum "Makara playlist oynatmaz; T-044 girişte engeller" gibi doğru bilgiyle güncellenebilir.
- [minor] `src/player/MpvEngine.cpp:246-250`: `load()` sayaçları sıfırladıktan sonra kuyrukta bekleyen önceki dosyanın
  `time-pos`/`duration` olayları işlenir; `m_lastPosition`/`m_duration`'ı eski değerlerle yeniden doldurur ve yeni dosya
  yüklenmişken eski dosyanın `positionChanged/durationChanged`'ını yayar. Blocker düzeltmesindeki `max(...)` ile birlikte
  eski dosyanın büyük konumu yeni dosyanın kesik tespitini kaçırabilir (yalnız yanlış negatif, güvenli yön). Bu turda
  zorunlu değil; `PlayerEngine.h`'a "load() sonrası önceki dosyaya ait gecikmiş konum/süre sinyalleri gelebilir;
  `fileLoaded`'a kadar yok sayın" notu düşülsün (T-022 için). İstenirse ileride `fileLoaded`'a kadar konum olaylarını
  yutan bir bayrakla çözülür.
- [nit] `src/player/MpvEngine.h:44-49`: `isPrematureEof` saf bir politika; CLAUDE.md'ye göre politikalar `src/core/`'da
  durur. Karar motorda kalmalı (kabul kriteri motor seviyesinde `endOfFile(Error)` istiyor ve seek hedeflerini motor
  biliyor), ama fonksiyonun kendisi ileride `core/`'a taşınabilir. Geri gönderme nedeni değil.
- [nit] `src/player/MpvEngine.cpp:141`: `Q_ASSERT` release'te düşer; `controller->mpv()==nullptr` ise
  `mpv_create_weak_client(nullptr)` çöker. `MpvAbstractItem` init'i bloklayarak çağırdığı için pratikte olmaz; isteğe bağlı
  `if (!controller->mpv()) { qCCritical...; return; }`.

**İstenen değerlendirmeler (özet):**
- *Weak client gerekli mi?* Evet, makul ve güvenli. MpvQt 1.1.1 `endFile(QString)` `stop` nedenini ve hata kodunu vermiyor;
  kabul kriteri `Error` + mesaj ve `Stopped` ayrımı istiyor. Alternatifler daha kötü: kendi `MpvController` muadili ADR-002
  geri dönüş planı kadar büyük iş; non-weak `mpv_create_client` çekirdeği canlı tutar. Kilit invariant'lar doğru:
  wakeup kaldırma `wakeup_lock` altında, motor `mpv_terminate_destroy`'dan önce yok ediliyor (`unique_ptr` üyesi; aksi
  halde GUI thread'i terminate'te weak client'ı beklerken kilitlenirdi), SHUTDOWN'da istemci bırakılıyor. `fileLoaded`
  (controller) ile `endOfFile` (weak) farklı kuyruklarda ama weak yol END_FILE anında çekirdek thread'inden post edildiği
  için "yeni dosyanın fileLoaded'ı eski dosyanın Stopped'ından önce" pratikte oluşmaz. Yarışın çaresi kuyruk birleştirmek
  değil, yukarıdaki "en ileri bilinen konum" (mpv property coalescing'i yüzünden).
- *Eşikler (≥2 sn kısa VE <%90):* mantıklı ve muhafazakâr. Bilinen sınırlar: (1) başlıktaki süresi gerçek akıştan >%10
  uzun, kötü mux'lanmış dosyalar yanlışlıkla `Error` olur (nadir); (2) kesik bir film ancak kesik noktaya gelindiğinde
  hata verir (aşağıya bkz.).

**Kullanıcının dikkatine:**
- **Yeni bağımlılık:** `libmpvqt-dev` / `MpvQt::MpvQt` (ADR-002'de öngörülmüş; yeni apt paketi yok).
- **Üçüncü taraf hata:** MpvQt 1.1.1 her async komut/özellik çağrısında birkaç on bayt sızdırıyor (QVariant → `mpv_node`
  dönüşümü). Uygulamada etkisi önemsiz ama sınırsız; LSan suppression ile susturulacak, upstream'e (KDE invent, mpvqt)
  bildirilmesi önerilir.
- **Ürün davranışı (US-010):** "kesik dosya" tespiti mpv'nin normal EOF'u + başlıktaki süre karşılaştırmasına dayanan bir
  sezgi. Başta kesilmiş dosyada ≤5 sn içinde hata çıkar; **ortadan kesilmiş uzun bir filmde hata ancak kesik noktaya
  gelindiğinde** gösterilir (US-010'un "≤5 sn" kriteri bu durumda karşılanamaz). T-026 "hata halinde ilerleme kaydı
  değişmez" kuralını bu geç hata ile birlikte düşünmeli.
- **Tasarımdan sapmalar (architect'e):** `PlaybackDiagnostics.hwdecRequested/glVendor`, iç içe `PlayerEngine::EndReason/
  SeekMode`, weak end-file client; `docs/04-architecture.md` "C++ arayüzleri" güncellenmeli. `load()` yerine geçtiğinde
  eski dosya için `endOfFile(Stopped)` gelir — T-022 bunu oturum sonu sanmamalı.
- **Teknik borç:** `load-scripts=no` `mpv_initialize` sonrası uygulandığı için yerleşik Lua betikleri (stats/console)
  yine yükleniyor (zararsız; ADR-002 geri dönüş planı ya da `mpvqt.conf` ile çözülebilir). MpvQt metatypes'ı için sistem
  başlığından elle moc JSON üretimi (`src/CMakeLists.txt`) bir MpvQt güncellemesinde kırılabilir.
- **Ertelenen:** klasör/playlist yolu → T-044 girişte kontrol (görev dosyasına not eklenmeli).

**Developer için düzeltme listesi (bu tur):**
1. `MpvEngine`: `m_furthestPosition` (= max(time-pos, load start, seek hedefi)); `load()` sıfırlar; EOF kararı bununla.
   Header yorumu + Developer notları güncelle; `tst_mpv_engine_qa` yarış satırı geçsin, "kesik dosyada %50'ye seek → Error"
   satırı eklensin.
2. `tools/lsan.supp` + asan test preset'inde `LSAN_OPTIONS`; yalnızca MpvQt (ve gerekiyorsa ayrı satırlarda
  fontconfig/dbus) kapsamlı; `ctest --preset asan` yeşil.
3. `PlayerEngine.h`: `load()` sonrası önceki dosyanın gecikmiş konum/süre sinyalleri ve `Stopped` notu (T-022 için).
4. Bitti ölçütü: `cmake --build --preset dev` uyarısız, `ctest --preset dev` yeşil, `ctest --preset asan` yeşil,
   `tools/lint.sh` temiz.

### Yeniden review (tur 1)
**Sonuç:** APPROVE (0 blocker, 0 major)

**Doğrulama:** Kod incelemesi (`MpvEngine.{h,cpp}`, `PlayerEngine.h`, `CMakePresets.json`, `tools/lsan.supp`,
`tst_mpv_engine_qa` yeni satırları) + `cmake --build --preset dev` (iş yok, uyarısız) + `ctest --preset dev -R
"tst_mpv_engine|tst_video_surface"` 6/6. ASan sonucu QA'nın raporuna dayanıyor (29/29 + kasıtlı sızıntı sondası).

**Önceki bulguların durumu:**
- [blocker] kesik dosya yarışı → **Kapandı.** `m_furthestPosition` önerildiği gibi ve dar kapsamlı: `load()`'da
  `max(0, startSeconds)` ile sıfırlanıyor (`MpvEngine.cpp:158`), `seek()`'te absolute = hedef / relative =
  `m_lastPosition + delta` (`:182-183`), gözlenen `time-pos` ile büyüyor (`:280`), EOF kararı ve hata metni bununla
  (`:377-380`). `isPrematureEof` imzası/eşikleri değişmedi; kalan risk `MpvEngine.h:48-54`'te doğru belgelenmiş.
  Yarış testi 0/50/500 ms QEXPECT_FAIL'siz, "%50'ye seek → Error" satırı eklendi; QA'nın 9 satırlık seek'li kesik dosya
  matrisi geri seek'in kararı bozmadığını gösteriyor.
- [major] ASan kırmızı → **Kapandı.** `tools/lsan.supp` fonksiyon düzeyi MpvQt kalıpları + yorumlu fontconfig/dbus
  satırları; `detect_leaks=1` korunmuş; preset'te yalnızca `LSAN_OPTIONS` eklendi. QA sondası (`MpvEngine` slotunda,
  controller thread'inde ve test kodunda kasıtlı sızıntılar raporlandı) suppression'ın uygulama kodunu örtmediğini
  kanıtlıyor. Queued bağlantılar sayesinde `MpvEngine` slotları `MpvController::*` çerçevesi altında çalışmıyor.
- [minor] REDIRECT yorumu → güncellendi (`MpvEngine.cpp:397-399`); klasör/playlist T-044'e ertelendi (XFAIL duruyor).
- [minor] load sonrası gecikmiş eski konum/süre → `PlayerEngine.h:100-103` notu eklendi; kod değişmedi (bilinçli).
- [nit] `isPrematureEof` → `core/`, `Q_ASSERT` → erken dönüş: açık, bu turda yapılmadı (geri gönderme nedeni değil).

**Yeni bulgular:**
- [nit] `tools/lsan.supp`: LSan kalıpları alt dize eşleşmesi yaptığı için `leak:MpvController::setProperty` zaten
  `setPropertyAsync`'i de kapsıyor; ayrı satır gereksiz ama zararsız (okunabilirlik için kalabilir).

**Bilinen yanlış negatifler (QA `truncatedFileFalseNegativesAreKnown`) değerlendirmesi:** Kabul edilebilir. Hepsi güvenli
yönde (Error yerine Eof), yalnızca hedef ≥ %90 ya da süreye ≤2 sn olduğunda oluşuyor; kesik noktanın ötesine yapılan
seek mpv'de anında EOF'a gittiği için "ileri seek + geri dön" senaryosu ancak hedef veri içindeyse mümkün ve o zaman karar
değişmiyor. Bunu kapatmanın tek yolu `playback-restart` gibi "seek gerçekleşti" sinyaline bağlamak; T-004 için orantısız.
Düzeltme yeni bir yanlış pozitif yolu açmıyor (furthest yalnızca büyür → yalnız Eof yönüne kayar).

**Kullanıcının dikkatine:**
- **Ürün davranışı (US-010/T-026):** ortadan kesilmiş bir filmde kullanıcı sona (%90+) sarar ya da sona yakın bir
  noktadan devam ederse hata ekranı yerine normal bitiş (`Eof`) görülür; T-026 bunu "izlendi" olarak işaretleyebilir.
  Nadir ve bilinçli kabul edildi; önceki turdaki "kesik film ancak kesik noktada hata verir" notu da geçerli.
- **Üçüncü taraf hata:** MpvQt 1.1.1 sızıntıları artık `tools/lsan.supp` ile susturuluyor; upstream'e (KDE invent,
  libraries/mpvqt) bildirim hâlâ yapılmadı, kullanıcı/architect takibi.
- Önceki turun diğer maddeleri (yeni bağımlılık `libmpvqt-dev`, mimari dokümana `hwdecRequested/glVendor`/nested
  enum/weak client güncellemesi, `load-scripts` teknik borcu, elle moc JSON, klasör yolu → T-044) aynen geçerli.

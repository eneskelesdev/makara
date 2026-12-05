# T-004: PlayerEngine arayüzü + MpvEngine (MpvQt) + headless libmpv testleri

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

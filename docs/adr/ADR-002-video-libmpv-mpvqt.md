# ADR-002: Video oynatma: libmpv + MpvQt (OpenGL), PlayerEngine soyutlaması, hwdec politikası

- **Durum:** Kabul edildi (Batch 1 spike'ı S-001 ile doğrulandı, 2026-12-07)
- **Tarih:** 2026-12-05

## Bağlam
libmpv'yi QML içine gömmenin iki yolu var:
1. **MpvQt** (KDE, `libmpvqt-dev 1.1.1` Ubuntu'da paketli; lisans LGPL-2.1-only / LGPL-3.0-only): `MpvAbstractItem`
   (`QQuickFramebufferObject` tabanlı) + `MpvController` (mpv olaylarını ayrı thread'de işleyen QObject). Haruna,
   PlasmaTube ve Jellyfin Desktop 2.0 kullanıyor. API: `setPropertyAsync/getProperty/commandAsync/observeProperty`,
   sinyaller `propertyChanged, fileLoaded, endFile, videoReconfig`.
2. **Doğrudan libmpv render API** (`mpv_render_context` + kendi `QQuickFramebufferObject` alt sınıfımız, ~300 satır).

Ayrıca hedef makine hibrit GPU: varsayılan olarak uygulamalar Intel iGPU'da render ediliyor (`prime-select on-demand`).
NVIDIA'da render için PRIME offload ortam değişkenleri gerekir. hwdec yolları:
- Intel render + `vaapi` (iHD sürücüsü `intel-media-va-driver` gerekir; Comet Lake HEVC 10-bit çözebilir) → sıfır kopya.
- Intel render + NVIDIA `nvdec-copy` → kopyalı, PCIe trafiği var.
- NVIDIA render (PRIME offload) + `nvdec` → sıfır kopya (CUDA-GL interop), ekrana kompozitör kopyalar.

## Karar
- **MpvQt kullanılır.** `MpvVideoItem : MpvAbstractItem` sınıfı QML'e `VideoSurface` olarak açılır.
- Uygulama kodu mpv'ye **doğrudan değil**, `PlayerEngine` soyut arayüzü üzerinden konuşur:
  ```
  class PlayerEngine : public QObject  // src/player/PlayerEngine.h
    virtual void load(const QString &path, double startSeconds) = 0;
    virtual void setPaused(bool) = 0; virtual void seek(double seconds, SeekMode) = 0;
    virtual void setSpeed(double) = 0; virtual void setVolume(int) = 0; virtual void setMuted(bool) = 0;
    virtual void setAbLoop(std::optional<double> a, std::optional<double> b) = 0;
    virtual void setSubDelay(double seconds) = 0;
    virtual void selectAudioTrack(int id) = 0; virtual void selectSubtitleTrack(int id /*0 = off*/) = 0;
    virtual void addExternalSubtitle(const QString &path, bool select) = 0;
    virtual void stop() = 0;
    // signals: positionChanged(double), durationChanged(double), pausedChanged(bool),
    //          tracksChanged(QList<TrackInfo>), fileLoaded(), endOfFile(EndReason, QString error),
    //          diagnosticsChanged(PlaybackDiagnostics)  // hwdec-current, codec, size, fps, drops
  ```
  Gerçek uygulama `MpvEngine` (MpvVideoItem'ı sarar). Testlerde `FakePlayerEngine` (tests/support) kullanılır.
  Tüm oynatıcı iş mantığı (A-B durum makinesi, hız sınırları, gecikme sınırları, iz döngüsü, OSD metni,
  ilerleme kaydetme politikası) `PlayerController`'dadır ve sahte motorla birim test edilir.
- **hwdec politikası:** varsayılan `hwdec=auto-safe`; donanım çözme olmazsa mpv yazılıma düşer (NFR-02, kullanıcıya hata yok).
  `MAKARA_HWDEC` ortam değişkeni ve `--hwdec=<değer>` komut satırı seçeneği spike/teşhis için değeri geçersiz kılar.
  Etkin değer `hwdec-current` özelliğinden okunur ve teşhis katmanında gösterilir.
- **mpv seçenekleri (başlangıç):** `vo=libmpv` (MpvQt), `hwdec=auto-safe`, `keep-open=no`, `audio-pitch-correction=yes`,
  `sub-auto=exact`, `sub-codepage=cp1254` (UTF-8 değilse Windows-1254 varsay, Türkçe arşiv için; T-024'te doğrulanır),
  `slang=<ayar sırası>`, `subs-fallback=no`, `input-default-bindings=no`, `osc=no`, `ytdl=no`, `load-scripts=no`.
- **GPU seçimi:** Uygulama kod içinde GPU seçmez. `tools/run-nvidia.sh` PRIME offload değişkenleriyle
  (`__NV_PRIME_RENDER_OFFLOAD=1 __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_nvidia.json __GLX_VENDOR_LIBRARY_NAME=nvidia`)
  başlatır. Hangi modun varsayılan olacağı Batch 1 spike ölçümüyle (T-005) belirlenir ve bu ADR güncellenir.
- **Geri dönüş planı:** Spike'ta MpvQt'den kaynaklı engelleyici bir sorun çıkarsa (ör. OpenGL FBO yolunda Wayland/NVIDIA
  hatası), `MpvVideoItem` doğrudan render API ile yeniden yazılır. `PlayerEngine` arayüzü değişmediği için başka kod etkilenmez.

## Değerlendirilen alternatifler
- **Doğrudan render API:** Tam kontrol, bir bağımlılık az. Ama thread/olay döngüsü, `mpv_render_context_update` ve
  FBO senkronizasyonu kodunu kendimiz yazıp hata ayıklamamız gerekir. MpvQt bu kodun üretimde sınanmış hali.
- **QtMultimedia (FFmpeg backend):** A-B döngü, altyazı gecikmesi, libass, iz seçimi zayıf.
- **mpv'yi ayrı süreç + `--wid`:** Wayland'da çalışmaz; overlay QML üstüne konamaz.

## Sonuçlar (artı/eksi)
- Artı: En az kodla kanıtlanmış yol; distro paketi var.
- Artı: `PlayerEngine` sayesinde oynatıcı mantığı GPU/ekran olmadan test edilir.
- Eksi: OpenGL RHI zorunlu (Vulkan RHI kullanılamaz); QML efektleri OpenGL'de sorunsuz.
- Eksi: MpvQt global `~/.config/mpvqt/mpvqt.conf` dosyasını okur; kullanıcı bu dosyayı oluşturursa davranış değişebilir (CLAUDE.md'de not).
- Eksi: MpvQt lisansı LGPL; GPL-3 uygulamayla uyumlu (ADR-009).

## Spike sonucu (T-005, `docs/spikes/S-001-hwdec.md`)
- **Varsayılan GPU/hwdec:** uygulama GPU seçmez (Intel iGPU'da render) + `hwdec=auto-safe`. Ölçülen makinede `auto-safe`
  kendiliğinden `vaapi`'ye (sıfır kopya) çözülüyor: 4K HEVC 10-bit ve 1080p H.264, 60 sn, tekrar ölçümünde düşen kare
  %0, ilk kare 61 ms / 44 ms. Çözücü tarafında hiçbir modda düşen kare yok.
- `nvdec-copy` çalışıyor ama ilk kare ~240 ms ve kazancı yok; varsayılan seçeneklere eklenmez.
- NVIDIA render (`tools/run-nvidia.sh` + `nvdec`) çalışıyor (GL vendor NVIDIA doğrulandı) ama dGPU'yu uyandırır ve
  ölçümde kararsızdı (6 çalıştırmanın 2'sinde VO tarafında %70–82 düşen kare); yalnızca teşhis aracı olarak kalır.
- Donanım çözme açılamazsa (`--hwdec=vaapi`, VA sürücüsü yok) mpv yazılıma düşer, `hwdec-current: no`, hata gösterilmez.
- Açık nokta: ilk ölçüm turunda tüm modlarda görülen yüksek VO düşen kare oranlarının kök nedeni (olası: pencere
  örtülü/görünmezken kompozitörün frame callback göndermemesi) doğrulanmadı; elle doğrulama ve pencere görünürlüğünü
  kaydeden bir tekrar ölçümü takip işi.
- MpvQt'nin `ready` sinyalinden (render bağlamı hazır) önce `loadfile` yapılırsa `vo=libmpv` render bağlamı bulamaz ve
  video izi kapanır (yalnızca ses çalar). `PlayerPage` motoru `ready`'den sonra bağlar; T-023 bunu korumalı.

## Güncelleme (2026-12-09, T-004/T-005 arayüz ekleri)
Karar değişmedi. Yukarıdaki `PlayerEngine` taslağına göre gerçek arayüzdeki farklar (`src/player/PlayerEngine.h`;
özet: `docs/04-architecture.md` "Oynatıcı"):
- `SeekMode {Absolute, Relative}` ve `EndReason {Eof, Stopped, Error}` sınıf içi `Q_ENUM`'lardır; `seek`'in varsayılanı
  `Absolute`.
- `virtual PlaybackDiagnostics diagnostics() const = 0` eklendi: son yayılan değeri geç bağlanan gözlemcilere verir.
- `PlaybackDiagnostics`'e `hwdecRequested` (uygulanan `hwdec` seçeneği), `glVendor` (GL_VENDOR; `glRenderer` ile
  birlikte render thread'inde bir kez okunur) ve `firstFrameMs` (`load()` → ilk `video-reconfig`, ms; -1 = yok) eklendi.
- **Weak client:** MpvQt 1.1.1 `endFile` yalnız "eof"/"error" verdiği için `MpvEngine` aynı çekirdeğe yalnız
  `MPV_EVENT_END_FILE` dinleyen bir `mpv_create_weak_client` açar (neden + hata kodu). `~MpvEngine` bu istemciyi
  controller yok edilmeden önce kapatır (`mpv_terminate_destroy` tüm istemcileri bekler).
- **Kesik dosya kuralı:** EOF, bilinen en ileri konum süreden ≥2 sn önce ve %90'dan önce gelirse `EndReason::Error`.
- `load()` sonrası önceki dosyanın gecikmiş konum/süre sinyalleri ve `endOfFile(Stopped)` gelebilir; tüketiciler
  yeni dosyanın `fileLoaded`'ına kadar konum/süreyi yok sayar.
- Seçenekler `mpv_initialize` sonrası uygulanır (MpvQt araya girme izni vermez); bu yüzden `load-scripts=no` yerleşik
  Lua betiklerini (stats/console) engellemez. Gerekirse geri dönüş planı (kendi controller'ımız) değerlendirilir.
- hwdec önceliği `HwdecConfig` ile uygulanır: `--hwdec` > `MAKARA_HWDEC` > `auto-safe` (boş değerler yok sayılır).

## Güncelleme (2026-12-17, T-045)
`packaging/makara.desktop` içinde `PrefersNonDefaultGPU` **yok**: spike'ta (T-005) varsayılan Intel render + `vaapi` düşen
kare vermedi, NVIDIA render ise kararsızdı ve dGPU'yu uyandırıyor. NVIDIA yalnızca `tools/run-nvidia.sh` ile, teşhis için.

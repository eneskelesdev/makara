# Mimari: Makara (Masaüstü Video Player)

> Sürüm: v1 (2026-12-05, architecture aşaması). Girdi: `docs/01-research.md`, `docs/02-product.md` (PRD v2, 34 story),
> `docs/03-design.md`, `docs/design/tokens.css`, `docs/design/prototype/assets/i18n.js`, `docs/STATE.md` (karar günlüğü).
> Çıktılar: bu doküman, `docs/adr/ADR-001…010`, `docs/tasks/T-001…T-050`, kökte `CLAUDE.md`.
>
> **Sürüm v1.1 (2026-12-09, Batch 3 öncesi):** Doküman Batch 1–2'de gerçekte yazılan kodla hizalandı (kaynaklar:
> `docs/reviews/batch-01.md` madde 7, `batch-02.md` madde 6, T-004…T-010 ve T-046 görev notları, `src/`, `qml/`,
> `src/data/migrations/0001_initial.sql`). Kural: bir bölümde **"(mevcut)"** yazan sözleşmeler koddadır ve koddan
> doğrulanmıştır; **"(planlı, T-NNN)"** yazanlar henüz yazılmamıştır, adlar ilgili görevde değişebilir. Kod ile bu doküman
> çelişirse kod ve görev dosyasının "Developer notları" geçerlidir; doküman bir sonraki architect dokunuşunda düzeltilir.

## Özet
- **Stack:** Qt 6.10 (QML + C++23) · libmpv 0.41 + MpvQt 1.1 (OpenGL) · SQLite (Qt SQL) · Qt Network · QtKeychain · libudev · CMake/Ninja · Qt Test + Qt Quick Test. Hepsi Ubuntu 26.04 apt paketlerinden.
- **Mimari:** Saf mantık (`core`) → veri (`data`) → servisler (`library`, `player`, `net`, `platform`, `ui`) → composition root (`app`) → QML modülü (`makara_qml`, yalnızca kayıt struct'ları + QML dosyaları). Dış dünyaya dokunan her şey (mpv, disk listesi, dosya sistemi yoklaması, HTTP, anahtar zinciri, saat) bir arayüzün arkasında; testlerde sahteleri kullanılır.
- **İlk risk önce:** Batch 1 spike'ı (S-001) Wayland + hibrit GPU'da libmpv'nin QML içinde donanım hızlandırmalı oynadığını doğruladı; varsayılan yol Intel render + `hwdec=auto-safe` (= vaapi) (ADR-002 "Spike sonucu", G5 Batch 1).
- **Plan:** 11 batch, 50 görev (T-046 Batch 2'ye, T-047/T-048/T-049 Batch 3'e, T-050 Batch 8'e orkestratör tarafından eklendi). Must'lar Batch 1-8'de, Should'lar 9-10'da, Could'lar 11'de (opsiyonel). Batch 1 ve 2 tamamlandı.

## Geliştirme makinesi kontrolü (2026-12-05)

> Tarihsel kayıt (G4 öncesi). Paketlerin hepsi G4'ten sonra kuruldu (STATE 2026-12-05: CMake 4.2.3, Qt 6.10.2,
> mpv 2.5.0, MpvQt 1.1.1, `intel-media-va-driver`); aşağıdaki "kurulu değil" satırları artık geçerli değil.

`/etc/os-release`, `dpkg-query`, `apt-cache policy`, `pkg-config`, `nvidia-smi`, `lspci` ile kontrol edildi. Hiçbir şey kurulmadı.

| Konu | Bulgu | Değerlendirme |
|---|---|---|
| İşletim sistemi | **Ubuntu 26.04.1 LTS** (resolute), çekirdek 7.0.0-44 | Güncel LTS. |
| Oturum | `XDG_SESSION_TYPE=wayland`, `ubuntu:GNOME` | NFR-01 ile uyumlu. |
| GPU | Intel CometLake-H GT2 (UHD) + NVIDIA RTX 2070 Super Mobile (TU104M) | Hibrit. |
| NVIDIA sürücüsü | `nvidia-driver-595` 595.112.07 kurulu; `libnvidia-decode-595` (NVDEC/libnvcuvid) ve `libnvidia-compute-595` (CUDA) kurulu; `libnvidia-egl-wayland1` kurulu | nvdec için gerekenler hazır. |
| PRIME modu | `prime-select query` → **on-demand** | Uygulamalar varsayılan olarak **Intel**'de render eder; NVIDIA için PRIME offload değişkenleri gerekir (ADR-002, `tools/run-nvidia.sh`). |
| VA-API | `libva2` 2.23 kurulu; **`intel-media-va-driver` kurulu değil**, `vainfo` yok | Intel'de vaapi şu an çalışmaz. Kurulması önerilir (spike için). |
| Qt çalışma kitaplıkları | `libqt6core6t64`, `gui`, `qml`, `quick`, `sql`, `sql-sqlite`, `network`, `dbus`, `svg`, `opengl`, `qt6-wayland` **6.10.2** kurulu | Çalışma zamanı kısmen var. |
| Qt geliştirme paketleri | `qt6-base-dev`, `qt6-declarative-dev`, `qt6-tools-dev`, `qml6-module-*` (QtQuick, Controls, Layouts, Dialogs, Effects, QtTest…) **kurulu değil** | Kurulmalı. Depoda **6.10.2** mevcut. |
| Qt6 sürüm yeterliliği | Depo: 6.10.2. İhtiyaç: ≥6.8 (QML_SINGLETON create(), `qt_add_translations`, `retranslate()`, `MultiEffect`, `QHttpServer`, qmllint/qmlformat) | **Yeterli** (ADR-001). MpvQt ≥6.5 istiyor. |
| libmpv | `libmpv2` / `libmpv-dev` **kurulu değil**; depoda **0.41.0** | Kurulmalı. 0.41 render API + `hwdec=auto-safe` destekli. |
| MpvQt | `libmpvqt-dev` **kurulu değil**; depoda **1.1.1** (LGPL) | Kurulmalı (ADR-002). |
| FFmpeg kitaplıkları | `libavcodec62` 8.0.1 kurulu (nvdec/cuvid `Suggests: libnvcuvid1`) | Kodek tarafı hazır. `ffmpeg` CLI kurulu değil (fixture üretimi için gerekli). |
| Derleme araçları | `g++` 15.2 ve `build-essential` kurulu; **`cmake`, `ninja-build` kurulu değil**; `pkg-config` 2.5.1 kurulu; `gdb` 17.1 kurulu | cmake + ninja kurulmalı. |
| Lint/format | `clang-format`, `clang-tidy` (21.1) **kurulu değil**; qmllint/qmlformat `qt6-declarative-dev-tools` ile gelir | Kurulmalı. |
| Gizli bilgi | `libsecret-1-0` kurulu; `qtkeychain-qt6-dev` **kurulu değil** (depoda 0.15.0) | Kurulmalı (ADR-007). |
| Disk | `udisks2` kurulu; `/dev/disk/by-uuid` mevcut; `libudev-dev` **kurulu değil** (depoda 259.9) | Kurulmalı (ADR-006). |
| Test sunucusu | `qt6-httpserver-dev` + `qt6-websockets-dev` kurulu (6.10.2) | ADR-004, sahte TMDB/OpenSubtitles. Ubuntu paketi `qt6-websockets-dev` bağımlılığını bildirmiyor; o olmadan `Qt6HttpServer` CMake paketi yüklenmez. |
| pkg-config modülleri | `mpv`, `Qt6*`, `libudev` için `.pc` yok (dev paketleri kurulu olmadığından) | Kurulumdan sonra `pkg-config --modversion mpv` 2.x vermeli. |

**Kurulacak paketler** (tek komut, `CLAUDE.md`'de de var):
```bash
sudo apt install \
  cmake ninja-build ccache \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
  qt6-svg-dev qt6-httpserver-dev qt6-websockets-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates qml6-module-qtquick-effects qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtqml-models qml6-module-qtcore qml6-module-qttest \
  libmpv-dev libmpvqt-dev qtkeychain-qt6-dev libudev-dev \
  clang-format clang-tidy gcovr \
  ffmpeg mpv intel-media-va-driver vainfo
```
`mpv` CLI ve `vainfo` yalnızca teşhis/karşılaştırma için (spike'ta "mpv tek başına nvdec ile oynatıyor mu?" sorusu).
Kurulum sonrası doğrulama: `cmake --version` (≥3.28), `pkg-config --modversion mpv`, `qmake6 -query QT_VERSION` (6.10.2),
`vainfo` (iHD sürücüsü, HEVC Main10 profili), `mpv --hwdec=nvdec --vo=gpu-next <dosya>` (nvdec kullanılıyor mu).

## Stack
| Katman | Seçim | Neden | Alternatif |
|---|---|---|---|
| Dil | C++23 (GCC 15.2) | Qt ana dili; `std::expected` | C++20 + kendi Result tipi |
| UI | QML (Qt Quick + Controls Basic, özel bileşenler) | Sinematik özel tasarım, animasyon, hızlı iterasyon | Qt Widgets (tasarıma uygun değil) |
| Çerçeve | Qt 6.10.2 (distro), asgari 6.8 | apt'te var, gereken her özellik mevcut (ADR-001) | Qt 6.8 LTS'i aqtinstall ile |
| Video | libmpv 0.41 + MpvQt 1.1.1, OpenGL RHI | Haruna/Jellyfin Desktop'ta kanıtlı; paketli (ADR-002) | Doğrudan libmpv render API (geri dönüş planı) |
| Veritabanı | SQLite, Qt SQL (QSQLITE), WAL | Sıfır ek bağımlılık, `:memory:` ile test (ADR-003) | sqlite3 C API / SQLiteCpp |
| Ayarlar | QSettings (INI, `~/.config/makara/makara.conf`) | Basit anahtar-değer, Qt yerleşik | Ayarları DB'de tutmak |
| HTTP | QNetworkAccessManager + `HttpClient` sarmalayıcı | Async, Qt olay döngüsüne doğal (ADR-004) | libcurl/cpr |
| Gizli bilgi | QtKeychain 0.15 → GNOME Keyring; 0600 dosya yedeği; `MAKARA_TMDB_API_KEY` | NFR-07 (ADR-007) | Sadece 0600 dosya |
| Disk kimliği | `/proc/self/mountinfo` + libudev (`ID_FS_UUID`) + POLLPRI bildirimi | UUID çakışmasını ve btrfs/bind mount'u doğru ele alır, test edilebilir (ADR-006) | UDisks2 D-Bus |
| Uyku engelleme | xdg-desktop-portal `org.freedesktop.portal.Inhibit` (QtDBus), yedek `org.freedesktop.ScreenSaver` | Wayland'da libmpv'nin `stop-screensaver`'ı gömülü modda çalışmaz | GNOME SessionManager.Inhibit |
| i18n | Qt Linguist, ID tabanlı `qsTrId`, `.ts/.qm`, `QQmlEngine::retranslate()` | Prototip anahtarlarıyla birebir; yeniden başlatmasız (ADR-008) | Metin tabanlı `qsTr` |
| İkonlar | Lucide SVG (ISC), repoya kopya | Tasarım önerisi (G3) | Elle çizim |
| Build | CMake ≥3.28 + Ninja, `CMakePresets.json` | Qt'nin birinci sınıf build sistemi | Meson, qmake |
| Test | Qt Test (C++), Qt Quick Test (QML, offscreen), CTest etiketleri | Qt olay döngüsü/QML ile doğal tek çerçeve (ADR-005) | Catch2 / GoogleTest |
| Sahte servisler | QHttpServer (testte), `FakePlayerEngine`, `FakeVolumeSource`, `InMemorySecretStore` | Ağsız/GPU'suz deterministik testler | QNAM alt sınıfı ile sahte yanıt |
| Lint/format | clang-format 21, clang-tidy 21, qmlformat, qmllint (`all_qmllint`) | Standart Qt/LLVM araçları | — |
| Lisans | GPL-3.0-or-later | libmpv (GPL) ile uyumlu (ADR-009) | GPL-2.0-or-later |

## Sistem görünümü
```mermaid
flowchart TB
  subgraph QML["qml/ (sunum, makara_qml)"]
    Shell[Main.qml + AppShell: TopBar + StackView] --> Pages[Home · Browse · MovieDetail · SeriesDetail · Unmatched · Settings · PlayerScreen]
    Pages --> Comp[components/: AppButton, IconButton, AppDialog, Banner, Toast, Badge, ... · ileride Poster, Shelf, OSD]
    Reg[registration/*Registration.h: QML_FOREIGN kayıt struct'ları]
  end
  App[app/: AppContext · CommandLine · DiagRun  (makara_app)]
  subgraph UI["src/ui (view-model + list model)"]
    VM[Router · WindowGeometry · LaunchContext · PlayerPageModel · ileride HomeVM, DetailVM, ...]
    Models[FolderListModel · ileride ShelfModel, GridModel, EpisodeListModel, UnmatchedModel, TrackListModel]
  end
  subgraph SVC["servisler (makara_services)"]
    Lib[library/: FolderService · ileride ScanService, MatchService, ContinueWatching, LibraryQueries]
    Play[player/: PlayerEngine⇢MpvEngine · MpvVideoItem · HwdecConfig · ileride PlayerController, PlaybackSession]
    Net[net/: ileride HttpClient, TmdbClient, OpenSubtitlesClient, ImageCache]
    Plat[platform/: VolumeSource⇢LinuxVolumeSource · FolderLocator · FileSystemProbe · LanguageManager · Fmt · AppPaths · ileride SecretStore, SleepInhibitor]
  end
  Core[core/: Error · Clock · MountInfoParser · WindowGeometryPolicy · ileride MediaNameParser, TmdbMatcher, ProgressPolicy, AbLoopState, OsHash, TextNormalize]
  Data[data/: Database · SqlScript · migrations · repositories]
  Reg --> App --> UI
  QML --> UI --> SVC
  SVC --> Core
  SVC --> Data
  Play -.->|MpvQt| MPV[(libmpv)]
  Net -.->|HTTPS| TMDB[(TMDB API)] & OS[(OpenSubtitles API)]
  Plat -.-> Kernel[(/proc/self/mountinfo · libudev · D-Bus portal · GNOME Keyring)]
  Data -.-> SQLite[(~/.local/share/makara/library.sqlite)]
```

## Modüller ve sorumlulukları
| Modül | Sorumluluk | Test |
|---|---|---|
| `src/core/` | Saf, Qt Core'a bağlı mantık. Mevcut: `Error` (`ErrorCode`, `Error{code, detail}`, `errorCodeName()`), `Clock` (+`SystemClock`; testte `ManualClock`), `MountInfoParser`, `WindowGeometryPolicy`. Planlı: `MediaNameParser` (T-011, US-003 tablosu), `TmdbMatcher` (T-015), `ProgressPolicy` (30 sn / %90, T-026), `AbLoopState` (T-022), `OsHash` (T-037), `TextNormalize` (Türkçe duyarsız katlama, T-041). (`Fmt` core'da değil, `platform`'dadır: ADR-010 T-046 notu.) | unit |
| `src/data/` | `Database` (açma, pragma, göç, iç içe `transaction()`), `SqlScript` (göç betiğini ifadelere böler; QSQLITE tek sorguda yalnız ilk ifadeyi çalıştırır), `DbLog`, `migrations/*.sql` (Qt resource, `qt_add_resources`), repository'ler: `FolderRepository`, `MediaFileRepository`, `MetadataRepository`, `PlaybackStateRepository`, `SubtitleRepository` (+ iç yardımcı `SqlValues.h`). | integration (geçici DB) |
| `src/platform/` | Mevcut: `VolumeSource` + `LinuxVolumeSource` (mountinfo+libudev+POLLPRI), `FileSystemProbe` (+`RealFileSystemProbe`), `FolderLocator` (saf, statik: `resolve`, `identifyPath`, `diskName`, `isPathWithin`), `LanguageManager`, `Fmt`, `AppPaths`, `VolumeLog`. Planlı: `SecretStore` (+Keychain/File/Fallback, T-014), `SleepInhibitor` (portal, T-023). | unit + integration |
| `src/net/` | Planlı (T-013/T-015/T-037): `HttpClient` (zaman aşımı, hata sınıfı, 429 geri çekilme, hız sınırı, log maskeleme), `TmdbClient`, `OpenSubtitlesClient`, `ImageCache` (indir → `images/`, dil tercih sırası). | integration (QHttpServer) |
| `src/library/` | Mevcut: `FolderService` (ekle/kaldır, durum yayını, `volumes` tablosu güncelleme) + `FolderInfo` değer tipi. Planlı: `ScanService` (T-012: worker'da gezinme+ayrıştırma, ana thread'de toplu yazma, N/M ilerleme, artımlı), `MatchService` (T-015: bekleyenleri eşleştir, görselleri indir, dil yenileme, elle düzeltme), `LibraryQueries` (T-017: raflar, ızgaralar, İzlemeye devam et, eşleşmeyenler, arama). | integration |
| `src/player/` | Mevcut: `PlayerEngine` (arayüz), `MpvEngine` + `MpvVideoItem` (MpvQt), `HwdecConfig` (`--hwdec` > `MAKARA_HWDEC` > `auto-safe`), `PlayerLog`. Planlı: `PlayerController` (T-022: hız, A-B, iz, gecikme, ses, OSD olayları), `PlaybackSession` (T-026: dosya ↔ DB: konum kaydı, izlendi, iz/gecikme geri yükleme, disk kopması). | unit (Fake) + integration (gerçek libmpv, `vo=null`) |
| `src/ui/` | QML'e açılan view-model'ler ve `QAbstractListModel`'ler. Mevcut: `Router` (sayfa yığını; kaydırma konumu **tutmaz**, bkz. "Router"), `WindowGeometry` (pencere boyutu/büyütülmüş durum, QSettings `window/`), `LaunchContext` (QML `Launch`: komut satırı dosyası, `attachPlayer` → `--diag-run`), `PlayerPageModel` (Batch 1 spike oynatıcı sayfasının view-model'i; T-022/T-023'te `PlayerController`'a devredilecek), `FolderListModel`, `UiLog`. | unit + qml |
| `src/app/` | `main.cpp` (OpenGL RHI seçimi, komut satırı, `LanguageManager`/`LaunchContext` kurulumu; yürütülebilirin tek kaynağı), `makara_app` kütüphanesi: `AppContext` (composition root), `CommandLine`, `DiagRun` (`--diag-run` JSON). `AppInfo.h` (ad, sürüm, QML URI). | unit + integration |
| `qml/` | `Main.qml`, `AppShell.qml`, `Theme.qml` (tokens), `components/`, `pages/` (+`pages/settings/`), `player/`, `registration/` (QML_FOREIGN kayıt başlıkları). İş kuralı yok. | qml |

### Build hedefleri ve bağımlılık yönü (mevcut; ADR-010 T-046/T-009 güncellemeleri)
| Hedef | İçerik | Bağlandığı |
|---|---|---|
| `makara_core` | `src/core/` | `Qt6::Core` |
| `makara_data` | `src/data/` + gömülü göçler (`qt_add_resources(makara_data "makara_migrations" PREFIX "/migrations" ...)`) | `makara_core`, `Qt6::Sql` |
| `makara_services` | `src/library`, `src/player`, `src/platform`, `src/ui` (ileride `src/net`); `qt_extract_metatypes` ile metatip dışa verir (MpvQt'nin `MpvAbstractItem`'ı için moc JSON'u özel komutla üretilir) | `makara_core`, `makara_data`, Qt Gui/Network/DBus/Qml/Quick/Svg, `MpvQt::MpvQt`, `PkgConfig::UDEV` |
| `makara_app` | `src/app/` (`AppContext`, `CommandLine`, `DiagRun`) | `makara_services` |
| `makara_qml` (+`makara_qmlplugin`) | QML modülü `Makara`: QML dosyaları, `qml/registration/*Registration.h`, ikon kaynakları, `.qm` çevirileri | `makara_app`, `makara_services` |
| `makara_app_info` | INTERFACE: `AppInfo.h` include yolu + `MAKARA_VERSION` | — |
| `makara` | yalnızca `src/app/main.cpp` | `makara_qmlplugin` (`Q_IMPORT_QML_PLUGIN(MakaraPlugin)`), `makara_app`, `makara_app_info`, alt katmanlar |

Yön: **`makara_qml` → `makara_app` → `makara_services` → `makara_data` → `makara_core`**. `makara_services` asla
`makara_qml`/`makara_qmlplugin`'e bağlanmaz (tests/CMakeLists.txt configure kontrolü, `tst_services_layering`,
`tst_project_config.py`). Testler katmanlara doğrudan bağlanır; sahteler `makara_test_fakes` (→ `makara_services`),
QML testleri `makara_qml_test_support` (→ `makara_qml`, `makara_test_fakes`). Bilinen istisna: `.qm` çeviri
kaynakları `makara_qml`'e gömülü olduğundan `tst_fmt`, `tst_language_manager`, `tst_i18n_acceptance` `makara_qml`'e
bağlanır (T-046 takip önerisi; taşıma planlanmadı).

### QML'e açma deseni (mevcut; ADR-010 T-046)
Sınıf kendi katmanında (`makara_services`) kalır ve `QML_*` makrosu taşımaz. `makara_qml`'de
`qml/registration/<Alan>Registration.h` içine ince bir struct yazılır:
```cpp
// qml/registration/LibraryRegistration.h (kısaltılmış)
struct FoldersRegistration {
    Q_GADGET
    QML_FOREIGN(FolderService)
    QML_NAMED_ELEMENT(Folders)
    QML_SINGLETON
public:
    static FolderService *create(QQmlEngine *, QJSEngine *) {
        AppContext *context = AppContext::current();
        if (!context) return nullptr;                       // AppContext'siz motor: QML erişimi hata verir
        QJSEngine::setObjectOwnership(&context->folders(), QJSEngine::CppOwnership);
        return &context->folders();
    }
};
```
- Uygulama ömürlü servis singleton'ları nesneyi `AppContext::current()` (ya da `LanguageManager::current()`,
  `LaunchContext::current()`) üzerinden döndürür ve `CppOwnership` uygular. `Router` ve `WindowGeometry` AppContext
  yoksa motor başına yeni örnek döndürür (araçlar, AppContext kurmayan QML testleri); `Folders` AppContext olmadan yoktur.
- Durumsuz, motor başına yardımcılar (`Fmt`) her motor için yeni, motorun sahip olduğu örnek döndürür.
- Diğer biçimler: `QML_UNCREATABLE` (`PlayerEngine`, `FolderListModel`), `QML_VALUE_TYPE` (`playbackDiagnostics`),
  `QML_ANONYMOUS` (`MpvAbstractItem`, `VideoSurface`'ın tabanı), oluşturulabilir tür (`PlayerPageModel`, `VideoSurface`).
- Kayıt dosyaları: `PlatformRegistration.h` (LanguageManager, Fmt), `PlayerRegistration.h` (VideoSurface, PlayerEngine,
  PlaybackDiagnostics), `UiRegistration.h` (PlayerPageModel, Launch, Router, WindowGeometry), `LibraryRegistration.h`
  (Folders, FolderListModel). Yeni alanlar (ör. `NetRegistration.h`, T-013/T-014) aynı deseni izler ve `qml/CMakeLists.txt`
  `SOURCES` listesine eklenir. Context property kullanılmaz.

### `AppContext` (mevcut, T-009)
`src/app/AppContext.{h,cpp}` (`makara_app`). Uygulama grafiğinin sahibi ve QML singleton'larının kaynağı.
- `struct Parts { unique_ptr<Database> database /*açık + göç edilmiş*/; unique_ptr<VolumeSource> volumes;
  const Clock *clock /*nullptr = SystemClock*/; const FileSystemProbe *probe /*nullptr = RealFileSystemProbe*/;
  QString settingsFile; QString subtitlesDir; }` → `explicit AppContext(Parts)`.
- Sahip olduğu nesneler: `Database`, `VolumeSource`, `Router`, `WindowGeometry`, `FolderService` (erişim: `database()`,
  `volumes()`, `router()`, `windowGeometry()`, `folders()`). Yeni servisler (ScanService, TmdbClient, SecretStore,
  MatchService, ...) buraya `unique_ptr` üye + erişimci olarak eklenir ve kurucuda bağımlılık sırasıyla oluşturulur.
- `static createDefault()` → `std::expected<unique_ptr<AppContext>, Error>`: `AppPaths::ensureDataDirs()` →
  `Database::open(AppPaths::databaseFile())` → `LinuxVolumeSource` → `AppContext`. Hata: `IoError` / `Database*`.
- `static current()` / `setCurrent(AppContext*)`: QML singleton `create()` fonksiyonlarının okuduğu örnek.
  AppContext her QML motorundan uzun yaşamalıdır (singleton'lar C++ sahipli).
- `LanguageManager` ve `LaunchContext` AppContext'e ait **değildir**: `main.cpp` bunları AppContext'ten önce kurar
  (çeviriler DB açılmadan yüklenir; T-047 başlangıç hata penceresi bu sayede çevrili metin gösterebilir).
- Testler: `tests/support/TestAppContext` geçici DB + `FakeVolumeSource` + gerçek dosya sistemiyle bir `AppContext`
  kurup `setCurrent()` yapar; QML testlerinde `MakaraTest` → `TestEnv` (mount/unmount, geçici dizin, medya satırı ekleme).

### Başlangıç sırası (`main.cpp` + `AppContext`)
Mevcut (Batch 2 sonu, `src/app/main.cpp`):
1. `QQuickWindow::setGraphicsApi(OpenGL)` → `QGuiApplication` → `parseCommandLine` (hata: stderr + çıkış 2) →
   `HwdecConfig::setCommandLineValue`.
2. `LanguageManager` (QSettings `ui/language`, `--lang` oturum geçersiz kılması, çevirmenler yüklenir) → `setCurrent`.
3. `LaunchContext` (komut satırı dosyası) → `setCurrent`.
4. `AppContext::createDefault()`: veri dizinleri → `Database` aç + göç → `LinuxVolumeSource` ilk listeyi okur →
   `FolderService` kurucuda tüm klasörleri `FolderLocator` ile çözer. Hata: bugün stderr + çıkış 1; **T-047** bunu
   çevrili bir hata penceresine çevirir (LanguageManager zaten kurulu olduğundan metinler çevrilidir).
5. `--diag-run` varsa `DiagRun` `Launch.playerAttached`'a bağlanır.
6. `QQmlApplicationEngine` → `languages.attachEngine()` → `loadFromModule("Makara", "Main")`; `Main.qml`
   `WindowGeometry.restore()` + `Router.start(Launch.initialFile)`.

Planlı ekler (adım 4'ün sonuna, ilgili görevlerde):
- `SecretStore` async okuma başlatılır (T-014).
- QML yüklenir; ana sayfa **önbellekten** (DB + `images/`) çizilir (US-021 ≤2 sn, US-005 ≤2 sn) (T-016).
- Arka planda: çevrimiçi klasörler için artımlı tarama (T-012) → anahtar hazırsa bekleyen eşleştirmeler (T-015) →
  dil değişmişse metadata yenileme (T-031).

### Oynatma akışı
Bugün (Batch 1–2): `Router.openPlayer(filePath)` (komut satırı ya da Ana sayfadaki "Dosya aç") yığına `PlayerScreen`
iter; `PlayerScreen` T-005'in `PlayerPage`'ini sarar, `PlayerPageModel` motoru yalnızca `VideoSurface`'ın `ready()` sinyalinden
sonra yükler (ADR-002 spike bulgusu). Hedef (T-022'den itibaren `openPlayer` kaldırılır):
`Router.play(PlayRequest{fileId, mode: resume|start|ask})` → `PlaybackSession` dosyanın klasörünün durumunu
`FolderService::folder(id)`'den okur (FolderService her `VolumeSource.changed`'de `FolderLocator` ile yeniden çözer;
çözümü tekrar hesaplamaya gerek yok):
Offline/Duplicate → "Diski takın" diyaloğu (US-022); MissingOnDisk veya dosya yok → "Dosya bulunamadı";
Online → `PlayerPage` açılır, `PlayerController` motoru yükler (`start` konumu, kayıtlı iz/gecikme), `PlaybackSession`
10 sn'de bir ve çıkışta kaydeder. `Folders.statusChanged` ile oynayan dosyanın klasörü çevrimdışı olursa veya mpv okuma
hatası verirse: konum kaydedilir, oynatma durur, "Disk bağlantısı kesildi" (US-024).

## Veri modeli
SQLite şema v2. **Tek doğruluk kaynağı `src/data/migrations/` göçleridir** (`0001_initial.sql` + `0002_scan.sql`);
aşağıdaki blok v1 dosyasının birebir kopyasıdır (2026-12-09; yalnızca baştaki SPDX/başlık yorumları çıkarıldı), v2'nin
eklediği iki sütun `media_files` tablosunda `-- v2` yorumuyla gösterilir ve bloğun altındaki "v2 (T-012)" notunda
açıklanır. Zamanlar Unix epoch saniye (INTEGER). Şema değişikliği yalnızca yeni bir göç dosyasıyla yapılır; bu blok o
zaman güncellenir.
```sql
-- Last seen disk information (display: disk name).
CREATE TABLE volumes (
    uuid TEXT PRIMARY KEY,
    label TEXT,
    last_mount_point TEXT,
    last_seen_at INTEGER
);

CREATE TABLE library_folders (
    id INTEGER PRIMARY KEY,
    identity_mode TEXT NOT NULL CHECK (identity_mode IN ('uuid', 'path')),
    volume_uuid TEXT,                 -- set in uuid mode (volumes.uuid), NULL in path mode
    rel_path TEXT NOT NULL,           -- uuid: relative to the file system root ("/Filmler"); path: absolute path
    last_abs_path TEXT NOT NULL,      -- last resolved full path (Settings: "current path")
    previous_abs_path TEXT,           -- previous path if it changed ("disk mounted at a new path")
    added_at INTEGER NOT NULL,
    last_scan_at INTEGER,
    CHECK ((identity_mode = 'uuid') = (volume_uuid IS NOT NULL)),
    UNIQUE (identity_mode, volume_uuid, rel_path)
);
-- UNIQUE above treats NULL volume_uuid values as distinct, so path-mode folders need their own unique index.
CREATE UNIQUE INDEX idx_folders_path ON library_folders(rel_path) WHERE identity_mode = 'path';

CREATE TABLE media_files (
    id INTEGER PRIMARY KEY,
    folder_id INTEGER NOT NULL REFERENCES library_folders(id) ON DELETE CASCADE,
    rel_path TEXT NOT NULL,           -- relative to the folder
    size_bytes INTEGER,
    mtime INTEGER,
    added_at INTEGER NOT NULL,
    presence TEXT NOT NULL DEFAULT 'present' CHECK (presence IN ('present', 'missing')), -- US-030
    parsed_kind TEXT NOT NULL CHECK (parsed_kind IN ('movie', 'episode', 'unknown')),
    parsed_title TEXT,
    parsed_year INTEGER,
    parsed_season INTEGER,
    parsed_episode INTEGER,
    series_group_key TEXT,            -- normalize(series name) + series root folder (US-020 group)
    match_state TEXT NOT NULL CHECK (match_state IN ('pending', 'matched', 'unmatched')),
    unmatched_reason TEXT CHECK (unmatched_reason IN ('parse_failed', 'no_result', 'ambiguous')),
    manual_match INTEGER NOT NULL DEFAULT 0, -- 1 = fixed by hand, scans never change it
    movie_id INTEGER REFERENCES movies(id) ON DELETE SET NULL,
    episode_id INTEGER REFERENCES episodes(id) ON DELETE SET NULL,
    UNIQUE (folder_id, rel_path)
    -- v2 (0002_scan.sql, ALTER TABLE ... ADD COLUMN, so they come last in the column order):
    -- parsed_season_assumed INTEGER NOT NULL DEFAULT 0, -- episodes: season 1 assumed (ParsedMedia::seasonAssumed)
    -- is_extra INTEGER NOT NULL DEFAULT 0               -- bonus material (isExtra()): unmatched, never sent to TMDB
);
CREATE INDEX idx_files_added ON media_files(added_at DESC);
CREATE INDEX idx_files_movie ON media_files(movie_id);
CREATE INDEX idx_files_episode ON media_files(episode_id);

CREATE TABLE movies (
    id INTEGER PRIMARY KEY,
    tmdb_id INTEGER UNIQUE NOT NULL,
    title TEXT,
    original_title TEXT,
    year INTEGER,
    overview TEXT,
    runtime_min INTEGER,
    rating REAL,
    poster_file TEXT,                 -- file name relative to images/
    backdrop_file TEXT,
    meta_language TEXT NOT NULL,
    updated_at INTEGER
);

CREATE TABLE series (
    id INTEGER PRIMARY KEY,
    tmdb_id INTEGER UNIQUE NOT NULL,
    title TEXT,
    original_title TEXT,
    first_air_year INTEGER,
    last_air_year INTEGER,
    overview TEXT,
    poster_file TEXT,
    backdrop_file TEXT,
    meta_language TEXT NOT NULL,
    updated_at INTEGER
);

CREATE TABLE episodes (
    id INTEGER PRIMARY KEY,
    series_id INTEGER NOT NULL REFERENCES series(id) ON DELETE CASCADE,
    season INTEGER NOT NULL,
    episode INTEGER NOT NULL,
    title TEXT,
    overview TEXT,
    runtime_min INTEGER,
    still_file TEXT,
    UNIQUE (series_id, season, episode)
);

-- Genre names are in the interface language.
CREATE TABLE genres (
    tmdb_id INTEGER PRIMARY KEY,
    name TEXT NOT NULL
);
CREATE TABLE movie_genres (
    movie_id INTEGER REFERENCES movies(id) ON DELETE CASCADE,
    genre_id INTEGER REFERENCES genres(tmdb_id),
    PRIMARY KEY (movie_id, genre_id)
);
CREATE TABLE series_genres (
    series_id INTEGER REFERENCES series(id) ON DELETE CASCADE,
    genre_id INTEGER REFERENCES genres(tmdb_id),
    PRIMARY KEY (series_id, genre_id)
);

CREATE TABLE playback_state (
    file_id INTEGER PRIMARY KEY REFERENCES media_files(id) ON DELETE CASCADE,
    position_s REAL,                  -- NULL = no saved position
    duration_s REAL,
    watched INTEGER NOT NULL DEFAULT 0,
    watched_at INTEGER,
    last_played_at INTEGER,
    audio_track TEXT,                 -- "aid:<n>"
    subtitle_track TEXT,              -- "sid:<n>" | "ext:<external_subtitles.id>" | "off"
    sub_delay_ms INTEGER NOT NULL DEFAULT 0,
    hidden_from_continue INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE series_continue_hidden (
    series_id INTEGER PRIMARY KEY REFERENCES series(id) ON DELETE CASCADE,
    hidden_at INTEGER NOT NULL
);

CREATE TABLE external_subtitles (
    id INTEGER PRIMARY KEY,
    file_id INTEGER NOT NULL REFERENCES media_files(id) ON DELETE CASCADE,
    stored_path TEXT NOT NULL,        -- subtitles/<file_id>/<name> (copy converted to UTF-8)
    display_name TEXT,
    language TEXT,
    source TEXT NOT NULL CHECK (source IN ('file', 'opensubtitles')),
    provider_file_id TEXT,
    added_at INTEGER NOT NULL
);
-- Cascade deletes of media_files look rows up by file_id; without this index every deleted file scans the table.
CREATE INDEX idx_subtitles_file ON external_subtitles(file_id);
```
**v2 (T-012, `0002_scan.sql`):** yalnız sütun ekler (tablo yeniden kurulmaz; FK uyarısı geçerli değil).
- `media_files.parsed_season_assumed`: ayrıştırıcı sezonu yoldan bulamayıp 1 varsaydıysa 1 ("Ezel/Ezel 45. Bölüm.mkv");
  T-015 bu (çoğunlukla mutlak) bölüm numaralarını TMDB sezon listesiyle eşler.
- `media_files.is_extra`: ekstra (fragman, kamera arkası, ...; `isExtra()`). US-019 "hiçbir dosya kaybolmaz": satır
  tutulur, `match_state='unmatched'`, `unmatched_reason='parse_failed'` (ayrıştırıcı ekstralar için `Unknown` döner),
  TMDB'ye sorulmaz (T-015 yalnız `pending` satırları işler), raflarda yok, Eşleşmeyenler'de görünür; T-029/T-030 bu
  bayrakla ayrı/katlanmış grup yapabilir. `unmatched_reason`'a `'extra'` değeri eklemek CHECK kısıtı yüzünden tablo
  yeniden kurmayı gerektirirdi; bayrak sütunu bu yüzden seçildi.

G4 sürümüne göre T-006'da eklenen üç madde (gerekçeli, review onaylı):
- `CHECK ((identity_mode = 'uuid') = (volume_uuid IS NOT NULL))`: uuid modunda UUID zorunlu, path modunda yasak
  (repository doğrulamasının DB karşılığı).
- `idx_folders_path` (kısmi UNIQUE): `UNIQUE (identity_mode, volume_uuid, rel_path)` NULL `volume_uuid`'leri farklı
  saydığı için path modundaki çift kayıtları engellemiyordu.
- `idx_subtitles_file`: `media_files` silinirken `ON DELETE CASCADE` `external_subtitles`'ı `file_id` ile arar; indeks
  olmadan her silinen dosya tabloyu baştan tarar.

### Göç ve erişim kuralları (mevcut, T-006)
- **Gömme:** Göç dosyaları `data.qrc` ile değil, `src/CMakeLists.txt`'te
  `qt_add_resources(makara_data "makara_migrations" PREFIX "/migrations" BASE .../data/migrations FILES ...)` ile
  `:/migrations/NNNN_<ad>.sql` olarak gömülür. **Yeni göç dosyası bu `FILES` listesine elle eklenmelidir**; adlar
  1..N boşluksuz numaralanmalıdır (`Database::latestVersion` aksi halde hata verir).
- **Uygulama:** `Database::open(path[, Options{migrationsDir}])` dosyayı/üst dizini oluşturur, `foreign_keys=ON`,
  `journal_mode=WAL`, `synchronous=NORMAL` ayarlar; `PRAGMA user_version`'dan büyük her göçü sırayla, **her birini
  `user_version` artışıyla birlikte tek transaction'da** uygular. Başarısız göç geri alınır, DB önceki sürümde kalır
  (`DatabaseMigrationFailed`); DB daha yeniyse `DatabaseSchemaTooNew`. İlk göç başarısız olursa diskte v0 (boş) dosya
  kalır, sonraki açılışta yeniden denenir. Testler `Options::migrationsDir` ile ek göçlü bir dizin verebilir.
- **Göçlerde FK uyarısı (T-006 review minor 3):** Göçler `foreign_keys=ON` iken transaction içinde çalışır ve SQLite'ta
  transaction içinde `PRAGMA foreign_keys=OFF` **etkisizdir**. Bu yüzden SQLite'ın "tabloyu yeniden kur" (yeni tablo →
  kopyala → `DROP TABLE` eski → yeniden adlandır) kalıbıyla yazılacak bir göçte `DROP TABLE media_files` örtük bir
  `DELETE` yapar ve `ON DELETE CASCADE` ile `playback_state` / `external_subtitles` verisini **siler**. Kural: tablo
  yeniden kuran bir göç yazılmadan önce `Database`'e göç başına bir işaret (ör. dosya başında `-- makara: foreign_keys=off`)
  ile "FK'yi transaction dışında kapat → göçü uygula → `PRAGMA foreign_key_check` (boş olmalı) → FK'yi aç" mekanizması
  eklenmeli ve bir v1→v2 testinde ilerleme/altyazı satırlarının korunduğu doğrulanmalıdır. Sütun ekleme (`ALTER TABLE
  ... ADD COLUMN`) ve yeni tablo/indeks bu riski taşımaz. Bugün yalnızca v1 var; etkisi yok (ADR-003 güncellemesi).
- **Boş string → NULL:** Repository'ler metin alanlarını `SqlValues::bindText` ile bağlar: boş `QString` NULL olarak
  saklanır, NULL null `QString` olarak okunur. Bu yüzden "boş" ile "yok" ayrımı metin sütunlarında yapılmaz; sorgularda
  `= ''` değil `IS NULL` kullanılır. `std::optional<T>` alanlar `bindOptional` ile NULL'a eşlenir.
- **Tek bağlantı, ana thread:** `Database` sahip thread dışından kullanılırsa reddeder (log + hata). `prepare()` her
  zaman bağlı değer kullanır (SQL'e değer birleştirilmez); SQLite kısıt hataları `ErrorCode::ConstraintViolation`'a
  eşlenir. `transaction()` iç içe çağrılabilir (iç seviye SAVEPOINT). `close()` sonrası repository'ler çökmeden
  `DatabaseQueryFailed` döner.
- **`MediaFileRepository::upsertBatch`:** tek transaction + `RETURNING id`. Yeniden taramada ayrıştırma alanları
  değişmişse ve `manual_match = 0` ise eşleşme `pending`'e döner (film/bölüm bağı temizlenir); `manual_match = 1`
  satırlara dokunulmaz. Başlangıç durumu ayrıştırmadan gelir (T-012): `parsed_kind = 'unknown'` (ekstralar dahil) →
  `unmatched` / `parse_failed`, diğerleri `pending`; ayrıştırma değişip eşleşme sıfırlanınca da aynı başlangıç durumuna
  döner. "Ayrıştırma değişti" karşılaştırması tür, ad, yıl, sezon, bölüm, `series_group_key`, `parsed_season_assumed`
  ve `is_extra` alanlarını kapsar (T-012: `series_group_key` değişimi dizinin başka bir gruba/köke düştüğü anlamına
  gelir; eski bölüm bağı yanlış diziye işaret edebileceği için otomatik eşleşme sıfırlanır). Otomatik eşleştirmenin elle düzeltmeyi ezmemesi için
  T-015/T-030 `WHERE manual_match = 0` koşullu yolu kullanır (review minor 2).

Kurallar:
- Bir film birden fazla dosyayla eşleşirse ızgarada tek kart; oynatılan dosya en son eklenen (Varsayım 4).
- Klasör kaldırılınca (`FolderService::removeFolder`, tek transaction) `ON DELETE CASCADE` dosyaları, ilerlemeyi ve
  altyazı kayıtlarını siler; `MetadataRepository::pruneOrphans()` hiçbir dosyanın göstermediği filmleri ve hiçbir
  bölümüne dosya bağlı olmayan dizileri siler (var olan dizinin dosyasız bölümleri kalır). Ardından yalnızca
  `subtitles/<file_id>/` kopyaları silinir; arşive dokunulmaz.
- **Hiçbir tarama, `FolderLocator` durumu `Online` olmayan bir klasörün satırlarını silmez veya `missing` yapmaz**
  (`MissingOnDisk` de sayılmaz: gvfs/bağlı olmayan paylaşımlar bu duruma düşebilir).
- `volumes` tablosu `FolderService` tarafından güncellenir (klasör eklenince ve disk her görüldüğünde etiket + bağlama
  noktası); yalnızca çevrimdışı diskin adını göstermek içindir.

## API / arayüz sözleşmeleri
### C++ arayüzleri (sahte uygulamaları `tests/support/`'ta)
Aşağıdaki bloklar kısaltılmış özetlerdir; ayrıntılı sözleşme (yorumlar, ön koşullar) başlık dosyasındadır.

**Oynatıcı (mevcut, T-004/T-005; ADR-002)**
```cpp
// src/player/PlayerEngine.h
struct TrackInfo { Q_GADGET  // Q_PROPERTY MEMBER'lar; operator== default
  enum Type { Audio, Subtitle };  int id; Type type; QString lang, title, codec; int channels;
  bool external, isDefault; QString externalPath; };
struct PlaybackDiagnostics { Q_GADGET  // QML değer tipi `playbackDiagnostics`
  QString hwdecRequested;   // uygulanan mpv `hwdec` seçeneği (HwdecConfig) — T-004 eki
  QString hwdecCurrent, hwdecInterop, videoCodec;
  QString glRenderer, glVendor;  // Qt Quick GL bağlamından bir kez okunur — glVendor T-004 eki
  int width, height; double fps; qint64 droppedFrames, decoderDroppedFrames;
  qint64 firstFrameMs = -1; };   // load() → ilk video-reconfig (ms); -1 = yok — T-005 eki
class PlayerEngine : public QObject {
public:
  enum class SeekMode { Absolute, Relative };  Q_ENUM   // iç içe enum'lar (QML/QSignalSpy için)
  enum class EndReason { Eof, Stopped, Error };  Q_ENUM
  virtual void load(const QString &path, double startSeconds) = 0;
  virtual void setPaused(bool) = 0;  virtual void seek(double s, SeekMode = SeekMode::Absolute) = 0;
  virtual void setSpeed(double) = 0; virtual void setVolume(int percent) = 0; virtual void setMuted(bool) = 0;
  virtual void setAbLoop(std::optional<double> a, std::optional<double> b) = 0;
  virtual void setSubDelay(double seconds) = 0;
  virtual void selectAudioTrack(int id) = 0; virtual void selectSubtitleTrack(int id) = 0; // 0 = kapalı
  virtual void addExternalSubtitle(const QString &path, bool select) = 0;  virtual void stop() = 0;
  [[nodiscard]] virtual PlaybackDiagnostics diagnostics() const = 0;  // son yayılan değer (geç gözlemciler için) — T-005 eki
signals:
  void positionChanged(double); void durationChanged(double); void pausedChanged(bool);
  void tracksChanged(const QList<TrackInfo> &); void fileLoaded();
  void endOfFile(PlayerEngine::EndReason, const QString &error); void diagnosticsChanged(const PlaybackDiagnostics &); };
```
Sözleşme notları (T-022/T-026 için bağlayıcı):
- Tüm istekler asenkron; sinyaller motorun sahibi olan thread'de (GUI) gelir.
- `load()` sonrası önceki dosyanın gecikmiş `positionChanged`/`durationChanged`'i ve değiştirilen dosya için
  `endOfFile(Stopped)` gelebilir: konum/süre yeni dosyanın `fileLoaded`'ına kadar yok sayılır, bu `Stopped` yeni
  oturumun sonu sayılmaz (`PlayerPageModel` bugün bunu yapıyor).
- **Weak client:** MpvQt 1.1.1 `endFile` hata kodunu/`stop` nedenini vermediği için `MpvEngine` aynı mpv çekirdeğine
  yalnızca `MPV_EVENT_END_FILE` dinleyen bir `mpv_create_weak_client` açar; `~MpvEngine` bu istemciyi controller
  yok edilmeden önce kapatmalıdır.
- **Kesik dosya:** EOF, bilinen en ileri konum (`max(time-pos, load start, seek hedefi)`) süreden ≥2 sn önce VE %90'dan
  önce gelirse `EndReason::Error` ("file ended at X s of Y s (truncated?)") verilir (`MpvEngine::isPrematureEof`).
- `MpvVideoItem` (QML `VideoSurface`, `engine` özelliği CONSTANT/CppOwnership) motorun sahibidir; ADR-002 başlangıç
  seçenekleri `HwdecConfig::effective()` ile kurucuda uygulanır. Motor `VideoSurface`'ın `ready()` sinyalinden önce `load()` almamalı.
- Sahte: `tests/support/FakePlayerEngine` (`calls()`, `emit*`, `setTracks`, `setDiagnostics[Values]`; QML'de `MakaraTest`).

**Disk ve klasör çözümleme (mevcut, T-007/T-009; ADR-006)**
```cpp
// src/platform/VolumeSource.h
struct MountedVolume { QString uuid /*boş = yok*/, label, mountPoint, fsRoot, device, fsType;
                       quint64 devNum /*aynı devNum = aynı fs (btrfs alt birimi, bind)*/; };
class VolumeSource : public QObject { virtual QList<MountedVolume> volumes() const = 0; /*bağlama sırasıyla*/
                                      signals: void changed(); };
// Gerçek: LinuxVolumeSource (POLLPRI + 300 ms debounce + 3 sn yoklama). Sahte: tests/support/FakeVolumeSource.

// src/platform/FileSystemProbe.h — salt okunur dosya sistemi soruları
class FileSystemProbe { virtual bool exists(const QString &) const = 0;
                        virtual bool isReadableDir(const QString &) const = 0; };  // RealFileSystemProbe::instance()

// src/platform/FolderLocator.h — saf (G/Ç yalnız FileSystemProbe üzerinden)
enum class FolderStatus { Online, Offline, MissingOnDisk, DuplicateUuid };
struct FolderResolution { FolderStatus status; QString absPath; QString diskName;
                          QString mountPoint, label;           // eşleşen fs'in; yoksa boş — T-007 eki
                          bool remounted; QString previousPath; };
struct PathIdentity { FolderIdentityMode mode; QString volumeUuid, relPath, absPath, mountPoint, label, diskName; };
class FolderLocator { public:
  static FolderResolution resolve(const FolderRecord &, const QList<MountedVolume> &, const FileSystemProbe &,
                                  const std::optional<VolumeRecord> &lastSeen = std::nullopt);
  static PathIdentity identifyPath(const QString &canonicalAbsPath, const QList<MountedVolume> &);
  static QString diskName(FolderIdentityMode, const QString &label, const QString &mountPoint, const QString &folderPath);
  static bool isPathWithin(const QString &path, const QString &base); };  // bileşen bazlı önek
```
`FolderLocator` kuralları (başlıktaki yorum esastır):
- **uuid modu:** UUID'si eşleşen bağlamalar bulunur; **UUID karşılaştırması harfe duyarsızdır**. Aynı `devNum`'un
  birden fazla bağlaması tek dosya sistemidir; `relPath`'i kapsayan en özgül `fsRoot` seçilir (eşitlikte son bilinen
  yolu veren). 0 eşleşme → `Offline` (eski yola başka disk bağlı olsa bile); ≥2 farklı cihaz → `DuplicateUuid`;
  1 → `absPath = mountPoint + (relPath - fsRoot)`, okunabilir dizinse `Online`, değilse `MissingOnDisk`.
  Dosya sistemi bağlı ama klasörü içeren alt birim/bind bağlı değilse → `Offline`. **İç içe mount:** diskten sonra
  klasör yoluna ya da diskin bağlama noktası ile klasör arasına bağlanan başka bir mount klasörü gizler → `Offline`.
  Yol `lastAbsPath`'ten farklıysa `remounted = true`, `previousPath = lastAbsPath`.
- **path modu:** klasör yalnızca okunabilir bir dizinse **ve** onu tutan en uzun önekli mount'un UUID'i yoksa (ya da
  hiçbir mount onu tutmuyorsa) `Online`. Bağlı olmayan ağ paylaşımı sistem diskinde boş, okunabilir bir bağlama noktası
  dizini bırakır; bu durum `Offline`'dır, böylece tarama onu boş klasör sanmaz (US-021). Bilinen kusur (T-012'ye
  aktarıldı): path modunda `mountPoint` yalnız paylaşım tutarken doldurulmalı; bugün bağlı olmayan paylaşımın
  ayrıntısında "Bağlama noktası: /" görünüyor.
- **`lastSeen`** (`volumes` satırı) yalnızca çevrimdışı klasörün disk adını vermek içindir; yoksa disk adı son bilinen
  klasör yoludur. Disk adı kuralı: etiket → bağlama noktasının son bileşeni → "/" için `qtTrId("system_disk")` → path
  modunda klasör yolu.
- **`identifyPath` ön koşulu:** `absPath` kanonik olmalıdır (`QFileInfo::canonicalFilePath()`); aksi halde sembolik bağla
  ulaşılan klasör bağın bulunduğu diskin UUID'ini alır. `FolderService::addFolder` kanonikleştirmeyi hem kimlikten hem
  yinelenme kontrolünden önce yapar. tmpfs listelenmediği için `/tmp` altındaki klasör kök diskin UUID'iyle kaydolur
  (kabul edilen sınır).

**Klasör servisi (mevcut, T-009)** — QML singleton `Folders`
```cpp
// src/library/FolderService.h  (yalnız ana thread)
class FolderService : public QObject {
  Q_PROPERTY(FolderListModel *model READ model CONSTANT)
  Q_PROPERTY(QString duplicateDiskName READ duplicateDiskName NOTIFY foldersChanged)  // S-08 çakışma uyarısı; yoksa ""
public:
  enum class AddError { Unreadable, Duplicate, Storage };
  struct Options { QString subtitlesDir; };
  FolderService(Database &, VolumeSource &, const Clock &, const FileSystemProbe &, Options, QObject *parent = nullptr);
  std::expected<FolderInfo, AddError> addFolder(const QString &path);  // başarıda scanRequested(id) dönmeden yayılır
  std::expected<void, Error> removeFolder(qint64 id);                    // çevrimdışı klasör de kaldırılabilir
  QList<FolderInfo> folders() const;  std::optional<FolderInfo> folder(qint64 id) const;
  void refresh();                                                        // VolumeSource::changed'e bağlı, senkron
  Q_INVOKABLE QString addFromUrl(const QUrl &url);  // "" = başarı, değilse çevrilmiş hata (err_folder_read/dup, err_library_db)
  Q_INVOKABLE QString remove(qint64 id);            // onaydan sonra; "" = başarı
  static QString errorMessage(AddError);
signals:
  void foldersChanged();                               // ekleme/kaldırma ya da bir klasörün verisi değişti
  void statusChanged(qint64 folderId, FolderStatus);   // yalnız var olan klasörün durumu hacim değişiminde değişince
  void scanRequested(qint64 folderId); };              // yeni eklenen klasör taranmalı (T-012)
// src/library/FolderInfo.h — değer tipi: id, identityMode, status, name, diskName, absPath, uuid, relPath,
//   mountPoint, label, previousPath (yalnız disk bağlıyken), lastScanAt, itemCount
```
Yinelenme kuralı: aynı disk (UUID harfe duyarsız) ve `rel_path`'lerden biri diğerinin içinde (diskin bugünkü bağlama
noktasından bağımsız); ya da path modu kayıtlar ve erişilebilir klasörler için aynı/iç içe mutlak yol (path modu
kaydın `rel_path`'i durumdan bağımsız karşılaştırılır: çevrimdışı paylaşım yeniden eklenemez). Planlanan `rescanAll()`
T-012'de eklenecek (yeri ve adı T-012'de kesinleşir; bkz. Varsayım 15).

**Gezinme (mevcut, T-008/T-010)** — QML singleton `Router`
```cpp
// src/ui/Router.h
class Router : public QObject {
  Q_PROPERTY(QString activeTab ...)  Q_PROPERTY(Page currentPage ...)  Q_PROPERTY(int depth ...)
  Q_PROPERTY(bool canGoBack ...)     Q_PROPERTY(bool topBarVisible ...)   // NOTIFY currentChanged
public:
  enum class Page : quint8 { None, Home, Browse, Movie, Series, Unmatched, Settings, Player };
  struct Entry { Page page; QVariantMap properties; };
  Q_INVOKABLE void start(const QString &initialFile = {});
  Q_INVOKABLE void goHome();  Q_INVOKABLE bool openBrowse(const QString &mode, const QString &argument = {});
  Q_INVOKABLE void openMovie(qint64 id);  Q_INVOKABLE void openSeries(qint64 id);  Q_INVOKABLE void openUnmatched();
  Q_INVOKABLE void openSettings(const QString &section = {});
  Q_INVOKABLE void openPlayer(const QString &filePath);  // GEÇİCİ: T-022'de play(request) ile değişir
  Q_INVOKABLE bool back();
  QList<Entry> stack() const;  static QUrl pageUrl(Page);
signals:
  void popRequested(int depth); void pushRequested(const QUrl &url, const QVariantMap &properties);
  void currentChanged(); void settingsSectionChanged(const QString &section); };
```
- **Sayfa yığını C++'tadır** (tek doğruluk kaynağı, QML'siz test edilebilir). `AppShell.qml` onu bir `StackView`'da
  `popRequested`/`pushRequested` ile yansıtır. Yığın kuralı: kök her zaman Home; bölüm sayfaları (Browse "movies"/"series",
  Unmatched, Settings) doğrudan Home'un üstüne oturur (Esc her bölümden Ana sayfaya döner; G5 Batch 2'de bu davranış
  onaylandı); detay sayfaları ve oynatıcı açık olanın üstüne itilir; aynı sayfayı yeniden açmak no-op; oynatıcı
  üstteyken yeni dosya oynatıcıyı değiştirir.
- **Kaydırma konumunu Router tutmaz.** `StackView` alttaki sayfaları canlı tuttuğu için `back()` aynı sayfa örneğine
  döner ve `contentY` korunur (`tst_Router.qml::test_backKeepsScrollPosition`). Bir sayfa yığından çıkarılıp yeniden
  açılırsa konum kaybolur (kabul edilen davranış; G4'teki "Router kaydırma konumu saklar" maddesi geçersiz).
- **`openSettings(section)`:** Ayarlar zaten en üstteyse yeni sayfa itilmez; girdinin `section`'ı yerinde güncellenir,
  `settingsSectionChanged(section)` + `currentChanged` yayılır (bölüm değişimi geri geçmişine girmez). Başka sayfadan
  çağrı yığını yeniden kurar. Bilinmeyen/boş bölüm = "general".
- **`openPlayer(filePath)`** Batch 1 oynatıcısının kabukta çalışması için geçicidir; T-022 `play(PlayRequest)`'i ekleyip
  bunu kaldırır (T-022'ye aktarılan not: oynatıcının üstüne detay sayfası itilmesin).
- Üst çubuğun saydam/opak olması sunum bağlamasıdır (`AppShell`: `!page.transparentTopBar || page.scrolled`), Router'da değil.

**Diğer (mevcut)**
- `src/ui/PlayerPageModel.h` (QML'de oluşturulabilir `PlayerPageModel`, T-005): `engine` + `filePath` ikisi de verilince
  `load()`'u kuyruğa alır (gözlemciler önce bağlansın diye); `loaded, paused, position, duration, failed, errorText,
  diagnostics, platform`; `togglePause()`, `seekToFraction()`, `seekBy()`. Yalnızca spike oynatıcı sayfası içindir;
  T-022 `PlayerController` (`Player` singleton) gelince kaldırılır ya da ona devreder.
- `src/ui/LaunchContext.h` (singleton `Launch`): `initialFile`, `localFile(url)`, `attachPlayer(engine)` →
  `playerAttached` (`DiagRun` bağlanır).
- `src/ui/WindowGeometry.h` (singleton `WindowGeometry`): `restore(window)`, `save()`, `stored()`; QSettings `window/`
  (width, height, x, y, maximized); tam ekran saklanmaz; Wayland'de konum uygulanamaz.
- `src/core/Error.h`: `enum class ErrorCode`, `struct Error { ErrorCode code; QString detail; }`, `errorCodeName()`.
  `errorMessageId(ErrorCode)` (ADR-010) **henüz yok**; kullanıcıya hata gösteren ilk görev (T-047) ekler.
- `src/core/Clock.h`: `Clock` (`nowSecs()`), `SystemClock::instance()`; testte `ManualClock`.

**Planlı arayüzler (taslak; adlar ilgili görevde kesinleşir)**
```cpp
// src/platform/SecretStore.h  (ADR-007, T-014)
class SecretStore : public QObject { virtual void read(const QString& key) = 0; virtual void write(const QString& key, const QString& value) = 0;
  virtual void remove(const QString& key) = 0; signals: readFinished(QString key, std::optional<QString> value, Error);
  writeFinished(QString key, Error); };

// src/net/TmdbClient.h  (ADR-004, T-013) — tüm çağrılar async, QFuture<std::expected<T, Error>> döner
validateKey(); searchMovie(query, year, lang); searchTv(query, firstAirYear, lang);
movieDetails(id, lang); tvDetails(id, lang); seasonDetails(tvId, season, lang); images(kind, id, langs);

// src/core/MediaNameParser.h  (T-011)
struct ParsedMedia { enum Kind { Movie, Episode, Unknown } kind; QString title; std::optional<int> year, season, episode; QString seriesGroupKey; };
ParsedMedia parseMediaPath(const QString& relPathInFolder);
```

### QML'e açılan türler ve singleton'lar (ADR-010)
| Ad (QML) | Tür | Durum | Başlıca özellik/metot |
|---|---|---|---|
| `LanguageManager` | singleton (`LanguageManager::current()`) | mevcut | `language` (system/tr/en, yazılabilir), `effectiveLanguage`, `systemLanguage`, `locale`, `revision`, `setLanguage()`, `nativeLanguageName(code)` |
| `Fmt` | singleton (motor başına) | mevcut | `revision`, `speed()`, `signedSeconds()`, `clock()`, `durationMinutes()`, `count()`, `dateTime(epochSecs)`, `decimal(v, n)`; planlı: `remainingMinutes()` |
| `Router` | singleton (AppContext) | mevcut | yukarıda "Gezinme"; `play(request)` T-022'de |
| `WindowGeometry` | singleton (AppContext) | mevcut | `restore(window)`, `save()`, `stored()` |
| `Launch` | singleton (`LaunchContext::current()`) | mevcut | `initialFile`, `localFile(url)`, `attachPlayer(engine)` |
| `Folders` | singleton (AppContext `FolderService`) | mevcut | `model` (`FolderListModel`; roller: folderId, name, diskName, absPath, status, identityMode, uuid, relPath, mountPoint, label, previousPath, lastScanAt, itemCount), `duplicateDiskName`, `addFromUrl(url)`, `remove(id)`; sinyaller `foldersChanged`, `statusChanged(folderId, status)`, `scanRequested(folderId)`; planlı (T-012): yeniden tarama girişi |
| `VideoSurface` | oluşturulabilir (`MpvVideoItem`) | mevcut | `engine` (PlayerEngine); `ready()` sinyali (MpvQt, render bağlamı hazır) |
| `PlayerEngine`, `FolderListModel` | uncreatable | mevcut | — |
| `playbackDiagnostics` | değer tipi | mevcut | `PlaybackDiagnostics` alanları |
| `PlayerPageModel` | oluşturulabilir | mevcut (geçici) | yukarıda; T-022/T-023'te `Player`'a devreder |
| `Library` | singleton | planlı (T-012/T-016/T-017) | `homeHero`, `continueModel`, `recentModel`, `genreShelves`, `movieGrid`, `seriesGrid`, `unmatchedCount`, `scanState {running, done, total}`, `metadataRefresh {running, done, total}`, `banners` |
| `TmdbSettings` | singleton | planlı (T-014) | `keySource` (none/settings/env), `maskedKey`, `saveAndTest(key)`, `state`, `lastError` |
| `Player` | singleton | planlı (T-022) | `PlayerController` örneği: `position`, `duration`, `paused`, `speed`, `volume`, `muted`, `abState`, `subDelay`, `audioTracks`, `subtitleTracks`, `osd(signal)`, `diagnostics` |
| `Theme` | QML singleton (`qml/Theme.qml`) | mevcut | tokens.css karşılıkları (`Theme.colorBgBase`, `Theme.space4`, …); "QML-only" bölümü tokens.css'te karşılığı olmayan oynatıcı/ayarlar ölçülerini tutar (designer tokenlaştırması ertelendi, G5 Batch 2) |

### Log kategorileri
`Q_LOGGING_CATEGORY`, varsayılan seviye info, `QT_LOGGING_RULES="makara.<ad>.debug=true"` ile açılır. Gizli bilgiler
maskelenir (ADR-007).
| Kategori | Değişken / dosya | Durum |
|---|---|---|
| `makara.player` | `lcPlayer`, `src/player/PlayerLog` | mevcut |
| `makara.volume` | `lcVolume`, `src/platform/VolumeLog` | mevcut |
| `makara.db` | `lcDb`, `src/data/DbLog` | mevcut |
| `makara.i18n` | `lcI18n`, `src/platform/LanguageManager.cpp` | mevcut |
| `makara.ui` | `lcUi`, `src/ui/UiLog` (bilinmeyen gezinme modu, geometri geri yükleme) | mevcut (T-008) |
| `makara.scan` | `lcScan` | planlı (T-012) |
| `makara.net` | `lcNet` | planlı (T-013) |

### Komut satırı ve ortam değişkenleri
| Ad | Amaç |
|---|---|
| `makara [dosya]` | Dosyayı doğrudan oynatıcıda aç (Batch 1 spike; US-032'de tam davranış) |
| `--hwdec=<değer>` / `MAKARA_HWDEC` | mpv hwdec'i geçersiz kıl (`auto-safe` varsayılan, `nvdec`, `nvdec-copy`, `vaapi`, `no`) |
| `--diag-run=<sn>` | Dosyayı N sn oynatıp teşhis JSON'unu stdout'a yazar ve çıkar (spike ölçümü, `gpu` testleri) |
| `--lang=tr\|en` | Dil seçimini bu çalıştırma için geçersiz kıl (QA/test) |
| `MAKARA_TMDB_API_KEY` | TMDB anahtarı (ayar yoksa kullanılır, US-001) — planlı (T-014) |
| `MAKARA_DATA_DIR`, `MAKARA_CONFIG_DIR` | Veri/ayar dizinlerini değiştir (test, deneme profili) |
| `MAKARA_TMDB_BASE_URL`, `MAKARA_TMDB_IMAGE_BASE_URL`, `MAKARA_OPENSUBTITLES_BASE_URL` | Sahte sunucuya yönlendir (test, demo) — planlı (T-013, T-037) |
| `MAKARA_TEST_DIRECT`, `MAKARA_KEEP_TEST_DIRS` | Doğrudan çalıştırılan test ikilisinin `$TMPDIR/makara-<test>.*` yalıtımı (`tests/support/DirectRunIsolation.cpp`); yalnız testler |

Komut satırı hatası (`--lang` geçersiz, `--hwdec=` boş, `--diag-run` pozitif tamsayı değil ya da dosyasız) stderr + çıkış 2;
profil açılamazsa bugün stderr + çıkış 1 (T-047 pencereye çevirir); `--diag-run` sonucu: 0 başarı/EOF, 1 hata/zaman aşımı.

## Test stratejisi
Ayrıntı: ADR-005. Komutlar: `CLAUDE.md`.

| Seviye | Araç | Ne test edilir | Etiket |
|---|---|---|---|
| Birim | Qt Test | `core/` saf mantığı (ayrıştırma tablosu, A-B, %90/30 sn, hız/gecikme sınırları, eşleştirme kararları, OsHash, mountinfo, Türkçe katlama, biçimlendirme), `PlayerController` (FakePlayerEngine), `FolderLocator` (FakeVolumeSource) | `unit` |
| Entegrasyon | Qt Test | DB göçleri ve repository'ler (geçici DB), ScanService (geçici dizin ağacı), TmdbClient/MatchService/OpenSubtitlesClient (QHttpServer sahte sunucu), SecretStore (dosya yedeği izinleri), `MpvEngine` gerçek libmpv `vo=null ao=null` | `integration` |
| QML | Qt Quick Test, offscreen | Ekranlar ve bileşenler sahte servislerle: boş durumlar, diyaloglar, kısayollar, OSD metinleri, dil değişimi, 1024×640'ta taşma (`implicitWidth > width` denetimi) | `qml` |
| Performans | Qt Test (`QElapsedTimer`) | 1.000 dosya tarama ≤30 sn, 2.000 öğe ana sayfa modeli ≤2 sn, ızgara ≤1 sn, arama ≤300 ms | `perf` |
| GPU / sistem | `makara --diag-run`, elle | hwdec etkin mi, 4K HEVC 10-bit 60 sn düşen kare <%1, ilk kare ≤1,5 sn | `gpu` (varsayılan hariç) |
| Canlı servis | Qt Test | Gerçek TMDB/OpenSubtitles duman testi | `live` (varsayılan hariç) |
| Elle | Görev dosyasındaki "Elle doğrulama" listesi | Ses perdesi, kaydırma akıcılığı, gerçek disk tak/çıkar/farklı yola bağlama, ekran kararmaması | — |

Test edilebilirlik kuralları:
- Dış dünya arayüz arkasında: `PlayerEngine`, `VolumeSource`, `FileSystemProbe`, `SecretStore`, `SleepInhibitor`, `Clock`, HTTP taban URL'leri.
- Uygulama grafiği testte `TestAppContext` (geçici DB + `FakeVolumeSource`) ile kurulur; QML testleri `MakaraTest` modülündeki `TestEnv` ve `FakePlayerEngine`'i kullanır.
- Doğrudan çalıştırılan test ikilisi gerçek profile yazmaz (`MAKARA_TEST_DIRECT`); CTest zaman aşımında önce SIGTERM gönderir.
- Süreler parametre (10 sn kayıt, 3 sn gizleme, 300 ms debounce): testler kısaltılmış sürelerle çalışır.
- Kabul kriterindeki her kullanıcı metni çeviri ID'siyle doğrulanır (QA, TR ve EN değerlerini `.ts`'ten okur).
- Arşive yazmama (NFR-08): `ScanService`/altyazı testleri arşiv dizininin dosya listesini öncesi/sonrası karşılaştırır.

## Klasör yapısı
Mevcut dosyalar düz, planlılar `(+ ...)` içinde.
```
CMakeLists.txt  CMakePresets.json  LICENSE  THIRD_PARTY.md  CLAUDE.md  .clang-format  .clang-tidy  .qmlformat.ini  .gitignore
src/
  CMakeLists.txt  makara_core / makara_data (+ makara_migrations kaynağı) / makara_services / makara_app hedefleri
  app/        main.cpp, AppContext.{h,cpp}, AppInfo.h, CommandLine.{h,cpp}, DiagRun.{h,cpp}
  core/       Error.h, Clock.h, MountInfoParser, WindowGeometryPolicy, CorePlaceholder.cpp (tst_lint_tools çapası)
              (+ MediaNameParser, TmdbMatcher, ProgressPolicy, AbLoopState, OsHash, TextNormalize)
  data/       Database, SqlScript, DbLog, repositories/{Folder,MediaFile,Metadata,PlaybackState,Subtitle}Repository + SqlValues.h,
              migrations/0001_initial.sql  (qt_add_resources ile gömülü; data.qrc yok)
  platform/   VolumeSource.h, LinuxVolumeSource, VolumeLog, FileSystemProbe.h, FolderLocator, LanguageManager, Fmt, AppPaths
              (+ SecretStore*, SleepInhibitor)
  net/        (+ HttpClient, TmdbClient, OpenSubtitlesClient, ImageCache)
  library/    FolderService, FolderInfo.h  (+ ScanService, MatchService, LibraryQueries, ContinueWatching)
  player/     PlayerEngine.{h,cpp}, MpvEngine, MpvVideoItem, HwdecConfig, PlayerLog  (+ PlayerController, PlaybackSession)
  ui/         Router, WindowGeometry, LaunchContext, PlayerPageModel, FolderListModel, UiLog  (+ *ViewModel, *Model)
qml/
  CMakeLists.txt  Main.qml  AppShell.qml  Theme.qml
  registration/ LibraryRegistration.h PlatformRegistration.h PlayerRegistration.h UiRegistration.h  (+ NetRegistration.h ...)
  components/ AppButton AppDialog AppIcon AppPage AppScrollBar AppText AppToolTip Badge Banner ControlBase ElevationShadow
              EmptyState FocusRing IconButton NavTab ProgressLine RadioRow Skeleton Spinner Toast TopBar
              (+ Poster, ContinueCard, Shelf, Menu*, ...)
  pages/      HomePage BrowsePage MovieDetailPage SeriesDetailPage UnmatchedPage SettingsPage PlayerScreen
              settings/{GeneralSection,LibrarySection}.qml  (+ SetupView, settings/{Tmdb,Subtitles,About}Section ...)
  player/     PlayerPage DiagnosticsPanel PlayerButton  (+ Overlay, SeekBar, SpeedMenu, TrackPanel, OnlineSubtitlePanel, Osd)
assets/icons/ (Lucide 1.8.0 SVG alt kümesi + LICENSE-lucide.txt + README.md), (+ assets/tmdb/ resmi logo)
i18n/         makara_en.ts  makara_tr.ts
tests/
  CMakeLists.txt
  support/    FakePlayerEngine, FakeVolumeSource, TestAppContext, QmlTestEnvironment, MediaFixtures, TempDataDir, LogCapture,
              DirectRunIsolation.cpp, run_isolated.sh
              (+ FakeTmdbServer, FakeOpenSubtitlesServer, InMemorySecretStore, fake_services demo yürütülebilir)
  unit/       tst_*.cpp, tst_*.py
  integration/ tst_*.cpp, tst_*.py, tst_*.sh
  qml/        tst_*.qml + qml_test_main.cpp
  fixtures/   mountinfo/*.txt  migrations/*.sql  i18n/  (+ tmdb/*.json  opensubtitles/*.json  subtitles/*.srt)
tools/        lint.sh  format.sh  common.sh  make_fixtures.sh  run-nvidia.sh  lsan.supp  i18n_import.py  i18n_check.py  i18n_lib.py  i18n_catalog.py
docs/         pipeline dokümanları (uygulama kodu değil)
```

## Önemli kararlar (ADR)
| ADR | Konu | Durum |
|---|---|---|
| [ADR-001](adr/ADR-001-stack-qt6-qml-cpp.md) | Qt 6.10 / QML + C++23, CMake+Ninja, yalnızca apt bağımlılıkları | Önerildi |
| [ADR-002](adr/ADR-002-video-libmpv-mpvqt.md) | libmpv + MpvQt (OpenGL), `PlayerEngine` soyutlaması, hwdec politikası, GPU seçimi | Kabul edildi (S-001, 2026-12-07) |
| [ADR-003](adr/ADR-003-persistence-sqlite-qtsql.md) | SQLite (Qt SQL), göçler, veri dizinleri, QSettings | Önerildi (+ güncelleme 2026-12-09: gömme, boş→NULL, göçlerde FK) |
| [ADR-004](adr/ADR-004-http-tmdb-opensubtitles.md) | QNAM, enjekte edilebilir taban URL, 429/hız sınırı, QHttpServer sahte sunucu | Önerildi |
| [ADR-005](adr/ADR-005-test-strategy.md) | Qt Test + Qt Quick Test + CTest etiketleri, ffmpeg ile fixture üretimi | Önerildi |
| [ADR-006](adr/ADR-006-disk-identity-uuid.md) | Disk kimliği: mountinfo + libudev UUID, POLLPRI bildirimi, yolla tanıma yedeği | Önerildi (+ güncelleme 2026-12-09: T-007/T-009 kuralları) |
| [ADR-007](adr/ADR-007-secrets-storage.md) | QtKeychain (GNOME Keyring), 0600 dosya yedeği, `MAKARA_TMDB_API_KEY` | Önerildi |
| [ADR-008](adr/ADR-008-i18n-qt-idbased.md) | Qt i18n, ID tabanlı `qsTrId`, i18n.js aktarımı, çalışma anında dil değişimi | Önerildi |
| [ADR-009](adr/ADR-009-license-gpl3.md) | GPL-3.0-or-later | Önerildi |
| [ADR-010](adr/ADR-010-layering-threading.md) | Katmanlar, QML singleton açma, thread modeli, hata/log | Önerildi (+ güncellemeler T-001, T-046, 2026-12-09: AppContext/makara_app, `makara.ui`) |

## Görev planı
Görev ayrıntıları `docs/tasks/T-NNN-*.md`. Sıra: Must → Should → Could. Her batch sonunda elle denenebilir bir şey var.
Durum (2026-12-09): Batch 1 ve 2 **tamamlandı** (G5 onaylı, `main`'e birleştirildi); Batch 3 sürüyor (`batch-03`).

### Batch 1 (tamamlandı): İskelet + hwdec spike — *sonunda:* `makara <video>` ya da "Dosya aç" ile bir video QML penceresinde oynar; teşhis paneli hwdec (nvdec/vaapi/yazılım), render GPU'su, kodek, çözünürlük ve düşen kareleri gösterir; `tools/run-nvidia.sh` ile NVIDIA'da da denenir; TR/EN arasında anında geçilir
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-001 | Proje iskeleti, CMake preset'leri, boş pencere, lint/format | NFR-14, NFR-15 | - |
| T-002 | Test altyapısı (Qt Test, Qt Quick Test, CTest etiketleri, fixture üretimi) | ADR-005 | T-001 |
| T-003 | i18n altyapısı: .ts aktarımı, LanguageManager, Fmt, i18n_check | US-034, NFR-13 | T-001, T-002 |
| T-004 | PlayerEngine arayüzü + MpvEngine (MpvQt) + headless libmpv testleri | US-009, US-010, NFR-02 | T-002 |
| T-005 | Spike oynatıcı ekranı, teşhis paneli, `--diag-run`, run-nvidia.sh, spike raporu | US-009, NFR-02, B5 | T-003, T-004 |

### Batch 2 (tamamlandı): Kalıcılık, uygulama kabuğu, disk kimliği, ayarlar — *sonunda:* üst gezinmeli kabuk açılır; Ayarlar > Genel'den dil anında değişir; Ayarlar > Kütüphane'den klasör eklenir/kaldırılır, disk adı, tam yol, durum ve UUID ayrıntısı görünür; disk takılıp çıkarılınca ya da farklı yola bağlanınca durum ≤5 sn'de güncellenir; yeniden başlatınca her şey yerinde
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-046 | QML_FOREIGN kayıt deseni (LanguageManager/Fmt → makara_services) + i18n_check kapsamı (Batch 1 sonrası orkestratör ekledi, G5 Batch 1 onaylı) | US-034 (altyapı), NFR-13 | T-003 |
| T-006 | Veritabanı, şema v1, göç altyapısı, repository'ler | US-002, US-016, NFR-09 | T-002, T-046 |
| T-007 | VolumeSource (mountinfo + libudev + POLLPRI) ve FolderLocator | US-033, US-023, US-021 | T-002 |
| T-008 | Uygulama kabuğu: Theme, temel bileşenler, üst çubuk, Router, pencere geometrisi | US-005 (gezinme), NFR-11, NFR-14 | T-003 |
| T-009 | FolderService + Ayarlar > Kütüphane (ekle/kaldır/durum/ayrıntı) | US-002, US-033 | T-006, T-007, T-008 |
| T-010 | Ayarlar sayfası iskeleti + Genel > Dil | US-034 | T-008 |

### Batch 3: Tarama ve TMDB eşleştirme — *sonunda:* klasör ekleyince "N / M dosya" ilerlemesi görünür, ana sayfada öne çıkan alan ve "Son eklenenler" rafı TMDB posterleriyle dolar; Ayarlar > TMDB'de anahtar kaydedilip test edilir; anahtar yoksa uyarı şeridi çıkar; anahtar olmadan `fake_services` demo sunucusuyla da denenebilir
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-011 | MediaNameParser (US-003 ayrıştırma tablosu) | US-003 | T-002 |
| T-012 | ScanService: worker'da tarama, artımlı, N/M ilerleme, çevrimdışı koruması | US-003, US-021, US-033 | T-006, T-007, T-011 |
| T-013 | HttpClient + TmdbClient + FakeTmdbServer + `fake_services` | US-004, US-001, NFR-10 | T-002 |
| T-014 | SecretStore + TMDB anahtarı ayarı + ortam değişkeni + uyarı şeridi | US-001, NFR-07 | T-010, T-013 |
| T-015 | MatchService: TmdbMatcher, metadata kaydı, ImageCache, bekleyenleri yeniden deneme | US-004 | T-012, T-013, T-014 |
| T-016 | Ana sayfa v1: kurulum/boş durum, tarama ilerlemesi, öne çıkan alan, Son eklenenler | US-005, US-002, US-003 | T-009, T-015 |
| T-048 | i18n_check ifade bazlı tarama (çok satırlı ifadeler; G5 Batch 2 kararı, orkestratör ekledi) | US-034, NFR-13 | T-046 |
| T-047 | Başlangıç hata penceresi (profil/DB açılamazsa; G5 Batch 2 kararı, orkestratör ekledi) | NFR-11, US-034 | T-009, T-010 |
| T-049 | Ayarlar > TMDB "Anahtarı kaldır" + config dizini 0700 (kullanıcı kararı 2026-12-10, orkestratör ekledi) | US-001, NFR-07 | T-014 |

Bağımlılık kontrolü (2026-12-09): tablo görev dosyalarıyla aynı; döngü yok, Batch 3 dışı bekleyen bağımlılık yok
(T-002, T-006, T-007, T-009, T-010, T-046 tamamlandı). Notlar:
- **T-012** görev dosyasında T-009 bağımlılık olarak yazılı değil, ama `Folders.scanRequested`/`statusChanged`'e bağlanır
  ve `FolderService`'i kullanır (görevin "aktarılan notlar" bölümü). T-009 tamamlandığı için sıralamayı etkilemez.
- **T-048** yalnızca araç (`tools/i18n_check.py`, `tests/unit/tst_i18n_tools.py`); diğer görevlerle dosya çakışması yok,
  ilk sırada ya da paralel yapılabilir. Batch 3'ün QML ekranlarından (T-014, T-016, T-047) önce bitmesi, onların çok
  satırlı bağlamalarının da denetlenmesini sağlar.
- **T-047** `main.cpp` ve `AppContext`'e dokunur; T-012–T-015 de AppContext'e servis ekler. Aynı dosyada çakışmayı
  azaltmak için STATE'teki sıra (T-047 en sonda) uygundur. T-047 `errorMessageId(ErrorCode)`'u (ADR-010) ekler.
- **T-016** `Toast.show()`'u ilk kullanan görevdir: açık toast'un dil değişiminde çevrilmesi (T-010 review) orada çözülür.

### Batch 4: Göz atma — *sonunda:* Filmler/Diziler ızgaraları sıralamayla, film ve dizi detay sayfaları (sezon seçici, bölüm listesi) gezilir; klavyeyle dolaşılır; detaydan "Oynat" videoyu açar
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-017 | LibraryQueries + Grid/Shelf/Episode modelleri + performans testleri | US-005, US-006, NFR-03, NFR-04 | T-015 |
| T-018 | Poster, ContinueCard, Shelf bileşenleri (hover, odak, yer tutucu, rozetler) + klavye gezinmesi | US-005, NFR-11 | T-016 |
| T-019 | Filmler ve Diziler ızgara sayfaları | US-006 | T-017, T-018 |
| T-020 | Film detay sayfası | US-007 | T-017, T-018, T-005 |
| T-021 | Dizi detay sayfası | US-008 | T-017, T-018, T-005 |

### Batch 5: Oynatıcı ve izleme araçları — *sonunda:* tam oynatıcı: kaybolan overlay, ilerleme çubuğu, tüm kısayollar, hız menüsü, A-B tekrar, ses/altyazı izi paneli, altyazı gecikmesi, dosyadan/sürükle-bırak altyazı, oynatılamayan dosya hatası
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-022 | PlayerController: hız, A-B, iz döngüsü, gecikme, ses, OSD olayları | US-011, US-012, US-013, US-014, US-009 | T-004, T-003 |
| T-023 | Oynatıcı ekranı: overlay, ilerleme çubuğu, otomatik gizleme, kısayollar, OSD, tam ekran, hata ekranı, uyku engelleme | US-009, US-010 | T-022, T-008 |
| T-024 | Hız menüsü, altyazı/ses paneli, gecikme paneli | US-011, US-013, US-014 | T-023 |
| T-025 | Harici altyazı: dosyadan yükle, sürükle-bırak, kopya + UTF-8, yan altyazı, varsayılan iz seçimi | US-015, US-013 | T-024, T-006 |

### Batch 6: Kalınan yer, izlendi, İzlemeye devam et — *sonunda:* filmi yarıda bırakıp çıkınca ana sayfada "İzlemeye devam et" rafında görünür, "Devam et (ss:dd:ss)" kaldığı yerden (iz ve gecikmeyle) başlar; %90'da izlendi işaretlenir; dizide sıradaki bölüm rafta çıkar
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-026 | PlaybackSession: periyodik/çıkış kaydı, 30 sn/%90 kuralları, iz ve gecikme geri yükleme | US-016, US-017, US-013, US-014 | T-022, T-025, T-006 |
| T-027 | Elle izlendi işaretleri, rozetler, sezonu işaretle, N/M bölüm | US-017, US-008 | T-026, T-020, T-021 |
| T-028 | İzlemeye devam et sorgusu + rafı + öne çıkan kuralı + Listeden kaldır + devam/baştan seçimi | US-018, US-005, US-016, US-007, US-008 | T-026, T-018 |

### Batch 7: Eşleşmeyenler, eşleşme düzeltme, dil değişiminde metadata — *sonunda:* "Eşleşmeyenler" sayfası sayı rozetiyle açılır, dosya oynatılır ya da TMDB'de aranıp doğru kayda bağlanır; dil değişince başlık/özet/posterler arka planda yeni dilde yenilenir
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-029 | Eşleşmeyenler sayfası + gezinme rozeti + eşleşmeden oynatma | US-019 | T-017, T-023 |
| T-030 | Eşleşme düzeltme diyaloğu + uygula (film / dizi grubu) + elle kilit | US-020 | T-029, T-015 |
| T-031 | Dil değişiminde metadata yenileme (arka plan, ilerleme hapı) | US-034, US-004 | T-015, T-010 |

### Batch 8: Harici disk davranışları, Hakkında, i18n denetimi (Must'ların sonu) — *sonunda:* disk çıkarılınca şerit + soluk öğeler; çevrimdışı öğeyi oynatınca "Diski takın" diyaloğu, disk takılınca oynatma kendiliğinden başlar; oynatırken disk çekilirse konum kaydedilip uyarı çıkar; Hakkında ekranı; iki dilde tüm ekranlar 1024×640'ta taşmasız
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-032 | Çevrimdışı görünüm: disk ve UUID çakışma şeritleri, örtü ve rozetler | US-021, US-033, US-007 | T-028, T-019 |
| T-033 | Çevrimdışı oynatma denemesi: "Diski takın" diyaloğu, otomatik başlama, dosya bulunamadı | US-022 | T-032, T-026 |
| T-034 | Disk yeniden takılınca artımlı tarama; oynatma sırasında disk çıkarılması | US-023, US-024 | T-033, T-012 |
| T-035 | Hakkında ekranı: TMDB atfı, sürüm, lisanslar | US-025 | T-010 |
| T-036 | i18n ve yerleşim denetimi: tamlık, çoğul/biçim, 1024×640 taşma testleri | US-034, NFR-13 | T-032, T-035 |
| T-050 | Kalıcı olmayan konumdan (tmpfs, gvfs) klasör eklerken uyarı (kullanıcı kararı 2026-12-10, orkestratör ekledi) | US-002, US-033 | T-009 |

### Batch 9: OpenSubtitles (Should) — *sonunda:* Ayarlar > Altyazılar'da hesap girilip test edilir, dil sırası düzenlenir; oynatıcıda "İnternette ara" ile altyazı bulunup indirilir, kalan kota görünür
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-037 | OpenSubtitlesClient + OsHash + FakeOpenSubtitlesServer | US-026, US-027 | T-013 |
| T-038 | Ayarlar > Altyazılar: hesap ve altyazı dil sırası | US-026, US-013 | T-037, T-014 |
| T-039 | Oynatıcıda internetten altyazı arama/indirme paneli | US-027 | T-038, T-025 |

### Batch 10: Tür rafları, arama, kaybolan dosyalar (Should) — *sonunda:* ana sayfada tür rafları, Ctrl+F ile Türkçe karakter duyarsız arama, diskten silinen dosyaların "Bulunamadı" işaretlenmesi ve temizlenmesi
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-040 | Tür rafları ve tür ızgarası | US-028 | T-019 |
| T-041 | Kütüphanede arama | US-029 | T-019 |
| T-042 | Kaybolan dosyaların işaretlenmesi ve temizlenmesi | US-030 | T-034 |

### Batch 11: Could + yerel kurulum (opsiyonel; zaman yoksa "Sonra"ya kayar) — *sonunda:* bölüm bitince "Sıradaki" geri sayımı; Ctrl+O / sürükle-bırak / komut satırıyla kütüphane dışı dosya; uygulama GNOME uygulama menüsünden açılır
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-043 | Sonraki bölümü otomatik oynatma | US-031 (Could) | T-028 |
| T-044 | Kütüphane dışı dosyayı açma | US-032 (Could) | T-026 |
| T-045 | Yerel kurulum: `.desktop`, uygulama ikonu, `cmake --install` | NFR-01 | T-001 |

**Story kapsama kontrolü:** 34 story'nin hepsi en az bir göreve bağlı. Must (27): Batch 1-8. Should (5: US-026…030): Batch 9-10. Could (2: US-031, US-032): Batch 11.

## Riskler
| Risk | Olasılık | Etki | Azaltma |
|---|---|---|---|
| MpvQt (QQuickFramebufferObject/OpenGL) Wayland + NVIDIA PRIME offload'da sorun çıkarır | Düşük (spike sonrası) | Yüksek | **Kapandı (S-001):** varsayılan Intel + `auto-safe` (vaapi) %0 düşen kare; NVIDIA yolu yalnız teşhis aracı (6 ölçümün 2'sinde VO düşüşü). Geri dönüş planı (doğrudan render API) korunuyor; `PlayerEngine` arayüzü değişmez |
| `auto-safe` hibrit sistemde beklenmedik yolu seçer (ör. Intel render + nvdec-copy, yüksek PCIe trafiği) | Düşük | Orta | **Kapandı:** ölçümde Intel render'da `auto-safe` → `vaapi`; ADR-002 "Spike sonucu". Teşhis paneli ve `--diag-run` etkin yolu gösterir |
| 4K HEVC 10-bit'te düşen kare >%1 (B5) | Orta | Orta | Sıfır kopya yolu (Intel vaapi ya da NVIDIA nvdec) seçimi; `vo` ayarları; ölçüm `--diag-run` |
| `sub-codepage=cp1254` beklenmedik sonuç (UTF-8 BOM'suz Türkçe vs. Latin-1) | Düşük | Orta | T-025'te fixture testleri; harici yüklemede kendi UTF-8 dönüşümümüz |
| mountinfo POLLPRI bazı durumlarda tetiklenmez | Düşük | Orta | 3 sn periyodik yoklama güvenlik ağı |
| TMDB eşleştirme oranı <%90 (B2) | Orta | Orta | Belirsizse Eşleşmeyenler'e düşür, elle düzeltme; parser tablosu genişletilebilir |
| Ajanların QML'de görsel kaliteyi tutturamaması | Orta | Orta | Theme.qml tokens birebir; prototip ekran referansı her görevde; G5'te kullanıcı gözle kontrol |
| ID tabanlı çeviri araç zinciri (`-idbased`) yanlış yapılandırılır | Düşük | Orta | T-003'te CMake + `i18n_check` testi; ilk batch'te doğrulanır |
| GNOME Keyring kilitli/erişilemez | Düşük | Düşük | 0600 dosya yedeği (ADR-007) |
| Kapsam büyüklüğü (48 görev) | Yüksek | Orta | Must'lar önce; Batch 9-11 Should/Could, ertelenebilir |
| Tabloyu yeniden kuran bir göç `ON DELETE CASCADE` ile ilerleme/altyazı verisini siler (FK transaction içinde kapatılamaz) | Düşük (bugün yalnız v1) | Yüksek | "Göç ve erişim kuralları"ndaki FK mekanizması o göçten önce eklenir + v1→v2 veri koruma testi (ADR-003 güncellemesi) |
| `AppContext` kurucusu servis sayısıyla büyür; Batch 3'te birden çok görev aynı dosyaya dokunur | Orta | Düşük | Görevler sıralı (STATE); servis başına bir üye + erişimci + kurucuda tek satır; gerekirse alt bileşenlere bölme (ADR-010 "Eksi") |
| MpvQt 1.1.1 her async çağrıda küçük bellek sızdırır | Kesin | Düşük | `tools/lsan.supp` yalnız MpvQt fonksiyonlarını susturur; v1.0 sonrası hedef (STATE) |
| `i18n_check` satır bazlı olduğu için çok satırlı bağlamalardaki çevrilmemiş literal'ler kaçar | Orta | Orta | T-048 (Batch 3 başı): ifade bazlı tarama |

## Varsayımlar
1. Uygulama adı/kimliği "Makara" (`makara`); G3'te varsayılan kabul edildi. Ad değişirse `AppInfo.h`, `app_name` çeviri ID'si ve `.desktop` güncellenir.
2. Kullanıcı Ubuntu 26.04 + depo Qt 6.10.2 kullanmaya devam eder; asgari Qt 6.8 desteklenir.
3. GPU seçimi kod içinde yapılmaz; varsayılan başlatma modu spike sonucuna göre belgelenir (`tools/run-nvidia.sh` ya da varsayılan Intel render).
4. Bir TMDB filmi birden fazla dosyayla eşleşirse (ör. iki sürüm) tek kart gösterilir ve en son eklenen dosya oynatılır; sürüm seçimi MVP dışı.
5. TMDB görselleri `images/` altında kalıcı tutulur (cache dizininde değil), çevrimdışı gösterim (US-004, US-021) için.
6. Ses/altyazı izi kalıcılığı mpv iz numarasıyla (`aid/sid`) yapılır; aynı dosyada iz numaraları değişmez. Harici altyazılar `ext:<id>` ile.
7. Yan altyazı dosyaları (US-013) arşivden okunur (yazılmaz); elle yüklenen/indirilen altyazılar UTF-8'e çevrilmiş kopya olarak veri dizinine yazılır.
8. Disk kimliği çakışması "farklı blok cihazlarında aynı `ID_FS_UUID`" olarak tanımlanır; aynı cihazın birden fazla bağlaması (btrfs alt birimleri, bind mount) çakışma değildir.
9. Oynatıcı teşhis paneli (Batch 1) geliştirici aracıdır; MVP'de `Ctrl+Shift+D` ile açılır kapanır, kullanıcı metni değildir ama yine de çeviri ID'leri kullanır.
10. Toast/şerit/diyalog gibi yeni arayüz metinleri (ör. "Anahtar zinciri kullanılamıyor") i18n.js'te yoksa developer `.ts` dosyalarına TR+EN ekler.
11. (v1.1) Varsayılan GPU yolu: uygulama GPU seçmez (Intel render) + `hwdec=auto-safe` (= vaapi). NVIDIA yalnız
    `tools/run-nvidia.sh` ile, teşhis için (G5 Batch 1).
12. (v1.1) Kaydırma konumu yalnızca yığında canlı kalan sayfalarda korunur (StackView). Bir bölüm sekmesinden diğerine
    geçince eski bölüm sayfası yığından çıkar; geri dönüldüğünde liste en baştan başlar. Batch 4 ızgaralarında bu
    davranış kullanıcıya görünür hale gelir (bkz. Açık soru 2).
13. (v1.1) Metin sütunlarında boş ile NULL ayrımı yapılmaz (repository'ler boş string'i NULL saklar). Bir alanda
    "boş ama var" anlamı gerekirse o görev ayrı bir bayrak sütunu ekler.
14. (v1.1) Tabloyu yeniden kuran ilk göçe kadar göç mekanizması değişmez; FK mekanizması o göçü yazan görevin kapsamındadır.
15. (v1.1) "Yeniden tara" girişi (G4'teki `Folders.rescanAll()`) bugünkü `Folders` API'sinde yoktur; T-012 ekler. Tercih:
    tarama durumu (`scanState`) ile aynı yerde (ScanService / `Library` tarafı); T-012 adı ve yeri kesinleştirir.
16. (v1.1) GNOME Dosyalar'ın (gvfs) bağladığı SMB/NFS paylaşımları ve `/tmp` altındaki klasörler sistem diskinin kimliğiyle
    (uuid modu) kaydolur; paylaşım gidince klasör `MissingOnDisk` olur ve kayıtları korunur (yalnız `Online` klasörde
    "Bulunamadı" değerlendirilir). Doğru "yolla tanıma" için paylaşım fstab/`mount.cifs` ile bağlanmalıdır (Batch 2 raporu).
17. (v1.1) `PlaybackSession` (T-026) klasör durumunu `FolderLocator`'ı yeniden çağırarak değil `FolderService`'ten
    (`folder(id)`, `statusChanged`) okur; FolderService durumun tek sahibidir.

## Açık sorular
G4'teki dört soru kapandı (STATE karar günlüğü): (1) varsayılan GPU yolu spike'a göre Intel + `auto-safe` (G5 Batch 1);
(2) `intel-media-va-driver` kuruldu; (3) Batch 11 opsiyonel, Batch 10 sonrası karar verilecek; (4) lisans GPL-3.0-or-later.

Yeni (v1.1, kullanıcı için; hiçbiri Batch 3'ü engellemiyor, yanıt gelene kadar öneri varsayılan kabul edilir):
1. **gvfs ağ paylaşımları ve `/tmp`:** GNOME Dosyalar'dan bağlanan paylaşım (`/run/user/<uid>/gvfs/...`) ya da `/tmp`
   altındaki bir klasör eklenince Makara bunu sistem diski kimliğiyle kaydediyor (Varsayım 16). Eklerken "Bu konum
   kalıcı değil / yolla tanınmayacak" uyarısı gösterelim mi? (Öneri: uyarı göster ama eklemeye izin ver; Batch 8'de
   T-032/T-034 civarında küçük bir görev.)
2. **Izgara kaydırma konumu:** Filmler ızgarasında aşağı kaydırıp Diziler sekmesine geçince, Filmler'e dönüşte liste en
   baştan açılacak (Varsayım 12; detay sayfasından "Geri" ise konumu korur). Sekmeler arası geçişte de konumun
   hatırlanması istenirse Router'a bölüm başına konum saklama eklenir (T-019). (Öneri: Batch 4'te mevcut davranışla dene,
   gerekirse ekle.)
3. **Dağıtım hedefi** (STATE'te açık): yalnız bu makine mi? (Öneri: evet; T-045 yalnız `cmake --install` + `.desktop`.)

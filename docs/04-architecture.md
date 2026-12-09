# Mimari: Makara (Masaüstü Video Player)

> Sürüm: v1 (2026-12-05, architecture aşaması). Girdi: `docs/01-research.md`, `docs/02-product.md` (PRD v2, 34 story),
> `docs/03-design.md`, `docs/design/tokens.css`, `docs/design/prototype/assets/i18n.js`, `docs/STATE.md` (karar günlüğü).
> Çıktılar: bu doküman, `docs/adr/ADR-001…010`, `docs/tasks/T-001…T-045`, kökte `CLAUDE.md`.

## Özet
- **Stack:** Qt 6.10 (QML + C++23) · libmpv 0.41 + MpvQt 1.1 (OpenGL) · SQLite (Qt SQL) · Qt Network · QtKeychain · libudev · CMake/Ninja · Qt Test + Qt Quick Test. Hepsi Ubuntu 26.04 apt paketlerinden.
- **Mimari:** Saf mantık (`core`) → veri (`data`) → servisler (`library`, `player`, `net`, `platform`) → view-model (`ui`) → QML. Dış dünyaya dokunan her şey (mpv, disk listesi, HTTP, anahtar zinciri, saat) bir arayüzün arkasında; testlerde sahteleri kullanılır.
- **İlk risk önce:** Batch 1, Wayland + hibrit GPU üzerinde libmpv'nin QML içinde donanım hızlandırmalı oynatıldığını kanıtlayan spike'tır.
- **Plan:** 11 batch, 45 görev. Must'lar Batch 1-8'de, Should'lar 9-10'da, Could'lar 11'de (opsiyonel).

## Geliştirme makinesi kontrolü (2026-12-05)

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
| Test sunucusu | `qt6-httpserver-dev` **kurulu değil** (depoda 6.10.2) | Kurulmalı (ADR-004, sahte TMDB/OpenSubtitles). |
| pkg-config modülleri | `mpv`, `Qt6*`, `libudev` için `.pc` yok (dev paketleri kurulu olmadığından) | Kurulumdan sonra `pkg-config --modversion mpv` 2.x vermeli. |

**Kurulacak paketler** (tek komut, `CLAUDE.md`'de de var):
```bash
sudo apt install \
  cmake ninja-build ccache \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
  qt6-svg-dev qt6-httpserver-dev \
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
  subgraph QML["qml/ (sunum)"]
    Shell[Main.qml + TopBar + StackView] --> Pages[Home · Browse · MovieDetail · SeriesDetail · Unmatched · Settings · Player]
    Pages --> Comp[components/: Poster, Shelf, Card, Button, Dialog, Banner, Toast, OSD]
  end
  subgraph UI["src/ui (view-model + list model)"]
    VM[HomeVM · BrowseVM · DetailVM · SettingsVM · PlayerVM]
    Models[ShelfModel · GridModel · EpisodeListModel · FolderListModel · UnmatchedModel · TrackListModel]
  end
  subgraph SVC["servisler"]
    Lib[library/: FolderService · ScanService · MatchService · ContinueWatching · LibraryQueries]
    Play[player/: PlayerController · PlaybackSession · PlayerEngine⇢MpvEngine]
    Net[net/: HttpClient · TmdbClient · OpenSubtitlesClient · ImageCache]
    Plat[platform/: VolumeSource⇢LinuxVolumeSource · FolderLocator · SecretStore · SleepInhibitor · LanguageManager · Fmt]
  end
  Core[core/: MediaNameParser · TmdbMatcher · ProgressPolicy · AbLoopState · OsHash · MountInfoParser]
  Data[data/: Database · migrations · repositories]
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
| `src/core/` | Saf, Qt Core'a bağlı mantık. `MediaNameParser` (US-003 tablosu), `TmdbMatcher` (aday seçimi, yıl, belirsizlik), `ProgressPolicy` (30 sn / %90), `AbLoopState` (A-B durum makinesi), `OsHash` (OpenSubtitles hash), `MountInfoParser`, `TextNormalize` (Türkçe duyarsız katlama), `Error`. | unit |
| `src/data/` | `Database` (açma, pragma, göç), `migrations/*.sql`, repository'ler: `FolderRepository`, `MediaFileRepository`, `MetadataRepository`, `PlaybackStateRepository`, `SubtitleRepository`. | integration (geçici DB) |
| `src/platform/` | `VolumeSource` + `LinuxVolumeSource` (mountinfo+libudev+POLLPRI), `FolderLocator` (klasör durumu: Online/Offline/MissingOnDisk/DuplicateUuid, yol güncelleme), `SecretStore` (+Keychain/File/Fallback), `SleepInhibitor` (portal), `LanguageManager`, `Fmt`, `AppPaths`. | unit + integration |
| `src/net/` | `HttpClient` (zaman aşımı, hata sınıfı, 429 geri çekilme, hız sınırı, log maskeleme), `TmdbClient`, `OpenSubtitlesClient`, `ImageCache` (indir → `images/`, dil tercih sırası). | integration (QHttpServer) |
| `src/library/` | `FolderService` (ekle/kaldır/doğrula, durum yayını), `ScanService` (worker'da gezinme+ayrıştırma, ana thread'de toplu yazma, N/M ilerleme, artımlı), `MatchService` (bekleyenleri eşleştir, görselleri indir, dil yenileme, elle düzeltme), `LibraryQueries` (raflar, ızgaralar, İzlemeye devam et, eşleşmeyenler, arama). | integration |
| `src/player/` | `PlayerEngine` (arayüz), `MpvEngine` + `MpvVideoItem` (MpvQt), `PlayerController` (hız, A-B, iz, gecikme, ses, OSD olayları), `PlaybackSession` (dosya ↔ DB: konum kaydı, izlendi, iz/gecikme geri yükleme, disk kopması). | unit (Fake) + integration (gerçek libmpv, `vo=null`) |
| `src/ui/` | QML'e açılan view-model'ler ve `QAbstractListModel`'ler; navigasyon için `Router` (sayfa istekleri, geri yığını, kaydırma konumu). | qml |
| `src/app/` | `main.cpp` (OpenGL RHI seçimi, komut satırı), `AppContext` (composition root, başlangıç sırası), `AppInfo` (ad, sürüm). | qml/integration |
| `qml/` | `Main.qml`, `Theme.qml` (tokens), `components/`, `pages/`, `player/`. İş kuralı yok. | qml |

### Başlangıç sırası (`AppContext`)
1. `AppPaths` dizinleri oluşturur → `LanguageManager` (QSettings'ten dil, çevirmenleri yükler) → `Database` aç + göç.
2. `SecretStore` async okuma başlatılır; `VolumeSource` ilk listeyi okur → `FolderLocator` durumları hesaplar.
3. QML yüklenir; ana sayfa **önbellekten** (DB + `images/`) çizilir (US-021 ≤2 sn, US-005 ≤2 sn).
4. Arka planda: çevrimiçi klasörler için artımlı tarama → anahtar hazırsa bekleyen eşleştirmeler → dil değişmişse metadata yenileme.

### Oynatma akışı
`Router.play(PlayRequest{fileId, mode: resume|start|ask})` → `PlaybackSession` dosyanın klasörünü `FolderLocator`'a sorar:
Offline/Duplicate → "Diski takın" diyaloğu (US-022); MissingOnDisk veya dosya yok → "Dosya bulunamadı";
Online → `PlayerPage` açılır, `PlayerController` motoru yükler (`start` konumu, kayıtlı iz/gecikme), `PlaybackSession`
10 sn'de bir ve çıkışta kaydeder. `VolumeSource.changed` ile oynayan dosyanın klasörü çevrimdışı olursa veya mpv okuma
hatası verirse: konum kaydedilir, oynatma durur, "Disk bağlantısı kesildi" (US-024).

## Veri modeli
SQLite şema v1 (`src/data/migrations/0001_initial.sql`). Zamanlar Unix epoch saniye (INTEGER).
```sql
CREATE TABLE volumes (                     -- son görülen disk bilgisi (gösterim: disk adı)
  uuid TEXT PRIMARY KEY, label TEXT, last_mount_point TEXT, last_seen_at INTEGER);

CREATE TABLE library_folders (
  id INTEGER PRIMARY KEY,
  identity_mode TEXT NOT NULL CHECK (identity_mode IN ('uuid','path')),
  volume_uuid TEXT,                        -- uuid modunda dolu (volumes.uuid)
  rel_path TEXT NOT NULL,                  -- uuid: dosya sistemi köküne göre ("/Filmler"); path: mutlak yol
  last_abs_path TEXT NOT NULL,             -- son çözülen tam yol (Ayarlar'da "güncel yol")
  previous_abs_path TEXT,                  -- yol değiştiyse önceki ("Disk yeni yola bağlandı")
  added_at INTEGER NOT NULL, last_scan_at INTEGER,
  UNIQUE (identity_mode, volume_uuid, rel_path));

CREATE TABLE media_files (
  id INTEGER PRIMARY KEY,
  folder_id INTEGER NOT NULL REFERENCES library_folders(id) ON DELETE CASCADE,
  rel_path TEXT NOT NULL,                  -- klasöre göre göreli
  size_bytes INTEGER, mtime INTEGER, added_at INTEGER NOT NULL,
  presence TEXT NOT NULL DEFAULT 'present' CHECK (presence IN ('present','missing')),   -- US-030
  parsed_kind TEXT NOT NULL CHECK (parsed_kind IN ('movie','episode','unknown')),
  parsed_title TEXT, parsed_year INTEGER, parsed_season INTEGER, parsed_episode INTEGER,
  series_group_key TEXT,                   -- normalize(dizi adı) + dizi kök klasörü (US-020 grup)
  match_state TEXT NOT NULL CHECK (match_state IN ('pending','matched','unmatched')),
  unmatched_reason TEXT CHECK (unmatched_reason IN ('parse_failed','no_result','ambiguous')),
  manual_match INTEGER NOT NULL DEFAULT 0, -- 1 = elle düzeltildi, tarama değiştirmez
  movie_id INTEGER REFERENCES movies(id) ON DELETE SET NULL,
  episode_id INTEGER REFERENCES episodes(id) ON DELETE SET NULL,
  UNIQUE (folder_id, rel_path));
CREATE INDEX idx_files_added ON media_files(added_at DESC);
CREATE INDEX idx_files_movie ON media_files(movie_id);
CREATE INDEX idx_files_episode ON media_files(episode_id);

CREATE TABLE movies (
  id INTEGER PRIMARY KEY, tmdb_id INTEGER UNIQUE NOT NULL,
  title TEXT, original_title TEXT, year INTEGER, overview TEXT, runtime_min INTEGER, rating REAL,
  poster_file TEXT, backdrop_file TEXT,    -- images/ altındaki göreli dosya adı
  meta_language TEXT NOT NULL, updated_at INTEGER);
CREATE TABLE series (
  id INTEGER PRIMARY KEY, tmdb_id INTEGER UNIQUE NOT NULL,
  title TEXT, original_title TEXT, first_air_year INTEGER, last_air_year INTEGER, overview TEXT,
  poster_file TEXT, backdrop_file TEXT, meta_language TEXT NOT NULL, updated_at INTEGER);
CREATE TABLE episodes (
  id INTEGER PRIMARY KEY, series_id INTEGER NOT NULL REFERENCES series(id) ON DELETE CASCADE,
  season INTEGER NOT NULL, episode INTEGER NOT NULL, title TEXT, overview TEXT, runtime_min INTEGER, still_file TEXT,
  UNIQUE (series_id, season, episode));
CREATE TABLE genres (tmdb_id INTEGER PRIMARY KEY, name TEXT NOT NULL);           -- arayüz dilinde
CREATE TABLE movie_genres  (movie_id INTEGER REFERENCES movies(id) ON DELETE CASCADE,  genre_id INTEGER REFERENCES genres(tmdb_id), PRIMARY KEY (movie_id, genre_id));
CREATE TABLE series_genres (series_id INTEGER REFERENCES series(id) ON DELETE CASCADE, genre_id INTEGER REFERENCES genres(tmdb_id), PRIMARY KEY (series_id, genre_id));

CREATE TABLE playback_state (
  file_id INTEGER PRIMARY KEY REFERENCES media_files(id) ON DELETE CASCADE,
  position_s REAL,                         -- NULL = kayıtlı konum yok
  duration_s REAL, watched INTEGER NOT NULL DEFAULT 0, watched_at INTEGER,
  last_played_at INTEGER,
  audio_track TEXT,                        -- "aid:<n>"
  subtitle_track TEXT,                     -- "sid:<n>" | "ext:<external_subtitles.id>" | "off"
  sub_delay_ms INTEGER NOT NULL DEFAULT 0,
  hidden_from_continue INTEGER NOT NULL DEFAULT 0);
CREATE TABLE series_continue_hidden (series_id INTEGER PRIMARY KEY REFERENCES series(id) ON DELETE CASCADE, hidden_at INTEGER NOT NULL);

CREATE TABLE external_subtitles (
  id INTEGER PRIMARY KEY, file_id INTEGER NOT NULL REFERENCES media_files(id) ON DELETE CASCADE,
  stored_path TEXT NOT NULL,               -- subtitles/<file_id>/<ad> (UTF-8'e çevrilmiş kopya)
  display_name TEXT, language TEXT, source TEXT NOT NULL CHECK (source IN ('file','opensubtitles')),
  provider_file_id TEXT, added_at INTEGER NOT NULL);
```
Kurallar:
- Bir film birden fazla dosyayla eşleşirse ızgarada tek kart; oynatılan dosya en son eklenen (Varsayım 4).
- Klasör kaldırılınca `ON DELETE CASCADE` dosyaları, ilerlemeyi ve altyazı kayıtlarını siler; `subtitles/<file_id>/`
  dizinleri `FolderService` tarafından silinir. Hiçbir film/dizi kaydına bağlı dosya kalmazsa film/dizi satırı temizlenir.
- **Hiçbir tarama, `FolderLocator` durumu `Online` olmayan bir klasörün satırlarını silmez veya `missing` yapmaz.**

## API / arayüz sözleşmeleri
### C++ arayüzleri (sahte uygulamaları `tests/support/`'ta)
```cpp
// src/player/PlayerEngine.h  (ADR-002)
struct TrackInfo { int id; enum Type { Audio, Subtitle } type; QString lang; QString title; QString codec;
                   int channels; bool external; bool isDefault; QString externalPath; };
struct PlaybackDiagnostics { QString hwdecCurrent, hwdecInterop, videoCodec, glRenderer; int width, height;
                             double fps; qint64 droppedFrames, decoderDroppedFrames; };
enum class EndReason { Eof, Stopped, Error };
class PlayerEngine : public QObject { /* load, setPaused, seek, setSpeed, setVolume, setMuted, setAbLoop,
  setSubDelay, selectAudioTrack, selectSubtitleTrack, addExternalSubtitle, stop;
  signals: positionChanged, durationChanged, pausedChanged, tracksChanged, fileLoaded,
           endOfFile(EndReason, QString), diagnosticsChanged */ };

// src/platform/VolumeSource.h  (ADR-006)
struct MountedVolume { QString uuid, label, mountPoint, fsRoot, device, fsType; quint64 devNum; };
class VolumeSource : public QObject { virtual QList<MountedVolume> volumes() const = 0; signals: changed(); };

// src/platform/FolderLocator.h — saf
enum class FolderStatus { Online, Offline, MissingOnDisk, DuplicateUuid };
struct FolderResolution { FolderStatus status; QString absPath; QString diskName; bool remounted; QString previousPath; };
FolderResolution resolveFolder(const FolderRecord&, const QList<MountedVolume>&, const FileSystemProbe&);

// src/platform/SecretStore.h  (ADR-007)
class SecretStore : public QObject { virtual void read(const QString& key) = 0; virtual void write(const QString& key, const QString& value) = 0;
  virtual void remove(const QString& key) = 0; signals: readFinished(QString key, std::optional<QString> value, Error);
  writeFinished(QString key, Error); };

// src/net/TmdbClient.h  (ADR-004) — tüm çağrılar async, QFuture<std::expected<T, Error>> döner
validateKey(); searchMovie(query, year, lang); searchTv(query, firstAirYear, lang);
movieDetails(id, lang); tvDetails(id, lang); seasonDetails(tvId, season, lang); images(kind, id, langs);

// src/core/MediaNameParser.h
struct ParsedMedia { enum Kind { Movie, Episode, Unknown } kind; QString title; std::optional<int> year, season, episode; QString seriesGroupKey; };
ParsedMedia parseMediaPath(const QString& relPathInFolder);
```

### QML'e açılan singleton'lar (ADR-010)
| Singleton | Başlıca özellik/metot |
|---|---|
| `LanguageManager` | `language` (system/tr/en), `effectiveLanguage`, `locale`, `revision`, `setLanguage()` |
| `Fmt` | `speed()`, `signedSeconds()`, `clock()`, `durationMinutes()`, `count()`, `remainingMinutes()` |
| `Router` | `goHome()`, `openBrowse(mode, arg)`, `openMovie(id)`, `openSeries(id)`, `openUnmatched()`, `openSettings(section)`, `play(request)`, `back()` |
| `Library` | `homeHero`, `continueModel`, `recentModel`, `genreShelves`, `movieGrid`, `seriesGrid`, `unmatchedCount`, `scanState {running, done, total}`, `metadataRefresh {running, done, total}`, `banners` |
| `Folders` | `model` (ad, tam yol, durum, uuid, mod, önceki yol), `addFolder(url)`, `removeFolder(id)`, `rescanAll()` |
| `TmdbSettings` | `keySource` (none/settings/env), `maskedKey`, `saveAndTest(key)`, `state`, `lastError` |
| `Player` | `PlayerController` örneği: `position`, `duration`, `paused`, `speed`, `volume`, `muted`, `abState`, `subDelay`, `audioTracks`, `subtitleTracks`, `osd(signal)`, `diagnostics` |
| `Theme` (QML singleton, `qml/Theme.qml`) | tokens.css karşılıkları (`Theme.colorBgBase`, `Theme.space4`, …) |

### Komut satırı ve ortam değişkenleri
| Ad | Amaç |
|---|---|
| `makara [dosya]` | Dosyayı doğrudan oynatıcıda aç (Batch 1 spike; US-032'de tam davranış) |
| `--hwdec=<değer>` / `MAKARA_HWDEC` | mpv hwdec'i geçersiz kıl (`auto-safe` varsayılan, `nvdec`, `nvdec-copy`, `vaapi`, `no`) |
| `--diag-run=<sn>` | Dosyayı N sn oynatıp teşhis JSON'unu stdout'a yazar ve çıkar (spike ölçümü, `gpu` testleri) |
| `--lang=tr\|en` | Dil seçimini bu çalıştırma için geçersiz kıl (QA/test) |
| `MAKARA_TMDB_API_KEY` | TMDB anahtarı (ayar yoksa kullanılır, US-001) |
| `MAKARA_DATA_DIR`, `MAKARA_CONFIG_DIR` | Veri/ayar dizinlerini değiştir (test, deneme profili) |
| `MAKARA_TMDB_BASE_URL`, `MAKARA_TMDB_IMAGE_BASE_URL`, `MAKARA_OPENSUBTITLES_BASE_URL` | Sahte sunucuya yönlendir (test, demo) |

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
- Süreler parametre (10 sn kayıt, 3 sn gizleme, 300 ms debounce): testler kısaltılmış sürelerle çalışır.
- Kabul kriterindeki her kullanıcı metni çeviri ID'siyle doğrulanır (QA, TR ve EN değerlerini `.ts`'ten okur).
- Arşive yazmama (NFR-08): `ScanService`/altyazı testleri arşiv dizininin dosya listesini öncesi/sonrası karşılaştırır.

## Klasör yapısı
```
CMakeLists.txt  CMakePresets.json  LICENSE  THIRD_PARTY.md  CLAUDE.md  .clang-format  .clang-tidy  .qmlformat.ini  .gitignore
src/
  app/        main.cpp, AppContext.{h,cpp}, AppInfo.h, CommandLine.{h,cpp}
  core/       MediaNameParser, TmdbMatcher, ProgressPolicy, AbLoopState, OsHash, MountInfoParser, TextNormalize, Error.h
  data/       Database, repositories/*, migrations/0001_initial.sql, data.qrc
  platform/   VolumeSource, LinuxVolumeSource, FolderLocator, SecretStore*, SleepInhibitor, LanguageManager, Fmt, AppPaths
  net/        HttpClient, TmdbClient, OpenSubtitlesClient, ImageCache
  library/    FolderService, ScanService, MatchService, LibraryQueries, ContinueWatching
  player/     PlayerEngine.h, MpvEngine, MpvVideoItem, PlayerController, PlaybackSession
  ui/         Router, *ViewModel, *Model
qml/
  Main.qml  Theme.qml
  components/ Button.qml IconButton.qml Poster.qml ContinueCard.qml Shelf.qml Banner.qml Toast.qml AppDialog.qml Badge.qml ProgressLine.qml Menu*.qml ...
  pages/      HomePage.qml SetupView.qml BrowsePage.qml MovieDetailPage.qml SeriesDetailPage.qml UnmatchedPage.qml SettingsPage.qml settings/*.qml
  player/     PlayerPage.qml Overlay.qml SeekBar.qml SpeedMenu.qml TrackPanel.qml OnlineSubtitlePanel.qml Osd.qml DiagnosticsPanel.qml
assets/icons/ (Lucide SVG + LICENSE-lucide.txt), assets/tmdb/ (resmi logo)
i18n/         makara_en.ts  makara_tr.ts
tests/
  CMakeLists.txt
  support/    FakePlayerEngine, FakeVolumeSource, FakeTmdbServer, FakeOpenSubtitlesServer, InMemorySecretStore, TempDataDir, LogCapture, fake_services (demo yürütülebilir)
  unit/       tst_*.cpp
  integration/ tst_*.cpp
  qml/        tst_*.qml + qml_test_main.cpp
  fixtures/   tmdb/*.json  opensubtitles/*.json  mountinfo/*.txt  subtitles/*.srt
tools/        lint.sh  format.sh  make_fixtures.sh  run-nvidia.sh  i18n_import.py  i18n_check.py
docs/         pipeline dokümanları (uygulama kodu değil)
```

## Önemli kararlar (ADR)
| ADR | Konu | Durum |
|---|---|---|
| [ADR-001](adr/ADR-001-stack-qt6-qml-cpp.md) | Qt 6.10 / QML + C++23, CMake+Ninja, yalnızca apt bağımlılıkları | Önerildi |
| [ADR-002](adr/ADR-002-video-libmpv-mpvqt.md) | libmpv + MpvQt (OpenGL), `PlayerEngine` soyutlaması, hwdec politikası, GPU seçimi | Önerildi (spike ile doğrulanacak) |
| [ADR-003](adr/ADR-003-persistence-sqlite-qtsql.md) | SQLite (Qt SQL), göçler, veri dizinleri, QSettings | Önerildi |
| [ADR-004](adr/ADR-004-http-tmdb-opensubtitles.md) | QNAM, enjekte edilebilir taban URL, 429/hız sınırı, QHttpServer sahte sunucu | Önerildi |
| [ADR-005](adr/ADR-005-test-strategy.md) | Qt Test + Qt Quick Test + CTest etiketleri, ffmpeg ile fixture üretimi | Önerildi |
| [ADR-006](adr/ADR-006-disk-identity-uuid.md) | Disk kimliği: mountinfo + libudev UUID, POLLPRI bildirimi, yolla tanıma yedeği | Önerildi |
| [ADR-007](adr/ADR-007-secrets-storage.md) | QtKeychain (GNOME Keyring), 0600 dosya yedeği, `MAKARA_TMDB_API_KEY` | Önerildi |
| [ADR-008](adr/ADR-008-i18n-qt-idbased.md) | Qt i18n, ID tabanlı `qsTrId`, i18n.js aktarımı, çalışma anında dil değişimi | Önerildi |
| [ADR-009](adr/ADR-009-license-gpl3.md) | GPL-3.0-or-later | Önerildi |
| [ADR-010](adr/ADR-010-layering-threading.md) | Katmanlar, QML singleton açma, thread modeli, hata/log | Önerildi |

## Görev planı
Görev ayrıntıları `docs/tasks/T-NNN-*.md`. Sıra: Must → Should → Could. Her batch sonunda elle denenebilir bir şey var.

### Batch 1: İskelet + hwdec spike — *sonunda:* `makara <video>` ya da "Dosya aç" ile bir video QML penceresinde oynar; teşhis paneli hwdec (nvdec/vaapi/yazılım), render GPU'su, kodek, çözünürlük ve düşen kareleri gösterir; `tools/run-nvidia.sh` ile NVIDIA'da da denenir; TR/EN arasında anında geçilir
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-001 | Proje iskeleti, CMake preset'leri, boş pencere, lint/format | NFR-14, NFR-15 | - |
| T-002 | Test altyapısı (Qt Test, Qt Quick Test, CTest etiketleri, fixture üretimi) | ADR-005 | T-001 |
| T-003 | i18n altyapısı: .ts aktarımı, LanguageManager, Fmt, i18n_check | US-034, NFR-13 | T-001, T-002 |
| T-004 | PlayerEngine arayüzü + MpvEngine (MpvQt) + headless libmpv testleri | US-009, US-010, NFR-02 | T-002 |
| T-005 | Spike oynatıcı ekranı, teşhis paneli, `--diag-run`, run-nvidia.sh, spike raporu | US-009, NFR-02, B5 | T-003, T-004 |

### Batch 2: Kalıcılık, uygulama kabuğu, disk kimliği, ayarlar — *sonunda:* üst gezinmeli kabuk açılır; Ayarlar > Genel'den dil anında değişir; Ayarlar > Kütüphane'den klasör eklenir/kaldırılır, disk adı, tam yol, durum ve UUID ayrıntısı görünür; disk takılıp çıkarılınca ya da farklı yola bağlanınca durum ≤5 sn'de güncellenir; yeniden başlatınca her şey yerinde
| Görev | Başlık | Story | Bağımlılık |
|---|---|---|---|
| T-006 | Veritabanı, şema v1, göç altyapısı, repository'ler | US-002, US-016, NFR-09 | T-002 |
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
| MpvQt (QQuickFramebufferObject/OpenGL) Wayland + NVIDIA PRIME offload'da sorun çıkarır | Orta | Yüksek | Batch 1 spike; ölçüm matrisi (Intel+vaapi, Intel+nvdec-copy, NVIDIA+nvdec, yazılım). Engelleyici çıkarsa doğrudan render API'ye geçiş (ADR-002 geri dönüş planı); `PlayerEngine` arayüzü değişmez |
| `auto-safe` hibrit sistemde beklenmedik yolu seçer (ör. Intel render + nvdec-copy, yüksek PCIe trafiği) | Orta | Orta | Spike raporundaki ölçüme göre varsayılan (ör. `vaapi` Intel'de) ve başlatma modu ADR-002'ye yazılır |
| 4K HEVC 10-bit'te düşen kare >%1 (B5) | Orta | Orta | Sıfır kopya yolu (Intel vaapi ya da NVIDIA nvdec) seçimi; `vo` ayarları; ölçüm `--diag-run` |
| `sub-codepage=cp1254` beklenmedik sonuç (UTF-8 BOM'suz Türkçe vs. Latin-1) | Düşük | Orta | T-025'te fixture testleri; harici yüklemede kendi UTF-8 dönüşümümüz |
| mountinfo POLLPRI bazı durumlarda tetiklenmez | Düşük | Orta | 3 sn periyodik yoklama güvenlik ağı |
| TMDB eşleştirme oranı <%90 (B2) | Orta | Orta | Belirsizse Eşleşmeyenler'e düşür, elle düzeltme; parser tablosu genişletilebilir |
| Ajanların QML'de görsel kaliteyi tutturamaması | Orta | Orta | Theme.qml tokens birebir; prototip ekran referansı her görevde; G5'te kullanıcı gözle kontrol |
| ID tabanlı çeviri araç zinciri (`-idbased`) yanlış yapılandırılır | Düşük | Orta | T-003'te CMake + `i18n_check` testi; ilk batch'te doğrulanır |
| GNOME Keyring kilitli/erişilemez | Düşük | Düşük | 0600 dosya yedeği (ADR-007) |
| Kapsam büyüklüğü (45 görev) | Yüksek | Orta | Must'lar önce; Batch 9-11 Should/Could, ertelenebilir |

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

## Açık sorular
1. **Varsayılan GPU yolu:** Spike sonrası iki seçenek çıkacak: (a) uygulama Intel'de render eder, Intel vaapi ile çözer (pil dostu, sıfır kopya; `intel-media-va-driver` gerekir), (b) uygulama NVIDIA'da render eder, nvdec ile çözer (`run-nvidia.sh`/GNOME "Ayrık grafik kartıyla başlat"). STATE'te "NVIDIA kullanılıyor" deniyor; ölçüm (a)'yı daha iyi gösterirse varsayılanı (a) yapmak kabul edilir mi? (Öneri: ölçüme göre karar, iki yol da desteklenir.)
2. **`intel-media-va-driver` kurulumu:** Spike'ta Intel vaapi yolunu da ölçebilmek için bu paketin kurulmasını öneriyorum. Kabul mü?
3. **Batch 11 (Could + yerel kurulum):** MVP'ye dahil mi, yoksa Batch 10 sonrası sürüm kesilip "Sonra"ya mı bırakılsın?
4. **Repo uzak sunucusu yok:** Pipeline gereği push yapılmıyor; lisans GPL-3.0-or-later seçildi (ADR-009). Farklı bir GPL sürümü tercihin var mı?

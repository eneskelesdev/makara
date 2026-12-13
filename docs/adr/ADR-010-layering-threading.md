# ADR-010: Katmanlar, QML'e açma biçimi ve thread modeli

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
İş mantığının UI'dan ayrı ve test edilebilir olması gerekiyor (araştırma riski: C++/QML'de ajan verimliliği). Tarama
ve ağ arayüzü dondurmamalı (NFR-03: hiçbir etkileşim 100 ms'den uzun yanıtsız kalmaz).

## Karar
- **Katmanlar (bağımlılık yönü yukarıdan aşağı):**
  1. `qml/` – yalnızca sunum. İş kuralı yok; C++ view-model/servis çağırır.
  2. `src/ui/` – QML'e açılan view-model'ler ve `QAbstractListModel`'ler (ShelfModel, GridModel, EpisodeListModel,
     FolderListModel, UnmatchedModel, TrackListModel, SubtitleSearchModel).
  3. `src/app/` – `AppContext` (composition root: tüm servisleri oluşturur ve bağlar), başlangıç sırası, komut satırı.
  4. Servisler: `src/library/` (Scanner, MatchService, ContinueWatching, FolderService),
     `src/player/` (PlayerController, PlaybackSession, MpvEngine), `src/net/` (HttpClient, TmdbClient, OpenSubtitlesClient, ImageCache),
     `src/platform/` (VolumeSource, FolderLocator, SecretStore, SleepInhibitor, LanguageManager).
  5. `src/core/` – saf mantık (yalnızca Qt Core): MediaNameParser, TmdbMatcher, ProgressPolicy, AbLoopState, Fmt, OsHash, MountInfoParser.
  6. `src/data/` – Database, migrations, repository'ler.
- **Statik kütüphane hedefleri:** `makara_core`, `makara_data`, `makara_services` (library/player/net/platform/ui),
  `makara` (yürütülebilir: main + QML modülü). Testler bu kütüphanelere bağlanır.
- **QML'e açma:** Servis/view-model sınıfları `QML_NAMED_ELEMENT(X)` + `QML_SINGLETON` + statik
  `create(QQmlEngine*, QJSEngine*)` ile açılır; `create()` nesneyi `AppContext::current()`'ten döndürür ve
  `QJSEngine::setObjectOwnership(obj, CppOwnership)` uygular. Testler QML yüklemeden önce sahte servislerle
  kurulmuş bir `AppContext` atar (Qt Quick Test `qmlEngineAvailable`). Context property kullanılmaz.
- **Thread modeli:**
  - Ana thread: UI, DB (tek bağlantı), QNAM (async), servisler.
  - Worker (QtConcurrent/QThreadPool): dosya sistemi gezintisi + ayrıştırma (Scanner), görsel dosyası yazma, OsHash hesaplama.
    Worker'lar DB'ye ve QObject'lere dokunmaz; sonuç değer tipleri (struct) ile sinyal/`QFuture` üzerinden döner.
  - libmpv olayları: MpvQt'nin kendi thread'i; `MpvEngine` sinyalleri ana thread'e `Qt::QueuedConnection` ile taşır.
- **Saat ve zamanlayıcılar enjekte edilir:** 10 sn ilerleme kaydı, 3 sn overlay gizleme, 5 sn disk algılama gibi
  süre kuralları test edilebilsin diye `Clock` arayüzü / süre parametreleri (`PlaybackSession(…, saveIntervalMs=10000)`) kullanılır.
- **Hata yönetimi:** İş akışında istisna (exception) fırlatılmaz; başarısız olabilen işlemler `std::expected<T, Error>`
  döner (C++23, GCC 15 destekler). `Error { ErrorCode code; QString detail; }` `src/core/Error.h`'ta. Kullanıcıya görünen
  hatalar çeviri ID'sine eşlenir (`errorMessageId(ErrorCode)`).
- **Loglama:** `Q_LOGGING_CATEGORY` (`makara.player`, `makara.scan`, `makara.net`, `makara.volume`, `makara.db`, `makara.i18n`);
  varsayılan seviye info; `QT_LOGGING_RULES` ile açılır. Gizli bilgiler maskelenir (ADR-007).

## Değerlendirilen alternatifler
- **İş mantığını QML/JS'te yazmak:** Hızlı ama test edilmesi zor, performans riskli.
- **Context property'ler:** Qt 6'da tip bilgisi yok, qmllint uyarı verir; singleton + `create()` daha temiz.
- **Her servis için ayrı thread:** Ölçekte gereksiz karmaşıklık.

## Sonuçlar (artı/eksi)
- Artı: Saf mantık %100 birim test edilebilir; QML testleri sahte servislerle deterministik.
- Eksi: `AppContext` büyüyebilir; servis sayısı artınca alt bileşenlere bölünür.

## Güncelleme (2026-12-05, T-001)
QML modülü `Makara`, yürütülebilir dosyaya değil `makara_qml` statik kütüphanesine (+ `makara_qmlplugin`) bağlandı; `main.cpp` `Q_IMPORT_QML_PLUGIN(MakaraPlugin)` kullanır. Gerekçe: testlerin aynı modülü yükleyebilmesi. Sonuç: QML'e açılan tüm C++ sınıfları `makara_qml` hedefine eklenir.

## Güncelleme (2026-12-08, T-046): QML_FOREIGN kayıt deseni
Yukarıdaki T-001 notunun sonucu ("QML'e açılan tüm C++ sınıfları `makara_qml` hedefine") **geçersizdir**. Servislerin
birbirine (ör. `MatchService` → `LanguageManager`) hedef döngüsü olmadan bağlanabilmesi için:
- QML'e açılan sınıflar (servisler, view-model'ler, `LanguageManager`, `Fmt`) katmanlarına ait hedefte kalır
  (`makara_services`; sınıfın kendisinde `QML_*` makrosu yoktur). `makara_services` moc metatiplerini
  `qt_extract_metatypes` ile dışa verir.
- `makara_qml` yalnızca ince kayıt struct'ları içerir (`qml/registration/*Registration.h`):
  `Q_GADGET` + `QML_FOREIGN(X)` + `QML_NAMED_ELEMENT(X)` (+ `QML_SINGLETON` ve `static X *create(QQmlEngine*, QJSEngine*)`,
  ya da `QML_UNCREATABLE`, `QML_VALUE_TYPE`, `QML_ANONYMOUS`). Uygulama ömürlü servis singleton'larında `create()` nesneyi
  `X::current()` / `AppContext::current()`'ten döndürür ve `CppOwnership` uygular. İstisna: motor başına durumsuz yardımcılar
  (ör. `Fmt`) her motor için yeni örnek oluşturur ve sahipliği motora bırakır (`src/platform/Fmt.cpp`).
- Bağımlılık yönü: `makara_qml` → `makara_services` → `makara_data` → `makara_core`. `makara_services` asla
  `makara_qml`/`makara_qmlplugin`'e bağlanmaz (tests/CMakeLists.txt'te configure zamanı kontrolü; `tst_services_layering`
  yalnızca `makara_services` ile derlenir).
- Başlıklar tek yoldan dahil edilir: `#include "platform/LanguageManager.h"` (kök `src/`).
- **Fmt'nin yeri `src/platform/`** (madde 5'teki `src/core` listesi hatalı): Fmt çeviriye (`qtTrId`) ve `LanguageManager`'a
  bağlı olduğundan saf `core` değildir.
- **`makara_app` hedefi** (T-005): `src/app/` altındaki `CommandLine` ve `DiagRun` statik kütüphanesi; `main.cpp`
  yürütülebilirin tek kaynağıdır. `makara_app` → `makara_services`. `AppContext` de buraya eklenecektir.

## Güncelleme (2026-12-09, T-009 ve Batch 1–2 uyumu)
- **`AppContext` yazıldı** (`src/app/AppContext.{h,cpp}`, `makara_app`): `Database`, `VolumeSource`, `Router`,
  `WindowGeometry`, `FolderService`'in sahibidir; `createDefault()` gerçek grafiği kurar, `current()`/`setCurrent()`
  QML kayıt struct'larının kaynağıdır. `LanguageManager` ve `LaunchContext` AppContext'e ait değildir; `main.cpp` onları
  önce kurar (profil açılamazsa da çeviriler hazırdır).
- **Bağımlılık yönü (T-046 notundaki zincirin tamamı):** `makara_qml` → `makara_app` → `makara_services` →
  `makara_data` → `makara_core`. `makara_qml`, kayıt struct'larının `AppContext::current()`'i çağırabilmesi için
  `makara_app`'e bağlanır; `makara_app` QML modülüne bağlanmaz.
- **Katman listesi düzeltmesi:** Yukarıdaki "Karar" bölümünde `Fmt`'nin `src/core` altında sayılması hatalıdır (T-046);
  ayrıca `src/ui` `makara_services` içindedir ve `src/app` servislerin **üstündedir** (composition root), madde 3'teki
  sıra bağımlılık yönünü değil sorumluluk listesini gösterir.
- **Loglama:** kategori listesine `makara.ui` (`src/ui/UiLog`, T-008) eklendi. ~~`makara.scan` ve `makara.net` henüz yok.~~
  (Batch 3'te eklendi; aşağıdaki 2026-12-13 güncellemesi.)
- ~~**`errorMessageId(ErrorCode)`** henüz yazılmadı; kullanıcıya hata gösteren ilk görev (T-047) ekler.~~ Yazıldı (T-047):
  aşağıdaki 2026-12-13 güncellemesi.

## Güncelleme (2026-12-13, Batch 3 sonu: T-011…T-016, T-047, T-049)
- **`errorMessageId(ErrorCode)` yazıldı** (T-047): `src/core/ErrorMessages.{h,cpp}` (`makara_core`, yalnız Qt Core;
  `QT_TRID_NOOP` + `//%`). Her `ErrorCode` kısa bir kullanıcı cümlesinin çeviri kimliğine eşlenir (`err_io`, `err_db_open`,
  `err_db_migration`, `err_db_too_new`, `err_offline`, `err_timeout`, `err_unauthorized`, ...); gösterim
  `qtTrId(errorMessageId(code))` (C++) ya da çevrilmiş metnin QML'e verilmesiyle. `Error::detail` hiçbir zaman gösterilmez.
  Birim testi `tst_error_messages` her kimliğin iki `.ts`'te bitmiş çevirisi olduğunu doğrular. Servise özgü eşlemeler
  (`FolderService::errorMessage(AddError)`) şimdilik ayrı kalır.
- **Başlangıç hatası AppContext dışında** (T-047): `src/app/StartupError.{h,cpp}` (`makara_app`) pencere metinlerini C++'ta
  kurar ve `qml/StartupErrorWindow.qml`'i AppContext'siz bir motorda gösterir; QML yalnız gösterir. `--diag-run` hatada
  pencere açmaz (log + çıkış 1).
- **Loglama:** `makara.scan` (`src/library/ScanLog`; eşleştirme logları da burada, `match:` önekiyle), `makara.net`
  (`src/net/NetLog`) ve `makara.secrets` (`src/platform/SecretLog`) eklendi. Gizli bilgi en fazla son 4 karakter
  (`src/core/Redact`: `redactSecret`, `redactUrl`, `scrubSecrets`).
- **Thread modeli uygulandı:** tarama `QtConcurrent::run` worker'ında (`ScanService`: gezinme + ayrıştırma, değer tipi
  `ScanBatch` ile döner; DB yazması ana thread'de toplu transaction); görsel dosyası yazma `ImageCache`'te worker'da
  (`QSaveFile`). Bu yüzden `makara_services` `Qt6::Concurrent`'e bağlanır (qtbase; yeni paket yok). Ağ çağrıları
  `QFuture<std::expected<T, Error>>` döner ve devamları `.then(this, ...)` ile ana thread'de çalışır.
- **Async gizli bilgi arayüzü callback'lidir:** `SecretStore::read(key, ReadCallback)`, `write(key, value, WriteCallback)`,
  `remove(key, WriteCallback)` (sinyal değil); callback çağrının içinde değil, daha sonra sahibin thread'inde çalışır
  (ADR-007).
- **Yeni QML singleton'ları (QML_FOREIGN deseni):** `Scanner` (`ScanService`, değer tipi `scanState`), `Matcher`
  (`MatchService`, değer tipi `matchState`), `TmdbSettings` (`TmdbSettingsViewModel`), `Library` (`HomeViewModel`, değer
  tipi `homeHero`, `RecentShelfModel`). Hepsi `AppContext::current()`'ten döner; AppContext yoksa `nullptr`.


# T-006: Veritabanı, şema v1, göç altyapısı ve repository'ler

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-002, US-016, US-033, NFR-09 (altyapı; ADR-003)
- **Bağımlılık:** T-002, T-046

## Hedef
Tüm kalıcı verinin tutulacağı SQLite veritabanını, göç altyapısını ve SQL'i kapsülleyen repository sınıflarını kur.
Şema docs/04-architecture.md "Veri modeli" bölümündeki v1'dir.

## Kabul kriterleri
- [x] `Database::open(path)` dosyayı (yoksa) oluşturur, `PRAGMA journal_mode=WAL`, `synchronous=NORMAL`, `foreign_keys=ON` ayarlar ve `migrations/NNNN_*.sql` dosyalarını `PRAGMA user_version` sırasına göre, her biri tek transaction içinde uygular; başarısız göçte DB önceki sürümde kalır ve `std::expected` hata döner.
- [x] `0001_initial.sql` mimari dokümanındaki tüm tabloları, kısıtları ve indeksleri oluşturur; test boş DB → v1 sonrası `sqlite_master`'da beklenen tablo/indeks adlarını doğrular.
- [x] Göç testi: sahte bir `0002_test.sql` (yalnızca testte) eklenince v1 verisi korunarak v2'ye geçilir; aynı göç iki kez uygulanmaz.
- [x] Repository'ler: `FolderRepository` (ekle, listele, kaldır, yol/önceki yol güncelle), `MediaFileRepository` (toplu upsert `(folder_id, rel_path)` anahtarıyla, durum/presence güncelle, klasöre göre listele), `MetadataRepository` (movie/series/episode/genre upsert), `PlaybackStateRepository` (konum, izlendi, izler, gecikme, gizleme), `SubtitleRepository` — her biri için CRUD entegrasyon testleri geçici DB'de geçer.
- [x] Klasör kaldırma testi: bir klasörün dosyaları, playback_state ve external_subtitles satırları `ON DELETE CASCADE` ile silinir; başka klasörün kayıtları etkilenmez; hiçbir dosyaya bağlı kalmayan movie/series satırları `pruneOrphans()` ile temizlenir.
- [x] Toplu yazma performansı: 1.000 `media_files` satırının tek transaction'da upsert'i ≤200 ms (`perf` etiketli test).
- [x] Veri dizini `AppPaths` ile belirlenir (`MAKARA_DATA_DIR` varsa o, yoksa `QStandardPaths::AppDataLocation` = `~/.local/share/makara`); `images/`, `subtitles/` alt dizinleri oluşturulur. Birim test ortam değişkeniyle geçersiz kılmayı doğrular.
- [x] Çökme dayanıklılığı: playback_state'e yazılan değer, bağlantı `close()` edilmeden süreç sonlandırılsa bile (test: alt süreçte yaz + `std::_Exit`) yeniden açılışta okunur (NFR-09).

## Teknik notlar

> **T-002 review notu (orkestratör):** Bu görev profile (DB/QSettings) yazan ilk kodu getiriyor. Önce test izolasyonunu tamamla: test main, `MAKARA_TEST_ISOLATED` yoksa kendi `TempDataDir` + XDG/TMPDIR dizinlerini kurmalı; aksi hâlde `./build/dev/tests/<test>` doğrudan çalıştırıldığında gerçek `~/.local/share/makara`'ya yazar. Aynı görevde: `makara_add_test()` içinde `TIMEOUT_SIGNAL_NAME SIGTERM` + `TIMEOUT_SIGNAL_GRACE_PERIOD`, `run_isolated.sh` çocuğu `setsid` ile başlatıp grubu öldürsün; `LogCapture` iç içe PassThrough özyineleme hatası (segfault) düzeltilip test edilsin; `make_fixtures.sh` çalışma dizini `$out/.work.XXXXXX` olsun. Ayrıntı: T-002 görev dosyası Review sonucu.


> **T-001 review notu (orkestratör):** `organizationName` bilinçli olarak boş. QSettings varsayılan kurucusu `~/.config/makara.local/` altına yazar; QSettings her yerde AppPaths'ten gelen açık yol + `QSettings::IniFormat` ile kurulmalı (ADR-003: `~/.config/makara/makara.conf`). ~~QML'e açılan C++ sınıfları `makara_qml` hedefine eklenmeli~~ **(T-003 review ile değişti)**: sınıflar `makara_services`'te kalır; `makara_qml`'de yalnızca ince `QML_FOREIGN` + `QML_SINGLETON` + `create()` kayıt struct'ları olur. Bkz. T-046.

- ADR-003. Qt SQL: `QSqlDatabase::addDatabase("QSQLITE", connectionName)`; tek bağlantı ana thread'de. Göç dosyaları Qt resource (`:/migrations/`).
- `QSqlQuery` hazırlıklı ifadeler; string birleştirme ile SQL yok.
- Zaman damgaları `QDateTime::currentSecsSinceEpoch()` — testte enjekte edilebilir `Clock` kullan (`src/core/Clock.h`).
- Repository metotları `std::expected<T, Error>` döner (ADR-010).

## Muhtemel dosyalar
- `src/data/Database.{h,cpp}`
- `src/data/migrations/0001_initial.sql`
- `src/data/data.qrc`
- `src/data/repositories/*.{h,cpp}`
- `src/platform/AppPaths.{h,cpp}`
- `src/core/Clock.h`
- `src/core/Error.h`
- `tests/integration/tst_database.cpp`
- `tests/integration/tst_repositories.cpp`

---
## Developer notları
**Yapılanlar**
- `src/core/Error.h` (`ErrorCode`, `Error{code, detail}`, `errorCodeName()`), `src/core/Clock.h` (`Clock` arayüzü,
  `SystemClock`, testler için `ManualClock`).
- `src/data/Database.{h,cpp}`: `open(path[, Options{migrationsDir}])`; dosya + üst dizin oluşturma, `foreign_keys=ON`
  (geri okunarak doğrulanır), `journal_mode=WAL` (sonuç `wal` değilse hata; `:memory:` için `memory` kabul), `synchronous=NORMAL`.
  Göçler `:/migrations/NNNN_<ad>.sql` (adlar 1..N boşluksuz olmalı), `user_version`'dan büyük olanlar sırayla, her biri
  `user_version` artışıyla birlikte tek transaction'da. Başarısız göç → rollback, `DatabaseMigrationFailed`; DB daha yeni
  sürümdeyse `DatabaseSchemaTooNew`. `prepare()/exec()/execute()` yardımcıları (SQLite constraint hataları →
  `ConstraintViolation`), iç içe çağrılabilen `transaction()` (iç seviye SAVEPOINT). Sahip thread dışından kullanım reddedilir
  (log + hata). `close()` idempotent; kapalı DB'de repository'ler çökmeden `DatabaseQueryFailed` döner. Log kategorisi `makara.db` (`DbLog`).
- `src/data/SqlScript`: QSQLITE tek sorguda yalnızca ilk ifadeyi çalıştırdığı için göç betiği bölücü (string/tanımlayıcı/yorum,
  `CREATE TRIGGER ... END;` farkında).
- `src/data/migrations/0001_initial.sql`: mimari dokümanındaki tüm tablolar, kısıtlar, indeksler; Qt resource olarak
  `qt_add_resources(makara_data ...)` ile gömülü.
- Repository'ler (`src/data/repositories/`): `FolderRepository` (ekle, listele, bul, kimliğe göre bul, kaldır, `updatePath`
  önceki yolu otomatik taşır, `setPreviousPath`, `markScanned`, `upsertVolume`/`volume`), `MediaFileRepository`
  (`upsertBatch` tek transaction + `RETURNING id`, `setPresence`, `setMatch`, `listByFolder`, `find`, `findByPath`),
  `MetadataRepository` (movie/series/episode/genre upsert, tür bağlarını değiştirme, okuma, `pruneOrphans()`),
  `PlaybackStateRepository` (konum, izlendi, izler, gecikme, gizleme; dizi gizleme), `SubtitleRepository` (ekle/listele/bul/sil).
  Hepsi `std::expected<T, Error>` döner, zaman damgası `Clock`'tan.
- `src/platform/AppPaths`: `dataDir()` (`MAKARA_DATA_DIR` → yoksa `AppDataLocation`), `databaseFile()`, `imagesDir()`,
  `subtitlesDir()`, `ensureDataDirs()`.
- Review notları (batch-01):
  - Doğrudan çalıştırılan test izolasyonu: `tests/support/DirectRunIsolation.cpp` (OBJECT kütüphane, her SOURCES testine
    bağlanır). `MAKARA_TEST_ISOLATED` yoksa main'den önce `$TMPDIR/makara-<test>.XXXXXX` altında data/config/XDG_*/tmp kurar,
    `MAKARA_TEST_DIRECT=1` ekler, çıkışta siler (`MAKARA_KEEP_TEST_DIRS=1` saklar). `tst_smoke::runsHeadless` doğrudan
    çalıştırmada SKIP eder (platform kullanıcınınki kalır).
  - CTest zaman aşımı: `makara_add_test()` → `TIMEOUT_SIGNAL_NAME SIGTERM` + `TIMEOUT_SIGNAL_GRACE_PERIOD 5`.
    `run_isolated.sh` testi `setsid` ile kendi grubunda başlatır; TERM/INT grubu öldürür, 3 sn içinde ölmezse KILL;
    test normal bitince gruptaki başıboş torunlar da öldürülür. Elle doğrulandı: TIMEOUT 2 sn'lik sahte CTest testinde
    "Timeout (SIGTERM)", geçici dizin silindi, TERM'i yok sayan torun öldü.
  - `LogCapture`: iç içe + `PassThrough::Yes` özyinelemesi düzeltildi (önceki işleyici bir LogCapture ise mesaj doğrudan dıştaki
    capture'a verilir, zincir dışarı doğru ilerler).
  - `make_fixtures.sh`: çalışma dizini `$out/.work.XXXXXX` (aynı dosya sistemi, atomik `mv`).
  - QSettings: mevcut tek kullanım (`LanguageManager`) zaten `AppPaths::settingsFile()` + `IniFormat`; bu görevde yeni QSettings yok.
- `tools/common.sh` `list_files`: çalışma ağacında silinmiş ama index'te duran dosyaları atlar (DataPlaceholder.cpp silinince
  SPDX kontrolü yok olan dosyayı okumaya çalışıyordu). `tst_lint_tools.sh` SPDX adımı artık `src/data/SqlScript.cpp` kullanıyor.

**Değişen / yeni dosyalar**
- Yeni: `src/core/Error.h`, `src/core/Clock.h`, `src/data/{Database,DbLog,SqlScript}.{h,cpp}`, `src/data/migrations/0001_initial.sql`,
  `src/data/repositories/{Folder,MediaFile,Metadata,PlaybackState,Subtitle}Repository.{h,cpp}`, `src/data/repositories/SqlValues.h`,
  `tests/support/DirectRunIsolation.cpp`, `tests/fixtures/migrations/{0002_test,0002_broken}.sql`,
  `tests/unit/{tst_sql_script,tst_app_paths}.cpp`, `tests/integration/{tst_database,tst_repositories,tst_database_perf,tst_direct_run_isolation}.cpp`.
- Değişen: `src/CMakeLists.txt`, `src/platform/AppPaths.{h,cpp}`, `tests/CMakeLists.txt`, `tests/support/{LogCapture.{h,cpp},run_isolated.sh}`,
  `tests/unit/{tst_log_capture,tst_smoke}.cpp`, `tests/integration/{tst_run_isolated.sh,tst_lint_tools.sh,tst_test_registry.py}`,
  `tools/{make_fixtures.sh,common.sh}`. Silinen: `src/data/DataPlaceholder.cpp`.

**Testler** (`ctest --preset dev`: 40/40 geçti; `tools/lint.sh` temiz; dev build `-Werror` uyarısız; ASan preset'inde yeni/değişen 8 test geçti)
- `tst_database` (integration, 20): pragmalar, dosya oluşturma, `:memory:`, v1 tablo/indeks adları + CASCADE/SET NULL FK'ler,
  CHECK/FK zorlaması, yeniden açılışta göç tekrarlanmaz, v1→v2 veri korunur ve tek kez uygulanır, kırık göçte v1'de kalır ve
  kısmi değişiklik kalmaz, daha yeni şema reddi, bozuk göç dizinleri (boşluk/çift/ad/2'den başlama), DB olmayan dosya,
  iç içe transaction, kapalı DB, yabancı thread, çökme dayanıklılığı (alt süreç `--write-and-die` yazar + `std::_Exit`, WAL dosyası
  dolu, yeniden açılışta konum okunur).
- `tst_repositories` (integration, 17): her repository için CRUD, çiftler/geçersiz girdi, eşleşmenin taramada korunması/sıfırlanması,
  toplu yazmanın ya hep ya hiç olması, klasör kaldırma cascade + `pruneOrphans()`.
- `tst_database_perf` (perf): 1.000 satır upsert, ilk tarama ~20-30 ms, yeniden tarama ~85-95 ms (WAL otomatik checkpoint'i
  bu commit'e denk geliyor) — bütçe 200 ms.
- `tst_sql_script`, `tst_app_paths` (unit); `tst_direct_run_isolation` (tst_smoke'u sahte HOME ile doğrudan çalıştırır: HOME ve
  TMPDIR boş kalır, KEEP bayrağı dizini saklar); `tst_log_capture` +2; `tst_run_isolated` +2 adım; `tst_test_registry` +1.

**Sapmalar / varsayımlar**
- Şemaya mimari dokümanında olmayan üç ek (gerekçeli): `CHECK ((identity_mode='uuid') = (volume_uuid IS NOT NULL))`;
  `idx_folders_path` (path modunda `UNIQUE(identity_mode, volume_uuid, rel_path)` NULL uuid yüzünden çiftleri engellemiyordu);
  `idx_subtitles_file` (dosya silinirken cascade aramaları için). Mimari dokümanının "Veri modeli" bölümü güncellenmeli.
- `data.qrc` yerine CMake `qt_add_resources` (yeni göç dosyası `src/CMakeLists.txt`'teki listeye eklenmeli).
- Boş string'ler DB'de NULL saklanır, NULL null `QString` olarak okunur.
- `upsertBatch` yeniden taramada ayrıştırma alanları değişmişse ve eşleşme elle yapılmamışsa eşleşmeyi `pending`'e sıfırlar
  (film/bölüm bağı temizlenir); `manual_match=1` dosyalara dokunmaz. ScanService (T-012) farklı bir kural isterse burası değişir.
- `pruneOrphans()`: hiçbir dosyanın göstermediği filmleri ve hiçbir bölümüne dosya bağlı olmayan dizileri siler; mevcut dizilerin
  dosyasız bölümleri silinmez (dizi detay sayfası sezon listesi için gerekebilir).
- `Error`'a `errorMessageId(ErrorCode)` (ADR-010) henüz eklenmedi; kullanıcıya hata gösteren ilk ekranla eklenmeli.
- Yeni bağımlılık yok (Qt SQL zaten listede). Test hedefleri `tst_database`/`tst_repositories` kısmi designated initializer
  kullandığı için `-Wno-missing-field-initializers` ile derleniyor.

**Önerilen takip işi**
- Uygulama başlangıcında `AppPaths::ensureDataDirs()` + `Database::open(AppPaths::databaseFile())` çağrısı ve hata ekranı
  (AppContext görevi; bu görevde `main.cpp`'ye bağlanmadı).
- CLAUDE.md "Test" bölümü: doğrudan çalıştırmanın artık sandbox'lı olduğu, `MAKARA_TEST_DIRECT`, `MAKARA_KEEP_TEST_DIRS` notu.
- `docs/04-architecture.md` veri modeli ve klasör yapısı (`data.qrc` → `qt_add_resources`, ek indeks/CHECK'ler) güncellemesi.

## QA sonucu
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` → uyarısız · `ctest --preset dev` → 41/41 (yeni `tst_database_qa` dahil; 22 slot) ·
`tools/lint.sh` → temiz (`tst_lint_tools` bu koşuda geçti, 25,6 sn).

| Kriter | Sonuç | Test |
|---|---|---|
| `Database::open`: dosya oluşturma, WAL/NORMAL/foreign_keys, göç sırası, başarısız göçte önceki sürüm + `std::expected` hatası | PASS | `tst_database::openCreatesFileAndSetsPragmas`, `failedMigrationLeavesPreviousVersion`; QA: `tst_database_qa::firstMigrationFailureLeavesEmptyDatabase` (kırık 0001 → v0, `sqlite_master` boş, bağlantı serbest), `failureInTheMiddleOfAChainKeepsEarlierVersions` (0002 tamam + 0003 kısıt ihlaliyle yarıda → v2, v1 verisi ve v2 değişikliği yerinde, v3'ten iz yok; düzeltilince 0003 bir kez uygulanır, 0002 tekrarlanmaz, foreign_keys açık kalır) |
| `DatabaseSchemaTooNew` | PASS | `tst_database::newerSchemaIsRefused`; QA: `schemaTooNewLeavesFileUntouched` (iki kez reddedilir, user_version/veri değişmez, bağlantı serbest, sınır: user_version = son sürüm açılır) |
| `0001_initial.sql` tablo/kısıt/indeksler | PASS | `tst_database::schemaV1HasExpectedTablesAndIndexes`, `checkConstraintsAreEnforced`; QA: `schemaColumnsMatchArchitectureDocument` (12 tablonun sütunları sırasıyla mimari dokümanıyla birebir) |
| Göç testi v1→v2, tek kez | PASS | `tst_database::migratesV1ToV2KeepingData`, `reopeningDoesNotReapplyMigrations`; QA: `failureInTheMiddleOfAChainKeepsEarlierVersions` |
| Repository CRUD | PASS | `tst_repositories` (17 slot); QA: `folderRemovalEdgeCases` (bilinmeyen/iki kez silme → NotFound, silinmiş klasöre geç gelen tarama → ConstraintViolation ve hiçbir satır yazılmaz, boş batch) |
| Klasör kaldırma CASCADE + `pruneOrphans()` | PASS | `tst_repositories::folderRemovalCascadesAndPrunesOrphans`; QA: `cascadesWorkAtSqlLevelAfterReopen` (yeniden açılmış bağlantıda düz SQL DELETE, uuid modunda aynı rel_path'li iki klasör: dosya/izleme/altyazı silinir, diğer klasör ve `volumes` etkilenmez; film/dizi silinince SET NULL, bölüm ve `series_continue_hidden` cascade, `foreign_key_check` temiz) |
| 1.000 satır upsert ≤200 ms (`perf`) | PASS | `tst_database_perf` (0,14 sn toplam süreç) |
| `AppPaths` veri dizini + alt dizinler, ortam değişkeni | PASS | `tst_app_paths` (5 slot) |
| Çökme dayanıklılığı (NFR-09) | PASS | `tst_database::committedWritesSurviveACrash`; QA: `uncommittedWriteIsLostCleanlyAfterCrash` (transaction içinde `_Exit` → yazı yok, `integrity_check` ok, DB yazılabilir) |
| NFR-08: DB veri dizininde, kütüphane klasörüne yazılmaz | PASS | QA: `databaseLivesInDataDirAndNeverWritesTheLibrary` (`AppPaths::databaseFile()` `MAKARA_DATA_DIR` altında; ekle/upsert/presence/izleme/altyazı/updatePath/kaldır/prune sonrası kütüphane ağacının yol+boyut+mtime anlık görüntüsü aynı; üretilen her dosya profil dizininde) |
| Review notu: doğrudan çalıştırılan test gerçek profile yazmaz | PASS | `tst_direct_run_isolation`; QA: `directRunOpeningDefaultDatabaseNeverTouchesHome` (sahte HOME, MAKARA_/XDG_ yok, varsayılan DB açılır → yol `$TMPDIR/makara-*/data/library.sqlite`, HOME ve TMPDIR sonunda boş). Elle: `tst_database`, `tst_repositories`, `tst_app_paths`, `tst_language_manager`, `tst_smoke` gerçek HOME ile doğrudan çalıştırıldı ve tam `ctest` koşuldu; `~/.local/share/makara`, `~/.config/makara`, `~/.local/state/makara` oluşmadı, `/tmp/makara-*` artığı yok |

**Bulunan hatalar:** Yok.

**Notlar (önem sırasıyla, hata değil):**
1. Mimari dokümanı güncellenmeli (developer da not etmiş): şemadaki 3 ek (`CHECK` uuid/mod tutarlılığı, `idx_folders_path`, `idx_subtitles_file`) ve `data.qrc` yerine `qt_add_resources`. QA'nın sütun testi dokümanla birebir; ekler yalnızca kısıt/indeks.
2. İlk göç başarısız olursa diskte v0 (boş) bir DB dosyası kalır; bir sonraki açılışta göç baştan denenir, veri kaybı yok. Hata ekranını yapacak görev için bilgi.
3. `~/.cache/makara/qtpipelinecache-*` QA'dan önce (13:19) yazılmıştı; QA koşuları dokunmadı. Muhtemelen uygulamanın elle çalıştırılması ya da `gpu` testleri (gerçek oturum); bu görevin kapsamı dışında.

**Eklenen test:** `tests/integration/tst_database_qa.cpp` (QA (T-006), `integration` etiketi; `tests/CMakeLists.txt`'te kayıtlı).

## Review sonucu
**Sonuç:** APPROVE

İnceleme: `git diff` + untracked dosyaların tamamı (Database, SqlScript, 5 repository, 0001_initial.sql, AppPaths,
DirectRunIsolation, run_isolated.sh, LogCapture, common.sh, make_fixtures.sh, CMake, testler). Build `ninja: no work to do`
(uyarısız), ilgili 10 test yeniden koşuldu: yeşil. `run_isolated.sh` SIGTERM gecikmesi elle ölçüldü (~7 ms, dizin silindi).

Değerlendirme özeti:
- **SQL enjeksiyonu:** Tüm kullanıcı/dosya kaynaklı değerler `?` ile bağlanıyor. String birleştirme yalnızca sabit SQL
  parçaları (`kSelectColumns + "WHERE ..."`), derinlikten üretilen savepoint adı ve dosya adından ayrıştırılan tamsayı
  `user_version` için; hiçbiri girdi taşımıyor. Hata `detail`'ı yalnızca SQL metnini (placeholder'lı) içeriyor, bağlı değer yok.
- **Şemaya eklenen 3 madde yerinde:** `CHECK ((identity_mode='uuid') = (volume_uuid IS NOT NULL))` repository'deki doğrulamanın
  DB karşılığı; `idx_folders_path` (kısmi UNIQUE) gerçek bir açığı kapatıyor (NULL uuid'li `UNIQUE` çiftleri engellemiyordu);
  `idx_subtitles_file` FK çocuk sütunu indeksi (cascade silmede tam tarama olmaz). Üçü de mimari dokümanına yansıtılmalı (aşağıda).
- **upsertBatch eşleşme sıfırlama:** Makul. Ayrıştırma değişmedikçe satır aynı kalıyor (T-012 "ikinci taramada tüm sütunlar aynı"
  ile uyumlu); `manual_match=1` korunuyor (US-027). SET ifadelerinin eski satır değerlerini görmesi SQLite semantiğine uygun.
- **DirectRunIsolation / run_isolated.sh:** Sağlam. `setsid` açıklaması doğru (etkileşimsiz shell'de arka plan çocuğu grup lideri
  değil → `setsid` yerinde exec eder, `$!` = pgid). 3 sn TERM→KILL tırmanması CTest'in 5 sn grace süresinin içinde. Alt süreç
  testleri (`--write-and-die`) `MAKARA_TEST_ISOLATED`'ı miras aldığı için ikinci sandbox açmıyor.
- **tools/common.sh düzeltmesi:** Kabul edilebilir; `DataPlaceholder.cpp` silinmesinin doğrudan sonucu, davranışı daraltıyor
  (yalnızca var olan dosyalar), yan etkisi yok.
- **`-Wno-missing-field-initializers`:** Kabul edilebilir; yalnızca 3 test hedefine kapsamlı, üretim kodu tüm alanları açıkça
  başlatıyor.

**Bulgular:**
- [minor] `src/data/repositories/MediaFileRepository.cpp:115`: `upsertBatch` yeni satırı her zaman `match_state='pending'` ile ekliyor;
  T-012 kriteri ayrıştırma başarısızsa `unmatched` + `unmatched_reason='parse_failed'` ile eklemeyi istiyor. ScanService ikinci bir
  `setMatch` yazısı yapmak zorunda kalacak (aynı transaction'da değilse ara durum görünür). → T-012'de `parsedKind == Unknown`
  için başlangıç durumunu upsert'e katın (ya da `ScannedFile`'a başlangıç durumu ekleyin). Bu görevde değişiklik gerekmez.
- [minor] `src/data/repositories/MediaFileRepository.cpp:306-317`: `setMatch(..., {.manual = false})` elle yapılmış bir eşleşmenin
  `manual_match` bayrağını sessizce 0'a çekip üzerine yazar. Otomatik eşleştirme (T-015) yanlışlıkla elle düzeltmeyi ezebilir
  (US-027). → T-015/T-030'da otomatik yol için `WHERE id = ? AND manual_match = 0` koşullu ayrı bir metot ya da açık sözleşme notu.
- [minor] `src/data/Database.cpp:388`: Göçler `foreign_keys=ON` iken transaction içinde çalışıyor; transaction içinde
  `PRAGMA foreign_keys=OFF` etkisizdir. İleride SQLite'ın "tablo yeniden kur" (12 adım ALTER) kalıbıyla yazılacak bir göçte
  `DROP TABLE media_files` örtük DELETE yapar ve `ON DELETE CASCADE` ile `playback_state`/`external_subtitles` verisini siler.
  Bugün etkisi yok. → `Database.h` göç yorumuna ve ADR-003'e not: tablo yeniden kuran göçler için FK'yi transaction dışında kapatıp
  sonunda `PRAGMA foreign_key_check` çalıştıran bir mekanizma gerekir.
- [minor] `docs/04-architecture.md:136-197, 290`: Veri modeli bloğu 0001_initial.sql'den sapıyor (CHECK, `idx_folders_path`,
  `idx_subtitles_file`) ve klasör yapısında `data.qrc` yazıyor (gerçekte `qt_add_resources`, yeni göç `src/CMakeLists.txt`
  listesine eklenmeli). → Mimar/orkestratör dokümanı güncellesin (reviewer doküman değiştirmez).
- [nit] `src/data/repositories/MediaFileRepository.cpp:107-127`: SQL parçası için önişlemci makrosu; `series_group_key`
  değişimi "ayrıştırma değişti" koşuluna dahil değil (bilinçli olabilir, yorumda belirtilmeli).
- [nit] `tests/support/DirectRunIsolation.cpp:63`: Doğrudan çalıştırılan test çökerse/abort ederse yıkıcı çalışmaz,
  `$TMPDIR/makara-<test>.*` kalır. Gerçek profile yazılmadığı için kabul edilebilir; CLAUDE.md "Test" notunda söylenebilir.
- [nit] `src/data/Database.cpp:266`: `exec()` statik olduğu için thread kontrolü yalnızca `prepare()`'de; yabancı thread'e taşınan
  bir `QSqlQuery` yakalanmaz. Pratik risk düşük.

**Kullanıcının dikkatine:**
- Yeni bağımlılık yok (Qt SQL zaten stack'te).
- Tasarımdan sapma: şemaya mimari dokümanında olmayan 3 ek (CHECK + 2 indeks) ve `data.qrc` yerine `qt_add_resources`.
  Gerekçeli ve doğru; `docs/04-architecture.md` veri modeli + klasör yapısı güncellenmeli.
- Varsayım (T-012 için): yeniden taramada ayrıştırma alanları değişirse otomatik eşleşme `pending`'e döner, elle eşleşme korunur.
  Ayrıştırıcı sürüm değiştirdiğinde otomatik eşleşmeler yeniden eşleşmeye girer (kasıtlı davranış olarak onaylanmalı).
- Test altyapısı davranış değişikliği: `./build/dev/tests/tst_x` artık kendini `$TMPDIR/makara-<test>.*` altında sandbox'lıyor
  (`MAKARA_TEST_DIRECT=1`, `MAKARA_KEEP_TEST_DIRS=1` ile saklanır); CTest zaman aşımı önce SIGTERM gönderiyor. CLAUDE.md "Test"
  bölümüne eklenmeli.
- Teknik borç: `errorMessageId(ErrorCode)` (ADR-010) yok; DB henüz `main.cpp`/AppContext'e bağlı değil; tablo yeniden kuran göçler
  için FK stratejisi (yukarıdaki minor).

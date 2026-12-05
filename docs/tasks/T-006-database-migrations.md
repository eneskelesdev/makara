# T-006: Veritabanı, şema v1, göç altyapısı ve repository'ler

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-002, US-016, US-033, NFR-09 (altyapı; ADR-003)
- **Bağımlılık:** T-002, T-046

## Hedef
Tüm kalıcı verinin tutulacağı SQLite veritabanını, göç altyapısını ve SQL'i kapsülleyen repository sınıflarını kur.
Şema docs/04-architecture.md "Veri modeli" bölümündeki v1'dir.

## Kabul kriterleri
- [ ] `Database::open(path)` dosyayı (yoksa) oluşturur, `PRAGMA journal_mode=WAL`, `synchronous=NORMAL`, `foreign_keys=ON` ayarlar ve `migrations/NNNN_*.sql` dosyalarını `PRAGMA user_version` sırasına göre, her biri tek transaction içinde uygular; başarısız göçte DB önceki sürümde kalır ve `std::expected` hata döner.
- [ ] `0001_initial.sql` mimari dokümanındaki tüm tabloları, kısıtları ve indeksleri oluşturur; test boş DB → v1 sonrası `sqlite_master`'da beklenen tablo/indeks adlarını doğrular.
- [ ] Göç testi: sahte bir `0002_test.sql` (yalnızca testte) eklenince v1 verisi korunarak v2'ye geçilir; aynı göç iki kez uygulanmaz.
- [ ] Repository'ler: `FolderRepository` (ekle, listele, kaldır, yol/önceki yol güncelle), `MediaFileRepository` (toplu upsert `(folder_id, rel_path)` anahtarıyla, durum/presence güncelle, klasöre göre listele), `MetadataRepository` (movie/series/episode/genre upsert), `PlaybackStateRepository` (konum, izlendi, izler, gecikme, gizleme), `SubtitleRepository` — her biri için CRUD entegrasyon testleri geçici DB'de geçer.
- [ ] Klasör kaldırma testi: bir klasörün dosyaları, playback_state ve external_subtitles satırları `ON DELETE CASCADE` ile silinir; başka klasörün kayıtları etkilenmez; hiçbir dosyaya bağlı kalmayan movie/series satırları `pruneOrphans()` ile temizlenir.
- [ ] Toplu yazma performansı: 1.000 `media_files` satırının tek transaction'da upsert'i ≤200 ms (`perf` etiketli test).
- [ ] Veri dizini `AppPaths` ile belirlenir (`MAKARA_DATA_DIR` varsa o, yoksa `QStandardPaths::AppDataLocation` = `~/.local/share/makara`); `images/`, `subtitles/` alt dizinleri oluşturulur. Birim test ortam değişkeniyle geçersiz kılmayı doğrular.
- [ ] Çökme dayanıklılığı: playback_state'e yazılan değer, bağlantı `close()` edilmeden süreç sonlandırılsa bile (test: alt süreçte yaz + `std::_Exit`) yeniden açılışta okunur (NFR-09).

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

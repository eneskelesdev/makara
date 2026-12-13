# ADR-003: Kalıcılık: SQLite (Qt SQL), şema göçleri, veri dizinleri, QSettings

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
Kütüphane (5.000 dosya, 300 dizi), ilerleme, izlendi, iz tercihleri, elle eşleşmeler, altyazı ilişkileri yerel ve
kalıcı tutulmalı (NFR-04, NFR-09). Uygulama arşiv klasörlerine hiçbir şey yazmaz (NFR-08). Çökme sonrası en fazla
10 sn ilerleme kaybı kabul (NFR-09).

## Karar
- **Veritabanı:** SQLite, Qt SQL `QSQLITE` sürücüsü (`libqt6sql6-sqlite` makinede kurulu). `journal_mode=WAL`,
  `synchronous=NORMAL`, `foreign_keys=ON`.
- **Tek bağlantı, ana thread:** Tüm DB erişimi ana thread'deki `Database` nesnesinden geçer. Tarayıcı (scanner)
  dosya sistemi gezintisini ve ayrıştırmayı worker thread'de yapar, sonuçları toplu (batch) olarak ana thread'e
  gönderir; yazma tek transaction içinde yapılır. (1.000 satır < 50 ms; UI donmaz.) Bkz. ADR-010.
- **Göçler:** `src/data/migrations/NNNN_<ad>.sql` dosyaları Qt resource olarak gömülür; `PRAGMA user_version`
  ile sırayla uygulanır. Her göç tek transaction. Göç testi: boş DB → son sürüm; vN → vN+1 veri korunur.
- **Repository katmanı:** `LibraryRepository`, `PlaybackStateRepository`, `FolderRepository`, `SubtitleRepository`
  gibi sınıflar SQL'i kapsüller; QML ve servisler SQL görmez. Testlerde `:memory:` ya da geçici dizinde DB.
- **Dizinler** (`QStandardPaths`, `MAKARA_DATA_DIR` / `MAKARA_CONFIG_DIR` ile geçersiz kılınabilir):
  - `~/.local/share/makara/library.sqlite` (DB)
  - `~/.local/share/makara/images/{posters,backdrops,stills}/` (TMDB görselleri; çevrimdışı gerekli olduğu için cache dizininde DEĞİL)
  - `~/.local/share/makara/subtitles/<file_id>/` (indirilen ve elle yüklenen altyazı kopyaları)
  - `~/.config/makara/makara.conf` (QSettings INI: dil, ses düzeyi, pencere geometrisi, altyazı dil sırası, banner kapatma durumları)
- **Kimlik:** Dosya kayıtları `(library_folder_id, rel_path)` ile benzersizdir; klasör ise `(volume_uuid, rel_path_in_fs)`
  ile tanınır (ADR-006). Böylece bağlama yolu değişse de hiçbir kayıt değişmez.

## Değerlendirilen alternatifler
- **sqlite3 C API / SQLiteCpp:** Ek bağımlılık; Qt SQL zaten var ve QVariant ile doğal.
- **JSON dosyaları:** 5.000 kayıt, sorgular (İzlemeye devam et, sıralama) ve atomik güncelleme için uygun değil.
- **Ayrı DB thread'i:** Ölçek küçük; karmaşıklığa değmez. Ölçüm gerekirse sonra taşınır.

## Sonuçlar (artı/eksi)
- Artı: Sıfır ek bağımlılık, kolay test (`:memory:`), atomik yazma, çökmeye dayanıklı (WAL).
- Eksi: Ana thread'de sorgu; ağır sorgular (2.000 öğe ızgarası) için indeks ve ölçüm şart (perf testleri T-016).

## Güncelleme (2026-12-09, Batch 1–2 uyumu; T-006/T-009)
Karar değişmedi; uygulamadaki ayrıntılar (ayrıntı: `docs/04-architecture.md` "Veri modeli" → "Göç ve erişim kuralları"):
- **Gömme:** Göçler `data.qrc` ile değil `qt_add_resources(makara_data "makara_migrations" PREFIX "/migrations" ...)`
  ile gömülür (`src/CMakeLists.txt`). Yeni göç dosyası bu listeye elle eklenir; adlar 1..N boşluksuz olmalıdır.
- **Şema v1'e eklenenler:** `library_folders` için uuid/mod tutarlılık `CHECK`'i, path modu için kısmi UNIQUE
  `idx_folders_path`, `external_subtitles(file_id)` için `idx_subtitles_file`.
- **Boş string → NULL:** Repository'ler boş metni NULL saklar, NULL'ı null `QString` okur.
- **Göçlerde yabancı anahtar uyarısı:** Göçler `foreign_keys=ON` iken transaction içinde çalışır; transaction içinde
  `PRAGMA foreign_keys=OFF` etkisizdir. "Tabloyu yeniden kur" kalıbındaki `DROP TABLE` (ör. `media_files`) `ON DELETE
  CASCADE` ile bağlı satırları (`playback_state`, `external_subtitles`) siler. Böyle bir göç yazılmadan önce `Database`'e
  göç başına bir işaretle "FK'yi transaction dışında kapat → göç → `PRAGMA foreign_key_check` → FK'yi aç" adımı ve
  veri koruma testi eklenmelidir. `ADD COLUMN`, yeni tablo/indeks göçleri etkilenmez.
- **Ek hata kodu:** DB, uygulamanın bildiğinden yeni bir şemadaysa `DatabaseSchemaTooNew` döner ve dosyaya dokunulmaz.
- **Repository listesi:** `FolderRepository`, `MediaFileRepository`, `MetadataRepository`, `PlaybackStateRepository`,
  `SubtitleRepository` (yukarıdaki `LibraryRepository` adı kullanılmadı).
- **QSettings:** Her zaman `QSettings(AppPaths::settingsFile(), QSettings::IniFormat)` ile açılır (varsayılan kurucu
  `organizationName` boş olduğu için yanlış dizine yazar). Kullanılan gruplar: `ui/language`, `window/`.

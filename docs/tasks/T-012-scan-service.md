# T-012: ScanService: worker'da tarama, artımlı ekleme, N/M ilerleme, çevrimdışı koruması

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-003, US-021, US-033, US-002 (tarama başlatma)
- **Bağımlılık:** T-006, T-007, T-011

## Hedef
Kütüphane klasörlerini arka planda tarayıp yeni video dosyalarını ayrıştırarak veritabanına ekleyen servisi yaz.
Arayüz donmamalı, ilerleme "N / M dosya" olarak yayınlanmalı, çevrimdışı klasörlerde hiçbir kayıt silinmemeli,
disk farklı yola bağlansa da yinelenen öğe oluşmamalı.

## Kabul kriterleri
- [ ] `ScanService::scanFolder(id)` yalnızca `FolderLocator` durumu `Online` olan klasörü tarar; `Offline`/`MissingOnDisk`/`DuplicateUuid` klasörde hiçbir satır eklenmez, silinmez, `presence` değişmez (entegrasyon testi: önce/sonra DB dökümü aynı).
- [ ] Tarama alt klasörleri özyinelemeli gezer, `.` ile başlayan klasörleri ve dosyaları atlar, `isVideoFile`/`isSample` filtrelerini uygular; sembolik bağ döngüsünde takılmaz.
- [ ] Yeni dosya = `(folder_id, rel_path)` kayıtlı olmayan dosya; yeni dosyalar ayrıştırılıp `match_state='pending'` (ayrıştırma başarısızsa `unmatched`, `unmatched_reason='parse_failed'`) olarak eklenir; mevcut dosyaların satırları, ilerleme kayıtları ve elle eşleşmeleri değişmez (test: ikinci taramada önceki satırların tüm sütunları aynı).
- [ ] US-033: disk farklı bağlama noktasındayken (FakeVolumeSource) tarama sonrası öğe sayısı aynı kalır, yinelenen satır oluşmaz (test).
- [ ] Dosya sistemi gezintisi ve ayrıştırma worker thread'de çalışır; DB yazımı ana thread'de, partiler halinde (≤500 satır/transaction). Test: tarama sürerken ana thread olay döngüsü 100 ms'den uzun bloke olmaz (QTimer gecikme ölçümü).
- [ ] İlerleme: `scanState { running, folderName, done, total }` özellikleri; toplam önce dosya sayımıyla belirlenir, `done` artarak yayınlanır (sinyal testi).
- [ ] 1.000 video dosyalık geçici dizin ağacında (boş dosyalar, gerçekçi adlar) tarama+ayrıştırma+DB yazımı ≤30 sn (`perf`; hedef aslında birkaç saniye).
- [ ] Tetikleyiciler: `Folders.scanRequested` (klasör eklendi), uygulama açılışı (tüm çevrimiçi klasörler), `rescanAll()` (Ayarlar > Kütüphane "Yeniden tara" butonu bu görevde bağlanır); aynı klasör için eşzamanlı ikinci tarama isteği kuyruğa alınır, paralel çalışmaz.
- [ ] Arşive yazmama: tarama sonrası taranan dizinin dosya listesi ve mtime'ları değişmemiştir (test).
- [ ] Tarama bittiğinde `scanFinished(folderId, addedCount)` yayılır (T-015 eşleştirme buna bağlanır); `library_folders.last_scan_at` güncellenir.

## Teknik notlar
- ADR-010 thread modeli: `QtConcurrent::run` ile gezinme; sonuçlar `struct ScannedFile { relPath, size, mtime, ParsedMedia }` vektörleri olarak sinyalle ana thread'e.
- Klasöre göre göreli yol `QDir(folderAbs).relativeFilePath(path)`; ayrıştırmaya klasöre göreli yol verilir (dizi/sezon klasörleri ayrıştırma için anlamlı).
- `presence='missing'` işaretleme bu görevde YOK (US-030, T-042).
- Tarama iptali: klasör kaldırılırsa süren tarama iptal edilir (`QPromise`/atomic flag).

## Muhtemel dosyalar
- `src/library/ScanService.{h,cpp}`
- `src/library/FileWalker.{h,cpp}`
- `tests/integration/tst_scan_service.cpp`
- `tests/integration/tst_scan_perf.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-006 review) `MediaFileRepository::upsertBatch` yeni satırı her zaman `pending` ekliyor (`MediaFileRepository.cpp:115`). Ayrıştırma başarısızsa `unmatched` + `parse_failed` gerektiği için upsert'e başlangıç durumu parametresi eklenmeli.
- (T-006 varsayımı) Yeniden taramada ayrıştırılan alanlar değişirse ve eşleşme elle yapılmamışsa eşleşme `pending`'e sıfırlanıyor. `series_group_key` değişimi bu koşula dahil değil; T-012'de gözden geçir.
- (T-007 review) Dosyaları yalnızca `Online` klasörlerde "bulunamadı" işaretle; taramaya başlamadan hemen önce klasör durumunu yeniden çöz.
- (T-009 review) `Folders.scanRequested` ve `statusChanged` sinyallerine bağlan. Dosya varlığını yalnız `Online` klasörde değerlendir; `MissingOnDisk` sayılmaz (gvfs SMB yolları sistem diski kimliğiyle kaydolur, paylaşım gidince MissingOnDisk olur).
- (T-009 review, minor) `src/platform/FolderLocator.cpp:128-129`: path modunda `mountPoint` yalnız `heldByShare` iken set edilmeli; aksi halde bağlı olmayan paylaşımın ayrıntısında "Bağlama noktası: /" görünüyor.
- (T-011) `ParsedMedia::Kind` (core) ↔ data katmanındaki `ParsedKind` 1:1 eşlenir; `Unknown` → `UnmatchedReason::ParseFailed`. Filtre sırası: `isVideoFile` → `isSample` → `isExtra`.
- (T-011 review) **Ekstralar (`isExtra`) sessizce düşürülmez** (US-019 "hiçbir dosya kaybolmaz"). Kullanıcı kararı gelene kadar: kayıt tutulur, raflarda gösterilmez, TMDB'ye sorulmaz, Eşleşmeyenler'de görünür (`UnmatchedReason::Extra` ya da `is_extra` kolonu; ayrı/katlanmış grup T-029/T-030'a). Görev dosyasındaki "kütüphane dışında tut" notu bununla değiştirildi.
- (T-011 review) Göç: `media_files.parsed_season_assumed INTEGER NOT NULL DEFAULT 0` ekle ve `ParsedMedia::seasonAssumed`'ı yaz (T-015 kullanacak). Şema değişikliği, `docs/04-architecture.md` veri modelini de güncelle.
- (T-011 review) Birden fazla dosyanın aynı filme düştüğü durum (ör. `Inception (2010)/Trailer.mkv` → Inception 2010 ikinci dosya) için davranışı tanımla.

# T-012: ScanService: worker'da tarama, artımlı ekleme, N/M ilerleme, çevrimdışı koruması

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-003, US-021, US-033, US-002 (tarama başlatma)
- **Bağımlılık:** T-006, T-007, T-011

## Hedef
Kütüphane klasörlerini arka planda tarayıp yeni video dosyalarını ayrıştırarak veritabanına ekleyen servisi yaz.
Arayüz donmamalı, ilerleme "N / M dosya" olarak yayınlanmalı, çevrimdışı klasörlerde hiçbir kayıt silinmemeli,
disk farklı yola bağlansa da yinelenen öğe oluşmamalı.

## Kabul kriterleri
- [x] `ScanService::scanFolder(id)` yalnızca `FolderLocator` durumu `Online` olan klasörü tarar; `Offline`/`MissingOnDisk`/`DuplicateUuid` klasörde hiçbir satır eklenmez, silinmez, `presence` değişmez (entegrasyon testi: önce/sonra DB dökümü aynı).
- [x] Tarama alt klasörleri özyinelemeli gezer, `.` ile başlayan klasörleri ve dosyaları atlar, `isVideoFile`/`isSample` filtrelerini uygular; sembolik bağ döngüsünde takılmaz.
- [x] Yeni dosya = `(folder_id, rel_path)` kayıtlı olmayan dosya; yeni dosyalar ayrıştırılıp `match_state='pending'` (ayrıştırma başarısızsa `unmatched`, `unmatched_reason='parse_failed'`) olarak eklenir; mevcut dosyaların satırları, ilerleme kayıtları ve elle eşleşmeleri değişmez (test: ikinci taramada önceki satırların tüm sütunları aynı).
- [x] US-033: disk farklı bağlama noktasındayken (FakeVolumeSource) tarama sonrası öğe sayısı aynı kalır, yinelenen satır oluşmaz (test).
- [x] Dosya sistemi gezintisi ve ayrıştırma worker thread'de çalışır; DB yazımı ana thread'de, partiler halinde (≤500 satır/transaction). Test: tarama sürerken ana thread olay döngüsü 100 ms'den uzun bloke olmaz (QTimer gecikme ölçümü).
- [x] İlerleme: `scanState { running, folderName, done, total }` özellikleri; toplam önce dosya sayımıyla belirlenir, `done` artarak yayınlanır (sinyal testi).
- [x] 1.000 video dosyalık geçici dizin ağacında (boş dosyalar, gerçekçi adlar) tarama+ayrıştırma+DB yazımı ≤30 sn (`perf`; hedef aslında birkaç saniye).
- [x] Tetikleyiciler: `Folders.scanRequested` (klasör eklendi), uygulama açılışı (tüm çevrimiçi klasörler), `rescanAll()` (Ayarlar > Kütüphane "Yeniden tara" butonu bu görevde bağlanır — orkestratör kararıyla düğme T-034'e; burada servis API'si `Scanner.rescanAll()`); aynı klasör için eşzamanlı ikinci tarama isteği kuyruğa alınır, paralel çalışmaz.
- [x] Arşive yazmama: tarama sonrası taranan dizinin dosya listesi ve mtime'ları değişmemiştir (test).
- [x] Tarama bittiğinde `scanFinished(folderId, addedCount)` yayılır (T-015 eşleştirme buna bağlanır); `library_folders.last_scan_at` güncellenir.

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
**Ne yapıldı**
- `src/library/FileWalker.{h,cpp}`: `walkVideoFiles(root, cancelled)` saf, reentrant gezinme. Özyinelemeli; `.` ile
  başlayan klasör/dosya atlanır; sistem girişleri ve kırık bağlar atlanır; filtre sırası `isVideoFile` → `isSample`
  (ekstralar burada düşürülmez). Sembolik bağlar izlenir ama her gerçek dizin bir kez (kanonik yol kümesi): döngüler
  biter. Dizin bağları tüm gerçek dizinlerden sonra girilir, böylece hem doğrudan hem bağla ulaşılan dizin kendi yoluyla
  raporlanır (readdir sırasından bağımsız, kararlı `rel_path`). Sonuç `relPath`'e göre sıralı.
- `src/library/ScanService.{h,cpp}` + `ScanLog` (`makara.scan`): tek seferde bir klasör, kuyruk (aynı klasör kuyrukta
  bir kez; çalışan klasöre gelen istek bir kez kuyruğa alınır). Başlamadan hemen önce `FolderService::refresh()` +
  `folder(id)`: yalnız `Online` taranır (Offline/MissingOnDisk/DuplicateUuid atlanır, hiçbir satıra dokunulmaz).
  Worker (`QtConcurrent::run` + `QPromise<ScanBatch>`): gezinme → toplam (başlık sonucu) → her dosya için bilinen satır
  (boyut, mtime, present aynıysa) atlanır, diğerleri ayrıştırılıp ≤`batchSize` (varsayılan 200, en çok 500) partiler
  halinde ana threade (`QFutureWatcher::resultsReadyAt`). Worker yalnız değer kopyası (`QHash<relPath, KnownFile>`)
  okur. Ana thread her partiyi tek transaction'da `upsertBatch` ile yazar, `done` artar. Bitişte `markScanned`,
  `FolderService::refresh()` (öğe sayısı, son tarama), `scanFinished(folderId, addedCount)`. İptal: klasör kaldırılınca
  (`foldersChanged`) veya `statusChanged` ile Online olmaktan çıkınca; her parti yazımından önce de durum kontrol edilir.
  Yıkıcı iptal edip worker'ı bekler.
- `ScanState` (Q_GADGET: running, folderId, folderName, done, total, queued) + `Q_PROPERTY scanState`.
  QML: singleton `Scanner` ve değer tipi `scanState` (`qml/registration/LibraryRegistration.h`, QML_FOREIGN deseni).
  Mimari Varsayım 15 için ad/yer önerisi: yeniden tarama girişi `Scanner.rescanAll()` (Folders'a değil).
- Tetikleyiciler: `Folders.scanRequested` → `scanFolder` (Options `followScanRequests`); açılış: `main.cpp` QML yüklendikten
  sonra `scans().rescanAll()` (`--diag-run` hariç); `rescanAll()` yalnız Online klasörleri kuyruğa alır.
- `AppContext`: `ScanService` üyesi + `scans()`; `Parts::scanBatchSize`, `Parts::scanAddedFolders`. `TestAppContext`
  `scanAddedFolders=false` kurar: QML testleri klasör/satırları kendisi betikliyor, arka plan taraması onların
  kontrolleriyle yarışırdı (ör. `never_scanned`, öğe sayısı).
- **Şema v2** (`src/data/migrations/0002_scan.sql`, yalnız `ADD COLUMN`): `media_files.parsed_season_assumed`,
  `media_files.is_extra`. `docs/04-architecture.md` veri modeli bloğu ve göç/upsert notu güncellendi.
- `MediaFileRepository`: `MediaFileRecord`/`ScannedFile`'a `parsedSeasonAssumed`, `isExtra`; `MediaFileRecord`'a `operator==`.
  `upsertBatch` başlangıç durumu ayrıştırmadan türetilir (ayrı parametre yerine): `Unknown` (ekstralar dahil) →
  `unmatched`/`parse_failed`, diğerleri `pending`. "Ayrıştırma değişti" artık `series_group_key`,
  `parsed_season_assumed`, `is_extra`'yı da kapsar (T-006 varsayımı gözden geçirildi: grup anahtarı değişince bölüm bağı
  yanlış diziye işaret edebilir → elle olmayan eşleşme sıfırlanır); sıfırlanan satır da bu başlangıç durumuna döner.
- `FolderLocator.cpp` (T-009 minor): path modunda `mountPoint` yalnız paylaşım tutarken dolar.

**Kararlar / varsayımlar**
- Ekstralar: satır tutulur, `is_extra=1`, `unmatched`/`parse_failed`; T-015 yalnız `pending` işlediği için TMDB'ye
  sorulmaz; Eşleşmeyenler'de görünür (ayrı grup T-029/T-030). `UnmatchedReason::Extra` CHECK kısıtı nedeniyle tablo
  yeniden kurmayı gerektirdiği için seçilmedi.
- Aynı filme birden fazla dosya (`Inception (2010)/Trailer.mkv`): tarama her dosyaya kendi satırını verir, ayrıştırma
  aynıdır (ikisi de Movie/Inception/2010); T-015 ikisini aynı filme bağlar; ızgarada tek kart (Varsayım 4). Hangi dosyanın
  oynatılacağı T-017/T-022'nin işi (bkz. açık soru).
- "Artımlı": boyutu/mtime'ı değişmemiş ve `present` olan satır yazılmaz (tüm sütunları aynı kalır). Boyut/mtime değişen
  veya `missing` satır yeniden yazılır (aynı id, `added_at`, eşleşme korunur; presence `present` olur). Tarama hiçbir
  satırı silmez, `missing` işaretlemez (T-042).
- İlerleme: `total` gezinme bitince bilinir (o ana dek 0 = sayılıyor); `done` parti yazıldıkça artar (değişmeyenler de sayılır).
- Klasörler sırayla taranır (paralel değil), aynı diske eşzamanlı okuma yapılmaz.
- Sonuçlar `QFuture` sonuç deposunda tarama bitene dek tutulur (10k dosyada birkaç MB; kabul edildi).

**Test sonuçları:** yeni `tst_file_walker` (6), `tst_scan_service` (15, veri güdümlü 3 satır), `tst_scan_perf` (perf: 1000
dosya ilk tarama ~34 ms, değişmeyen ikinci ~10 ms); `tst_repositories`'e `mediaFileInitialStateAndScanColumns`,
`tst_folder_locator`'a mountPoint kontrolü. `tst_database`/`tst_database_qa`: göç mekanizması testleri fixture'ları
v1 tabanı üzerinde çalıştıracak şekilde (yalnız `0001_initial.sql` kopyalanır), sürüm beklentileri `kLatest = 2`'ye
çekildi; şema sütun listesine iki yeni sütun eklendi. Ana thread en uzun boşluk ölçümü 1000 dosyada ~17 ms.

**Eklenen bağımlılık:** `Qt6::Concurrent` (qtbase'in parçası, `qt6-base-dev` ile gelir; yeni apt paketi yok) — ADR-010
thread modeli `QtConcurrent::run` öngörüyor.

**Elle doğrulama**
- Gerçek harici diskte (USB HDD, binlerce dosya) klasör ekle: Ayarlar listesinde öğe sayısı/son tarama güncellenir,
  `QT_LOGGING_RULES="makara.scan.debug=true"` ile süre logu; tarama sırasında pencere kaydırılabilir kalır.
- Tarama sürerken diski çıkar: log "cancelling the scan ... not online", kayıtlar silinmez.
- Disk farklı bağlama noktasıyla takılıp uygulama yeniden açılınca yinelenen öğe yok.

**Önerilen takip işi**
- Mimari dokümanı (architect): `ScanService`/`Scanner`/`scanState` "mevcut" olarak; `makara.scan` log kategorisi mevcut;
  AppContext `scans()`; başlangıç sırasına `rescanAll()`; FolderLocator bilinen kusur notu kapandı; Varsayım 15 (`Scanner.rescanAll()`).
- T-034: Ayarlar "Yeniden tara" düğmesi → `Scanner.rescanAll()`; disk yeniden takılınca (`statusChanged` → Online) `scanFolder`.
- T-016: ilerleme göstergesi `Scanner.scanState` (`done`/`total`, total 0 iken belirsiz gösterge).
- T-015: `scanFinished` bağlanır; `is_extra=1` satırlarına dokunmaz; `parsed_season_assumed` kullanılır.

**Açık soru**
- Bir filme birden fazla dosya düştüğünde oynatılacak dosya: Varsayım 4 "en son eklenen" diyor; fragman gibi ekstra
  olarak tanınmayan küçük dosya en son eklenirse yanlış dosya oynar. Öneri: en büyük dosya (T-017/T-022 kararı).

### Düzeltme turu 1
- **Hata 1 (major, UTF-8 olmayan ad):** `src/library/FileWalker.cpp` dizinleri artık POSIX `opendir/readdir` +
  `fstatat` (`AT_SYMLINK_NOFOLLOW`, bağsa izleyerek ikinci `fstatat`) ile okuyor; `QDirIterator` kaldırıldı. Adı geçerli
  UTF-8 olmayan giriş (dosya ya da klasör) atlanıp `makara.scan`'e yüzde-kodlu yolla uyarı yazılıyor; dizinin geri kalanı
  listeleniyor. Ziyaret edilen dizinler kanonik yol yerine `(st_dev, st_ino)` ile izleniyor (döngü/çift bağ koruması ve
  "bağlar en sonda, ada göre sıralı" davranışı aynı). Okunamayan klasör ve `readdir` hatası için uyarı logu eklendi.
  `.` ile başlayan ad atlama, `isVideoFile`/`isSample` filtreleri, iptal yoklaması (her giriş öncesi), göreli yol ve
  sıralama korunuyor; `mtime` artık doğrudan `st_mtim.tv_sec`. Başlık yorumu (`FileWalker.h`) güncellendi.
- **Hata 2 (minor):** `ScanService::onFoldersChanged()` kuyruktan silme sonrası `scanState.queued`'i `setState` ile
  güncelliyor.
- Test: `tst_file_walker::nonUtf8NamesAreSkippedAndTheRestIsListed` (UTF-8 olmayan dosya + içinde video olan UTF-8 olmayan
  klasör; diğer 5 dosya listelenir, iki uyarı beklenir); `unreadableDirectoryIsSkipped` artık uyarı logunu da doğruluyor.
  Not: `QDir::removeRecursively()` de aynı Qt hatasından etkileniyor (geçici dizin silinemiyordu); test garip adları
  `unlink/rmdir` ile kendisi siliyor. T-042 (eksik dosya işaretleme) Qt listeleme API'si kullanmamalı.

### Düzeltme turu 2 (orkestratör, QA tur 2 minor bulgusu)
- Kök neden QA'nın tahmininden derin: `ConvertInitialBom` tek başına yetmedi. Qt'nin SQLite sürücüsü metni
  `sqlite3_bind_text16` ile bağlıyor ve SQLite UTF-16 metnin başındaki U+FEFF'i bayt sırası işareti sayıp siliyor; yani
  U+FEFF ile başlayan bir `rel_path` DB'den birebir dönemez.
- Karar: `FileWalker` U+FEFF ile başlayan adları (dosya/klasör) UTF-8 olmayan adlar gibi `makara.scan` uyarısıyla atlar;
  çözücü `Stateless | ConvertInitialBom` ile BOM'u korur ki bu algılansın. Log yolunda `/` artık kodlanmıyor.
- QA testleri bu karara uyarlandı: `nameWithLeadingBomKeepsItsBytes` → `nameWithLeadingBomIsSkippedWithAWarning`
  (BOM'suz kardeş korunur, satır var olan dosyayı gösterir, iki dosya tek satıra inmez); `invalidUtf8Variants...`
  BOM'lu adı geçerli listeden çıkarıp uyarı bekliyor.
- Sonuç: build uyarısız, `ctest --preset dev` 71/71, `tools/lint.sh` temiz.

## QA sonucu
### Tur 2 (düzeltme turu 1 sonrası yeniden doğrulama)
**Sonuç:** FAIL (1 minor hata; önceki turun iki hatası düzeldi, tüm kabul kriterleri sağlanıyor)
**Komut:** `cmake --build --preset dev` → uyarısız (FileWalker.cpp/ScanService.cpp dokunulup yeniden derlendi) ·
`ctest --preset dev` → 70/71 (yalnız `tst_scan_service_qa` kırmızı: 19/21 fonksiyon geçer, 2'si aşağıdaki hatayı
yeniden üretir; QA testleri eklenmeden önce 71/71) · `tools/lint.sh` → temiz. `tst_scan_service_qa` 10 kez art arda:
hep aynı 2 fonksiyon kırmızı, flaky yok.

| Kriter | Sonuç | Test |
|---|---|---|
| AC1 yalnız Online taranır; diğer durumlarda DB aynı | PASS | `tst_scan_service::folderThatIsNotOnlineIsLeftAlone`, QA `unpluggedMidScanKeepsWholeBatchesOnly` |
| AC2 özyineleme, `.` atlama, video/sample filtresi, sembolik bağ döngüsü | PASS (bkz. hata 3, BOM'lu ad) | `tst_file_walker` (6), QA `nonUtf8NameDoesNotHideOtherFiles` (artık PASS), `nonUtf8DirectoryAndLinkDoNotHideSiblings`, `invalidUtf8Variants...` (geçersiz kısmı PASS), `symbolicLinkLoopsEnd`, `symbolicLinksOfEveryKind`, `hiddenEntriesAtEveryDepth`, `unreadableSubfolderDoesNotStopTheScan`, `readableButNotSearchableDirectory`, `veryDeepAndOverlongPaths`, `longAndUnicodePathsAreStable`, `cancellationFromAnotherThreadIsPrompt` |
| AC3 yeni dosya pending/parse_failed; eski satırlar değişmez | PASS | `tst_scan_service::secondScanKeepsEarlierRows`, QA `repeatedScansChangeNothing`, `nonUtf8DirectoryAndLinkDoNotHideSiblings` (2. taramada satırlar birebir) |
| AC4 US-033 farklı bağlama noktası | PASS | `tst_scan_service::diskOnAnotherMountPointCreatesNoDuplicates` |
| AC5 worker, ≤500 satır/transaction, ana döngü <100 ms | PASS | `tst_scan_service::mainThreadStaysResponsive`, QA kesinti testleri |
| AC6 `scanState` ilerleme (+`queued`) | PASS | `tst_scan_service::progressIsPublished`, QA `repeatedScanRequestsAreCoalesced` (artık PASS), `removingAQueuedFolderPublishesTheQueueLength` (kaldırmada `scanStateChanged` yayılır, 2→1→0) |
| AC7 1.000 dosya ≤30 sn | PASS | `tst_scan_perf`; QA 2.000 dosya 58 ms, 5.000 dosya gezinme <1 sn |
| AC8 tetikleyiciler, kuyruk, paralel yok | PASS | `tst_scan_service::requestsForTheSameFolderAreQueued`, `rescanAllTakesOnlineFoldersOnly`, QA `repeatedScanRequestsAreCoalesced` |
| AC9 arşive yazmama | PASS | `tst_scan_service::scanningWritesNothingIntoTheArchive`, `tst_file_walker::walkingWritesNothing`, QA `readOnlyArchiveIsScannedAndUntouched` |
| AC10 `scanFinished`, `last_scan_at` | PASS | `tst_scan_service::addedFolderIsScanned`, QA `repeatedScansChangeNothing` |

**Önceki tur hatalarının doğrulaması**
- Hata 1 (UTF-8 olmayan ad): düzeldi. Bozuk dosya/klasör/sembolik bağ adı atlanıyor, `makara.scan`'e yüzde-kodlu uyarı
  (`... %DE%FE ...`) düşüyor, aynı dizindeki önceki/sonraki kardeşler ve alt ağaçları listeleniyor; ikinci tarama satırları
  değiştirmiyor. Sekiz geçersiz UTF-8 türünün hepsi (CP1254 baytları, overlong `C0 AF`, vekil `ED A0 80`, yarım dizi,
  yalnız devam baytı, >U+10FFFF, 5 baytlık biçim, `FF`) reddediliyor.
- Hata 2 (`scanState.queued`): düzeldi; kaldırma anında güncellenip sinyal yayılıyor.

**Yeniden yazılan FileWalker regresyon taraması (QA testleri, hepsi PASS):** bağ döngüleri (kendine, üst klasöre,
karşılıklı); dışarıdaki dosyaya/klasöre bağ (bağ yoluyla raporlanır); aynı dış klasöre iki bağ (bir kez, ada göre ilk bağ,
kararlı); kök klasörün kendisi bağ (aynı göreli yollar); kırık dosya/klasör bağı ve kendine bağ (ELOOP) atlanır; `.mkv`
adlı FIFO atlanır, bloke etmez; gizli dosya/klasör her derinlikte (`.Trash-1000`, `._` macOS çatalları) atlanır, gizli
UTF-8 olmayan ad uyarısız atlanır, adın ortasındaki nokta (`Mr. Robot`) gizli sayılmaz; 400 düzey iç içe klasör
listelenir; PATH_MAX'ı (4096) aşan yol uyarıyla atlanır, kalan dosyalar listelenir, takılma yok; başka thread'den iptal
<100 ms; tarama sonrası geçici ağaç POSIX ile temizleniyor (`/tmp`'de artık yok).

**Bulunan hatalar:**
3. **Minor: adı U+FEFF (BOM) ile başlayan dosya yanlış `rel_path` ile kaydediliyor; aynı adın BOM'suz hali de varsa biri
   kayboluyor (US-019).** `FileWalker.cpp` `decodeName()` `QStringDecoder(Utf8, Stateless)` kullanıyor; bu, baştaki BOM'u
   varsayılan olarak siliyor (`Flag::ConvertInitialBom` yok). Ad geçerli UTF-8 sayılıyor ama `QFile::encodeName(relPath)`
   diskteki baytlara geri dönmüyor. (Eski `QDirIterator`/`QFile::decodeName` de aynı davranıyordu; ayrı küçük programla
   doğrulandı: `ConvertInitialBom` ile ad birebir geri dönüyor.)
   Yeniden üretme: `ctest --preset dev -R tst_scan_service_qa` → `invalidUtf8VariantsAreSkippedAndValidNamesRoundTrip`,
   `nameWithLeadingBomKeepsItsBytes`. Elle: `python3 -c "open(b'd/\xef\xbb\xbfFilm (2001).mkv','w'); open(b'd/Film (2001).mkv','w')"`
   → klasörü ekle. Beklenen: 2 satır, her biri var olan dosyaya işaret eder. Gerçekleşen: 1 satır (`Film (2001).mkv`);
   yalnız BOM'lu dosya varsa satır diskte olmayan bir yolu gösterir (oynatma başarısız, T-042 onu "missing" sanabilir).
   Öneri: `Flag::Stateless | Flag::ConvertInitialBom`, ya da genel güvence olarak `QFile::encodeName(decoded) != raw` ise
   adı UTF-8 olmayan ad gibi uyarıyla atlamak. Gerçek arşivde nadir (Windows araçlarının ürettiği adlar); düşük öncelik.

**Gözlemler (hata değil):**
- Okunabilir ama aranamayan klasör (`r--`): adlar okunur ama `fstatat` EACCES verir, içerik **uyarısız** atlanır
  (yalnız `--x`/`---` klasör için "cannot read folder" uyarısı var). İsteğe bağlı: `fstatat` hatasında da uyarı.
- Klasör içindeki bir dosyaya sembolik bağ (`Kopya.mkv -> Gercek.mkv`) ikinci satır olur (dosyalar için tekilleştirme
  yok; klasörler için var). Belgelenmiş davranışla uyumlu; T-015 ikisini aynı filme bağlar.
- Gizli klasöre işaret eden görünür bağ (`Gorunur -> .gizli`) izlenir, içerik `Gorunur/...` olarak listelenir.
- Bağlama noktası sınırı: gezinme alt bağlamalara/bind mount'lara geçer (`st_dev` sınırı uygulanmıyor; eski davranışla
  aynı). Root yetkisi gerektirdiği için test edilmedi; kriterlerde istenmiyor.

**Eklenen testler (tur 2):** `tests/integration/tst_scan_service_qa.cpp`'ye 9 fonksiyon (toplam 21):
`invalidUtf8VariantsAreSkippedAndValidNamesRoundTrip`, `nonUtf8DirectoryAndLinkDoNotHideSiblings`,
`symbolicLinksOfEveryKind`, `readableButNotSearchableDirectory`, `veryDeepAndOverlongPaths`, `hiddenEntriesAtEveryDepth`,
`cancellationFromAnotherThreadIsPrompt`, `removingAQueuedFolderPublishesTheQueueLength`, `nameWithLeadingBomKeepsItsBytes`.
Test düzeltmesi: `cleanup()` geçici ağacı artık tanımlayıcı tabanlı POSIX çağrılarıyla siliyor (`removeTreeRaw`); Qt'nin
`removeRecursively()`'si UTF-8 olmayan adlarda ve PATH_MAX üstü yollarda silemiyordu.

### Tur 1 (özet)
**Sonuç:** FAIL. `ctest --preset dev` → 70/71; lint temiz; derleme uyarısız. Tüm kriterler normal girdilerle PASS.
- Hata 1 (major): Qt 6.10.2 dizin listeleme API'leri UTF-8 olmayan adda duruyor, dizinin geri kalanı sessizce kayboluyordu
  (`nonUtf8NameDoesNotHideOtherFiles`). → Tur 2'de düzeldi.
- Hata 2 (minor): kuyruktaki klasör kaldırılınca `scanState.queued` güncellenmiyordu (`repeatedScanRequestsAreCoalesced`).
  → Tur 2'de düzeldi.
- Gözlemler: silinen dosya satırı silinmez/`missing` işaretlenmez (T-042); yeniden adlandırma yeni satır, eski satır
  T-042'ye dek `present`; parti öncesi durum `FolderService` önbelleğinden okunur; v1'den gelen satırlarda yeni sütunlar 0;
  okunamayan dosya listelenir.
- Elle doğrulama (gerçek uygulama, izole profil, offscreen): sentetik 3.250 dosya 107 ms, +30.000 ile 33.210 satır
  ~0,8 sn; Elements (ntfs3, salt okunur) Movies 24 + Series 17 dosyanın tamamı bulundu, diskte ad/boyut/mtime/ctime değişmedi;
  tarama ortasında SIGKILL → `integrity_check ok`, yalnız tam partiler, sonraki açılış kalanı ekledi. T-011 notu:
  "Leon the Professional Extended" başlığında "Extended" kalıyor.
- Önceki görevlerden aktarılan notların hepsi karşılandı.

## Review sonucu
**Sonuç:** APPROVE
**İncelenen:** `git diff` (18 izlenen dosya) + izlenmeyen `src/library/{FileWalker,ScanLog,ScanService}.*`,
`0002_scan.sql`, `tst_{file_walker,scan_perf,scan_service,scan_service_qa}.cpp`. Blocker 0, major 0.
**Doğrulama (reviewer):** `cmake --build --preset dev` güncel · `ctest --preset dev` 71 test, başarısız yok (`tst_scan_service_qa` ayrıca yeniden koşuldu, yeşil) · `tools/lint.sh` temiz.

Kabul kriterleri kodla birebir karşılanıyor: worker yalnız değer kopyası (`QHash<relPath, KnownFile>`) okuyor, DB'ye ve
QObject'e dokunmuyor; parti başına `handled ≤ batchSize ≤ 500` olduğu için transaction başına satır ≤500; başlamadan
hemen önce `refresh()` + yalnız `Online`; her parti yazımından önce durum ve klasör varlığı yeniden kontrol ediliyor;
tarama hiçbir satırı silmiyor/`missing` işaretlemiyor; FileWalker yalnız `opendir/readdir/fstatat/stat` kullanıyor
(arşive yazma yolu yok, NFR-08); kuyruk tekilleştirmesi ve çalışan klasöre gelen isteğin bir kez kuyruğa alınması doğru;
`finishCurrent`/`scanFinished` içinden yeniden giriş (`scanFolder` → `startNext`) güvenli. Göç 0002 yalnız
`ADD COLUMN ... NOT NULL DEFAULT 0` (veri kaybı yok, FK uyarısı geçerli değil). QML kaydı ADR-010/T-046 desenine uygun
(`QML_FOREIGN` + `QML_NAMED_ELEMENT(Scanner)` + `QML_SINGLETON` + `create()` → `AppContext::current()`; `ScanState`
için `QML_VALUE_TYPE(scanState)`); context property yok. Kullanıcıya görünen metin yok (i18n etkilenmiyor). Testler
gerçek davranışı doğruluyor (önce/sonra DB dökümü, tüm sütun karşılaştırması `MediaFileRecord::operator==`,
mtime/ctime anlık görüntüsü, QTimer boşluk ölçümü, sinyal sırası).

**Bulgular:**
- [minor] `src/library/ScanService.cpp:132-138` (`~ScanService`) + `:295-303` (`cancelCurrent`): iptal yalnız worker'ın bir
  sonraki giriş öncesi yoklamasında etkili. Worker askıda kalmış bir ağ bağlamasında (CIFS hard mount, gvfs FUSE)
  `readdir`/`fstatat` içinde bloke olursa `finished` gelmez: kuyruk durur (sonraki klasörler taranmaz) ve uygulama
  kapanışında yıkıcıdaki `waitForFinished()` süresiz bekler. Yerel/USB disklerde sorun yok. → T-034/T-042: kapanışta
  süreli bekleme (ör. `QThreadPool` ile sınırlı bekle, aşılırsa log + devam) ve iptal edilmiş ama bitmemiş worker
  varken kuyruğun sonraki klasöre geçebilmesi (ayrı watcher) değerlendirilsin; SMB elle doğrulamasına "tarama sırasında
  paylaşımı kopar, uygulamayı kapat" eklensin.
- [minor] `src/library/ScanService.cpp:280-293` (`finishCurrent`) + `FileWalker.cpp:110-124`: gezinme sırasında okunamayan
  klasör/`readdir` hatası yalnız loglanıyor; tarama yine "tamamlandı" sayılıp `last_scan_at` güncelleniyor. Bugün zararsız
  (tarama silmiyor), ama T-042 "listede olmayan = missing" mantığını bu listeye dayandırırsa disk tarama ortasında
  koptuğunda (5 sn algılama penceresi) ya da tek klasör EACCES verdiğinde yanlış `missing` işaretler. → T-042:
  `walkVideoFiles` "eksiksiz mi" bilgisini (hata sayısı) dönsün; hata olan taramada ya da o alt ağaçta `missing`
  işaretleme yapılmasın; işaretlemeden hemen önce klasör durumu yeniden çözülsün.
- [minor] `src/library/ScanService.cpp:230-263` (`onResultsReady`): her `resultsReadyAt` olayı bir parti yazıyor, ama
  birikmiş olaylar aynı olay döngüsü turunda art arda işlenebilir; çok büyük ilk taramada (on binlerce değişen dosya,
  yavaş ev diski) ana thread bir kerede birden fazla 200'lük transaction yazabilir. 1.000 dosyada 17 ms ölçülmüş,
  QA 33k satır ~0,8 sn toplam; pratikte sorun görünmüyor. → T-016 (ilerleme UI) sırasında büyük arşivde gözle
  doğrulansın; gerekirse olay başına tek parti yazıp kalanı `QTimer::singleShot(0)` ile sıraya alın.
- [minor] `src/library/ScanService.cpp:184` (`startNext`) ve `:168` (`rescanAll`): `FolderService::refresh()` ana thread'de
  çalışıyor ve klasör çözümü `probe.isReadableDir` ile dosya sistemine dokunuyor; askıdaki ağ paylaşımında UI donabilir.
  Bu görevde eklenen bir risk değil (T-007/T-009 tasarımı), ama tarama her klasörden önce `refresh()` çağırdığı için
  sıklığı arttı. → T-034 / ağ paylaşımı elle doğrulaması.
- [minor] `src/library/FileWalker.cpp:149-155`: `fstatat` başarısızlığı (aranamayan `r--` klasördeki girdiler, EACCES)
  uyarısız atlanıyor (QA gözlemi). US-019 "hiçbir dosya kaybolmaz" açısından en azından bir `qCWarning` (klasör başına
  bir kez) iyi olur. → T-042 ile birlikte (yukarıdaki "eksiksiz mi" bilgisine de sayılsın).
- [nit] `src/library/FileWalker.cpp` gezinme alt bağlamalara/bind mount'lara geçiyor (`st_dev` sınırı yok; QA gözlemi).
  Kriterlerde istenmiyor; arşiv kökü altında başka disk bağlıysa o diskin dosyaları bu klasörün satırları olur.
  İleride gerekirse belgelenip karar verilsin.
- [nit] `src/library/ScanService.h:29` `ScanState` bir Q_GADGET; `Q_PROPERTY(... MEMBER ...)` alanları QML'den yazılabilir
  görünür (kopya üzerinde, servis etkilenmez). `CONSTANT`/salt okunur yapmak zorunlu değil.

**Sonraki görevlere aktarılacak notlar:**
- **T-015:** `scanFinished(folderId, addedCount)` bağlanır; yalnız `match_state='pending'` işlenir (`is_extra=1` satırlar
  `unmatched/parse_failed`, dokunulmaz); `parsed_season_assumed=1` bölümler TMDB sezon listesiyle eşlenir. Otomatik
  eşleştirme `WHERE manual_match = 0` yolunu kullanır. Aynı filme düşen birden fazla dosya (fragman vb.) aynı filme bağlanır.
- **T-016:** ilerleme `Scanner.scanState` (`total == 0` iken belirsiz gösterge, `queued` bilgisi); büyük ilk taramada ana
  thread akıcılığı gözle doğrulansın (yukarıdaki minor).
- **T-034:** Ayarlar "Yeniden tara" → `Scanner.rescanAll()`; `statusChanged` → `Online` olunca `scanFolder` (iptal edilen
  tarama bugün kendiliğinden yeniden başlamıyor); askıdaki ağ paylaşımında iptal/kapanış davranışı (yukarıdaki minor).
- **T-042:** `missing` işaretleme yalnız hatasız tamamlanmış taramaya dayansın (eksiksizlik bilgisi), işaretlemeden hemen
  önce durum yeniden çözülsün, yalnız `Online` klasör; dosya varlığı için Qt dizin listeleme API'si kullanılmasın
  (UTF-8 olmayan adlarda listeyi kesiyor; `FileWalker`'ı ya da POSIX çağrılarını kullanın).
- **T-017/T-022:** bir filme birden fazla dosya düştüğünde oynatılacak dosya (Varsayım 4 "en son eklenen" ↔ öneri "en büyük").
- **T-011 (takip):** "Leon the Professional Extended" başlığında "Extended" kalıyor (QA tur 1 notu).

**Kullanıcının dikkatine:**
- Yeni bağımlılık: `Qt6::Concurrent` (qtbase'in parçası, `qt6-base-dev` ile gelir; yeni apt paketi yok; ADR-010 öngörüyor).
- Şema v2 (`0002_scan.sql`): `media_files.parsed_season_assumed`, `media_files.is_extra` (yalnız sütun ekleme, mevcut
  veriler korunur). Ekstralar için `UnmatchedReason::Extra` yerine bayrak sütunu seçildi (CHECK kısıtı tablo yeniden
  kurmayı gerektirirdi).
- Davranış değişikliği (T-006 varsayımı gözden geçirildi): `series_group_key`, `parsed_season_assumed` veya `is_extra`
  değişirse elle yapılmamış eşleşme sıfırlanır.
- Tasarım kararı: adı geçerli UTF-8 olmayan ya da U+FEFF ile başlayan dosya/klasörler kütüphaneye alınmaz, yalnız
  `makara.scan` uyarısı yazılır (SQLite UTF-16 bağlamada baştaki BOM'u siliyor). Arayüzde görünmüyorlar; eski
  Latin-1/CP1254 adlı arşivlerde kullanıcı neden eksik olduğunu yalnız logdan görebilir. İleride "taranamayan dosyalar"
  listesi düşünülebilir.
- `TestAppContext` artık klasör eklenince taramıyor (`scanAddedFolders=false`); QML testleri tarama davranışını sınamaz,
  bu entegrasyon testlerinde.
- Açık soru (T-017/T-022): bir filme birden fazla dosya düştüğünde hangisi oynatılır.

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

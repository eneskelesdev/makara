# T-051: Ayrıştırıcı: kalite etiketinden sonraki yılı koru ("Ultra 4K (2019)")

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4 (ilk görev)
- **Story:** US-003, US-004 ("yanlış eşleştirmek yerine sormak")
- **Bağımlılık:** T-011, T-015
- **Kaynak:** T-011 QA tur 3 "kalan bulgu", T-015 review minor 2; Batch 3 G5 kararı 2 (kullanıcı 2026-12-13: klasör
  adındaki yıl korunsun, görev Batch 4'ün başına)

## Hedef
Başlığın içinde kalite etiketi gibi görünen bir sözcük (`4K`, `UHD`, `HDR`, ...) bugün başlığı keser ve etiketten sonra
gelen `(Yıl)`'ı da götürür: `Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv` → Movie "Ultra", **yıl yok**. Yılsız film
TMDB'de aynı adlı tek kayda yanlış bağlanabiliyor. Etiketten sonra gelen parantezli yıl korunsun; böylece eşleştirme yıl
kuralıyla (±0) yapılır ve yanlış film yerine dosya Eşleşmeyenler'e düşer. Var olan kütüphanelerde de düzelsin diye
ayrıştırıcı değiştiğinde dosyalar bir kez yeniden ayrıştırılsın.

## Bugünkü davranış (kod: `src/core/MediaNameParser.cpp`)
- `preClean()` ilk kalite etiketinden (`qualityTag()`, `[48]k` dahil) sonrasını atar; `movie()` yılı yalnız kesilmiş
  metinde arar; `Ad (Yıl)` klasör kuralı da `preClean(dirs.last())` üzerinde çalışır, kesilen klasör adı (`"Ultra "`)
  `movieFolder()`'a uymaz; ardından yılsız film kuralı (dosya adı = klasör adı) iki kesik adı eşit bulur → yılsız Movie.
- Dizi kök klasörünün yılı (`splitNameYear()`) da aynı `preClean()`'i kullanır: `Planet Earth II 4K (2016)/Season 1/...`
  kökünden yıl gelmez.
- `ScanService` boyutu ve `mtime`'ı değişmemiş, `present` satırları **yeniden ayrıştırmaz** (`runScan`, `unchanged`):
  yalnız ayrıştırıcıyı değiştirmek kullanıcının var olan "Ultra" satırını düzeltmez.

## Kabul kriterleri
### Ayrıştırıcı (birim, `tests/unit/tst_media_name_parser.cpp`)
- [ ] Kalite etiketi başlığı kestiğinde, kesilen kısımdaki **ilk parantezli yıl** `(YYYY)` (köşeli `[YYYY]` de;
      `bracketYear()` onu zaten `(YYYY)`'e çevirir) korunur. Etiketten önce bir yıl varsa o kazanır (bugünkü "son yıl"
      kuralı değişmez). Parantezsiz, etiketten sonraki çıplak sayılar yıl sayılmaz.
- [ ] Şu satırlar tablo testinde (`kind`, `title`, `year`):
      | Yol | Beklenen |
      |---|---|
      | `Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv` | Movie, `Ultra`, 2019 |
      | `Ultra 4K (2019).mkv` (kökte) | Movie, `Ultra`, 2019 (bugün Unknown) |
      | `Filmler/Ultra 4K (2019)/ultra.mkv` | Movie, `Ultra`, 2019 (klasör yılı) |
      | `Filmler/Ultra 4K (2019)/Ultra.2160p.HDR.mkv` | Movie, `Ultra`, 2019 |
      | `Filmler/Ultra 4K [2019]/Ultra 4K [2019].mkv` | Movie, `Ultra`, 2019 |
      | `Planet Earth II 4K (2016).mkv` | Movie, `Planet Earth II`, 2016 |
      | `Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv` | Episode, `Planet Earth II`, 2016, S1E1 (kök klasör yılı) |
      | `Inception.2010.1080p.BluRay.x264.mkv` | Movie, `Inception`, 2010 (değişmez) |
      | `Film.2010.1080p.(2019).mkv` | Movie, `Film`, 2010 (etiketten önceki yıl kazanır) |
      | `Filmler/Ultra 4K/Ultra 4K.mkv` | bugünkü davranış korunur (Movie `Ultra`, yılsız; bkz. "Kapsam dışı") |
      | `Film 1080p 2019.mkv` | parantezsiz yıl alınmaz: bugünkü sonuç değişmez |
- [ ] Dizi gruplama anahtarı (`seriesGroupKey`) değişmez (yıl anahtara girmez); T-011'in tüm mevcut tablo testleri ve
      `tst_media_name_parser_qa` değişmeden yeşil. 10.000 yol performans bütçesi (1 sn) korunur (`-L perf`).
- [ ] `src/core/` yalnız Qt Core'a bağlı kalır; yeni regex'ler `static const` (worker thread'den güvenli çağrı).

### Yeniden ayrıştırma (entegrasyon, `tests/integration/tst_scan_service.cpp`)
- [ ] `MediaNameParser.h`'ta ayrıştırıcı sürümü sabiti (`kMediaNameParserVersion`, bu görevle 1) bulunur; ayrıştırma
      sonucunu değiştiren her gelecek değişiklik onu artırır (başlık yorumunda kural yazılı).
- [ ] Şema v3: `0003_parser_version.sql` yalnız `ALTER TABLE library_folders ADD COLUMN parser_version INTEGER NOT NULL
      DEFAULT 0` ekler (tablo yeniden kurulmaz; FK uyarısı geçerli değil), `src/CMakeLists.txt` `FILES` listesine eklenir.
      v2 → v3 göç testi: var olan klasör/dosya/ilerleme satırları korunur, yeni sütun 0.
- [ ] Bir klasörün `parser_version`'ı `kMediaNameParserVersion`'dan küçükse, o klasörün sonraki (Online) taramasında
      **değişmemiş dosyalar da** yeniden ayrıştırılır; tarama tamamlanınca (iptal değil) `parser_version` güncellenir.
      İptal edilen tarama sürümü güncellemez (sonraki taramada yeniden denenir). Sürümü güncel klasörde değişmemiş dosya
      bugünkü gibi atlanır (test: ayrıştırıcı çağrı sayısı ya da `upsertBatch`'e giden satır sayısı).
- [ ] Yeniden ayrıştırmada: ayrıştırma alanları değişen ve `manual_match = 0` olan satır `pending`'e döner (mevcut
      `upsertBatch` kuralı); ayrıştırması aynı kalan satırın eşleşmesi, `added_at`'i ve `playback_state`'i değişmez;
      `manual_match = 1` satıra dokunulmaz; `scanFinished(folderId, addedCount)`'ta `addedCount` yalnız yeni dosyaları sayar.
- [ ] Çevrimdışı / `MissingOnDisk` / `DuplicateUuid` klasör taranmadığı için sürümü eski kalır ve satırlarına dokunulmaz
      (US-021, US-033); disk takılınca yeniden ayrıştırılır.
- [ ] Uçtan uca (sahte TMDB, `tst_match_service` ya da yeni QA testi): "Ultra" adında **tek** filmi (yıl ≠ 2019) olan
      fixture'la v2'de yılsız eşleşmiş `Ultra 4K (2019)` satırı, v3'e geçip yeniden tarandıktan sonra `pending` → yıl 2019
      ile aranır → `unmatched` / `no_result`; rafta yanlış film görünmez (`LibraryQueries::recentlyAdded`).
- [ ] Arşive hiçbir şey yazılmaz (NFR-08; tarama testlerindeki öncesi/sonrası dosya listesi karşılaştırması).

## Teknik notlar
- Öneri: `preClean()`'i kesilen kuyruğu da döndürecek şekilde ayır (ör. `struct Cleaned { QString text; std::optional<int>
  tailYear; }`) ve hem `movie()` (dosya adı + `Ad (Yıl)` klasör kuralı) hem `splitNameYear()` (dizi kök yılı) aynı yardımcıyı
  kullansın. `cleanMediaTitle()`'ın dönüşü (başlık metni) değişmemeli: başlık etiketten önce kesilmeye devam eder ("Ultra").
- Yıl bulunduktan sonra yılsız film kuralına hiç gidilmez; yani `Ultra 4K (2019)` artık yılsız eşleşme riskini taşımaz.
- Klasör yılı ile dosya yılı çelişirse (ikisi de varsa) dosya adındaki yıl kazanır (bugünkü sıra).
- Yeniden ayrıştırma bayrağı worker'a değer olarak geçer (`runScan(..., bool reparseAll)`); DB'yi yalnız ana thread okur
  ve yazar (ADR-010). `parser_version` `last_scan_at` ile aynı noktada (`finishCurrent`) yazılır.
- `FolderRecord`'a `parserVersion` alanı; `FolderRepository`'ye yazma metodu (ya da `setLastScanAt`'in genişletilmesi).
- Eşleşmesi değişen eski film/dizi kayıtları DB'de kalabilir (yetim); raflar dosyası olan kayıtları gösterdiği için
  görünmez. Yetim temizliği bu görevin işi değil (`MetadataRepository::pruneOrphans()` klasör kaldırmada çalışır).
- Elle düzeltme (T-030) bu görevden bağımsızdır; T-030 gelince kullanıcı kalan yanlış eşleşmeleri elle düzeltir.

## Kapsam dışı (bilinen sınır olarak kalır)
- Yılsız ve etiketle kesilen adlar (`Filmler/Ultra 4K/Ultra 4K.mkv` → yılsız Movie `Ultra`): yıl olmadığı için risk
  sürer. QA'nın "kesilmiş adlarda yılsız film kuralını uygulama" önerisi `Inception 1080p/Inception 1080p.mkv` gibi
  geçerli yılsız dosyaları da Eşleşmeyenler'e atacağı için bu görevde yapılmaz (açık soru, orkestratör/kullanıcı).
- "4K"nın başlığın parçası olduğu adlar ("Ultra 4K" diye bir film): başlık yine "Ultra" olur; T-030 ile düzeltilir.

## Muhtemel dosyalar
src/core/MediaNameParser.{h,cpp}, src/data/migrations/0003_parser_version.sql (yeni), src/CMakeLists.txt,
src/data/repositories/FolderRepository.{h,cpp}, src/library/ScanService.cpp, tests/unit/tst_media_name_parser.cpp,
tests/integration/tst_scan_service.cpp, tests/integration/tst_database.cpp (göç testi), tests/fixtures/tmdb/ (tek "Ultra" kaydı)

---
## Developer notları
**Ne yapıldı**
- Ayrıştırıcı (`src/core/MediaNameParser.cpp`): `preClean()` artık `preCleanWithTail()` üzerinden çalışıyor; bu, metinle
  birlikte kalite etiketinin kestiği kuyruktaki **ilk parantezli yılı** (`parenYear()`, `static const`) döndürüyor
  (`struct Cleaned { text, tailYear }`). Kuyruk yalnız etiket başlığı kestiğinde aranır (etiket başta: "1080p.Name (2019)"
  durumunda yıl zaten metinde kalır). Köşeli `[YYYY]` önceden `(YYYY)`'e çevrildiği için kendiliğinden kapsanır.
  - `movie()`: sıra (1) etiketten önceki son yıl (değişmedi), (2) dosya adının kuyruk yılı, (3) klasör `Ad (Yıl)` kuralı,
    (4) klasörün kuyruk yılı ("Ultra 4K (2019)" klasörü), (5) yılsız film kuralı. Yıl bulunursa (5)'e gidilmez.
  - `splitNameYear()` (dizi kök klasörü, `episode()` içindeki dosya öneki): `trailingYear` tutmazsa ve başlık boş değilse
    kuyruk yılı kullanılır. Başlık ve `seriesGroupKey` değişmez; `cleanMediaTitle()` dönüşü aynı.
- `MediaNameParser.h`: `inline constexpr int kMediaNameParserVersion = 1;` ve "sonucu değiştiren her değişiklik artırır"
  kuralı + sürüm geçmişi yorumu; `parseMediaPath()` belgesine yeni kural eklendi.
- Şema v3: `src/data/migrations/0003_parser_version.sql` (yalnız `ALTER TABLE library_folders ADD COLUMN parser_version
  INTEGER NOT NULL DEFAULT 0`), `src/CMakeLists.txt` `FILES` listesine eklendi.
- `FolderRepository`: `FolderRecord::parserVersion`; `markScanned(id)` → `markScanned(id, parserVersion)` (last_scan_at ve
  parser_version tek UPDATE'te).
- `ScanService`: `startNext()` klasör kaydını okuyup `reparseAll = parserVersion < kMediaNameParserVersion` hesaplar ve
  worker'a değer olarak geçer (`runScan(..., bool reparseAll)`); worker değişmemiş dosyaları da ayrıştırır, **elle
  eşleştirilmiş satırlar hariç** (`KnownFile::manualMatch`). `finishCurrent()` `markScanned(folderId,
  kMediaNameParserVersion)` yazar; iptal edilen tarama yazmaz. `addedCount` yine yalnız yeni satırlar (`newCount`).
  Çevrimdışı/MissingOnDisk/DuplicateUuid klasör eskisi gibi taranmaz, sürümü eski kalır.

**Testler**
- `tests/unit/tst_media_name_parser.cpp`: `yearAfterQualityTag` (görevdeki tablonun tüm satırları + "kuyruktaki ilk yıl",
  "dosya yılı klasör yılını yener", "klasörde parantezsiz yıl"), `yearAfterQualityTagKeepsKeyAndTitle`, `parserVersion`.
  T-011 tabloları ve `tst_media_name_parser_qa` değişmeden yeşil; `-L perf` yeşil.
- `tests/integration/tst_database.cpp`: `migratesV2ToV3KeepingData` (gömülü 0001+0002 ile v2, satırlar korunur, sütun 0);
  `kLatestVersion = 3`.
- `tests/integration/tst_scan_service.cpp`: `outdatedParserVersionParsesUnchangedFilesAgain` (yeniden ayrıştırma, pending'e
  dönüş, id/added_at/oynatma korunur, aynı ayrıştırmanın eşleşmesi korunur, manual satırın eski ayrıştırması bile
  korunur, addedCount=1, sürüm güncellenir; sürüm güncelken değişmemiş satır atlanır: elle bozulan `parsed_title` kalır),
  `cancelledScanKeepsTheParserVersion` (fiş çekilince sürüm 0 kalır, çevrimdışıyken dokunulmaz, takılınca yeniden
  ayrıştırılır); `folderThatIsNotOnlineIsLeftAlone` artık `parser_version = 0` ile koşuyor (dump aynı kalır).
  NFR-08 için mevcut `scanningWritesNothingIntoTheArchive` geçerli.
- `tests/integration/tst_match_service.cpp`: `outdatedParseIsRematchedWithTheKeptYear` (uçtan uca, sahte TMDB'de tek
  "Ultra" (2008, id 990001): v2 durumu yılsız eşleştirme ile gerçekten kurulur, rafta yanlış film görünür; sürüm 0 →
  yeniden tarama → `year=2019` ile arama → `unmatched/no_result`, `recentlyAdded` boş).
- Fixture: `tests/fixtures/tmdb/search_movie_ultra.{tr-TR,en-US}.json`, `movie_990001.{tr-TR,en-US}.json`, `routes.json`'a
  4 rota.

**Mevcut testlerde zorunlu uyarlamalar (davranış değil, şema sürümü)**
- `tst_repositories.cpp` (`markScanned` imzası, `parserVersion` doğrulaması), `tst_database_qa.cpp` (`kLatest = 3`,
  `library_folders` sütun listesine `parser_version`, `markScanned(id, 1)`), `tst_scan_service_qa.cpp` v1→güncel göç
  testi: `schemaVersion() == 3` ve `library_folders` satırlarının sonundaki yeni `|0` sütunu kırpılıyor (yorum güncellendi).

**Sapmalar / yorumlar**
- "`manual_match = 1` satıra dokunulmaz": `upsertBatch` kuralı manual satırın eşleşmesini zaten korur ama ayrıştırma
  alanlarını günceller; kabul kriterini tam karşılamak için yeniden ayrıştırmada manual satırlar worker'da hiç
  gönderilmiyor (değişmemişlerse). Diskte değişen manual satır eskisi gibi yazılır (eşleşme korunur).
- Klasörün kuyruk yılı kuralı `Ad (Yıl)` kuralıyla aynı yerde ve aynı koşulda (sezon klasöründe de) çalışır; `Ad (Yıl)`
  kuralı bugün de sezon klasörü ayrımı yapmıyor, tutarlılık için aynı bırakıldı.
- Yeni bağımlılık yok.

**Elle doğrulama**: yok (tümü otomatik).

**Önerilen takip işi**
- `docs/04-architecture.md` şema bölümü hâlâ "şema v2" diyor (satır ~256, ~305, ~400): v3 / `parser_version` eklenmeli
  (mimari senkronu, bu görevin kapsamı dışında bırakıldı).

**Komutlar**: `cmake --build --preset dev` uyarısız; `ctest --preset dev` 97/97 geçti; `tools/lint.sh` temiz.

## QA sonucu
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev` → 98/98 · `ctest --preset dev -L perf` → 4/4 ·
`tools/lint.sh` → temiz

| Kriter | Sonuç | Test |
|---|---|---|
| Kuyruktaki ilk parantezli/köşeli yıl korunur; etiketten önceki yıl kazanır; çıplak sayı yıl değil | PASS | `tst_media_name_parser::yearAfterQualityTag`; QA `tst_parser_folder_year_qa::qaYearAroundTheTag` (önce+sonra yıl dosyada ve klasörde, iki kuyruk yılı klasörde, iki etiket arası, `[Group] (2019)`, `[Group 2019]`, 1899/2100, `Ultra.4K.2019`, dosyada çıplak yıl + klasör kuyruk yılı, etiket başta, yalnız etiket+yıl) |
| Tablo satırları (11 satır) | PASS | `tst_media_name_parser::yearAfterQualityTag` (tümü mevcut) |
| `seriesGroupKey` değişmez; T-011 tabloları ve `tst_media_name_parser_qa` değişmeden yeşil; 10.000 yol < 1 sn | PASS | `yearAfterQualityTagKeepsKeyAndTitle`; QA `qaGroupKeyIgnoresTheKeptYear`; `tst_media_name_parser_qa` dosyası değişmedi ve yeşil; `-L perf` 4/4 |
| `src/core` yalnız Qt Core; regex'ler `static const`, thread güvenli | PASS | `makara_core` yalnız `Qt6::Core`'a bağlı; `parenYear()` `static const`; QA `qaReentrantAcrossThreads` (4 thread × 2000) |
| `kMediaNameParserVersion = 1` + başlık kuralı | PASS | `tst_media_name_parser::parserVersion`; `MediaNameParser.h` yorumu okundu |
| Şema v3: yalnız `ALTER TABLE ... ADD COLUMN`, `FILES`'ta; v2→v3 göçü veriyi korur | PASS | `tst_database::migratesV2ToV3KeepingData`; `tst_scan_service_qa::v1DatabaseWithDataUpgradesWithoutLoss` (v1→v3) |
| Eski sürümde değişmemiş dosyalar yeniden ayrıştırılır; tamamlanınca sürüm yazılır; iptal yazmaz; güncel sürümde atlanır | PASS | `tst_scan_service::outdatedParserVersionParsesUnchangedFilesAgain`, `cancelledScanKeepsTheParserVersion`; QA `qaReparseTouchesOnlyChangedAutomaticRows` (güncel sürümde bayat alan yenilenmez), `qaOnlyTheOutdatedFolderIsParsedAgain` (sürüm klasör bazında), `qaMissingFolderAndShutdownKeepTheOldVersion` (tarama ortasında kapatma sürümü yazmaz) |
| Değişen ayrıştırma `pending`; aynı ayrıştırma eşleşmesini/`added_at`/oynatmayı korur; `manual_match = 1` satıra dokunulmaz; `addedCount` yalnız yeni | PASS | dev testleri + QA `qaReparseTouchesOnlyChangedAutomaticRows` (`no_result`/`ambiguous` durumları korunur, yeni ayrıştırması farklı olacak elle eşleşmiş satır sütun sütun aynı, iki oynatma satırı korunur, `addedCount = 0`) |
| Çevrimdışı / MissingOnDisk / DuplicateUuid: sürüm eski kalır, satırlara dokunulmaz; geri gelince yeniden ayrıştırılır | PASS | `tst_scan_service::folderThatIsNotOnlineIsLeftAlone` (3 durum, `parser_version = 0` ile dump eşit), `cancelledScanKeepsTheParserVersion` (çevrimdışı → takılınca); QA `qaMissingFolderAndShutdownKeepTheOldVersion` (MissingOnDisk → klasör geri gelince) |
| Uçtan uca: v2'de yanlış eşleşmiş "Ultra" → yeniden tarama → `year=2019` ile arama → `unmatched/no_result`, rafta yok | PASS | `tst_match_service::outdatedParseIsRematchedWithTheKeptYear` |
| Arşive yazılmaz (NFR-08) | PASS | `scanningWritesNothingIntoTheArchive`, `readOnlyArchiveIsScannedAndUntouched`; QA `qaReparseTouchesOnlyChangedAutomaticRows` (yeniden ayrıştıran taramada ad/boyut/mtime/ctime anlık görüntüsü aynı) |

**Ek doğrulama (fark testi):** HEAD ile çalışma ağacındaki ayrıştırıcı ayrı ayrı derlenip ~19.900 yol (test
dosyalarındaki tüm yol literal'leri + başlık × etiket × yıl biçimi × düzen kombinasyonları) üzerinde karşılaştırıldı.
Farkların tümü parantezli/köşeli bir yıl içeren yollarda; `seriesGroupKey` ve `isExtra` hiçbir yolda değişmedi; eski
sonucu yılı olan hiçbir yolun yılı değişmedi; tür değişimleri yalnız Unknown → Movie. Başlık farkı yalnız
`Filmler/<Ad> 1080p (Yıl)/<küçük harfli ad>.mkv` gibi yollarda: artık mevcut `Ad (Yıl)` klasör kuralıyla aynı biçimde
klasör adından geliyor (tutarlı).

**Sapma değerlendirmesi (manual satırlar atlanıyor):** Kriter "`manual_match = 1` satıra dokunulmaz" diyor; değişmemiş
manual satırın hiç gönderilmemesi bunu harfiyen karşılıyor (QA testi satırı sütun sütun doğruladı). Bedeli: manual
satırın `parsed_*` alanları eski ayrıştırıcının çıktısı olarak kalır; eşleşme elle yapıldığı için bu alanlar
gösterimde/eşleştirmede kullanılmıyorsa etkisi yok. Diskte değişen manual satır eskisi gibi yeniden yazılır (eşleşme
korunur). Kabul edilebilir.

**Notlar (hata değil):**
- Klasör kuyruk yılı kuralı `Ad (Yıl)` kuralı gibi klasördeki her dosyaya uygulanıyor (`Filmler/Ultra 4K (2019)/x.mkv` →
  Movie "Ultra" 2019); mevcut kuralla tutarlı.
- Dizi bölümlerine de yıl geliyor (`Show 4K (2016) - S01E01.mkv` → yıl 2016); grup anahtarı aynı, bölüm satırları bir
  kez `pending`'e dönüp yıl ile yeniden eşleştirilir (amaçlanan).
- `parser_version` mevcut sürümden büyükse (sürüm geri alma) tarama onu 1'e indirir; kapsam dışı, bilgi için.
- `docs/04-architecture.md` hâlâ şema v2 diyor (developer'ın takip önerisi).

**Eklenen QA testleri:** `tests/unit/tst_parser_folder_year_qa.cpp` (yeni, `tests/CMakeLists.txt`'e kayıtlı, 25 vaka);
`tests/integration/tst_scan_service_qa.cpp` içinde 3 yeni slot (`qaReparseTouchesOnlyChangedAutomaticRows`,
`qaOnlyTheOutdatedFolderIsParsedAgain`, `qaMissingFolderAndShutdownKeepTheOldVersion`).

**Bulunan hatalar:** yok.

## Review sonucu
**Sonuç:** APPROVE
**Doğrulama:** `cmake --build --preset dev` (iş yok, uyarısız) · `ctest --preset dev` 98/98 · `tools/lint.sh` temiz.

**İncelenen noktalar (sorun yok):**
- Göç v3: yalnız `ALTER TABLE ... ADD COLUMN ... NOT NULL DEFAULT 0`, `FILES`'ta; v2→v3 ve v1→v3 testleri veriyi koruyor.
- `parser_version` yalnız `finishCurrent()`'te (`last_scan_at` ile tek UPDATE) yazılıyor; iptal yolu (`onWorkerFinished`
  → `cancelled`) ve Online olmayan klasör (`startNext` erken `continue`) yazmıyor. Yarıda yazılan batch'ler idempotent,
  sonraki tarama hepsini yeniden ayrıştırır.
- Worker: `reparseAll` değer olarak geçiyor, DB yalnız ana thread'de; `row == cend` iken `!unchanged` kısa devre yaptığı
  için `row->manualMatch` geçersiz iteratörden okunmuyor.
- Elle eşleşmiş satırları atlama sapması: kriterin "dokunulmaz" ifadesini harfiyen karşılıyor; `upsertBatch`'in
  `manual_match = 0` koşullu CASE'iyle birlikte güvenli. Kabul.
- Regex: `parenYear()` `static const`, yalnız etiket bulunup önünde metin varken ve `capturedEnd()`'den başlayarak
  çalışıyor; `-L perf` yeşil.
- Sürüm düşürme (QA notu): sorun değil, hatta doğru davranış. Daha eski ayrıştırıcının taraması değişen dosyaları eski
  kurallarla yazar; sürümü düşürmek yeniden yükseltmede tam yeniden ayrıştırmayı garanti eder (bedeli yalnızca bir kez
  fazladan ayrıştırma). T-051 öncesi derlemeler v3 veritabanını zaten "schema newer" ile reddediyor.
- `kMediaNameParserVersion` başlık yorumu kuralı (ne zaman artırılır, neyi tetikler, sürüm geçmişi) açık.
- Arşive yazma yok (NFR-08); gizli bilgi/ağ yüzeyi değişmedi; yeni bağımlılık yok.

**Bulgular:**
- [minor] src/library/ScanService.cpp:91: yeniden ayrıştırmada atlanan `manual_match = 1` satırların `parsed_*` alanları
  eski ayrıştırıcının çıktısı olarak kalıyor, ama klasör `parser_version` güncelleniyor. İleride elle eşleşme geri
  alınırsa (`MediaFileRepository.cpp:229` `manual_match = ?` yazabiliyor; T-030 "eşleşmeyi sıfırla" gibi) satır dosya
  değişene kadar hiç yeniden ayrıştırılmaz ve bayat başlık/yılla eşleştirilir. → Bugün etkisi yok; T-030'da
  `manual_match` 0'a çekilirken satırı yeniden ayrıştırma (ya da klasörün `parser_version`'ını sıfırlama) kuralı
  görev dosyasına not edilsin.
- [minor] docs/04-architecture.md (~256, ~305, ~400): hâlâ "şema v2"; `parser_version` sütunu ve yeniden ayrıştırma
  kuralı yok. → Batch sonu mimari senkronunda eklensin (developer takip önerisi).
- [nit] src/data/repositories/FolderRepository.cpp:187: `markScanned` `updateOne`'ın prepare/exec/numRowsAffected
  kalıbını tekrar ediyor. → `updateOne` çok değerli bağlamaya genişletilebilir; geri göndermeye değmez.

**Kullanıcının dikkatine:**
- Şema v3 (yeni sütun `library_folders.parser_version`); ilk açılışta her Online klasör bir kez tümüyle yeniden
  ayrıştırılır, ayrıştırması değişen otomatik satırlar `pending`'e dönüp yeniden eşleştirilir (TMDB istekleri artabilir).
- Tasarım sapması: elle eşleşmiş satırlar yeniden ayrıştırmada hiç yazılmıyor (ayrıştırma alanları eski kalır);
  T-030 için yukarıdaki minor not.
- Bilinen sınır sürüyor: etiketle kesilen yılsız adlar (`Ultra 4K/Ultra 4K.mkv`) hâlâ yılsız Movie (kapsam dışı, açık soru).

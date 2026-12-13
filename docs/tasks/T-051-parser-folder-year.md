# T-051: Ayrıştırıcı: kalite etiketinden sonraki yılı koru ("Ultra 4K (2019)")

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

# T-017: LibraryQueries + ızgara/raf/bölüm modelleri + performans testleri

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-005, US-006, US-008, NFR-03, NFR-04
- **Bağımlılık:** T-015

## Hedef
Göz atma ekranlarının ihtiyaç duyduğu tüm sorguları (`LibraryQueries`) ve QML'e açılan liste modellerini yaz;
2.000/5.000 öğelik kütüphanede performans hedeflerini otomatik ölç.

## Kabul kriterleri
- [ ] `GridModel` (mode: movies | series | genre(id) | search(q) — genre/search T-040/T-041'de doldurulur) rolleri: `itemId, kind, title, year, posterUrl, watched, progress (0-1), available (klasör Online mı), matchPending`; dizilerde her dizi tek satır (bölümler ayrı değil).
- [ ] Sıralama: varsayılan başlığa göre alfabetik (Türkçe yerel karşılaştırma, `QCollator` arayüz diline göre), "Son eklenen" (en yeni dosya `added_at`), "Yıl" (yeniden eskiye, eşitlikte başlık); test her üçünü fixture DB ile doğrular.
- [ ] `unmatched` dosyalar ızgara ve raflarda yer almaz; `presence='missing'` öğeler de yer almaz (US-030 ile tutarlı).
- [ ] `SeriesDetailModel`: dizi bilgisi, diskte bulunan sezonlar listesi (Sezon 0 "Özel bölümler" olarak en sonda), `EpisodeListModel(season)` rolleri: `fileId, season, episode, title, runtimeMin, stillUrl, overview, watched, progress, available, isNext`; diskte olmayan bölümler listede yok.
- [ ] `MovieDetailModel`: başlık, yıl, süre, türler, puan, özet, poster/arka plan, dosya adı, çözünürlük (varsa, dosyadan okunmadıysa boş), disk adı, durum, kayıtlı konum, izlendi.
- [ ] Klasör durumu değiştiğinde (`Folders.statusChanged`) `available` rolü ilgili satırlarda `dataChanged` ile güncellenir (test).
- [ ] Performans (`perf`, `LibraryFixtureBuilder` ile 2.000 öğe / 300 dizi / 5.000 dosya): film ızgarası modelinin ilk doldurulması ≤1 sn (hedef ≤200 ms), ana sayfa raf modellerinin tamamı ≤2 sn (hedef ≤300 ms), sıralama değişimi ≤300 ms.
- [ ] Gerekli indeksler eksikse eklenir (yeni göç dosyası `0002_*.sql`, göç testi geçer).

## Teknik notlar
- ADR-003, ADR-010. Sorgular `LibraryQueries`'de (SQL tek yerde); modeller sorgu sonuçlarını önbelleğe alır, `beginResetModel` yalnızca sıralama/mod değişince.
- Görsel URL'si: `file://` + `AppPaths::images()` + dosya adı; yoksa boş (QML yer tutucu gösterir).
- `isNext` hesaplaması (sıradaki bölüm) T-028'de `ContinueWatching` ile kesinleşir; bu görevde rol mevcut ama `false` dönebilir.

## Muhtemel dosyalar
- `src/library/LibraryQueries.{h,cpp}`
- `src/ui/GridModel.{h,cpp}`
- `src/ui/SeriesDetailModel.{h,cpp}`
- `src/ui/EpisodeListModel.{h,cpp}`
- `src/ui/MovieDetailModel.{h,cpp}`
- `src/data/migrations/0002_browse_indexes.sql`
- `tests/integration/tst_library_queries.cpp`
- `tests/integration/tst_library_perf.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-012) Bir filme birden fazla dosya düşebilir (ör. `Inception (2010)/Trailer.mkv`). Hangisinin oynatılacağı açık soru: "en son eklenen" yerine "en büyük dosya" önerildi (T-022 ile birlikte karar ver).
- (T-015 review) Görsel kolonları `images/`'a göreli yol tutar ("posters/abc.jpg"); `ImageCache::absolutePath()` / `imagesDir` ile çöz. Boş değer → yer tutucu. Bekleyen (`pending`) öğe `parsedTitle` + yer tutucu posterle gösterilir (T-015 AC 6'nın UI kısmı).
- (T-016 review, minor) `src/library/LibraryQueries.cpp:28-40`: eşleşmiş bir öğeye yeni dosya eklenince o dosya eşleşene kadar geçici ikinci bir "bekleyen" poster çıkabiliyor. Aynı başlık+yıl (film) ya da `series_group_key` (dizi) ile eşleşmiş dosyası olan bekleyen dosyaları o öğenin grubuna kat; regresyon testi ekle.
- (T-016 review) Raf kimliği değişince model reset ediliyor ve odak kaybolabiliyor; satır ekleme/taşıma (`beginInsertRows`/`beginMoveRows`) ile güncellemeyi düşün.

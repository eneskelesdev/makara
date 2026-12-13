# T-017: LibraryQueries + ızgara/raf/bölüm modelleri + performans testleri

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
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

**Ne yapıldı**
- `LibraryQueries` genişletildi: `gridItems(kind)`, `movieDetail(id)`, `seriesDetail(id)`, `episodes(seriesId, season)`;
  yeni değer tipleri `GridItem`, `MovieDetail`, `SeasonInfo`, `SeriesDetail`, `EpisodeRow`. Öğe sorgusu tek CTE'de
  (`kItemsCte`): öğe başına klasör listesi (`GROUP_CONCAT(DISTINCT folder_id)`), izlendi/ilerleme toplamları
  (`playback_state` LEFT JOIN). `recentlyAdded`/`shelfItemCount` aynı CTE'yi kullanır.
- T-016 review notu (aktarılan): bekleyen bir dosya, aynı `parsed_title`+`parsed_year`'lı (film) ya da aynı
  `series_group_key`'li (bölüm) eşleşmiş bir dosyanın film/dizisine katılır; rafta ve ızgarada ikinci "bekleyen" poster
  çıkmaz (regresyon testi `pendingFileOfMatchedItemJoinsIt`). Aynı başlık farklı yıl ayrı kalır.
- Yeni göç `0004_browse_indexes.sql` (şema v4): `idx_files_parsed_movie(parsed_title, parsed_year)`,
  `idx_files_series_group(series_group_key)`; yukarıdaki bekleyen dosya aramaları için (sorgu planı testte doğrulanır).
- `src/ui/GridModel`: `mode` (Movies | Series | Genre | Search; Genre/Search T-040/T-041'e kadar boş, `genreId` /
  `searchText` özellikleri hazır), `sort` (ByTitle | ByRecent | ByYear), `count`, `loaded`, `reload()`. Roller AC 1'deki
  gibi. Başlık sıralaması `QCollator` (arayüz dili `LanguageManager::current()->locale()`, değişimi izlenir; büyük/küçük
  harf duyarsız, sayılar değerce: "Rocky 2" < "Rocky 10"); eşitlikte yıl. "Yıl": yeniden eskiye, eşitlikte başlık, yılı
  bilinmeyenler sonda. "Son eklenen": en yeni dosyanın `added_at`'i, eşitlikte en yeni dosya id.
  Satırlar önbellekte; `reload()` satırları yerinde günceller (`dataChanged` / `rowsInserted` / `rowsRemoved` /
  `rowsMoved`; odak ve kaydırma korunur), satırların yarısından fazlası değişirse reset. Reset yalnızca mod/sıralama
  (ve başlık/yıl sıralamasında dil) değişince. `available` her `data()` çağrısında klasör durumundan hesaplanır;
  `FolderService::statusChanged` → etkilenen bitişik satır aralıkları için `dataChanged(…, {AvailableRole})`.
- `EpisodeListModel`: AC 4 rolleri; yalnızca diskteki (matched, present, extra olmayan) bölüm dosyaları, bölüm no sonra
  dosya id sırasıyla. `isNext` şimdilik `setNextFileId()` ile verilen dosya (varsayılan yok; T-021/T-028 bağlar).
  `statusChanged` → ilgili satırlarda `dataChanged({AvailableRole})`. Aynı sezon aynı dosyalarla yeniden yüklenince
  yalnızca `dataChanged`, değilse reset.
- `SeriesDetailModel` (QObject): başlık, özgün başlık, yıl aralığı, türler (TMDB sırası), özet, poster/arka plan URL'si,
  `seasons` (`[{season, episodeCount, watchedCount, specials}]`, Sezon 0 en sonda, `specials: true`; etiketi QML
  `qsTrId("specials")` ile yazar), `episodeCount`/`watchedCount` (US-017 "N/M"), `available`, `selectedSeason`
  (yüklemede diskteki ilk normal sezon; yalnızca özel bölüm varsa 0; diskte olmayan sezon seçilemez; `reload()` seçimi
  korur), `episodes` (EpisodeListModel).
- `MovieDetailModel` (QObject): başlık, özgün başlık, yıl, süre, türler, puan (0 = yok), özet, poster/arka plan URL'si,
  oynatılacak dosya (`firstPlayable` kuralı: en büyük mevcut dosya) → `fileId`, `fileName`, `resolution` (şimdilik hep
  boş), `diskName`, `folderStatus` ("online"/"offline"/"missingOnDisk"/"duplicateUuid", dosya yoksa ""), `available`,
  `savedPosition`/`duration` (sn, 0 = yok), `watched` (filmin mevcut dosyalarından biri izlenmiş).
  `statusChanged` → `availabilityChanged`.
- `src/ui/LibraryPresentation`: ortak küçük kurallar (görsel `file://` URL'si, klasör durumu, "en az bir klasör Online",
  durum adı).
- QML kaydı (`qml/registration/UiRegistration.h`): dört model `QML_UNCREATABLE` olarak (tipler/enum'lar QML'de bilinsin;
  onları sağlayan view-model'ler T-019–T-021'de).

**İzlendi/ilerleme tanımları (karar)**
- Film: dosyalarından biri izlenmişse `watched`; `progress` = izlenmemiş dosyalarının en ileri kayıtlı konumu / süre.
- Dizi: diskteki tüm bölüm dosyaları izlenmişse `watched` (US-017); değilse `progress` = izlenen bölüm dosyası oranı.
- `watched` iken `progress` 0.

**Testler**
- `tests/integration/tst_library_queries.cpp` (15 test, `integration`): roller, unmatched/missing/extra dışlama, dizi tek
  satır, üç sıralama (TR/EN collation dahil), izlendi/ilerleme, yerinde reload (dataChanged/insert/move/remove, reset
  yok; mod değişimi reset), Genre/Search boş, `available` + `dataChanged` (ızgara, bölüm, film detay; disk çıkar/tak),
  dizi detay (sezonlar, özel bölümler sonda, diskte olmayan bölüm yok, roller, `isNext`), yalnızca özel bölümlü dizi,
  film detay alanları, bekleyen dosyanın eşleşmiş öğeye katılması, v4 indeks kullanımı. `QAbstractItemModelTester` ile.
- `tests/integration/tst_library_perf.cpp` (`perf`; 1.700 film + 300 dizi / 5.000 dosya + izleme durumları + eşleşmiş
  öğelere katılan bekleyen dosyalar). Bu makinede (ısınmış): film ızgarası ilk doldurma ~19 ms (≤1 sn, hedef ≤200 ms),
  dizi ızgarası ~7 ms, ana sayfa rafları (HomeViewModel kurulumu: "Son eklenenler" + sayım) ~19 ms (≤2 sn, hedef
  ≤300 ms), sıralama değişimi en yavaş ~9 ms (≤300 ms).
- `tst_database`: `kLatestVersion` 4, beklenen indeks listesine iki yeni indeks, yeni `migratesV3ToV4KeepingData`.
  `tst_database_qa` (`kLatest` 4) ve `tst_scan_service_qa` (v1 → güncel sürüm 4) yalnızca sürüm sabitleri güncellendi.

**Değişen dosyalar**
- Yeni: `src/data/migrations/0004_browse_indexes.sql`, `src/ui/GridModel.{h,cpp}`, `src/ui/EpisodeListModel.{h,cpp}`,
  `src/ui/SeriesDetailModel.{h,cpp}`, `src/ui/MovieDetailModel.{h,cpp}`, `src/ui/LibraryPresentation.{h,cpp}`,
  `tests/integration/tst_library_queries.cpp`, `tests/integration/tst_library_perf.cpp`.
- Değişen: `src/library/LibraryQueries.{h,cpp}`, `src/CMakeLists.txt`, `qml/registration/UiRegistration.h`,
  `tests/CMakeLists.txt`, `tests/integration/tst_database.cpp`, `tests/integration/tst_database_qa.cpp`,
  `tests/integration/tst_scan_service_qa.cpp`.

**Sapmalar**
- Göç adı `0002_*` yerine `0004_browse_indexes.sql` (şema v3'tü; orkestratör notu).
- Görev "ızgara/raf modelleri" diyor; bu görevde yeni raf modeli yok (yalnızca mevcut "Son eklenenler" rafı;
  "İzlemeye devam et" T-028, tür rafları T-040). Perf testi "ana sayfa raflarının tamamı"nı bugünkü HomeViewModel
  dolumu olarak ölçer.
- Genre/Search modları rol/özellik olarak var ama boş liste döner (T-040/T-041).
- `resolution` hep boş (şemada çözünürlük sütunu yok; dosyadan okuma ayrı iş).
- Dizi için puan yok (şemada `series.rating` yok).
- Yeni bağımlılık yok.

**Önerilen takip işleri**
- (T-016 review notu, kısmen) `RecentShelfModel` hâlâ kimlik sırası değişince reset ediyor; `GridModel::updateTo`
  benzeri yerinde güncelleme (insert/move/remove) oraya da taşınabilir (T-018 raf odağı ile birlikte).
- `docs/04-architecture.md` senkronu: şema v4 (`0004_browse_indexes.sql`), `LibraryQueries` yeni metotları,
  `src/ui/` yeni modeller + `LibraryPresentation`, bekleyen dosyanın eşleşmiş öğeye katılma kuralı.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev` → 101/101 · `ctest --preset dev -L perf` → 5/5 ·
`tools/lint.sh` → temiz · `./build/dev/tests/tst_library_queries_qa` → 16/16 (yeni QA dosyası; geliştiricinin
`tst_library_queries` 15/15)

| Kriter | Sonuç | Test |
|---|---|---|
| AC1 GridModel modları/rolleri, dizi tek satır | PASS | `tst_library_queries`: movieGridRowsAndRoles, seriesGridOneRowPerSeries, genreAndSearchModesAreEmptyForNow |
| AC2 Sıralama (TR collation, Son eklenen, Yıl) | PASS | `tst_library_queries`: sorts*; QA: turkishCollationFullAlphabet (C/Ç, G/Ğ, ı/I/i/İ, O/Ö, S/Ş, U/Ü, büyük/küçük birlikte), collationFollowsLanguageManager (LanguageManager tr→en→tr ile reset; ByRecent'te dil değişimi reset etmez), yearAndRecentSortsForSeries |
| AC3 unmatched / missing / extra dışlanır | PASS | QA: excludedFilesAcrossGridsAndShelf (film/dizi ızgarası + "Son eklenenler" + sayım; tüm bölümleri missing dizi kaybolur, bekleyen+missing görünmez) |
| AC4 Dizi detay, Sezon 0 sonda, diskte olmayan bölüm yok | PASS | `tst_library_queries`: seriesDetailSeasonsAndEpisodes, seriesWithOnlySpecials; QA: specialsLastAfterDoubleDigitSeasons (1,2,10,0), episodeListOnlyFilesOnDisk (TMDB-only, missing, extra, bekleyen yok; çevrimdışı satır kalır, `available=false`) |
| AC5 MovieDetailModel alanları | PASS (sapma kabul) | `tst_library_queries`: movieDetailFields; QA: movieDetailWithoutPlayableFile. `resolution` hep boş: kriter "dosyadan okunmadıysa boş" diyor, uyumlu |
| AC6 Klasör durumu → `available` dataChanged | PASS | `tst_library_queries`: availableFollowsFolderStatus; QA: availableDataChangedPerRun (bitişik olmayan iki aralık = iki sinyal, yalnızca AvailableRole, reset yok, dizi detayı availabilityChanged) |
| AC7 Performans | PASS | `tst_library_perf`: film ızgarası 20 ms, dizi 8 ms, ana sayfa rafları 20 ms, sıralama 10 ms. Raf modelleri yalnızca bugünkü HomeViewModel; "İzlemeye devam et"/tür rafları T-028/T-040'ta ölçülmeli |
| AC8 İndeks göçü + göç testi | PASS (sapma kabul: ad 0004) | `tst_database`: migratesV3ToV4KeepingData, indeks listesi; QA: shippedMigrationsReachV4 (v1/v2/v3 → v4, veri korunur, göç sonrası bekleyen dosya eşleşmiş filme katılır) |
| Bekleyen dosya katılma kuralı (T-016 notu) | PASS | `tst_library_queries`: pendingFileOfMatchedItemJoinsIt; QA: pendingJoinRuleBoundaries (aynı başlık+yıl katılır; farklı yıl, yılsız, farklı group key ayrı kalır) |
| Yerinde güncelleme, odak/kaydırma | PASS | `tst_library_queries`: reloadUpdatesRowsInPlace; QA: reloadKeepsPersistentIndexes (QPersistentModelIndex ekleme/silme/veri değişiminde satırını izler, reset yok), randomizedReloadsMatchFreshModel (60 tur rastgele düzenleme + sıralama, QAbstractItemModelTester, taze modelle birebir) |

**Bulunan hatalar:** Yok.

**Notlar (hata değil, review/takip için):**
- Dizi ızgarasındaki `watched`/`progress` eşleşmiş diziye katılmış bekleyen bölüm dosyalarını da sayar; dizi detayındaki
  `episodeCount`/`watchedCount` (N/M) yalnızca eşleşmiş bölümleri sayar. Bekleme süresince ikisi farklı oranlar gösterebilir.
- `EpisodeListModel.load()` aynı sezonda dosya kümesi değişince reset eder (bölüm listesinde kaydırma kaybolabilir);
  GridModel'deki yerinde güncelleme burada yok.
- Dizide puan yok (şemada sütun yok); US-008 dizide puan istemiyor, uyumlu.

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->
**Sonuç:** APPROVE
**Doğrulama:** `cmake --build --preset dev` (iş yok, uyarısız) · `ctest --preset dev -R "library|database|scan"` 11/11 ·
`tools/lint.sh` temiz. SQL'in tamamı `LibraryQueries`'de, tüm değerler bağlanmış (`?`; enjeksiyon yüzeyi yok), modeller
ana thread'de, QML kaydı `QML_FOREIGN` + `QML_UNCREATABLE` deseninde, QML'de iş kuralı yok.

**Bulgular:**
- [minor] `src/library/LibraryQueries.cpp:43-49` (`kItemsCte` katılma alt sorguları): bekleyen dosyanın bağlandığı
  "çapa" eşleşmiş dosya için `presence`/`is_extra` filtresi yok. T-042 dosyaları `missing` işaretlemeye başlayınca
  (taşınmış/yeniden adlandırılmış dosya + TMDB yokken) film/dizi, ızgarada yalnızca bekleyen dosyayla görünür; ama
  `firstPlayable` (`kMovieFileSql`/`kSeriesFileSql`) ve `movieDetail`/`seriesDetail` yalnızca `matched` dosyalara baktığı
  için "Oynat" bir şey bulamaz, detayda dosya/sezon yoktur. Bugün `setPresence` çağrılmadığından erişilemez. → Ya çapaya
  `AND o.presence = 'present' AND o.is_extra = 0` ekle ya da oynatılabilir dosya/detay sorgularını katılan bekleyen
  dosyaları da kapsayacak şekilde genişlet; T-042'de en geç karar verilmeli.
- [minor] `src/ui/GridModel.cpp:285-330` (`updateTo`): reset eşiği yalnızca ekleme/silme sayar, taşımaları saymaz;
  hemen her başlığın değiştiği bir yeniden yükleme (T-031 meta veri dili değişimi) ~2.000 ayrı `beginMoveRows` üretir
  (QML'de her biri delegate hareketi). Ayrıca `keys.indexOf` doğrusal → en kötü O(n²) (2.000 satırda kabul edilebilir).
  → Eşiğe taşınan satırları da kat (ya da "sıra değişen satır > %50 ise reset"); konumu `QHash<QString,int>` ile tut.
  T-031'de ya da `RecentShelfModel`'e taşınırken (T-018) ele alınabilir.
- [minor] QA notu 1, `LibraryQueries.cpp` `MAKARA_ITEM_AGGREGATES` ↔ `kSeasonsSql`: dizi ızgarasının `watched`/`progress`'i
  katılan bekleyen bölümleri sayıyor, dizi detayındaki N/M saymıyor (filmde de `watched` benzer). Pencere kısa (eşleşene
  kadar) ve görünür etki küçük. → T-021'e not: tek tanım seç (öneri: ızgara toplamlarında yalnızca
  `match_state = 'matched'` dosyalar, böylece US-017 "N/M" ile birebir); bu görevde düzeltme şart değil.
- [minor] QA notu 2, `src/ui/EpisodeListModel.cpp:72-104`: aynı sezonda dosya kümesi değişince reset (kaydırma/odak
  kaybı). Detay sayfası açıkken yeni bölüm eşleşmesi gibi seyrek bir durum; sayfa henüz yok. → T-021'e not:
  GridModel'deki yerinde güncellemeyi ortak bir yardımcıya çıkarıp burada ve `RecentShelfModel`'de (T-018) kullan.
- [minor] `src/ui/MovieDetailModel.cpp:134-139` ↔ `GridModel` `AvailableRole`: ızgara "herhangi bir klasör Online" der,
  detay yalnızca en büyük dosyanın klasörüne bakar. Film iki diskte, büyük kopya çevrimdışıyken ızgara "erişilebilir",
  detay "çevrimdışı" gösterir ve Oynat çevrimdışı dosyayı seçer. → T-020/T-022'de (T-012'den açık "hangi dosya" sorusu)
  `firstPlayable`'ı Online klasörleri öne alacak şekilde netleştir.
- [nit] `tests/integration/tst_library_queries.cpp:706-709`: indeks testi CTE'deki gerçek ilişkili alt sorguyu değil,
  basitleştirilmiş bir sorguyu `EXPLAIN` ediyor. → İsteğe bağlı: `kGridSql` planında indeks adlarını ara.
- [nit] `src/ui/GridModel.cpp:120-125`: `setMode` sorgu hatasında boş liste ile `loaded = true` olur (`reload()` hatada
  `loaded`'ı değiştirmez); tutarsız ama zararsız.
- [nit] `src/ui/GridModel.cpp:88`: `KindRole` için `RecentShelfModel::kindName` kullanımı; `LibraryPresentation`'a taşınabilir.

**QA notlarının değerlendirmesi:** İkisi de bu görevi bloklamaz; ikisi de ilgili UI'nin geldiği T-021'de (EpisodeListModel
yerinde güncelleme ayrıca T-018 raf işiyle ortak yardımcı) çözülmeli. Görev dosyası "Önerilen takip işleri"ne eklenmesi yeterli.

**Kullanıcının dikkatine:**
- Şema v4 (`0004_browse_indexes.sql`, yalnızca iki indeks; görev metnindeki `0002_*` adından sapma, gerekçeli).
- Yeni bağımlılık yok. `docs/04-architecture.md` senkronu gerekiyor (şema v4, yeni `LibraryQueries` metotları, `src/ui/`
  modelleri, bekleyen dosyanın eşleşmiş öğeye katılma kuralı).
- Ürün kararı (Developer notu): film `watched` = dosyalarından biri izlenmiş; dizi `watched` = diskteki tüm bölümler
  izlenmiş, değilse `progress` = izlenen bölüm oranı. Dizide puan yok, `resolution` hep boş (şemada sütun yok).
- Teknik borç: yukarıdaki minor'lar T-018/T-020/T-021/T-031/T-042'ye aktarılmalı.

## Önceki görevlerden aktarılan notlar

- (T-012) Bir filme birden fazla dosya düşebilir (ör. `Inception (2010)/Trailer.mkv`). Hangisinin oynatılacağı açık soru: "en son eklenen" yerine "en büyük dosya" önerildi (T-022 ile birlikte karar ver).
- (T-015 review) Görsel kolonları `images/`'a göreli yol tutar ("posters/abc.jpg"); `ImageCache::absolutePath()` / `imagesDir` ile çöz. Boş değer → yer tutucu. Bekleyen (`pending`) öğe `parsedTitle` + yer tutucu posterle gösterilir (T-015 AC 6'nın UI kısmı).
- (T-016 review, minor) `src/library/LibraryQueries.cpp:28-40`: eşleşmiş bir öğeye yeni dosya eklenince o dosya eşleşene kadar geçici ikinci bir "bekleyen" poster çıkabiliyor. Aynı başlık+yıl (film) ya da `series_group_key` (dizi) ile eşleşmiş dosyası olan bekleyen dosyaları o öğenin grubuna kat; regresyon testi ekle.
- (T-016 review) Raf kimliği değişince model reset ediliyor ve odak kaybolabiliyor; satır ekleme/taşıma (`beginInsertRows`/`beginMoveRows`) ile güncellemeyi düşün.

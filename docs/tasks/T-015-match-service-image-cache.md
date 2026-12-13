# T-015: MatchService: TmdbMatcher, metadata kaydı, ImageCache, bekleyenleri yeniden deneme

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-004
- **Bağımlılık:** T-012, T-013, T-014

## Hedef
Ayrıştırılmış öğeleri TMDB'de eşleştirip metadata ve görselleri yerel önbelleğe yazan servisi yaz. Belirsizlikte
yanlış eşleştirmek yerine Eşleşmeyenler'e düşür; ağ/anahtar yokken öğeyi "eşleşmeyi bekliyor" bırak ve sonra yeniden dene.

## Kabul kriterleri
- [ ] `TmdbMatcher` (saf, `src/core/`) aday seçimi birim testlidir: yıl verilmiş ve aynı adlı birden fazla sonuçta yılı eşleşen seçilir (±0); yıl yok ve birden fazla güçlü aday (normalize ad tam eşit) varsa `Ambiguous`; sonuç yoksa `NoResult`; tek güçlü aday → `Match`. Fixture: `search_movie_*.json`.
- [ ] Film eşleşince başlık, orijinal başlık, yıl, özet, türler, süre, puan, poster, arka plan kaydedilir; dizi bölümünde dizi düzeyi (başlık, özet, poster, arka plan, türler, yıl aralığı) ve bölüm düzeyi (ad, özet, süre, küçük resim) kaydedilir; aynı dizinin bölümleri tek `series` satırı altında toplanır (sahte sunucu ile entegrasyon testi).
- [ ] US-003 tablosundaki film/dizi örnekleri (belirsiz hariç) sahte sunucu fixture'larında doğru TMDB kimliğine bağlanır (test: beklenen `tmdb_id` listesi).
- [ ] Dil kuralları: arayüz dili TR iken metin alanları `tr-TR` istenir; TR'de boş olan her alan için `en-US` değeri, o da yoksa orijinal başlık kullanılır; EN iken `en-US`, boşsa orijinal (fixture'da boş TR özetli film testi).
- [ ] Poster tercih sırası: arayüz dilindeki poster → dilsiz (`iso_639_1=null`) → İngilizce → TMDB varsayılanı (fixture testi). Görseller `ImageCache` ile `images/posters|backdrops|stills/` altına indirilir (poster `w342`, arka plan `w1280`, küçük resim `w300`), dosya adı TMDB yolundan türetilir; aynı görsel tekrar indirilmez.
- [ ] Ağ hatası veya anahtar yokken öğe `pending` kalır, dosya adından türetilmiş başlık ve yer tutucuyla görünür; `keyBecameValid`, uygulama açılışı ve `scanFinished` sonrasında bekleyenler otomatik yeniden denenir (test).
- [ ] 429 yanıtları yüzünden hiçbir öğe `unmatched` olmaz (sahte sunucu `RateLimitTwice` modu testi).
- [ ] Eşleşme tamamlandıktan sonra ağ kesilip uygulama (servis katmanı) yeniden kurulunca tüm metinler ve görsel dosyaları yerelden okunur; hiçbir HTTP isteği yapılmaz (sahte sunucu istek sayacı 0).
- [ ] İkinci taramada mevcut eşleşmiş öğeler için TMDB'ye istek atılmaz; elle eşleşmiş (`manual_match=1`) öğelere dokunulmaz (test).
- [ ] Eşleştirme ilerlemesi `matchState { running, done, total }` olarak yayınlanır; UI arka planda donmaz.

## Teknik notlar
- ADR-004. Eşleştirme kuyruğu sıralı, `HttpClient` hız sınırına tabi. Dizi: önce `searchTv` (dizi adı + yıl varsa `first_air_date_year`), sonra `tvDetails` + gerekli `seasonDetails` (sezon başına bir istek, aynı dizinin bölümleri için tekrar etmez).
- `genres` tablosu arayüz dilinde `genreList` ile doldurulur.
- `series_group_key` aynı olan bölümler tek dizi aramasıyla eşleştirilir.
- Görsel yazma worker'da (`QtConcurrent`), DB yazma ana thread'de.

## Muhtemel dosyalar
- `src/core/TmdbMatcher.{h,cpp}`
- `src/library/MatchService.{h,cpp}`
- `src/net/ImageCache.{h,cpp}`
- `tests/unit/tst_tmdb_matcher.cpp`
- `tests/integration/tst_match_service.cpp`
- `tests/fixtures/tmdb/*.json`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->
**Ne yapıldı**
- `src/core/TmdbMatcher.{h,cpp}` (saf, Qt Core): `choose()` (güçlü aday = `TextNormalize::foldKey` ile başlık ya da
  orijinal başlık tam eşit; yıl verildiyse yalnız aynı yıl (±0); 1 → `Match`, >1 → `Ambiguous`, 0 → `NoResult`; boş
  sorgu → `NoResult`), ülke etiketi kuralı (`The Office US`: tam eşleşme yoksa sondaki `us/uk/gb/au/ca/nz` atılıp
  `origin_country` tutan aday kabul edilir), `pickImage()` (arayüz dili → dilsiz → en → TMDB varsayılanı),
  `firstNonBlank()` (metin geri düşüşü), `mapAbsoluteEpisode()` (T-011 notu: varsayılan sezonlu mutlak bölüm no →
  (sezon, bölüm); özel sezon 0 atlanır).
- `src/net/ImageCache.{h,cpp}`: `images/posters|backdrops|stills/<ad>` (poster w342, arka plan w1280, küçük resim w300).
  TMDB yolu yerel ada çevrilmeden önce `localFileName()` ile temizlenir (tek `/` ile başlayan, yalnız `[A-Za-z0-9._-]`,
  `.` ile başlamayan, `..` içermeyen, ≤200 karakter; aksi `InvalidArgument`, istek yok; T-013 review notu). Diskte
  olan görsel tekrar indirilmez, eşzamanlı aynı dosya tek indirme paylaşır. İndirme ana thread'de (HttpClient, anahtar
  gönderilmez), yazma worker'da (`QtConcurrent::run` + `QSaveFile`); yıkıcı süren yazmaları bekler.
- `src/library/MatchService.{h,cpp}`: sıralı kuyruk; film grupları (katlanmış ad + yıl), dizi grupları
  (`series_group_key`, dizi başına tek `searchTv`, sezon başına tek `seasonDetails`). Aynı TMDB kimliği ve aynı
  metadata dilinde zaten kayıtlı film/dizi yeniden kullanılır (detay isteği yok). TR'de boş metin alanı varsa en-US
  detayı ayrıca istenir (başlık → en → orijinal; özet/bölüm adı/özeti → en). Arka plan: dilsiz → en → varsayılan.
  `genreList` dil+tür başına servis ömründe bir kez. Ağ sorunu (Offline/Timeout/Unauthorized/RateLimited/ServerError)
  koşuyu durdurur, kalanlar `pending` kalır; diğer hatalar (parse, DB) yalnız o grubu `pending` bırakır. Görsel
  indirme ağ dışı hatası (ör. güvensiz yol, 404) görselsiz kayda izin verir. Tetikleyiciler: `loadedChanged`
  (yüklendi + anahtar var = açılış), `keyBecameValid`, `ScanService::scanFinished`; koşu sırasında gelen tetik bir
  koşu daha kuyruğa alır. `matchState {running, done, total}` (`MatchProgress` gadget) + `runFinished(bool)`;
  gruplar arası olay döngüsüne dönülür (QTimer 0).
- `MediaFileRepository`: `listPending()` (`pending` + `manual_match=0` + `is_extra=0`) ve `setAutoMatch()`
  (`WHERE manual_match = 0`; T-006 notu: otomatik eşleşme elle düzeltmeyi ezemez). `setMatch()` belgesi netleştirildi.
- `TmdbTypes/TmdbJson`: arama sonucuna `originCountries`, dizi detayına `lastAirDate/lastAirYear` (yıl aralığı).
- `AppContext`: `images()`, `matches()`; `Parts.imagesDir`, `Parts.metadataLanguage` (boşsa `LanguageManager::current()`
  etkin dili), `Parts.autoMatch` (QML testlerinin `TestAppContext`'i `false`: satırları kendileri betikliyor).
  `main.cpp` değişmedi: açılıştaki `tmdbKeys().load()` → `loadedChanged` eşleştirmeyi, `rescanAll()` → `scanFinished`
  yeniden denemeyi başlatır.
- QML: `LibraryRegistration.h`'e `Matcher` singleton'ı ve `matchState` değer tipi (ADR-010 QML_FOREIGN deseni). UI yok.
- T-013 review minor düzeltildi: `HttpClient::onFinished` 2xx durum satırından sonra gövde gelirken kopan bağlantıyı
  artık `ServerError` değil ağ hatası (`classifyNetworkError` → Offline/Timeout) sayıyor. Test:
  `tst_http_client_qa::bodyCutAfterStatusLineIsOffline` (`ScriptedHttpServer`'a `contentLength` + `closeAfterWrite`).
- Fixture: `tv_1396.*.json` `last_air_date` = `2013-09-27` (yıl aralığı testi için; başka test etkilenmedi).

**Testler**
- `tests/unit/tst_tmdb_matcher.cpp` (unit, yalnız makara_core; `search_*.json` doğrudan QJsonDocument ile okunur):
  US-003 film/dizileri, yıl kuralı (The Office 2001/2005, ±1 yok), yılsız belirsizlik, sonuç yok, `Blade Runner`/2049,
  kısmi ad, Türkçe katlama, ülke etiketi, poster sırası (varsayılan dahil), metin geri düşüşü, mutlak bölüm eşleme.
- `tests/integration/tst_match_service.cpp` (FakeTmdbServer + gerçek ScanService/FolderService + FakeVolumeSource):
  US-003 örnekleri uçtan uca beklenen `tmdb_id`'lere bağlanır; film/dizi/bölüm alanları ve görsel dosyaları; iki dizi
  grubu → tek `series` satırı; varsayılan sezon eşleme; TR→en-US alan bazlı geri düşüş (2001 özeti, The Office bölüm
  özeti); EN arayüz yalnız en-US ister; poster sırası; ImageCache tek indirme/eşzamanlılık/güvensiz yollar; anahtarsız
  `pending` + `keyBecameValid`; ağ hatasında `pending` + `scanFinished` + açılış (`load()`) yeniden denemesi; 401'de
  `pending`; `RateLimitTwice` ile hiçbir öğe `unmatched` olmaz; kapatıp yeniden kurunca (DB yeniden açılır, yeni sunucu)
  0 istek, görseller ve metinler yerelde; ikinci taramada yalnız yeni dosya istenir, elle eşleşmiş satırlar
  (unmatched ve pending) değişmez; `matchState` ilerlemesi ve koşu sırasında ana thread'in çalışması.

**Sapmalar / kararlar**
- `TmdbMatcher` core'da olduğu için ağ tiplerini (TmdbTypes) kullanmaz; kendi `Candidate`/`ImageOption` tipleri var,
  dönüşüm MatchService'te.
- "Dizi Adı/Sezon 1/Bölüm 04.mkv" örneğinin sahte sunucu fixture'larında kaydı yok (ürün kuralı değil; sıkı okuma QA testi `turkishLayoutRowBindsToTmdbRecord` ile doğrulandı) → `unmatched/no_result` olarak test edildi
  (AC 3 listesinde değil). `rastgele_video_final2.mp4` `parse_failed` kalır, TMDB'ye gitmez.
- "Eşik" (T-011 review) tam katlanmış ad eşitliği + yılsız çoklu güçlü adayda `Ambiguous` olarak uygulandı; popülerlik
  eşiği kullanılmadı. Kalite etiketinde kesilmiş yılsız başlık ("Ultra") TMDB'de aynı adlı tek kayıt varsa
  eşleşebilir; bunu önlemek ayrıştırıcı işi (öneri aşağıda).
- Görsel indirme 404 / güvensiz yol: kayıt görselsiz yazılır (yer tutucu gösterilir), öğe yine `matched`.
- Sezon detayı 404: dizi eşleşir, bölüm satırı metadatasız oluşturulur (bağ için bölüm satırı gerekli).
- Eşleştirme iptali: koşu `QFuture::cancel()` kullanmaz; servis yıkılınca `then(this, ...)` devamları düşer,
  `HttpClient` yıkımı uçuştaki istekleri iptal eder (T-013 notu: bilinçli olarak ele alınmadı, gerek yok).
- Log kategorisi: `makara.scan` (eşleştirme kütüphane taramasının devamı; yeni kategori açılmadı).
- Yeni bağımlılık yok (Qt Concurrent zaten bağlı).

**Elle doğrulama**
- `./build/dev/tests/fake_services --port 8099 &` + CLAUDE.md'deki `MAKARA_TMDB_*` ortamıyla `./build/dev/makara`
  çalıştırıp `Filmler/Inception (2010)/Inception (2010).mkv` içeren bir klasör ekleyin; `~/.local/share/makara`
  yerine `MAKARA_DATA_DIR` altındaki `images/posters/` ve `library.sqlite` `movies` tablosu dolmalı (UI rafları T-016/T-017).

**Önerilen takip işi**
- MediaNameParser: kalite etiketiyle kesilen yılsız başlıklarda (`Ultra 4K (2019)`) klasör adındaki yılı kaybetmeme.
- docs/04-architecture.md'de MatchService/ImageCache/`Matcher` singleton'ını "planlı"dan "mevcut"a taşıma.
- US-034 (T-031): dil değişince `meta_language` farklı kayıtları yenileme; bugünkü yeniden kullanım kuralı dil farkında
  detayları yeniden çeker ama yalnız `pending` satırlar için.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` (uyarısız) && `ctest --preset dev -j1` → 89/89 · `tools/lint.sh` → temiz ·
`ctest --test-dir build/dev -R tst_match_service --repeat until-fail:5 -j1` → 2/2 (5 tekrar, flaky yok)

QA eklentisi: `tests/integration/tst_match_service_qa.cpp` (17 test fonksiyonu/satırı). Sahte TMDB sunucusu, fixture'ların
geçici bir kopyası ve birkaç QA kaydıyla çalışır (TV 990001 "Dizi Adı", film 990002 başlıksız, film 990003 güvensiz görsel
yolları). Görsel sunucusu hataları için görsel tabanı `ScriptedHttpServer`'a yönlendirilir. Gerçek TMDB'ye istek yok,
üretim kodu değişmedi.

| Kriter | Sonuç | Test |
|---|---|---|
| 1 TmdbMatcher: yıl ±0, yılsız çoklu güçlü aday → Ambiguous, NoResult, tek aday → Match | PASS | `tst_tmdb_matcher` (dev); `tst_match_service::ambiguousSeriesIsUnmatched`; `tst_match_service_qa::noResultIsUnmatched` |
| 2 Film/dizi/bölüm alanları, tek `series` satırı | PASS | `tst_match_service::movieMetadataIsStored`, `seriesAndEpisodesAreStoredUnderOneSeries`; `qa::turkishLayoutRowBindsToTmdbRecord` (yıl aralığı, bölüm süresi, küçük resim) |
| 3 US-003 film/dizi örnekleri doğru `tmdb_id` | PASS (QA testi sıkı okumayla) | `tst_match_service::us003ExamplesMatchTheRightRecords` (8 satır); `qa::turkishLayoutRowBindsToTmdbRecord` ("Dizi Adı/Sezon 1/Bölüm 04.mkv" → 990001, S01E04) |
| 4 Dil: TR → en-US → orijinal başlık; EN → orijinal | PASS | `tst_match_service::turkishFallsBackToEnglishPerField`, `englishInterface`; `qa::titleFallsBackToOriginalTitle`, `qa::englishTitleFallsBackToOriginalTitle` |
| 5 Poster sırası, `images/posters\|backdrops\|stills`, boyutlar, tek indirme, yol temizleme | PASS | `tst_match_service::posterPreferenceOrder`, `imageCacheDownloadsOnce`, `movieMetadataIsStored`; `qa::titleFallsBackToOriginalTitle` (görsel listesi yok → TMDB varsayılanı), `qa::unsafeImagePathsNeverLeaveImagesDir` |
| 6 Ağ hatası/anahtar yok → `pending`; açılış, `keyBecameValid`, `scanFinished` yeniden denemesi | PASS (servis katmanı; yer tutucu poster UI'ı T-016/T-017) | `tst_match_service::withoutKeyFilesStayPendingUntilKeyBecomesValid`, `networkErrorKeepsPendingAndTriggersRetry`, `unauthorizedKeepsPending`; `qa::serverErrorAndTimeoutKeepPending(500, timeout)`, `qa::imageServerFailureKeepsPending(500, connection dropped)`, `qa::triggerDuringRunQueuesAnotherRun` |
| 7 429 yüzünden `unmatched` yok | PASS | `tst_match_service::rateLimitNeverMakesFilesUnmatched` |
| 8 Yeniden kurulumda 0 HTTP isteği, metin ve görseller yerelde | PASS | `tst_match_service::offlineRestartMakesNoRequests`; `qa::offlineRestartWithoutServerKeepsEverything` |
| 9 İkinci taramada istek yok, `manual_match=1`'e dokunulmaz | PASS | `tst_match_service::secondScanAndManualMatches`; `qa::extrasAreNeverSent` (is_extra) |
| 10 `matchState {running, done, total}`, UI donmaz | PASS | `tst_match_service::progressIsPublished` |
| NFR-08 arşive yazma yok | PASS | `qa::libraryTreeIsNeverWritten` (arşiv ağacının ad, boyut, mtime ve SHA-256 anlık görüntüsü eşleştirmeden önce ve sonra aynı; veri dizininde yalnız `library.sqlite*` ve `images/` var) |
| Gizli bilgi logda yok | PASS | `qa::secretsNeverLogged` (`makara.*` debug açık, 401 ve 500 yolları dahil; hiçbir mesajda `test-key` yok); `qa::imageNotFoundStillMatches` (görsel isteklerinde `api_key`/`Authorization` yok) |
| HttpClient 2xx gövde kopması → ağ hatası | PASS, regresyon yok | `tst_http_client`, `tst_http_client_qa` (dev testi `bodyCutAfterStatusLineIsOffline` dahil) |

**Değerlendirmeler (hata değil):**
- **AC 3, "Dizi Adı/Sezon 1/Bölüm 04.mkv":** Kriter yalnızca "belirsiz" satırı (`rastgele_video_final2.mp4`) dışarıda
  bırakıyor; bu satır tabloda "Dizi" olarak geçtiği için kapsam içinde. Developer'ın testi
  (`tst_match_service.cpp:56-57`, `:299-302`) bu satırı `unmatched/no_result` olarak doğruluyor. Bu, kriterin
  testte **zayıflatılması**dır, çünkü sahte sunucuda kaydın olmaması üründen değil fixture'dan kaynaklanıyor. Uygulama
  sıkı okumayı karşılıyor: TMDB'de kayıt varken Türkçe klasör düzeni (`Sezon 1`/`Bölüm 04`) doğru kayda S01E04 olarak
  bağlanıyor (`qa::turkishLayoutRowBindsToTmdbRecord`). Bu yüzden FAIL değil. Öneri: dev testindeki yorumu
  "placeholder" yerine "fixture kaydı yok" diye düzeltin ya da fixture'a bir kayıt ekleyin.
- **Görsel 404 veya güvensiz yol → görselsiz `matched`:** Kriterler "TMDB'nin sunduğu görsel indirilir" diyor. TMDB
  görseli sunamıyorsa öğeyi `pending`'de bekletmek sonsuz yeniden denemeye yol açardı. Yer tutucu US-005'e uygun,
  kabul edilebilir (`qa::imageNotFoundStillMatches`, `qa::unsafeImagePathsNeverLeaveImagesDir`). Yan etkisi: böyle bir
  görsel bir daha hiç denenmez (yenileme US-034/T-031'de). Görsel sunucusunun 500 dönmesi ya da bağlantının kopması
  ise doğru biçimde `pending` bırakıyor.
- **Sezon detayı 404 → metadatasız bölüm satırı, dosya `matched`:** T-011 notuyla tutarlı ("diziyi eşleştir, bölüm
  metadatasını boş bırak"), kabul edilebilir (`tst_match_service::assumedSeasonIsMappedWithTheSeasonList`).
- **DB yalnız ana thread'de:** Kod incelemesinde doğrulandı. Worker'da yalnız `writeImage` (`ImageCache.cpp:21-38`,
  QSaveFile) çalışıyor. Tüm devamlar `.then(this, ...)` ile ana thread'e dönüyor ve DB yazmaları orada yapılıyor.
- **Küçük not:** Çevrimdışıyken kaydedilen anahtar (`SavedUnverified`) `keyBecameValid` yaymıyor. Bu yüzden eşleştirme
  bir sonraki `scanFinished` ya da açılışa kalıyor. US-004 ("bir sonraki açılışta tekrar denenir") ile uyumlu.

**Bulunan hatalar:** yok.

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->
**Sonuç:** APPROVE

Doğrulama: `cmake --build --preset dev` (iş yok, uyarısız) · `ctest --preset dev -R "match|tmdb|image|http_client" -j1` → 11/11.
İncelenen: `git diff` + izlenmeyen dosyalar (TmdbMatcher, MatchService, ImageCache, testler).

**Bulgular:**
- [minor] `tests/integration/tst_match_service.cpp:52-53, 295, 310-313, 639, 782`: "Dizi Adı/Sezon 1/Bölüm 04.mkv"
  satırı "placeholder" olarak adlandırılıp `unmatched/no_result` doğrulanıyor. US-003 tablosunda bu satır "Dizi"
  olarak geçiyor; sonucun `no_result` olmasının sebebi üründeki bir kural değil, sahte sunucuda kaydın olmaması. Bu
  test yanlış bir sözleşme belgeliyor: bir gün fixture'a "Dizi Adı" kaydı eklenirse test kırılır ve okuyan kişi
  davranışın bilinçli olduğunu sanar. Sıkı okuma `qa::turkishLayoutRowBindsToTmdbRecord` ile zaten kapsanıyor, AC 3
  karşılanıyor; bu yüzden geri gönderme sebebi değil. → Yorumları "sahte sunucu fixture'ında kaydı yok (sıkı AC 3:
  tst_match_service_qa::turkishLayoutRowBindsToTmdbRecord)" diye düzeltin. Developer notlarındaki "yer tutucu bir ad"
  ifadesini de aynı şekilde düzeltin. Bir sonraki dokunuşta yapılabilir.
- [minor] `src/core/TmdbMatcher.cpp` / MediaNameParser: T-011 review notunda "Ultra 4K (2019)" → yılsız "Ultra" için
  "yanlış eşleştirme yerine Eşleşmeyenler" isteniyordu. Bugün TMDB'de aynı adlı tek kayıt varsa bu dosya yanlış filme
  bağlanabiliyor (developer bunu belgeledi). Kök neden ayrıştırıcıda (klasör adındaki yıl kayboluyor). Kalıcı yanlış
  eşleşme T-030'daki elle düzeltmeyle giderilebilir. → Ayrıştırıcı için takip görevi açın (aşağıda).
- [minor] `src/library/MatchService.cpp:301-309, 477-485`: `markFiles()` içindeki `setAutoMatch` hatası
  yalnızca loglanıyor, transaction'ı geri almıyor. Film satırı yazılıyor ama dosya `pending` kalıyor. Bir sonraki
  koşuda film yeniden kullanıldığı için kendiliğinden düzeliyor; veri kaybı yok. → İsterseniz `markFiles`
  `std::expected` döndürsün, film transaction'ı içindeki hata da yukarı taşınsın.
- [nit] `src/library/MatchService.cpp:633-636`: bölüm numarası olmayan bir Episode satırı `(sezon, 0)` bölüm satırına
  bağlanır; birden fazla dosya aynı satırda toplanabilir. Ayrıştırıcı bugün böyle bir satır üretmiyor; savunma amaçlı
  `unmatched/no_result` daha açık olurdu.
- [nit] `qml/registration/LibraryRegistration.h:4-5`: yorum satırı "and the" sonrasında erken kırılmış (eski satır
  genişletilirken). Yeniden sarın.
- [nit] Log kategorisi `makara.scan`: CLAUDE.md'deki kategori listesinde ayrı bir eşleştirme kategorisi yok ve
  eşleştirme taramanın devamı. Kabul edilebilir; bütün mesajlar "match:" önekiyle süzülebiliyor. Yeni kategori
  gerekmiyor.

**Kontrol edilip sorun bulunmayanlar:**
- `HttpClient.cpp:254-256`: 2xx + `NoError` önceki dalda kalıyor. 2xx + ağ hatası artık `classifyNetworkError` yolunda
  ve ayrıntı `scrubSecrets` ile maskeleniyor. 3xx/4xx/5xx davranışı değişmedi. `ScriptedHttpServer`'daki
  `contentLength`/`closeAfterWrite` yalnızca test desteği, varsayılanlar eski davranışı koruyor. Doğru.
- Güvenlik: `ImageCache::localFileName` (tek `/`, `[A-Za-z0-9._-]`, `.` ile başlamıyor, `..` yok, ≤200) kaçışa
  kapalı. Görsel istekleri `secrets = {}` ile ve görsel tabanına gidiyor (anahtar yok). Loglarda yalnızca yol/ayrıştırılmış
  başlık ve maskelenmiş HTTP ayrıntısı var. Yazma yalnızca `imagesDir` altında ve `QSaveFile` ile atomik (NFR-08;
  QA ağaç anlık görüntüsü testi).
- Mimari: `TmdbMatcher` yalnızca Qt Core + `TextNormalize` kullanıyor, ağ tipine bağlı değil. DB yazmaları
  `.then(this, …)` ile ana thread'de, worker'da yalnızca dosya yazımı var. QML kaydı QML_FOREIGN desenine uygun
  (context property yok). Hatalar `std::expected`. Yıkım sırası doğru (MatchService → ImageCache, yazmalar bekleniyor).
- `setAutoMatch` `WHERE manual_match = 0` ile T-006 notunu, `listPending` ise T-012 notunu (is_extra, manual) karşılıyor.
- Görsel 404/güvensiz yol → görselsiz `matched`: kabul edilebilir. Sonsuz `pending` döngüsünden daha iyi, yer tutucu
  US-005 ile uyumlu. Yeniden deneme T-031'e kalıyor (aşağıda).

**Kullanıcının dikkatine:**
- Tasarımdan küçük sapma: TMDB'nin sunamadığı (404) ya da güvensiz yollu görseller kalıcı olarak görselsiz kalır.
  Öğe `matched` sayılır, yer tutucu poster gösterilir ve bu görsel ancak metadata yenilemede (T-031) yeniden denenir.
- Bilinen yanlış eşleşme riski: kalite etiketinde kesilen yılsız başlıklar ("Ultra 4K (2019)" → "Ultra") TMDB'de
  aynı adlı tek kayıt varsa yanlış filme bağlanabilir. Düzeltme ayrıştırıcıda yapılmalı.
- Çevrimdışıyken kaydedilen TMDB anahtarı `keyBecameValid` yaymıyor. Eşleştirme bir sonraki tarama sonuna ya da
  açılışa kalıyor (US-004 ile uyumlu).
- Yeni bağımlılık yok. Fixture değişikliği: `tv_1396.*.json` `last_air_date` = `2013-09-27`.

**Sonraki görevlere notlar:**
- (T-016/T-017) Görsel kolonları `images/`'a göreli yol taşıyor ("posters/abc.jpg"). UI bunu
  `ImageCache::absolutePath()` / `imagesDir` ile çözmeli. Boş değer → yer tutucu. Bekleyen öğe `parsedTitle` +
  yer tutucuyla gösterilir (AC 6'nın UI kısmı). `Matcher.matchState` ilerleme göstergesi için hazır.
- (T-030) Elle eşleştirme `setMatch(manual=true)` kullanmalı. `setAutoMatch` elle eşleşmeyi ezmez; yanlış otomatik
  eşleşmeler (ör. "Ultra") burada düzeltilir.
- (T-031) Dil değişiminde `meta_language` farklı film/dizi kayıtlarını yenile. Görseli olmayan (`poster_file` boş)
  kayıtların görsellerini de burada yeniden dene. `m_genresLoaded` dil anahtarlı, uyumlu.
- (Takip, ayrıştırıcı; yeni görev ya da T-011 devamı) Kalite etiketiyle kesilen yılsız başlıklarda klasör adındaki yılı
  koru ("Ultra 4K (2019)").
- (Belgeler) `docs/04-architecture.md:99-123, 694-700`: TmdbMatcher, ImageCache ve MatchService'i "planlı"dan
  "mevcut"a taşıyın. `Matcher` singleton'ını ve `matchState` değer tipini ekleyin.

## Önceki görevlerden aktarılan notlar

- (T-006 review) `MediaFileRepository::setMatch(manual=false)` elle yapılmış eşleşmenin `manual_match` bayrağını sessizce siliyor (`MediaFileRepository.cpp:306-317`). Otomatik eşleştirme kullanıcının düzeltmesini ezmemeli (US-027): koşullu bir metot ya da açık sözleşme gerekli.
- (T-011) `seasonAssumed` olan bölümlerde (sezon klasörü/sözcüğü olmadan sezon 1 varsayıldı; Türk dizilerinde düz numaralandırma: `Ezel/Ezel 45. Bölüm`) mutlak bölüm numarasını TMDB'nin sezon listesiyle (sezon, bölüm)'e çevir; çevrilemezse diziyi eşleştir ama bölüm metadatasını boş bırak.
- (T-011 review) Yılsız filmlerde ve kök klasör adından gelen dizilerde katlanmış başlıkta tam eşleşme + eşik iste; `Blade Runner 2049.mkv` gibi yıl sanılan sayılarda yıl uyuşmazsa Eşleşmeyenler. Kalite etiketinde kesilmiş yılsız başlıklara dikkat (`Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv` → yılsız "Ultra"): yanlış eşleştirme yerine Eşleşmeyenler.
- (T-012 review) `ScanService::scanFinished(folderId, addedCount)` sinyaline bağlan. Yalnız `match_state='pending'` satırları işle; `is_extra=1` satırlara dokunma (TMDB'ye sorma). `parsed_season_assumed` kolonunu kullan. Otomatik eşleştirme `manual_match = 0` koşulunu korumalı.
- (T-013 review) Boş ya da yalnız boşluk arama sorgusu gönderme (bugün `query=` ile istek gidiyor). Uç noktalar `page` parametresi göndermiyor (TMDB varsayılanı 1).
- (T-013 review, minor) `src/net/HttpClient.cpp:250-258`: durum satırından sonra gövde gelirken oluşan ağ hatası (gövdede zaman aşımı, kopan bağlantı) `ServerError` ("HTTP 200") olarak sınıflanıyor; 2xx durumda `classifyNetworkError()` kullanılarak `Timeout`/`Offline` olmalı. Görevin başında düzelt.
- (T-013 review, minor) `src/net/HttpClient.cpp:196`: çağıranın `QFuture::cancel()`'ı uçuştaki isteği iptal etmiyor (yalnız istemci yıkımı iptal ediyor; belgeli). Eşleştirme iptali gerekiyorsa ele al.
- (T-013 review) `TmdbClient::imageUrl()` TMDB yolunu göreli çözümlemeyle URL'e çeviriyor; görsel önbelleğinde bu yolu yerel dosya adına çevirmeden önce temizle (`..`, `/`, boş vb.).
- (T-013 review, nit) `languageTag("ja")` → "ja-JA" üretiyor; TR/EN dışı dil eklenirse düzelt.
- (T-014 review) `tmdbKeys().keyBecameValid()`'e bağlan; açılışta `isLoaded()`/`loadedChanged` ve `hasKey()` bekle (anahtar keychain'den asenkron yüklenir).

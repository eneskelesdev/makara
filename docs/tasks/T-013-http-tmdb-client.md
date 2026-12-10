# T-013: HttpClient + TmdbClient + FakeTmdbServer + fake_services demo sunucusu

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-004, US-001 (doğrulama), US-020 (arama), NFR-10
- **Bağımlılık:** T-002

## Hedef
TMDB API'sine istek atan ağ katmanını yaz: zaman aşımı, hata sınıflandırma, 429'da geri çekilme, hız sınırı, gizli
bilgi maskeleme. Testlerde ve elle denemede kullanılacak, fixture JSON'larla yanıt veren sahte TMDB sunucusunu da kur.

## Kabul kriterleri
- [ ] `HttpClient` her isteğe `User-Agent: Makara/<sürüm> (Linux; +GPL-3.0)` ekler (kişisel bilgi yok), varsayılan 10 sn zaman aşımı uygular ve hataları `Offline | Timeout | Unauthorized | NotFound | RateLimited | Server | Parse` olarak sınıflandırır (her biri için sahte sunucu testi).
- [ ] 429 yanıtında `Retry-After` başlığına (yoksa üstel 1-2-4-8-16 sn; testte kısaltılmış) göre bekleyip en fazla 5 kez yeniden dener; sahte sunucu "ilk 2 istekte 429" modunda istek sonunda başarılı olur ve çağırana hata dönmez.
- [ ] Hız sınırlayıcı TMDB için saniyede en fazla 20 istek gönderir (test: 100 istek kuyruğa alınınca ilk saniyede ≤20 istek sunucuya ulaşır).
- [ ] `TmdbClient` taban URL'leri yapıcıdan alır; üretimde `https://api.themoviedb.org/3` ve `https://image.tmdb.org/t/p/`, ortamda `MAKARA_TMDB_BASE_URL`/`MAKARA_TMDB_IMAGE_BASE_URL` varsa onlar.
- [ ] Kimlik doğrulama: `eyJ` ile başlayan anahtar `Authorization: Bearer`, diğerleri `api_key` sorgu parametresi; `validateKey()` `GET /authentication` çağırır ve `Valid | Invalid | NetworkUnavailable` döner (sahte sunucu testleri).
- [ ] Uç noktalar ve JSON ayrıştırma: `searchMovie(query, year, lang)`, `searchTv(query, year, lang)`, `movieDetails(id, lang)` (genres, runtime, vote_average, poster_path, backdrop_path, `append_to_response=images` + `include_image_language`), `tvDetails(id, lang)`, `seasonDetails(tvId, season, lang)`, `genreList(kind, lang)`; her biri için `tests/fixtures/tmdb/` altında gerçek API şemasına uygun fixture ve ayrıştırma testi.
- [ ] Log hijyeni: `LogCapture` ile, tam API anahtarı hiçbir log satırında geçmez; URL loglanırken `api_key` değeri `…<son4>` olarak maskelenir (test).
- [ ] `tests/support/FakeTmdbServer` (QHttpServer) fixture'ları yol + sorgu eşlemesiyle sunar ve modlar destekler: `Normal`, `InvalidKey` (401), `RateLimitOnce/Twice`, `ServerError`, `Slow` (zaman aşımı), `Empty` (boş sonuç); görselleri (küçük PNG fixture) `/tmdb-img/` altında sunar.
- [ ] `fake_services` yürütülebilir dosyası (`build/dev/tests/fake_services --port 8099`) sahte TMDB'yi (ve T-037'den sonra OpenSubtitles'ı) başlatır; CLAUDE.md'deki komutla uygulama anahtar ve internet olmadan demo kütüphane gösterebilir. Fixture kümesi US-003 tablosundaki film/dizi örneklerini (Inception, The Matrix, Blade Runner 2049, 2001, Breaking Bad, Dark, The Office US, Severance) TR ve EN dilinde içerir.

## Teknik notlar
- ADR-004. `QNetworkAccessManager` tek örnek (AppContext). `QNetworkRequest::setTransferTimeout`. Async API: `QFuture<std::expected<T, Error>>` ya da callback; seçim tutarlı olmalı.
- TMDB dil parametresi `tr-TR`/`en-US`; görsel dili `include_image_language=tr,null,en` (US-004 poster tercih sırası T-015'te uygulanır).
- Fixture'lar TMDB API belgesindeki örnek yanıtlardan sadeleştirilir; telifli görsel konmaz (görseller düz renkli PNG).
- `Qt6::HttpServer` yalnızca test hedeflerine bağlanır, `makara` ikilisine değil.

## Muhtemel dosyalar
- `src/net/HttpClient.{h,cpp}`
- `src/net/RateLimiter.{h,cpp}`
- `src/net/TmdbClient.{h,cpp}`
- `src/net/TmdbTypes.h`
- `src/core/Redact.{h,cpp}`
- `tests/support/FakeTmdbServer.{h,cpp}`
- `tests/support/fake_services_main.cpp`
- `tests/fixtures/tmdb/*.json`
- `tests/integration/tst_http_client.cpp`
- `tests/integration/tst_tmdb_client.cpp`

---
## Developer notları
**Ne yapıldı**
- `src/core/Error.h`: yeni ağ kodları `Offline, Timeout, Unauthorized, RateLimited, ServerError, ParseError`
  (404 için mevcut `NotFound`); `errorCodeName()` güncel.
- `src/core/Redact.{h,cpp}`: `redactSecret()` ("…" + son 4; ≤4 karakterlik sır yalnız "…"), `redactUrl()` (`api_key`
  değeri maskeli, user-info düşer), `scrubSecrets()` (metindeki düz ve percent-encoded sırları maskeler; ör.
  `QNetworkReply::errorString()` tam URL içerir).
- `src/net/` (yeni, `makara_services`): `NetLog` (`makara.net`), `RateLimiter` (kayan pencere, FIFO; bağlam nesnesi
  ölünce geri çağrı düşer), `HttpClient` (GET; `User-Agent: Makara/<sürüm> (Linux; +GPL-3.0)`, `setTransferTimeout`
  varsayılan 10 sn, hata sınıflandırma, 429'da `Retry-After` saniye/HTTP-date ya da 1-2-4-8-16 sn üstel bekleme,
  en çok 5 yeniden deneme, her denemede RateLimiter; loglarda URL `redactUrl`, hata metinleri `scrubSecrets`),
  `TmdbTypes.h` (değer tipleri), `TmdbJson` (saf JSON → tip ayrıştırma), `TmdbClient` (Endpoints
  `production()`/`fromEnvironment()`, `eyJ` → `Authorization: Bearer`, diğer → `api_key`; `validateKey()`,
  `searchMovie/searchTv` (+`include_adult=false`, `year`/`first_air_date_year`), `movieDetails/tvDetails`
  (`append_to_response=images`, `include_image_language`), `seasonDetails`, `genreList`, `imageUrl()`,
  `languageTag()` ("tr"→"tr-TR"), `imageLanguages()` ("tr"→"tr,null,en", "en"→"en,null"); 20 istek/sn RateLimiter).
- `AppContext`: tek `QNetworkAccessManager` + `http()` + `tmdb()`; `Parts::tmdbEndpoints` (nullopt → ortam). Anahtar
  atanmıyor (T-014); anahtarsız TMDB çağrısı istek göndermeden `Unauthorized` döner. `TestAppContext` alanı dolduruyor.
- `tests/support/FakeTmdbServer.{h,cpp}` (QHttpServer, tek "missing handler" yönlendirici): `/tmdb/3/...` için
  `tests/fixtures/tmdb/routes.json` (yol + sorgu öğeleri → dosya; `query` büyük/küçük harf ve noktalama duyarsız; en çok
  öğe eşleşen kazanır; `language` yoksa en-US); bilinmeyen arama boş sayfa, diğerleri TMDB 404 gövdesi; anahtarsız
  istek 401. Modlar `Normal, InvalidKey, RateLimitOnce, RateLimitTwice, ServerError, Slow, Empty` + yardımcılar
  `setRetryAfter()`, `setSlowDelay()`, `setExpectedKey()`, `setRateLimitedRequests(n)`; her istek kaydedilir (yol,
  sorgu, User-Agent, Authorization, varış ms, yanıt kodu). `/tmdb-img/<boyut>/<ad>` adına göre `poster/backdrop/still.png`.
- `tests/fixtures/tmdb/`: 47 rota; US-003 tablosundaki 4 film + 4 dizinin TR/EN arama, detay (images dahil), birer sezon
  (BB S1, Dark S2, The Office S2, Severance S1), film/dizi tür listeleri, `/authentication`, 3 düz renk PNG. Ek
  adaylar (Matrix devam filmleri, Blade Runner 1982, The Office UK — `"The Office"` aramasında, Dark Matter/Dark Winds)
  T-015 eşleştirme kuralları için; bazı TR alanlar bilerek boş (2001 TR özeti, The Office S2 TR bölüm adları "N. Bölüm").
- `tests/support/fake_services_main.cpp` → `build/dev/tests/fake_services --port 8099 [--fixtures dir] [--tmdb-mode M]`;
  taban URL'leri stdout'a yazar.
- `tests/support/FutureWait.h`: `waitForFuture()/awaitResult()` (olay döngüsünü döndürerek QFuture bekler).
- Testler: `tst_redact`, `tst_rate_limiter`, `tst_tmdb_json` (unit); `tst_http_client`, `tst_tmdb_client`,
  `tst_fake_services` (integration); `tst_tmdb_live` (`live`, gerçek anahtar yoksa SKIP; varsayılan sette yok).

**Kabul kriterleri → test**
- UA/zaman aşımı/sınıflandırma: `tst_http_client` (`userAgentHasNoPersonalData`, `defaultOptions`, `classifies*`).
- 429: `retriesTwice429WithRetryAfter`, `retriesOnce429`, `exponentialBackoffWithoutRetryAfter`, `retryDelayRules`
  (1-2-4-8-16 sn, Retry-After saniye/tarih, üst sınır), `classifiesRateLimitedAfterAllRetries` (1 + 5 deneme).
- Hız sınırı: `tst_tmdb_client::atMostTwentyRequestsPerSecond` (100 istek; ilk saniyede ≤20, ilk 2 sn'de ≤40) +
  `tst_rate_limiter`.
- Taban URL/ortam: `productionEndpoints`, `endpointsFromEnvironment`, `requestsGoToInjectedBase`.
- Kimlik doğrulama/validateKey: `v3KeyGoesToQuery`, `v4TokenGoesToBearerHeader`, `validateKey*`.
- Uç noktalar/ayrıştırma: `tst_tmdb_json` (fixture'lar) + `tst_tmdb_client` (parametreler, `demoFixtures` 8 başlık × 2 dil).
- Log hijyeni: `tst_http_client::secretsNeverLoggedOrInErrors`, `tst_tmdb_client::logsNeverContainTheKey`
  (`makara.net.debug` açık, LogCapture; `api_key=…<son4>` görünür, tam anahtar/Bearer token hiçbir satırda ve
  `Error::detail`'de yok).
- FakeTmdbServer modları ve görseller, fake_services: yukarıdaki testler + `tst_fake_services`.

**Kararlar / sapmalar**
- Async API: `QFuture<std::expected<T, Error>>` (mimarideki taslak), `QPromise` + `.then(this, …)`; istemci yok
  edilince bekleyen future'lar `isCanceled()`. `validateKey()` `QFuture<TmdbKeyStatus>` döner (hata yok: kriter üç
  durum istiyor). 401/403 → Invalid; ağ yok, zaman aşımı, 5xx, 429 tükendi → NetworkUnavailable; anahtar boşsa
  istek atmadan Invalid.
- 5xx ve diğer 4xx yeniden denenmez (yalnız 429). Diğer 4xx (ör. 422) `ServerError`'a eşlenir.
- `QUrlQuery` `+` karakterini kodlamadığı için arama metnindeki `+` `%2B` olarak gönderilir (test var).
- User-Agent sürümü `AppInfo::kVersion`'dan: `makara_services` `makara_app_info`'ya PRIVATE bağlandı (yalnız başlık).
- `images(kind, id, langs)` (mimari taslağı) ayrı uç nokta olarak eklenmedi: görseller detay çağrısında
  `append_to_response=images` ile geliyor (kriter böyle tanımlıyor).
- **Ortam sorunu / CMake geçici çözümü:** Ubuntu 26.04 `qt6-httpserver-dev` paketi `qt6-websockets-dev`'e bağımlılık
  bildirmiyor; `Qt6HttpServer` CMake paketi WebSockets bulunamadığı için yüklenmiyor (makinede kurulu değil, sudo
  yetkim yok). Kütüphane yalnızca WebSockets *çalışma* kitaplığını ister, başlıkları da QtWebSockets'i yalnız
  `QT_WEBSOCKETS_LIB` tanımlıyken içerir. `tests/CMakeLists.txt` bu durumda kurulu `libQt6HttpServer.so` + başlıklardan
  bir arayüz hedefi (`Qt6::HttpServer` takma adı) kurar; o da yoksa ağ entegrasyon testleri QSKIP eden bir taslaktan
  (`tests/support/missing_dependency_skip.cpp`) derlenir (CTest'te "Skipped", asla sessiz geçiş değil) ve
  fake_services derlenmez. Önerilen: kurulum listesine `qt6-websockets-dev` eklenmesi (CLAUDE.md ve mimari §kurulum);
  kurulunca resmi CMake paketi kullanılır, geçici çözüm devreye girmez.
- Yeni bağımlılık yok (Qt Network zaten bağlı; Qt HttpServer yalnız test hedeflerinde, ADR-004).

**Test sonuçları**
- `cmake --build --preset dev`: uyarısız. `ctest --preset dev`: 77/77 geçti (yeni 6 test dahil; atlanan yok). Ağ testleri `--repeat until-fail:4 -j3` ile de yeşil. `tools/lint.sh`: temiz.
- clang-tidy (yeni dosyalar): yalnız projede zaten kabul edilen `performance-enum-size` ve iki stil uyarısı kaldı.

**Sonraki görevlere notlar**
- T-014: anahtarı `AppContext::tmdb().setApiKey()` ile ver; `validateKey()` sonucu doğrudan US-001 mesajlarına
  eşlenir. `MAKARA_TMDB_API_KEY` okuması T-014'te (bu görev okumuyor).
- T-015: `TmdbClient::imageUrl(path, "w500"/"original")` + `HttpClient::get()` ile indirme; poster dil sırası
  `TmdbImages::posters[].language` ("" = dilsiz). Fake server her görsel adına PNG döner (uzantı .jpg olsa da).
  `"The Office US"` → yalnız US kaydı; `"The Office"` → UK + US (belirsizlik testi için).
- T-037: `FakeTmdbServer` tek bir "missing handler" ile yönlendiriyor; OpenSubtitles sahtesi aynı süreçte ayrı
  `QHttpServer`/port ya da ortak yönlendiriciyle eklenebilir; `fake_services_main.cpp` ona göre genişler.
- Elle doğrulama: `fake_services --port 8099` + CLAUDE.md komutuyla uygulamanın demo kütüphanesi göstermesi eşleştirme
  (T-015) gelince mümkün; bu görevde sunucu tarafı `tst_fake_services` ile doğrulandı.

### Düzeltme turu 1
- **Hata 1 (sorgu kodlaması):** `TmdbClient` artık `QUrlQuery` kullanmıyor; parametreler düz (kodlanmamış) ad/değer
  çiftleri (`QueryItems`) olarak toplanır, `getJson()` `api_key`'i başa ekler ve sorgu dizesini tek seferde
  `QUrl::toPercentEncoding` ile kurar (`url.setQuery(..., QUrl::StrictMode)`); çözüp yeniden kurma yok. Arama metni telde
  birebir: `+`→`%2B`, `%`→`%25`, boşluk→`%20` (iki anahtar türünde aynı). Eski `queryValue()` (`+`→`%2B` yaması) kaldırıldı.
  Yan etki: `include_image_language` virgülleri `%2C` olarak gider (sunucu aynı okur).
- **Hata 2 (yönlendirme):** `HttpClient::send()` her isteğe `ManualRedirectPolicy` koyar; hiçbir yönlendirme izlenmez,
  başka origin'e istek/başlık gitmez. 3xx yanıt `ServerError` olur, `detail` "(redirect not followed)" içerir
  (`Location` loglanmaz). Aynı origin'e izin vermek yerine tamamen kapatmak seçildi: TMDB API yönlendirme kullanmıyor ve
  davranış deterministik. Başlıktaki sınıf açıklaması güncellendi.
- **Hata 3 (taşma):** `retryDelay()` girdiyi çarpmadan önce `maxRetryDelay`'e kırpar (saniye değeri ve HTTP tarihi
  farkı); `retryAfterUnit` ≥ 1 ms olduğu sürece kırpılmış değer yine en az tavana ölçeklenir.
- **CMake (orkestratör isteği):** `qt6-websockets-dev` kurulu olduğundan geçici çözüm kaldırıldı:
  `find_package(Qt6 REQUIRED COMPONENTS HttpServer)`. En basit doğru seçenek REQUIRED: paket yoksa yapılandırma açık bir
  hatayla durur (sessiz geçiş imkânsız), `MAKARA_HAVE_HTTP_SERVER` dalı ve `tests/support/missing_dependency_skip.cpp`
  silindi. `cmake --preset dev` ile resmi paketin kullanıldığı doğrulandı (derleme satırında `-DQT_HTTPSERVER_LIB
  -DQT_WEBSOCKETS_LIB`, `-isystem .../QtHttpServer`, `.../QtWebSockets`).
- **Yeni geliştirici testleri:** `tst_http_client::redirectIsNotFollowed` (302 → başka sunucu; ServerError, ikinci sunucuya
  0 istek), `retryDelayRules`'a taşma satırları (`INT64_MAX`, `10^13`, 9999 yılı tarihi → 60 sn),
  `tst_tmdb_client::searchTextIsEncodedOnce` (api_key/bearer; telde `C%2B%2B%2050%2541%20%252B`).
  `tst_http_client` `support/ScriptedHttpServer.h`'yi (QA'nın ham sunucusu) yeniden kullanır.
- Değişen dosyalar: `src/net/TmdbClient.{h,cpp}`, `src/net/HttpClient.{h,cpp}`, `tests/CMakeLists.txt`,
  `tests/integration/tst_http_client.cpp`, `tests/integration/tst_tmdb_client.cpp`; silinen:
  `tests/support/missing_dependency_skip.cpp`. QA testlerine dokunulmadı. Yeni bağımlılık yok.

## QA sonucu
### Tur 2 (düzeltme turu 1 sonrası yeniden doğrulama)
**Sonuç:** PASS

**Komut:**
- `cmake --preset dev --fresh` → resmi paket: `Qt6HttpServer_DIR=/usr/lib/x86_64-linux-gnu/cmake/Qt6HttpServer`,
  `Qt6WebSockets_DIR=.../cmake/Qt6WebSockets`; `build.ninja`'da `-DQT_HTTPSERVER_LIB`; `missing_dependency_skip.cpp` ve
  `MAKARA_HAVE_HTTP_SERVER` dalı yok. Ayrı bir boş dizine (`-B`) temiz yapılandırma da aynı paketi buldu.
- `cmake --build --preset dev --clean-first` → uyarısız
- `ctest --preset dev` → **79/79** (QA testleri dahil; atlanan yok)
  - `tst_http_client_qa` → 88/88 fonksiyon/satır · `tst_tmdb_client_qa` → 160/160
- Zamanlamaya duyarlı ağ testleri: `ctest --preset dev -R "tst_(http_client|tmdb_client|fake_services|rate_limiter)" --repeat until-fail:4 -j3`
  iki kez → 6/6 (her biri 4 tekrar, paralel yükte); flaky yok.
- ASan/UBSan (`build/asan`; `tst_http_client{,_qa}`, `tst_tmdb_client{,_qa}`, ikililer doğrudan da): bulgu yok (önceki turun taşma uyarısı gitti).
- `tools/lint.sh` → temiz.

**Önceki tur hatalarının durumu:**
1. `+`/`%41` arama metni bozulması → **düzeldi.** `searchTextArrivesIntact` (20 satır, iki anahtar türü) geçiyor; telde `+`→`%2B`, `%`→`%25`.
2. Çapraz origin yönlendirmede Bearer sızıntısı → **düzeldi.** Hiçbir 3xx izlenmiyor (aynı origin dahil); `crossOriginRedirectDoesNotLeakToken` geçiyor.
3. `Retry-After` taşması → **düzeldi.** `retryDelayDoesNotOverflow` geçiyor; UBSan temiz.

| Kriter | Sonuç | Test |
|---|---|---|
| UA, 10 sn zaman aşımı, hata sınıflandırma | PASS | tur 1 testleri (değişmedi, yeşil) |
| 429: Retry-After / üstel, ≤5 yeniden deneme | PASS | tur 1 testleri + `retryDelayDoesNotOverflow` + yeni `retryDelayProductionScaling` (üretim seçenekleri: 0/1/59/60/61/60000 sn, `int64 max-1`, boşluklu, `+5`, `int64 min`→üstel, başlıksız 5./7./100. deneme→16 sn/60 sn tavan, HTTP tarihi +30 sn/+2 sa/geçmiş/yıl 1) |
| Hız sınırı ≤20/sn | PASS | `everyOneSecondWindowHasAtMostTwenty`, `atMostTwentyRequestsPerSecond` (8 tekrar paralel yükte) |
| Taban URL'ler yapıcıdan/ortamdan; yalnız enjekte edilen tabana istek | PASS | tur 1 testleri + yeni `redirectsAreNeverFollowed` (300/301/302/303/307/308 × aynı/çapraz origin × api_key/Bearer = 24 satır: tek istek, yeniden deneme yok, hedefe 0 istek, `ServerError` + "redirect not followed" + durum kodu, `getJson` de aynı), `redirectAfter429IsNotFollowed`, `baseUrlVariants` (`/tmdb/3`, `/tmdb/3/`, yalnız host, `/`, derin önek × görsel tabanı `/tmdb-img` ve `/tmdb-img/`; sezon yolu, `imageUrl` `/p.jpg` ve `p.jpg`) |
| `eyJ` → Bearer, diğer → `api_key`; validateKey | PASS | tur 1 testleri + `everyEndpointSendsExactParameters` (Bearer'da `api_key` yok, `Authorization` tam; api_key'de başlık yok) |
| Uç noktalar + parametreler + arama metni kodlaması | PASS | yeni `everyEndpointSendsExactParameters` (2 anahtar × 5 dil [`tr`,`en`,boş,`pt-BR`,`de`] × 9 uç nokta + authentication + yıl 0/negatif atlanır + dil enjeksiyonu: telde **sıralı tam parametre listesi**; her ad/değer yalnız unreserved bayt ya da `%XX`; `include_image_language` `tr%2Cnull%2Cen` → `tr,null,en`; sezon 0 ve 2 yol parçasında), `searchTextEdgeCases` (emoji/ZWJ, birleşik aksan, CJK, sekme/satır sonu, `=;&&`, literal `%2C`/`%20`, `\[]{}|^``, boş, yalnız boşluk, 2800 karakter Türkçe+`+`+`%`; iki anahtar türü), `fakeServerStillMatchesStrictEncoding` (QUrlQuery tabanlı FakeTmdbServer `%2C`'yi `tr,null,en` okuyor; film/dizi/sezon/arama fixture'ları iki anahtar türünde eşleşiyor), `searchTextArrivesIntact` |
| Log hijyeni | PASS | tur 1 testleri + `redirectsAreNeverFollowed` (`makara.net.debug` açık: `Location` değeri/işaretçisi, anahtar, anahtar-son4 öneki, JWT gövdesi/imzası hiçbir log satırında ve `Error::detail`'de yok) + `unusualKeyIsEncodedAndRedacted` (`+ / = & % boşluk ğ #` içeren v3 anahtarı sunucuya birebir gidiyor, ham/percent-encoded hali logda ve hatada yok, `…wxyz` görünüyor) |
| FakeTmdbServer modları + görseller; fake_services | PASS | tur 1 testleri, `fakeServerStillMatchesStrictEncoding` |
| Eşzamanlılık, iptal, yıkım | PASS | tur 1 testleri; ASan temiz |

**Bulunan hatalar:** yok (kabul kriterlerini etkileyen).

**Notlar (hata değil, review/sonraki görevler için):**
- Taban URL'in kendi sorgusu düşüyor: `MAKARA_TMDB_BASE_URL=http://h/tmdb/3?proxy=1` → istek `/tmdb/3/genre/movie/list?api_key=…&language=tr-TR`
  (`proxy=1` sessizce yok; `QUrl::resolved` davranışı, tur 1'de de aynıydı). Kriter gerektirmiyor; yol öneki korunuyor. `baseUrlWithOwnQuery` davranışı belgeliyor.
- `Retry-After: 9223372036854775808` ve üstü (int64'e sığmayan) sayı geçersiz sayılıp üstel beklemeye (1 sn) düşüyor, tavana (60 sn) değil.
  UB yok, yeniden deneme sınırı (5) geçerli; RFC dışı değer olduğundan kabul edilebilir.
- `searchMovie("")`/yalnız boşluk istek gönderiyor (`query=`); TMDB bunu boş sonuç/422 ile yanıtlar. Çağıran (T-015) boş sorguyu göndermemeli.
- Uç noktaların `page` parametresi yok (TMDB varsayılanı 1); kriter istemiyor.
- Log satırlarında URL `redactUrl` ile yeniden kodlanıyor (`include_image_language=tr,null,en`); yalnız görüntü, teldeki kodlama değil.
- `tests/CMakeLists.txt`: `tst_main_window`/`tst_theme_tokens` `SOURCES`'una ilgisiz `support/ScriptedHttpServer.h` eklenmiş (zararsız, temizlenebilir).
- Bu turda eklenen QA testleri: `tst_http_client_qa` → `redirectsAreNeverFollowed`, `redirectAfter429IsNotFollowed`, `retryDelayProductionScaling`;
  `tst_tmdb_client_qa` → `everyEndpointSendsExactParameters`, `searchTextEdgeCases`, `fakeServerStillMatchesStrictEncoding`, `baseUrlVariants`,
  `baseUrlWithOwnQuery`, `unusualKeyIsEncodedAndRedacted`. Uygulama koduna dokunulmadı.

### Tur 1 (özet)
**Sonuç:** FAIL · `ctest --preset dev` → 77/79 (kırmızı: `tst_http_client_qa` 42/45, `tst_tmdb_client_qa` 33/36). Lint temiz;
geri kalan kriterler PASS (UA/zaman aşımı/sınıflandırma, hız sınırı, kimlik doğrulama, log hijyeni, sahte sunucu, eşzamanlılık/yıkım, ASan/LSan).
Hatalar:
1. v3 `api_key` yolunda arama metnindeki `+` boşluğa dönüşüyordu (sorgu `FullyDecoded` ile çözülüp yeniden kuruluyordu); `%41` gibi dizgiler iki yolda da çözülüyordu.
2. `QNetworkAccessManager` varsayılan yönlendirme politikasıyla 302'yi başka origin'e izleyip `Authorization: Bearer` başlığını taşıyordu.
3. `HttpClient::retryDelay()` çok büyük `Retry-After`'ta `qint64` çarpımını taşırıyordu (UBSan), tavan yerine 1 sn bekleme.
Notlar: sandbox DNS'i NXDOMAIN'i ~10 sn'de verdiğinden "host yok" testi 20 sn zaman aşımı kullanır; QNAM `Accept-Language` ekler (kişisel değil);
hız sınırı ölçümünde 150 ms varış toleransı.

## Review sonucu
**Sonuç:** APPROVE

Doğrulama (reviewer): `cmake --build --preset dev` uyarısız; `ctest --preset dev` yeşil (yalnız `-j8` paralel koşuda
`tst_database_perf` bir kez kırmızı, tek başına yeniden koşunca geçti: yük altında perf eşiği, T-013 ile ilgisiz);
`tools/lint.sh` temiz. Kabul kriterlerinin tamamı kodda ve testlerde karşılanıyor; QA tur 1 hataları (çift kodlama,
yönlendirme, taşma) doğru yerde ve doğru biçimde düzeltilmiş.

Güvenlik özeti: istekler yalnız enjekte edilen taban URL'e gidiyor; yönlendirme hiçbir koşulda izlenmiyor
(`ManualRedirectPolicy`), TLS/SSL yapılandırmasına dokunulmamış (gevşetme yok); User-Agent sabit, kişisel bilgi yok;
anahtar `api_key` ve `Authorization` yollarının ikisinde de `request.secrets`'e giriyor, log URL'i `redactUrl` +
`scrubSecrets`, `errorString()` içeren hata metni `scrubSecrets`'ten geçiyor; `setApiKey` logu yalnız son 4 karakter.
Fixture'lar uydurma görsel yolları, yeniden yazılmış kısa özetler ve 3 adet 20-32 px düz renkli PNG içeriyor (gerçek
TMDB görseli/uzun özet kopyası yok; birkaç kısa tagline gerçek, sorun değil). Sahte anahtar `test-key-0000`.

**Bulgular:**
- [minor] src/net/HttpClient.cpp:250-258 (`onFinished`, `status > 0` dalı): durum satırı geldikten sonra gövde
  aktarımı sırasında oluşan ağ hatası (gövdede `setTransferTimeout` aşımı → `OperationCanceledError`, bağlantı kopması →
  `RemoteHostClosedError`) `HttpStatusCodeAttribute` 200 olduğu için `classifyStatus(200)` = `ServerError` ("HTTP 200")
  olarak sınıflanıyor; `Timeout`/`Offline` olmalı. Kriter testleri (Slow modu başlıktan önce bekliyor) bunu yakalamıyor.
  → `status` 2xx iken (ya da genel olarak `reply->error()` HTTP durum kaynaklı değilken) `classifyNetworkError()`
  kullanılması; yavaş gövde senaryosuna test. T-015 bu iki hatayı aynı ele alıyorsa (sonra yeniden dene) etki düşük;
  T-015 başında düzeltilebilir.
- [minor] src/net/HttpClient.cpp:196 (`send`): çağıran `QFuture::cancel()` yaparsa yalnız henüz gönderilmemiş/yeniden
  denenecek istek düşüyor; uçuştaki `QNetworkReply` iptal edilmiyor (sonuç atılır ama istek tamamlanır). Şimdilik iptal
  istemci yıkımıyla yapılıyor ve belgelenmiş; T-015/T-041'de toplu iptal gerekirse `QFutureWatcher`/`promise` iptali
  izlenip `reply->abort()` çağrılmalı.
- [nit] tests/CMakeLists.txt:199 `tst_main_window`/`tst_theme_tokens` `SOURCES`'una ilgisiz `support/ScriptedHttpServer.h`
  eklenmiş (kapsam dışı, zararsız) → kaldırılsın.
- [nit] tests/CMakeLists.txt:16 `FutureWait.h` (QTest'e bağlı) "Core-only" `makara_test_support` listesinde; yalnız
  başlık olduğu için derlemeyi etkilemiyor, yorum ile çelişiyor.
- [nit] src/net/TmdbClient.cpp:124 `languageTag()`: bölgesiz bilinmeyen kod `xx-XX` üretir ("ja" → "ja-JA",
  "en" dışı birçok dilde yanlış bölge). Uygulama yalnız tr/en desteklediği için etkisiz; ileride dil eklenirse tablo.
- [nit] src/net/TmdbClient.cpp:144 `imageUrl()`: `filePath` TMDB'den geliyor ve `QUrl` göreli çözümlemesine giriyor
  (`?`/`#`/`..` içerirse sorgu/parça/üst dizin olarak yorumlanır; host'tan kaçamaz). T-015 ImageCache yerel dosya adını
  bu yoldan türetirken yol geçişine karşı ayrıca temizlemeli.

**Kullanıcının dikkatine:**
- Yeni geliştirme bağımlılığı: `qt6-websockets-dev` (Ubuntu `qt6-httpserver-dev` paketi bildirmediği halde
  `Qt6HttpServer` CMake paketi istiyor); CLAUDE.md ve `docs/04-architecture.md` kurulum listelerine eklendi. Yapılandırma
  artık `find_package(Qt6 REQUIRED COMPONENTS HttpServer)` ile bu paket olmadan durur. `Qt6::HttpServer` yalnız test
  hedeflerine bağlı; `makara` ikilisine değil (doğrulandı).
- Tasarımdan küçük sapmalar: mimarideki `images(kind, id, langs)` ayrı uç noktası yok (detayda
  `append_to_response=images`); `validateKey()` `QFuture<TmdbKeyStatus>` döner (hata kanalı yok); ErrorCode adları
  `ServerError`/`ParseError` (ADR-004'te `Server`/`Parse`); 3xx dahil diğer 4xx/3xx → `ServerError`. Mimari dokümanı
  T-013 sonrası senkronda güncellenmeli (`src/net/` "Planlı" yazıyor, taslak imza listesi).
- `MAKARA_TMDB_API_KEY` bu görevde okunmuyor (T-014); `fake_services` ile uçtan uca demo T-014 + T-015 gelince mümkün.

**Sonraki görevlere notlar:**
- T-014: anahtarı `AppContext::tmdb().setApiKey()` ile ver; `validateKey()` → US-001 mesajları. Anahtar ayarlanırken
  log yalnız son 4 karakter (mevcut). `MAKARA_TMDB_API_KEY` okuması burada.
- T-015: boş/yalnız boşluk sorguyu `searchMovie/searchTv`'ye gönderme (istek `query=` ile gidiyor); `page` parametresi yok
  (ilk sayfa yeterliyse sorun değil); yukarıdaki iki minor (gövde hatası sınıflandırması, uçuştaki isteğin iptali) ve
  `imageUrl`/yerel dosya adı temizliği.
- T-037: OpenSubtitles `Api-Key` başlığı ve oturum token'ı `HttpClient` tarafından otomatik gizli sayılmıyor (yalnız
  `api_key` sorgusu ve `Authorization`); `HttpRequest::secrets`'e açıkça eklenmeli ya da otomatik liste genişletilmeli.
  OpenSubtitles için ayrı `RateLimiter(1, 1000ms)`.
- Taban URL'in kendi sorgusu (`?proxy=1`) düşüyor (`QUrl::resolved`); ortam değişkeni yalnız test/demo için, kabul
  edilebilir. int64'e sığmayan `Retry-After` üstel beklemeye düşüyor (RFC dışı değer, kabul edilebilir).

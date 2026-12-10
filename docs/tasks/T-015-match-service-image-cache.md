# T-015: MatchService: TmdbMatcher, metadata kaydı, ImageCache, bekleyenleri yeniden deneme

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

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

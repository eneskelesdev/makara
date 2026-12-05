# T-013: HttpClient + TmdbClient + FakeTmdbServer + fake_services demo sunucusu

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

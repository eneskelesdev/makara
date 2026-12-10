# T-037: OpenSubtitlesClient + OsHash + FakeOpenSubtitlesServer

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 9
- **Story:** US-026, US-027 (Should)
- **Bağımlılık:** T-013

## Hedef
OpenSubtitles REST API istemcisini (giriş, kota, arama, indirme), dosya özeti (hash) hesaplamasını ve sahte sunucuyu yaz.

## Kabul kriterleri
- [ ] `OsHash::compute(path)` OpenSubtitles hash algoritmasını uygular (dosya boyutu + ilk ve son 64 KiB'nin 64-bit toplamı); bilinen test vektörüyle (OpenSubtitles belgesindeki örnek) ve küçük dosya (<128 KiB) kenar durumuyla birim testli; worker thread'de çalışır.
- [ ] `OpenSubtitlesClient` taban URL'yi yapıcıdan alır (üretim `https://api.opensubtitles.com/api/v1`, ortamda `MAKARA_OPENSUBTITLES_BASE_URL`), her istekte `Api-Key` ve `User-Agent: Makara v<sürüm>` gönderir; hız sınırı saniyede 1 istek.
- [ ] `login(user, pass)` → token + `allowed_downloads/remaining_downloads`; hatalı kullanıcı/şifre (401) ve hatalı API anahtarı (403 ya da servis mesajı) ayrı hata türleri döner (sahte sunucu testi).
- [ ] `search({moviehash, tmdb_id | parent_tmdb_id + season_number + episode_number | query}, languages)` sonuçları dil, sürüm/dosya adı, indirme sayısı, `moviehash_match`, `file_id` ile ayrıştırır.
- [ ] `download(file_id)` → indirme bağlantısı + kalan kota; bağlantıdan dosya indirilir; kota doldu (406 / `remaining=0`) durumunda sıfırlanma zamanı (`reset_time_utc`) ile `QuotaExceeded` döner.
- [ ] `FakeOpenSubtitlesServer` modları: `Normal`, `BadCredentials`, `BadApiKey`, `QuotaExceeded`, `Empty`, `Timeout`; fixture'lar `tests/fixtures/opensubtitles/`; `fake_services` yürütülebilirine eklenir.
- [ ] Şifre, token ve API anahtarı loglarda görünmez (LogCapture testi).

## Teknik notlar
- ADR-004, ADR-007. API belgeleri: opensubtitles.com REST v1 (`/login`, `/subtitles`, `/download`, `/infos/user`). Güncel şema developer tarafından belgeden doğrulanır; fixture'lar ona göre.
- Token bellek içinde tutulur, diske yazılmaz.

## Muhtemel dosyalar
- `src/core/OsHash.{h,cpp}`
- `src/net/OpenSubtitlesClient.{h,cpp}`
- `tests/support/FakeOpenSubtitlesServer.{h,cpp}`
- `tests/fixtures/opensubtitles/*.json`
- `tests/unit/tst_os_hash.cpp`
- `tests/integration/tst_opensubtitles_client.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-013 review) OpenSubtitles `Api-Key` başlığı ve oturum token'ı otomatik gizli sayılmaz; her istekte `HttpRequest::secrets`'e ekle (log/hata maskeleme buna dayanır). Ayrı bir `RateLimiter(1, 1000ms)` kullan. `HttpClient` yönlendirme izlemez (3xx → `ServerError`); OpenSubtitles indirme bağlantısı yönlendirme kullanıyorsa ayrı ele al.
- (T-014 review) Aynı `SecretStore` (`FallbackSecretStore`: keychain, olmazsa 0600 `secrets.ini`) kullanılır.
- (T-014 yeniden review, nit) `src/platform/FallbackSecretStore.cpp:57-67`: dosyadaki eski değer keychain'e taşınırken aynı anda yeni bir kayıt yapılırsa yeni değer ezilebilir (dar yarış). OpenSubtitles bilgileri de bu yolu kullanacağı için burada kapat.
- (T-014 yeniden review, nit) `src/platform/FileSecretStore.cpp:101-129,174-188`: yeniden yazımda tanınmayan satırlar düşüyor; `isValidKey` `;`/`#` ile başlayan adı kabul ediyor ama okuyucu yorum sayıyor. Yeni anahtar adı eklerken dikkat.

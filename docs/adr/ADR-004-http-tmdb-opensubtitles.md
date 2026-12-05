# ADR-004: HTTP ve dış servisler: QNetworkAccessManager, enjekte edilebilir taban URL, sahte sunucu

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
TMDB (metadata, görseller) ve OpenSubtitles (altyazı) REST API'leri kullanılacak. İstek sınırlarına uyulmalı,
429'da geri çekilip yeniden denenmeli (NFR-10), kişisel bilgi içermeyen User-Agent gönderilmeli. Kabul kriterleri
otomatik test edilebilmeli: ağ yok, geçersiz anahtar, sonuç yok, kota doldu, 429 gibi durumlar tekrarlanabilir olmalı.

## Karar
- **HTTP:** Qt Network `QNetworkAccessManager` (async, olay döngüsüyle uyumlu). Tek paylaşılan QNAM, `HttpClient`
  ince sarmalayıcısı: zaman aşımı (`setTransferTimeout`, varsayılan 10 sn), JSON çözme, hata sınıflandırma
  (`NetworkError::Offline | Timeout | Unauthorized | NotFound | RateLimited | Server | Parse`), 429 / `Retry-After`
  ile üstel geri çekilme (en fazla 5 deneme), istek hızı sınırlayıcı (TMDB: en fazla 20 istek/sn; OpenSubtitles: 1 istek/sn).
- **Taban URL'ler enjekte edilir:** `TmdbClient(HttpClient&, QUrl apiBase, QUrl imageBase)`. Üretimde
  `https://api.themoviedb.org/3` ve `https://image.tmdb.org/t/p/`; testlerde ve elle denemede
  `MAKARA_TMDB_BASE_URL`, `MAKARA_TMDB_IMAGE_BASE_URL`, `MAKARA_OPENSUBTITLES_BASE_URL` ile yerel sahte sunucu.
- **TMDB kimlik doğrulama:** Anahtar `eyJ` ile başlıyorsa v4 "Read Access Token" → `Authorization: Bearer`;
  değilse v3 API key → `api_key` sorgu parametresi. Doğrulama: `GET /authentication` (v3/v4 ikisinde de çalışır).
  Logda URL yazılırken `api_key` maskelenir (son 4 karakter).
- **Dil:** `language=tr-TR` / `en-US`; görsel dili için `include_image_language=<tr|en>,null,en`.
- **Sahte sunucu:** Testlerde `QHttpServer` (paket `qt6-httpserver-dev`) ile `tests/support/FakeTmdbServer` ve
  `FakeOpenSubtitlesServer`; yanıtlar `tests/fixtures/tmdb/*.json` ve `tests/fixtures/opensubtitles/*.json`
  dosyalarından. Senaryo seçimi: sunucu nesnesine programatik olarak (ör. `server.setMode(Mode::RateLimitOnce)`).
- **Ağ ayrıştırma ve karar mantığı HTTP'den ayrıdır:** `TmdbMatcher` (aday seçimi, yıl kuralı, belirsizlik)
  saf fonksiyondur; JSON fixture'larla birim test edilir.
- **User-Agent:** `Makara/<sürüm> (Linux; +GPL-3.0)`; kişisel bilgi yok. OpenSubtitles için ayrıca `Api-Key` başlığı.

## Değerlendirilen alternatifler
- **libcurl / cpr:** Ek bağımlılık ve kendi thread modeli; Qt olay döngüsüyle entegrasyon ek iş.
- **QNAM'ı alt sınıflayıp sahte yanıt dönmek:** Mümkün ama HTTP katmanını (başlıklar, durum kodları, zaman aşımı) test etmez.
- **Gerçek TMDB'ye karşı test:** Anahtar ve ağ gerektirir, kararsız. Sadece elle duman testi (opsiyonel, `ctest -L live`).

## Sonuçlar (artı/eksi)
- Artı: Tüm hata senaryoları ağsız, deterministik test edilir.
- Artı: Kullanıcı da sahte sunucuyla uygulamayı deneyebilir (anahtar olmadan demo).
- Eksi: Fixture JSON'ları gerçek API şemasıyla uyumlu tutulmalı; ilk fixture'lar TMDB/OpenSubtitles belgelerinden alınır.

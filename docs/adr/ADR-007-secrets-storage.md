# ADR-007: Gizli bilgiler: QtKeychain (Secret Service / GNOME Keyring), 0600 dosya yedeği, ortam değişkeni

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
TMDB API anahtarı ve OpenSubtitles kimlik bilgileri (API anahtarı, kullanıcı adı, şifre) repoya, loglara, hata
mesajlarına yazılmamalı; yalnızca dosya sahibinin okuyabileceği şekilde saklanmalı (NFR-07, US-001, US-026).
US-001: anahtar ortam değişkeninden de verilebilmeli; ayar ortam değişkeninden önceliklidir.
Ortam: GNOME, `libsecret-1-0` kurulu, GNOME Keyring oturumla açılıyor.

## Karar
- **Birincil depo:** **QtKeychain** (`qtkeychain-qt6-dev 0.15`), Linux'ta Secret Service (libsecret → GNOME Keyring).
  Servis adı `makara`, anahtarlar: `tmdb/api_key`, `opensubtitles/api_key`, `opensubtitles/username`, `opensubtitles/password`.
  QtKeychain işleri async'tir; `SecretStore` arayüzü async API sunar (`read(key, callback)`, `write`, `remove`).
- **Yedek depo:** Secret Service erişilemezse (keyring yok/kilitli/reddedildi) `~/.config/makara/secrets.ini`
  dosyasına yazılır; dosya `0600` izinle oluşturulur (`QFile::setPermissions(ReadOwner|WriteOwner)`), izinler her
  okumada doğrulanır, geniş izinliyse düzeltilir ve uyarı loglanır. Ayarlar ekranında "Anahtar zinciri kullanılamıyor,
  bilgiler yalnızca sizin okuyabileceğiniz bir dosyada saklanıyor" bilgisi gösterilir.
  (Bu metin yeni bir arayüz metnidir; i18n kataloğuna eklenir.)
- **Ortam değişkeni:** `MAKARA_TMDB_API_KEY`. Öncelik: depodaki ayar > ortam değişkeni > yok. Ayarlar ekranı kaynağı
  gösterir ("Ortam değişkeninden okunuyor"). OpenSubtitles için ortam değişkeni yok (PRD istemiyor).
- **Arayüz:** `SecretStore` (abstract) → `KeychainSecretStore`, `FileSecretStore`, `FallbackSecretStore`
  (önce keychain, hata olursa dosya), testlerde `InMemorySecretStore`.
- **Log hijyeni:** `redactSecret(QString) → "…abcd"` yardımcı fonksiyonu; `HttpClient` URL loglarken `api_key`,
  `Authorization`, `Api-Key`, `password` alanlarını maskeler. Birim testi: bir `LogCapture` mesaj yakalayıcısı ile
  tam anahtarın hiçbir log satırında geçmediği doğrulanır.
- **Repo hijyeni:** `.gitignore` `secrets.ini`, `.env*` içerir. Testler sahte anahtar kullanır (`test-key-0000`).

## Değerlendirilen alternatifler
- **Sadece 0600 ayar dosyası:** Basit, NFR-07'yi karşılar; ama düz metin. Keychain yokken yedek olarak tutuldu.
- **libsecret'i doğrudan kullanmak:** QtKeychain aynı şeyi Qt dostu ve platformlar arası yapıyor.
- **Uygulamaya gömülü anahtar:** G1 kararı gereği yok (kullanıcının kendi anahtarı).

## Sonuçlar (artı/eksi)
- Artı: GNOME'da gizli bilgiler şifreli anahtar zincirinde; ayarlar dosyası paylaşılsa bile sızmaz.
- Eksi: Async okuma: uygulama açılışında anahtar okunana kadar TMDB işleri bekler (başlangıç sırası `AppContext`'te).
- Eksi: Keyring kilitliyse GNOME parola isteyebilir; bu durum yedek depoya düşmez (kullanıcı iptal ederse düşer).

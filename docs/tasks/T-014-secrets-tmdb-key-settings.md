# T-014: SecretStore + TMDB anahtarı ayarı + ortam değişkeni + uyarı şeridi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-001, NFR-07
- **Bağımlılık:** T-010, T-013

## Hedef
TMDB API anahtarını güvenli saklayan `SecretStore` katmanını (QtKeychain, 0600 dosya yedeği) ve Ayarlar > TMDB
ekranını yaz: "Kaydet ve test et", ortam değişkeni desteği, anahtar yokken ana sayfa uyarı şeridi.

## Kabul kriterleri
- [ ] `SecretStore` arayüzü + `KeychainSecretStore` (QtKeychain, servis `makara`, anahtar `tmdb/api_key`), `FileSecretStore` (`<config>/secrets.ini`, oluştururken ve her okumada `0600`; daha geniş izin bulunursa düzeltip uyarı loglar), `FallbackSecretStore` (keychain hata verirse dosyaya düşer), `InMemorySecretStore` (test). Dosya izin testi ve fallback testi geçer.
- [ ] Ayarlar > TMDB: anahtar alanı (maskeli gösterim), "Kaydet ve test et"; geçerli anahtarla ≤10 sn içinde "Doğrulandı" mesajı ve anahtar kalıcı (uygulama yeniden başlatılınca hâlâ tanımlı) — sahte sunucu ile QML+entegrasyon testi.
- [ ] Geçersiz anahtarda "Anahtar geçersiz" hatası, anahtar kaydedilmez (önceki değer korunur).
- [ ] Ağ yokken (sahte sunucu kapalı/ulaşılamaz) anahtar kaydedilir ve "Doğrulanamadı, ağ yok" uyarısı gösterilir.
- [ ] Ayarlarda anahtar yok ve `MAKARA_TMDB_API_KEY` dolu → o anahtar kullanılır, Ayarlar'da "Ortam değişkeninden okunuyor" ibaresi görünür; ikisi de doluysa ayardaki kullanılır (birim test: `TmdbKeyProvider` öncelik kuralı).
- [ ] Anahtar hiçbir kaynakta yokken ana sayfada "TMDB anahtarı yok" uyarı şeridi (`banner_nokey`) ve "Ayarlara git" butonu görünür (Ayarlar > TMDB'yi açar); uygulama çalışmaya devam eder.
- [ ] Anahtar yeni doğrulandığında `TmdbKeyProvider.keyBecameValid()` sinyali yayılır (T-015 bekleyen eşleştirmeleri buna bağlar).
- [ ] Hiçbir log satırında, hata mesajında veya QML'e açılan özellikte tam anahtar yoktur; QML yalnızca `maskedKey` (`••••abcd`) görür (LogCapture testi).
- [ ] Keychain kullanılamıyorsa Ayarlar'da "Anahtar zinciri kullanılamıyor; bilgiler yalnızca sizin okuyabileceğiniz bir dosyada saklanıyor" bilgisi gösterilir.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] GNOME'da anahtarı kaydet; `seahorse` (Parolalar ve Anahtarlar) içinde `makara` girdisi görünür; `~/.config/makara/` altında düz metin anahtar yoktur.

## Teknik notlar
- ADR-007. `find_package(Qt6Keychain REQUIRED)` (paket `qtkeychain-qt6-dev`), hedef `Qt6Keychain::Qt6Keychain`. QtKeychain işleri async (`QKeychain::ReadPasswordJob`).
- Açılışta anahtar okuma async; `AppContext` anahtar hazır olana kadar eşleştirmeyi başlatmaz.
- Tasarım: `s08-settings.html` (TMDB bölümü durumları), `s02-home.html#nokey`.
- Keychain'i testte kullanma (D-Bus oturumu yok); testler `InMemorySecretStore`/`FileSecretStore` ile.

## Muhtemel dosyalar
- `src/platform/SecretStore.h`
- `src/platform/KeychainSecretStore.{h,cpp}`
- `src/platform/FileSecretStore.{h,cpp}`
- `src/platform/FallbackSecretStore.{h,cpp}`
- `src/library/TmdbKeyProvider.{h,cpp}`
- `src/ui/TmdbSettingsViewModel.{h,cpp}`
- `qml/pages/settings/TmdbSection.qml`
- `tests/support/InMemorySecretStore.{h,cpp}`
- `tests/unit/tst_tmdb_key_provider.cpp`
- `tests/integration/tst_secret_store.cpp`
- `tests/qml/tst_TmdbSection.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-013 review) Anahtarı `AppContext::tmdb().setApiKey()` ile ver; `MAKARA_TMDB_API_KEY` ortam değişkenini burada oku (T-013 AppContext'e anahtar koymadı; anahtarsız TMDB çağrıları istek göndermeden `Unauthorized` döner). Doğrulama `TmdbClient::validateKey()` → `QFuture<TmdbKeyStatus>` (Valid/Invalid/NetworkUnavailable).

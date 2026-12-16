# T-038: Ayarlar > Altyazılar: OpenSubtitles hesabı ve altyazı dil sırası

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 9
- **Story:** US-026, US-013 (dil sırası)
- **Bağımlılık:** T-037, T-014

## Hedef
Kullanıcı OpenSubtitles API anahtarı, kullanıcı adı ve şifresini girip test edebilsin; altyazı dil tercih sırasını düzenleyebilsin.

## Kabul kriterleri
- [ ] Ayarlar > Altyazılar'da API anahtarı, kullanıcı adı, şifre (maskeli) alanları ve "Kaydet ve test et" bulunur; geçerli bilgilerle ≤10 sn içinde "Giriş başarılı" ve "Bugün kalan: N" görünür (sahte sunucu testi).
- [ ] Hatalı kullanıcı adı/şifre veya API anahtarında hangi bilginin hatalı olduğu (servis belirtiyorsa) gösterilir ve bilgiler kaydedilmez.
- [ ] Bilgiler `SecretStore`'da (`opensubtitles/*`) saklanır; yeniden başlatmada tanımlıdır; şifre loglarda ve ekranda düz metin görünmez.
- [ ] "Hesabı kaldır" onaylanınca saklanan tüm OpenSubtitles bilgileri silinir (test: SecretStore boş).
- [ ] Altyazı dil tercih sırası düzenlenebilir (dil ekle/kaldır, yukarı/aşağı taşı); varsayılan Türkçe, İngilizce; QSettings `subtitles/languages`; arayüz dilinden bağımsız; bu sıra otomatik iz seçiminde (T-025) ve aramada (T-039) kullanılır (test: sıra değişince mpv `slang` güncellenir).

## Teknik notlar
- Tasarım: `s08-settings.html` (Altyazılar bölümü durumları).
- Dil listesi: ISO 639-2 kodları (mpv `tur`, `eng`) ↔ ISO 639-1 (OpenSubtitles `tr`, `en`) eşlemesi `TrackNames`'te.

## Muhtemel dosyalar
- `qml/pages/settings/SubtitlesSection.qml`
- `src/ui/SubtitleSettingsViewModel.{h,cpp}`
- `src/library/OpenSubtitlesAccount.{h,cpp}`
- `tests/qml/tst_SubtitlesSection.qml`
- `tests/integration/tst_opensubtitles_account.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-035) OpenSubtitles özelliği gelince `AppInfo::kOpenSubtitles` `true` yapılır (Hakkında ekranındaki atıf);
  `tst_AboutSection` buna göre güncellenir.
- (T-037) `OpenSubtitlesClient` henüz `AppContext`'te değil: `OpenSubtitlesClient(http, OpenSubtitlesClient::baseFromEnvironment())`.
  Gerçek hesapla giriş, hatalı şifre ve hatalı API anahtarı denenmeli (API şeması resmi belgeden doğrulanamadı).

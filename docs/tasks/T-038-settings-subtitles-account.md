# T-038: Ayarlar > Altyazılar: OpenSubtitles hesabı ve altyazı dil sırası

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 9
- **Story:** US-026, US-013 (dil sırası)
- **Bağımlılık:** T-037, T-014

## Hedef
Kullanıcı OpenSubtitles API anahtarı, kullanıcı adı ve şifresini girip test edebilsin; altyazı dil tercih sırasını düzenleyebilsin.

## Kabul kriterleri
- [x] Ayarlar > Altyazılar'da API anahtarı, kullanıcı adı, şifre (maskeli) alanları ve "Kaydet ve test et" bulunur; geçerli bilgilerle ≤10 sn içinde "Giriş başarılı" ve "Bugün kalan: N" görünür (sahte sunucu testi).
- [x] Hatalı kullanıcı adı/şifre veya API anahtarında hangi bilginin hatalı olduğu (servis belirtiyorsa) gösterilir ve bilgiler kaydedilmez.
- [x] Bilgiler `SecretStore`'da (`opensubtitles/*`) saklanır; yeniden başlatmada tanımlıdır; şifre loglarda ve ekranda düz metin görünmez.
- [x] "Hesabı kaldır" onaylanınca saklanan tüm OpenSubtitles bilgileri silinir (test: SecretStore boş).
- [x] Altyazı dil tercih sırası düzenlenebilir (dil ekle/kaldır, yukarı/aşağı taşı); varsayılan Türkçe, İngilizce; QSettings `subtitles/languages`; arayüz dilinden bağımsız; bu sıra otomatik iz seçiminde (T-025) ve aramada (T-039) kullanılır (test: sıra değişince mpv `slang` güncellenir).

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
- `OpenSubtitlesAccountService` (hesabın tek sahibi; `SecretStore` `opensubtitles/*`), `SubtitleSettingsViewModel` (QML singleton
  `SubtitleSettings`), `SubtitleLanguages` (QSettings `subtitles/languages`), `SubtitlesSection.qml`. Sınıf adı `OpenSubtitlesAccount`
  değil, çünkü istemcide aynı adlı bir değer tipi var. `AppInfo::kOpenSubtitles` `true`.
- Bilgiler yalnızca giriş başarılı olursa saklanır. Ağ yoksa da saklanmaz (TMDB anahtarından farklı; tasarımda tanımlı değildi).
  Boş bırakılan alan kayıtlı değeri kullanır. Yazma yarıda kalırsa eski bilgiler geri yazılır.
- Dil sırası en az bir dil içerir. Değişiklik sonraki açılan dosyada `slang` olarak mpv'ye gider (test sahte motorla yapılan çağrıyı
  doğrular; gerçek mpv'de dil tercihinin etkisi `tst_external_subtitles::preferredLanguages`ta).
- `ContextMenu` pencereye sığmayan listede artık kayar (dil ekleme menüsü 31 dil).

### Elle doğrulama (kullanıcı)
- [ ] Gerçek hesapla: doğru bilgiler, yanlış şifre, yanlış API anahtarı; her birinde doğru mesaj çıkmalı.
- [ ] Uygulamayı yeniden aç: hesap hâlâ tanımlı.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-035) OpenSubtitles özelliği gelince `AppInfo::kOpenSubtitles` `true` yapılır (Hakkında ekranındaki atıf);
  `tst_AboutSection` buna göre güncellenir.
- (T-037) `OpenSubtitlesClient` henüz `AppContext`'te değil: `OpenSubtitlesClient(http, OpenSubtitlesClient::baseFromEnvironment())`.
  Gerçek hesapla giriş, hatalı şifre ve hatalı API anahtarı denenmeli (API şeması resmi belgeden doğrulanamadı).

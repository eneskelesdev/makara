# T-035: Hakkında ekranı: TMDB atfı, sürüm, lisans ve bileşenler

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-025
- **Bağımlılık:** T-010

## Hedef
Ayarlar > Hakkında TMDB'nin istediği atfı, uygulama sürümünü, lisansı ve başlıca açık kaynak bileşenleri göstersin.

## Kabul kriterleri
- [x] Hakkında bölümünde TMDB'nin resmi logosu (`assets/tmdb/`, TMDB logo kurallarına uygun boyut/renk) ve İngilizce sabit "This product uses the TMDB API but is not endorsed or certified by TMDB." cümlesi görünür; cümle her iki arayüz dilinde İngilizce kalır (QML testi TR ve EN).
- [x] Uygulama adı, sürüm (`AppInfo`), lisans adı ("GPL-3.0-or-later") ve lisans metnine bağlantı (yerel `LICENSE` ya da gnu.org) görünür.
- [x] Başlıca bileşenler listesi `THIRD_PARTY.md` ile aynı içerikte (Qt, libmpv/mpv, FFmpeg, MpvQt, QtKeychain, SQLite, libudev, Lucide) adı + lisansıyla görünür (test: liste ile dosya senkron — tek kaynaktan, ör. derleme zamanında gömülen JSON).
- [x] OpenSubtitles özelliği derlemede etkinse (Batch 9 sonrası) OpenSubtitles atfı da görünür; şimdilik koşullu blok ve test bayrağı.

## Teknik notlar
- Tasarım: `s08-settings.html` (Hakkında). TMDB logosu TMDB'nin resmi "logos" sayfasından alınır (lisans/kullanım koşulları THIRD_PARTY.md'ye not edilir).
- TMDB cümlesi `i18n_check` izin listesindedir (ADR-008).

## Muhtemel dosyalar
- `qml/pages/settings/AboutSection.qml`
- `assets/tmdb/tmdb-logo.svg`
- `src/app/ThirdParty.{h,cpp}`
- `THIRD_PARTY.md`
- `tests/qml/tst_AboutSection.qml`

---
## Developer notları
- `AboutSection.qml` + `AboutInfo` (QML tekili `About`): bileşen listesi `THIRD_PARTY.md`'nin kendisinden okunur (dosya kaynak
  olarak gömülür), ayrı liste yok. Parantez içindeki açıklamalar ekranda gösterilmez.
- Logo: TMDB'nin "Primary short (blue)" SVG'si, kullanıcı onayıyla resmi siteden indirildi, değiştirilmedi.
- "Lisans metni" düğmesi gnu.org'daki GPL-3.0 sayfasını tarayıcıda açar; uygulamanın kendisi istek atmaz.
- OpenSubtitles atfı `AppInfo::kOpenSubtitles` ile açılır (şimdi `false`; T-038'de `true` yapılacak).
- `Wordmark.qml` üst çubuktan ayrıldı, iki yerde kullanılıyor.
- Testler: `tst_about_info`, `tst_AboutSection`. Elle doğrulama: "Lisans metni" tarayıcıyı açıyor mu.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

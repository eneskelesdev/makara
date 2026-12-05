# T-035: Hakkında ekranı: TMDB atfı, sürüm, lisans ve bileşenler

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-025
- **Bağımlılık:** T-010

## Hedef
Ayarlar > Hakkında TMDB'nin istediği atfı, uygulama sürümünü, lisansı ve başlıca açık kaynak bileşenleri göstersin.

## Kabul kriterleri
- [ ] Hakkında bölümünde TMDB'nin resmi logosu (`assets/tmdb/`, TMDB logo kurallarına uygun boyut/renk) ve İngilizce sabit "This product uses the TMDB API but is not endorsed or certified by TMDB." cümlesi görünür; cümle her iki arayüz dilinde İngilizce kalır (QML testi TR ve EN).
- [ ] Uygulama adı, sürüm (`AppInfo`), lisans adı ("GPL-3.0-or-later") ve lisans metnine bağlantı (yerel `LICENSE` ya da gnu.org) görünür.
- [ ] Başlıca bileşenler listesi `THIRD_PARTY.md` ile aynı içerikte (Qt, libmpv/mpv, FFmpeg, MpvQt, QtKeychain, SQLite, libudev, Lucide) adı + lisansıyla görünür (test: liste ile dosya senkron — tek kaynaktan, ör. derleme zamanında gömülen JSON).
- [ ] OpenSubtitles özelliği derlemede etkinse (Batch 9 sonrası) OpenSubtitles atfı da görünür; şimdilik koşullu blok ve test bayrağı.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

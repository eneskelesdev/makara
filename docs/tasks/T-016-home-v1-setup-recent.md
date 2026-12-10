# T-016: Ana sayfa v1: kurulum/boş durum, tarama ilerlemesi, öne çıkan alan, Son eklenenler

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-005, US-002 (boş durum), US-003 (ilerleme), US-004 (yer tutucu)
- **Bağımlılık:** T-009, T-015

## Hedef
Batch 3'ün denenebilir çıktısı: boş kütüphanede kurulum ekranı (S-01), klasör eklenince tarama ilerlemesi, ardından
öne çıkan alan ve TMDB posterleriyle dolan "Son eklenenler" rafı. Poster bileşeninin temel hali burada yazılır; hover/odak
ve rozet durumları T-018'de tamamlanır.

## Kabul kriterleri
- [ ] Kütüphanede klasör yokken ana sayfa S-01 kurulum ekranını gösterir: açıklama, TMDB adımı (anahtar varsa "tamam" durumu, yoksa "Anahtarı gir" → Ayarlar > TMDB), "Kütüphane klasörü ekle" butonu (klasör seçici → FolderService.addFolder); hatalar toast olarak (`err_folder_dup`, `err_folder_read`).
- [ ] Tarama sürerken ilerleme kartı "N / M dosya" (`scan_progress`, sayılar `Fmt.count`) ve "şu ana kadar N öğe eklendi" (çoğul) görünür; üst çubukta durum hapı görünür, bitince kaybolur.
- [ ] Kütüphanede en az bir öğe varken üstte öne çıkan alan: arka plan görseli (yoksa `surface-2→bg-base` gradient), scrim gradient'leri, başlık (hero tipografisi, <1440 genişlikte küçük), yıl, kısa özet (3 satır, elide), "Oynat" ve "Detaylar" butonları. Bu görevde seçim kuralı "Son eklenenler"in ilk öğesi (İzlemeye devam et kuralı T-028'de eklenir).
- [ ] "Son eklenenler" rafı eklenme tarihine göre en yeni 20 öğeyi (film veya dizi; dizi en son eklenen bölümüne göre) 2:3 posterlerle yatay listeler; eşleşmemiş (`unmatched`) öğeler rafta görünmez, `pending` öğeler yer tutucu posterle görünür (DB fixture ile QML testi).
- [ ] Poster v1: görsel (`Image`, `asynchronous: true`, `sourceSize` poster boyutu, `cache: true`) + görsel yoksa yer tutucu (surface-2 zemin, film/dizi ikonu, başlık); tıklanınca `Router.openMovie/openSeries` (detay sayfaları T-020/T-021'e kadar yer tutucu).
- [ ] "Oynat" film için oynatıcıyı (T-005 sayfası) dosyayla açar; dizi için ilk bölümü açar.
- [ ] Sıcak önbellekle 2.000 öğelik DB'de ana sayfa açılışı (QML yüklendi → ilk raf modeli dolu) ≤2 sn (`perf` QML testi ya da C++ zamanlaması).
- [ ] Kütüphane boşken ve dolu iken iki dilde 1024×640'ta metinler taşmaz (QML testi: ilgili `Text` öğelerinde `truncated` yalnızca elide izinli olanlarda).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek TMDB anahtarıyla gerçek bir klasör ekle: posterler indirilir, "Son eklenenler" dolar; interneti kapatıp uygulamayı yeniden açınca posterler yine görünür.

## Teknik notlar
- Tasarım: `docs/design/prototype/s01-setup.html`, `s02-home.html` (normal, yükleniyor, tarama, TMDB anahtarı yok). Ölçüler `docs/03-design.md` "Pencere boyutu ve uyarlama" tablosu.
- `Library` singleton'ı (C++) `homeHero`, `recentModel`, `scanState` sağlar; QML yalnızca bağlar. Ayrıntılı modeller T-017'de genişletilir; bu görev `recentModel`'i ve hero'yu yazar.
- Görseller `file://` + `images/` yolu (`AppPaths`).

## Muhtemel dosyalar
- `qml/pages/HomePage.qml`
- `qml/pages/SetupView.qml`
- `qml/components/Hero.qml`
- `qml/components/Poster.qml`
- `qml/components/Shelf.qml`
- `qml/components/ScanProgressCard.qml`
- `src/ui/HomeViewModel.{h,cpp}`
- `src/ui/RecentShelfModel.{h,cpp}`
- `tests/qml/tst_HomePage.qml`
- `tests/support/LibraryFixtureBuilder.{h,cpp}`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-008 review) `AppIcon` her ikon için bir `MultiEffect` kullanıyor; poster ızgarasında yüzlerce örnekte maliyetli olabilir, ölç.
- (T-010 QA/review, minor) `qml/components/Toast.qml:22-33`: `show()` çevrilmiş metni sabit yazıyor; açık toast dil değişince çevrilmiyor (US-034). Toast'u ilk kullanan görev bu (`err_folder_dup`, `err_folder_read`). Öneri: `show()` metin yerine kimlik + argüman alsın, metin `LanguageManager.revision`'a bağlı kurulsun. Düzelince `tests/qml/tst_SettingsQa.qml:278`'deki `expectFail` satırını kaldır. T-025 de aynı API'yi kullanacak.
- (T-012 review) İlerleme göstergesi `Scanner.scanState` (`running`, `folderName`, `done`, `total`, `queued`) okur; `total` 0 iken belirsiz gösterge. `ScanState`'in `MEMBER` özellikleri QML'den yazılabilir görünüyor (kopya, servisi etkilemez): QML'de yazma.
- (T-012 review, minor) Birikmiş sonuç olayları aynı olay döngüsü turunda art arda birden çok transaction yazabilir (`ScanService.cpp:230-263`); 1.000 dosyada en uzun boşluk 17 ms. Büyük gerçek arşivle ilk taramada arayüz akıcılığını gözle kontrol et.
- (T-014 review) Ana sayfa yeniden yazılırken `AppPage.header` yuvası ve `noKeyBanner` korunmalı; offline/uuid şeritleri de aynı yuvaya girer.
- (T-015 review) Görsel kolonları `images/`'a göreli yol tutar ("posters/abc.jpg"); `ImageCache::absolutePath()` / `imagesDir` ile çöz. Boş değer → yer tutucu. Bekleyen (`pending`) öğe `parsedTitle` + yer tutucu posterle gösterilir (T-015 AC 6'nın UI kısmı).
- (T-015 review) Eşleştirme ilerlemesi için `Matcher.matchState {running, done, total}` hazır.

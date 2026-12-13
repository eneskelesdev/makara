# T-019: Filmler ve Diziler ızgara sayfaları

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-006, US-017 (rozet), US-021 (örtü)
- **Bağımlılık:** T-017, T-018

## Hedef
Üst gezinmedeki Filmler ve Diziler sekmeleri tüm kütüphaneyi poster ızgarası olarak, sıralama seçenekleriyle göstersin.

## Kabul kriterleri
- [ ] "Filmler" tüm filmleri, "Diziler" her diziyi tek poster olarak ızgarada listeler; başlıkta sayı ("N film" / "N dizi", çoğul ID'leri).
- [ ] Sıralama menüsü: "Başlık (A–Z)" (varsayılan), "Son eklenen", "Yıl"; seçim anında uygulanır ve sayfa oturum boyunca hatırlanır.
- [ ] Izgara sütun sayısı pencere genişliğine göre uyarlanır (`GridView` hücre genişliği poster boyutu + 16 aralık); poster oranı 2:3 bozulmaz (QML testi 1024 ve 1920 genişlikte sütun sayısı ve oran).
- [ ] İzlenmiş filmde onay rozeti, kısmen izlenmişte ilerleme çizgisi görünür; çevrimdışı klasördeki öğeler örtü + rozetle görünür.
- [ ] Film/dizi yoksa "Henüz film yok" / "Henüz dizi yok" boş durumu + "Klasörleri yönet" (Ayarlar > Kütüphane).
- [ ] Yükleme sırasında skeleton ızgara.
- [ ] 2.000 öğede sayfa açılışı ≤1 sn (QML perf testi: `Router.openBrowse` → `GridView.count` doluyken geçen süre).
- [ ] Klavye: ok tuşlarıyla ızgarada gezinme, Enter detay, Esc geri; posterden detaya gidip geri dönünce kaydırma konumu korunur.

## Teknik notlar
- Tasarım: `s03-browse.html` (filmler, diziler, sıralama menüsü, çevrimdışı, yükleniyor, boş).
- `BrowsePage.qml` tek sayfa, `mode` özelliğiyle; T-040 (tür) ve T-041 (arama) aynı sayfayı kullanacak.

## Muhtemel dosyalar
- `qml/pages/BrowsePage.qml`
- `qml/components/SortMenu.qml`
- `qml/components/EmptyState.qml`
- `src/ui/BrowseViewModel.{h,cpp}`
- `tests/qml/tst_BrowsePage.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-008 review) `AppIcon` her ikon için bir `MultiEffect` kullanıyor; poster ızgarasında yüzlerce örnekte maliyetli olabilir, ölç.
- (T-016 review) Yer tutucu posterdeki `AppIcon` her örnekte bir `MultiEffect` kullanıyor; yüzlerce posterlik ızgarada ölç, gerekirse tek paylaşılan efekt ya da önceden renklendirilmiş SVG kullan.
- (T-018 review, minor) Her Poster/ContinueCard delegesi iki ekran dışı doku (kendi `layer` + aynı maske katmanı) ve bir `MultiEffect` taşıyor; delegeler yeniden kullanılmıyor. 2.000 öğelik ızgarada takılma riski: GridView'de `reuseItems: true`, maskeyi ızgara başına tek öğe olarak paylaş ya da katmanı yalnız görsel hazırken aç. Perf/FPS ölçümüyle karar ver.
- (T-018 review, nit) `Shelf.qml`: `contentY: -Theme.shelfPaddingTop` → `-list.topMargin`'e bağla; `indexAt`'e verilen y `shelf.itemHeight / 2` olmalı (satır ~232); 1440 px'te odak halkası üstten ~1 px kırpılıyor, `shelfPaddingTop`'u poster yüksekliği ve halka payından türet; hover'da katman dokusu 1,05 büyütüldüğü için hafif bulanıklık (`layer.textureSize`).

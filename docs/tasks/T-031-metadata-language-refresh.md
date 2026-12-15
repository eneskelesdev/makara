# T-031: Dil değişiminde metadata yenileme

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 7
- **Story:** US-034, US-004, NFR-13(h)
- **Bağımlılık:** T-015, T-010

## Hedef
Arayüz dili değişince eşleşmiş tüm öğelerin başlık, özet, tür ve bölüm adları ile posterleri arka planda yeni dilde
yenilensin; ağ/anahtar yoksa sonraki fırsatta denensin.

## Kabul kriterleri
- [ ] `LanguageManager.languageChanged` sonrası, anahtar ve ağ varsa `MatchService` eşleşmiş tüm film/dizi/bölüm kayıtlarını yeni dilde (US-004 yedek kurallarıyla) yeniden çeker; posterler dil tercih sırasına göre yeniden seçilir (sahte sunucu TR/EN fixture testi).
- [ ] Yenileme sürerken eski metadata gösterilmeye devam eder; üst çubukta "Bilgiler yenileniyor N / M" durum hapı görünür; arayüz donmaz (ana thread blokaj testi).
- [ ] Elle eşleşmeler (`manual_match`) aynı TMDB kimliğinde kalır, yalnızca metinleri yenilenir; ilerleme kayıtları değişmez (test).
- [ ] Ağ veya anahtar yoksa arayüz metinleri yeni dile geçer, metadata eski dilde kalır; `movies/series.meta_language` farklı olan kayıtlar bir sonraki açılışta ya da anahtar doğrulandığında otomatik yenilenir (test).
- [ ] Altyazı dil tercih sırası arayüz dili değişince değişmez (test).
- [ ] Yenileme yarıda kesilirse (uygulama kapanır) sonraki açılışta kalan kayıtlarla devam eder (`meta_language` farkına göre).
- [ ] İstek sınırına uyulur (HttpClient hız sınırı); 2.000 öğelik fixture'da yenileme tamamlanır ve hiçbir öğe `unmatched`'e düşmez.

## Teknik notlar
- PRD varsayım 9: metadata tek dilde tutulur.
- Tasarım: durum hapı `s02-home.html` (tarama hapı ile aynı bileşen).

## Muhtemel dosyalar
- `src/library/MatchService.{h,cpp}`
- `src/library/MetadataRefreshJob.{h,cpp}`
- `qml/components/TopBar.qml`
- `tests/integration/tst_metadata_refresh.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-015 review) Dil değişiminde `meta_language` farklı olan kayıtları yenile. 404 ya da güvensiz yol yüzünden görselsiz `matched` kalan kayıtların görsellerini de burada yeniden dene (T-015'te bir daha denenmiyor).
- (T-015 review, minor) `src/library/MatchService.cpp:301-309, 477-485`: `markFiles` içinde `setAutoMatch` hatası transaction'ı geri almıyor, yalnız loglanıyor (sonraki koşuda düzeliyor). Bu koda dokunurken düzelt.
- (T-017 review) `GridModel::updateTo` reset eşiği taşımaları saymıyor; meta veri dili değişiminde ~2.000 `beginMoveRows` çıkabilir. Eşiğe taşınan satırları kat, konumları `QHash` ile tut (T-018'de yapılmadıysa).

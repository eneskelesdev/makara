# T-030: Eşleşme düzeltme diyaloğu: TMDB'de ara, uygula (film / dizi grubu), elle kilit

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 7
- **Story:** US-020
- **Bağımlılık:** T-029, T-015

## Hedef
Kullanıcı yanlış eşleşmiş ya da eşleşmemiş bir öğeyi TMDB'de arayıp doğru kayda bağlayabilsin; elle düzeltme yeniden
taramada korunsun.

## Kabul kriterleri
- [x] Diyalog (720 px) Eşleşmeyenler'deki "Eşleştir" ve detay sayfasındaki "Eşleşmeyi düzelt" ile açılır; tür (Film/Dizi segmented), ad ve yıl alanları mevcut ayrıştırma sonucuyla dolu gelir.
- [x] "Ara" TMDB'de arar; ≤5 sn içinde en fazla 20 sonuç poster, ad, yıl ve kısa özetle listelenir (sahte sunucu testi); aranırken skeleton satırlar.
- [x] Film sonucu seçilip "Uygula" → öğenin metadata ve görselleri ≤5 sn içinde güncellenir, detay sayfası ve raflar yeni bilgiyi gösterir; `manual_match=1`.
- [x] Dizi sonucu seçilip "Uygula" → aynı `series_group_key`'e sahip (aynı ayrıştırılmış dizi adı + aynı dizi kök klasörü) tüm bölümler yeni diziye bağlanır; bölüm bilgileri yeni diziden çekilir (sahte sunucu testi). Diyalogda bu davranışı açıklayan not görünür.
- [x] Elle düzeltilmiş öğeler yeniden taramada ve otomatik eşleştirmede değişmez (test).
- [x] Düzeltme sonrası öğenin ilerleme ve izlendi kayıtları korunur (test: `playback_state` aynı).
- [x] Sonuç yoksa "Sonuç bulunamadı" mesajı, diyalog açık kalır; ağ yok / anahtar yok / anahtar geçersiz ise nedeni belirten hata, diyalog açık kalır (sahte sunucu modları).
- [x] "İptal" (ya da Esc) hiçbir değişiklik yapmaz.

## Teknik notlar
- Tasarım: `s07-unmatched.html` (film sonuçları, dizi grup notu, aranıyor, sonuç yok, ağ yok, anahtar geçersiz, uygulanıyor).
- `MatchService::applyManualMatch(fileId, kind, tmdbId)`; eski film/dizi satırı başka dosyaya bağlı değilse `pruneOrphans()`.

## Muhtemel dosyalar
- `qml/components/FixMatchDialog.qml`
- `src/ui/FixMatchViewModel.{h,cpp}`
- `src/library/MatchService.cpp`
- `tests/integration/tst_manual_match.cpp`
- `tests/qml/tst_FixMatchDialog.qml`

---
## Developer notları
- `MatchService::applyManualMatch/cancelManualMatch/filesToFix/fileToFix`, `FixMatchViewModel` (QML `FixMatch`), `FixMatchDialog.qml`
  (`AppShell` içinde tek örnek), `Router::replaceItem`, `AppDialog.acceptCloses`. Her şey indirilene kadar dosyalara yazılmaz;
  hata ya da iptal hiçbir dosyayı değiştirmez. Sonra kullanılmayan film/dizi satırları silinir.
- Film: aynı filme bağlı, aynı ad ve yıllı kopyalar birlikte taşınır. Dizi: aynı klasördeki aynı `series_group_key`.
- Detay sayfasından açılınca, öğe birkaç gruptan oluşuyorsa elle düzeltilmemiş ve yılsız olan grup seçilir; pencerede dosya adı
  görünür. Uygulanınca detay sayfasının yerini yeni öğeninki alır.
- Ek: elle düzeltilmiş gruba sonradan gelen bölüm, aramadan aynı diziye bağlanır. Elle eşleştirilen ekstra kütüphane öğesi olur.
- Sapma: yıl alanı 96 yerine 116 px ("İsteğe bağlı" sığmıyordu); alçak pencerede sonuç listesi 340 px'ten kısa.
- Sınır: adında bölüm numarası olmayan dosya diziye S1 B0 olarak, dosya adıyla eklenir (pencerede sezon/bölüm alanı yok).
- Testler: `tst_match_service` (ayrı `tst_manual_match` yerine; aynı düzenek), `tst_FixMatchDialog`.
- Elle doğrulama: gerçek TMDB ile ara ve uygula (posterler, süre); ikonlar (test çiziminde görünmüyor).

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-006 review) `MediaFileRepository::setMatch(manual=false)` elle yapılmış eşleşmenin `manual_match` bayrağını sessizce siliyor (`MediaFileRepository.cpp:306-317`). Otomatik eşleştirme kullanıcının düzeltmesini ezmemeli (US-027): koşullu bir metot ya da açık sözleşme gerekli.
- (T-011 review) Unknown dosyada düzeltme diyaloğunun başlık alanını `cleanMediaTitle(stem)` ile ön doldur. Ekstralar Eşleşmeyenler'de ayrı, katlanmış "Ekstralar (N)" grubunda; rozet sayısına girmez (kullanıcı kararına bağlı).
- (T-015 review) Elle eşleştirme `MediaFileRepository::setMatch(manual=true)` kullanmalı; otomatik eşleştirme (`setAutoMatch`) `manual_match = 0` satırlara yazar, elle düzeltmeyi ezmez. Kalite etiketiyle kesilen yılsız başlıklar (ör. "Ultra 4K (2019)" → "Ultra") yanlış filme eşleşebilir; düzeltme yolu burası.
- (T-051 review) Yeniden ayrıştırmada (`parser_version` eski) elle eşleşmiş satırlar tamamen atlanır; `parsed_*` alanları eski ayrıştırıcının çıktısı kalabilir. Elle eşleşme geri alınırken (`manual_match` → 0) satırı güncel `MediaNameParser` ile yeniden ayrıştır.

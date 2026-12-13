# T-030: Eşleşme düzeltme diyaloğu: TMDB'de ara, uygula (film / dizi grubu), elle kilit

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 7
- **Story:** US-020
- **Bağımlılık:** T-029, T-015

## Hedef
Kullanıcı yanlış eşleşmiş ya da eşleşmemiş bir öğeyi TMDB'de arayıp doğru kayda bağlayabilsin; elle düzeltme yeniden
taramada korunsun.

## Kabul kriterleri
- [ ] Diyalog (720 px) Eşleşmeyenler'deki "Eşleştir" ve detay sayfasındaki "Eşleşmeyi düzelt" ile açılır; tür (Film/Dizi segmented), ad ve yıl alanları mevcut ayrıştırma sonucuyla dolu gelir.
- [ ] "Ara" TMDB'de arar; ≤5 sn içinde en fazla 20 sonuç poster, ad, yıl ve kısa özetle listelenir (sahte sunucu testi); aranırken skeleton satırlar.
- [ ] Film sonucu seçilip "Uygula" → öğenin metadata ve görselleri ≤5 sn içinde güncellenir, detay sayfası ve raflar yeni bilgiyi gösterir; `manual_match=1`.
- [ ] Dizi sonucu seçilip "Uygula" → aynı `series_group_key`'e sahip (aynı ayrıştırılmış dizi adı + aynı dizi kök klasörü) tüm bölümler yeni diziye bağlanır; bölüm bilgileri yeni diziden çekilir (sahte sunucu testi). Diyalogda bu davranışı açıklayan not görünür.
- [ ] Elle düzeltilmiş öğeler yeniden taramada ve otomatik eşleştirmede değişmez (test).
- [ ] Düzeltme sonrası öğenin ilerleme ve izlendi kayıtları korunur (test: `playback_state` aynı).
- [ ] Sonuç yoksa "Sonuç bulunamadı" mesajı, diyalog açık kalır; ağ yok / anahtar yok / anahtar geçersiz ise nedeni belirten hata, diyalog açık kalır (sahte sunucu modları).
- [ ] "İptal" (ya da Esc) hiçbir değişiklik yapmaz.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-006 review) `MediaFileRepository::setMatch(manual=false)` elle yapılmış eşleşmenin `manual_match` bayrağını sessizce siliyor (`MediaFileRepository.cpp:306-317`). Otomatik eşleştirme kullanıcının düzeltmesini ezmemeli (US-027): koşullu bir metot ya da açık sözleşme gerekli.
- (T-011 review) Unknown dosyada düzeltme diyaloğunun başlık alanını `cleanMediaTitle(stem)` ile ön doldur. Ekstralar Eşleşmeyenler'de ayrı, katlanmış "Ekstralar (N)" grubunda; rozet sayısına girmez (kullanıcı kararına bağlı).
- (T-015 review) Elle eşleştirme `MediaFileRepository::setMatch(manual=true)` kullanmalı; otomatik eşleştirme (`setAutoMatch`) `manual_match = 0` satırlara yazar, elle düzeltmeyi ezmez. Kalite etiketiyle kesilen yılsız başlıklar (ör. "Ultra 4K (2019)" → "Ultra") yanlış filme eşleşebilir; düzeltme yolu burası.
- (T-051 review) Yeniden ayrıştırmada (`parser_version` eski) elle eşleşmiş satırlar tamamen atlanır; `parsed_*` alanları eski ayrıştırıcının çıktısı kalabilir. Elle eşleşme geri alınırken (`manual_match` → 0) satırı güncel `MediaNameParser` ile yeniden ayrıştır.

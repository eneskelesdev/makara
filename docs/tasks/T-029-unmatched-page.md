# T-029: Eşleşmeyenler sayfası, gezinme rozeti ve eşleşmeden oynatma

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 7
- **Story:** US-019
- **Bağımlılık:** T-017, T-023

## Hedef
Otomatik eşleşemeyen dosyalar tek bir listede görünsün; üst gezinmede sayı rozeti olsun; dosyalar eşleşme olmadan oynatılabilsin.

## Kabul kriterleri
- [ ] Eşleşmeyenler sayfası ayrıştırılamayan ve TMDB'de sonucu olmayan/belirsiz dosyaları dosya adı (mono) ve klasör yoluyla listeler; her satırda neden rozeti ("Ayrıştırılamadı" / "Sonuç yok" / "Birden fazla aday") (S-07).
- [ ] Üst gezinmedeki "Eşleşmeyenler" girişinde sayı rozeti görünür; 0'da gizli; tarama/eşleştirme/düzeltme sonrası canlı güncellenir (QML testi).
- [ ] Satırdaki "Oynat" dosyayı eşleşme olmadan oynatır; ilerleme kaydı tutulur (T-026).
- [ ] Satırdaki "Eşleştir" düzeltme diyaloğunu açma sinyali verir (diyalog T-030).
- [ ] Liste boşken "Tüm dosyalar eşleşti" boş durumu.
- [ ] Eşleşmeyen dosyalar ana sayfa raflarında ve ızgaralarda görünmez (T-017 kuralının regresyon testi).
- [ ] Çevrimdışı klasördeki eşleşmeyen dosyalar listede soluk + "Bağlı değil" ile görünür; Oynat → T-033 davranışı (o görev gelene kadar devre dışı buton).

## Teknik notlar
- Tasarım: `s07-unmatched.html` (liste, boş).
- `UnmatchedModel` rolleri: `fileId, fileName, folderPath, reason, available`.

## Muhtemel dosyalar
- `qml/pages/UnmatchedPage.qml`
- `src/ui/UnmatchedModel.{h,cpp}`
- `qml/components/TopBar.qml`
- `tests/qml/tst_UnmatchedPage.qml`
- `tests/integration/tst_unmatched_model.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-011 review) Unknown dosyada düzeltme diyaloğunun başlık alanını `cleanMediaTitle(stem)` ile ön doldur. Ekstralar Eşleşmeyenler'de ayrı, katlanmış "Ekstralar (N)" grubunda; rozet sayısına girmez (kullanıcı kararına bağlı).
- (T-016 review, karar 4; kullanıcıya Batch 3 raporunda sorulacak) Klasör var ama rafta gösterilecek öğe yokken (yalnız eşleşmeyen/ayrıştırılamayan dosyalar ya da video yok) bugün "Kütüphanen boş" kurulum ekranı geliyor; aynı klasörü yeniden eklemek `err_folder_dup` veriyor. Öneri: kurulum ekranında klasör adımı "tamam", düğme "Klasörleri yönet" (`manage_folders` → `Router.openSettings("library")`), eşleşmeyen dosya varsa Eşleşmeyenler'e bağlantı (`unmatched_count`). Mod kuralı C++'ta kalır. Mevcut davranış testi: `tst_library_home_qa::folderWithNothingDisplayableShowsSetup` (güncellenmeli).

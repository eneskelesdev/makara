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
- [ ] **Kurulum ekranı, klasör var ama gösterilecek öğe yok** (kullanıcı kararı 2026-12-13, Batch 3 G5 kararı 1): en az
      bir kütüphane klasörü kayıtlıyken (çevrimdışı olanlar dahil) rafta gösterilecek öğe yoksa (hepsi eşleşmemiş/ayrıştırılamamış,
      ekstra ya da klasörde video yok) ve ilk tarama sürmüyorsa ana sayfadaki kurulum ekranında (`SetupView`):
      - klasör adımı **tamam** görünür (TMDB adımındaki gibi onay işareti, `step_folder_done` "Klasörler tamam");
        adım açıklaması `setup_folders_no_items` olur;
      - adımın düğmesi "Kütüphane klasörü ekle" yerine **"Klasörleri yönet"** (`manage_folders`) olur ve
        `Router.openSettings("library")`'yi çağırır (aynı klasörü yeniden ekleyip `err_folder_dup` alma yolu kalkar);
      - eşleşmeyen dosya sayısı > 0 ise ekranda **Eşleşmeyenler bağlantısı** görünür: metni `unmatched_count` (çoğul,
        "%n eşleşmeyen dosya"), `Router.openUnmatched()`'i açar; sayı 0 ise (ör. klasörde video yok) bağlantı gizli;
      - giriş metni (`empty_lib_text`, "klasörü ekle…") yerine `setup_folders_no_items` gösterilir; başlık `empty_lib_title`
        kalır; TMDB adımı bugünkü gibi.
      Klasör yokken ekran bugünkü gibidir (adım 2 "Kütüphane klasörü ekle"). Durum kuralı C++'tadır (`Library`
      view-model'i, ör. `folderCount`/`hasFolders` + `unmatchedCount`; QML yalnız gösterir). Testler: C++
      (`tst_library_home`): klasörsüz / klasörlü-öğesiz-eşleşmeyenli / klasörlü-öğesiz-boş / çevrimdışı klasörlü-öğesiz
      durumları için özellikler; QML (`tst_HomePage`): üç görünüm, düğme hedefleri (`Router` sayfası/bölümü), bağlantının
      görünürlüğü, sayı canlı güncellenir, klavyeyle erişim ve `Accessible.name`. Mevcut
      `tst_library_home_qa::folderWithNothingDisplayableShowsSetup` yeni davranışa göre güncellenir. Mod adları
      (`setup`/`preparing`/`home`) ve öğe gelince `home`'a geçiş değişmez.
- [ ] Yeni metinler iki `.ts`'e bitmiş çeviri olarak eklenir (i18n.js'te yok; önerilen kimlikler):
      `step_folder_done` "Klasörler tamam" / "Folders added";
      `setup_folders_no_items` "Klasörlerinde rafa konacak film ya da dizi bulunamadı. Eşleşmeyen dosyaları
      eşleştirebilir ya da klasörlerini kontrol edebilirsin." / "No movies or shows for your shelves were found in your
      folders. You can match the unmatched files or check your folders.".
      Var olanlar kullanılır: `manage_folders`, `unmatched_count` (numerus), `empty_lib_title`, `step_folder`.
      TR ve EN'de 1024×640'ta taşma yok.

## Teknik notlar
- Tasarım: `s07-unmatched.html` (liste, boş). Kurulum ekranı: `s01-setup.html` (adım "done" görünümü TMDB adımında
  var: onay işareti + yeşil daire); prototipte "klasör var, öğe yok" durumu çizilmedi, aynı adım bileşeni kullanılır.
- Kurulum ekranı durumu için `step_folder_text`/`empty_lib_text` metinleri klasörsüz durumda aynen kalır.
- `UnmatchedModel` rolleri: `fileId, fileName, folderPath, reason, available`.

## Muhtemel dosyalar
- `qml/pages/UnmatchedPage.qml`
- `src/ui/UnmatchedModel.{h,cpp}`
- `qml/components/TopBar.qml`
- `tests/qml/tst_UnmatchedPage.qml`
- `tests/integration/tst_unmatched_model.cpp`
- `qml/pages/SetupView.qml`, `src/ui/HomeViewModel.{h,cpp}`, `tests/integration/tst_library_home*.cpp`, `tests/qml/tst_HomePage.qml` (kurulum ekranı durumu)
- `i18n/makara_tr.ts`, `i18n/makara_en.ts`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-011 review) Unknown dosyada düzeltme diyaloğunun başlık alanını `cleanMediaTitle(stem)` ile ön doldur. Ekstralar Eşleşmeyenler'de ayrı, katlanmış "Ekstralar (N)" grubunda; rozet sayısına girmez (kullanıcı kararına bağlı).
- (T-016 review, karar 4; **2026-12-13'te kullanıcı kabul etti, kabul kriteri olarak yukarıya eklendi**) Klasör var ama rafta gösterilecek öğe yokken (yalnız eşleşmeyen/ayrıştırılamayan dosyalar ya da video yok) bugün "Kütüphanen boş" kurulum ekranı geliyor; aynı klasörü yeniden eklemek `err_folder_dup` veriyor. Öneri: kurulum ekranında klasör adımı "tamam", düğme "Klasörleri yönet" (`manage_folders` → `Router.openSettings("library")`), eşleşmeyen dosya varsa Eşleşmeyenler'e bağlantı (`unmatched_count`). Mod kuralı C++'ta kalır. Mevcut davranış testi: `tst_library_home_qa::folderWithNothingDisplayableShowsSetup` (güncellenmeli).

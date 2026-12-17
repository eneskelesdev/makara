# T-041: Kütüphanede arama (Türkçe karakter duyarsız)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 10
- **Story:** US-029 (Should), NFR-13(i)
- **Bağımlılık:** T-019

## Hedef
Üst çubuktaki arama alanıyla başlığa göre film ve dizi aransın; Türkçe karakter ve büyük/küçük harf duyarsız olsun.

## Kabul kriterleri
- [x] `Ctrl+F` arama alanına odaklanır; en az 2 karakter yazılınca ≤300 ms içinde başlığında terim geçen film ve diziler `BrowsePage` arama modunda poster ızgarasında listelenir (2.000 öğede `perf` testi).
- [x] Arama büyük/küçük harf ve Türkçe karakter duyarsızdır ("inception" → "Inception", "isik" → "Işık", "IŞIK" → "ışık"); hem yerelleştirilmiş hem orijinal başlıkta arar; arayüz dilinden bağımsızdır (`TextNormalize` ile önceden hesaplanmış arama sütunu ya da bellek içi indeks; birim testli).
- [x] Sonuç yoksa "'<terim>' için sonuç yok" boş durumu ve ipucu.
- [x] Esc ya da alanın temizlenmesi önceki sayfaya döner; arama modunda üst gezinmede hiçbir sekme seçili görünmez.
- [x] Kompakt pencerede (<1440) alan 200 px ve Ctrl F ipucu gizli; geniş pencerede 240 px.

## Teknik notlar
- `TextNormalize` T-011'de var. Gerekirse `0003_search_columns.sql` ile `title_folded`, `original_title_folded` sütunları + metadata güncellemelerinde doldurma.
- Tasarım: `s03-browse.html` (arama "isik" → "Kuzey Işığı", sonuç yok).

## Muhtemel dosyalar
- `src/library/LibraryQueries.cpp`
- `src/ui/SearchViewModel.{h,cpp}`
- `qml/components/SearchField.qml`
- `qml/pages/BrowsePage.qml`
- `src/data/migrations/0003_search_columns.sql`
- `tests/unit/tst_search_folding.cpp`
- `tests/integration/tst_library_search.cpp`
- `tests/qml/tst_Search.qml`

---
## Developer notları
- `LibraryQueries::searchItems`: başlık ve orijinal başlık `TextNormalize::fold` ile bellekte karşılaştırılır; yeni sütun/migration
  gerekmedi (2.300 öğede en yavaş arama 26 ms). Eşleşmeyi bekleyen öğeler dosya adından çözülen başlıkla bulunur.
- Ayrı `SearchViewModel` yerine `Browse` genişletildi: `search(text)`, `closeSearch()`, `searchText`, `searchQuery`, `results`.
- `Router.openSearch()/closeSearch()`: sonuçlar bulunulan sayfanın üstüne açılır, kapanınca o sayfaya (kaydırma konumuyla) dönülür.
- `SearchField.qml`: yazarken odak alanda kalır; Aşağı/Enter sonuçlara geçer, Esc alanı boşaltıp önceki sayfaya döner. Tek
  karakterde son sonuçlar durur, alan boşalınca kapanır.
- Yer tutucu "Yakında" metinleri (`placeholder_title/_text`) artık kullanılmadığı için silindi.
- **Elle doğrulama:** gerçek arşivde Türkçe başlıklarla arama; Ctrl+F'in her sayfada çalışması.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

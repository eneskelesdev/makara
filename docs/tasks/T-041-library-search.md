# T-041: Kütüphanede arama (Türkçe karakter duyarsız)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 10
- **Story:** US-029 (Should), NFR-13(i)
- **Bağımlılık:** T-019

## Hedef
Üst çubuktaki arama alanıyla başlığa göre film ve dizi aransın; Türkçe karakter ve büyük/küçük harf duyarsız olsun.

## Kabul kriterleri
- [ ] `Ctrl+F` arama alanına odaklanır; en az 2 karakter yazılınca ≤300 ms içinde başlığında terim geçen film ve diziler `BrowsePage` arama modunda poster ızgarasında listelenir (2.000 öğede `perf` testi).
- [ ] Arama büyük/küçük harf ve Türkçe karakter duyarsızdır ("inception" → "Inception", "isik" → "Işık", "IŞIK" → "ışık"); hem yerelleştirilmiş hem orijinal başlıkta arar; arayüz dilinden bağımsızdır (`TextNormalize` ile önceden hesaplanmış arama sütunu ya da bellek içi indeks; birim testli).
- [ ] Sonuç yoksa "'<terim>' için sonuç yok" boş durumu ve ipucu.
- [ ] Esc ya da alanın temizlenmesi önceki sayfaya döner; arama modunda üst gezinmede hiçbir sekme seçili görünmez.
- [ ] Kompakt pencerede (<1440) alan 200 px ve Ctrl F ipucu gizli; geniş pencerede 240 px.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

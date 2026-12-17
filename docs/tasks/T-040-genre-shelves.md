# T-040: Tür rafları ve tür ızgarası

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 10
- **Story:** US-028 (Should)
- **Bağımlılık:** T-019

## Hedef
Ana sayfada "Son eklenenler"in altında TMDB türlerine göre raflar görünsün; raf başlığı tür ızgarasını açsın.

## Kabul kriterleri
- [x] Eşleşmiş öğelerin türlerine göre raflar "Son eklenenler"in altında görünür; tür adları arayüz dilinde (TMDB tür listesi).
- [x] 3'ten az öğesi olan tür için raf gösterilmez.
- [x] Raflar öğe sayısına göre azalan sıralanır (eşitlikte ad); en fazla 8 tür rafı, her rafta en fazla 20 öğe (sorgu testi).
- [x] Raf başlığı ve "Tümünü gör" o türdeki tüm öğeleri gösteren ızgarayı (`BrowsePage` `genre` modu, başlıkta tür adı + sayı) açar.
- [x] Çevrimdışı öğeler raflarda T-032 görünümüyle yer alır; eşleşmeyen ve bulunamayan öğeler yer almaz.

## Teknik notlar
- `LibraryQueries::genreShelves(limitShelves=8, limitItems=20, minItems=3)`. Tasarım: `s02-home.html`, `s03-browse.html` (tür).

## Muhtemel dosyalar
- `src/library/LibraryQueries.cpp`
- `src/ui/GenreShelvesModel.{h,cpp}`
- `qml/pages/HomePage.qml`
- `tests/integration/tst_genre_shelves.cpp`
- `tests/qml/tst_GenreShelves.qml`

---
## Developer notları
- `LibraryQueries::genreShelves/genreItems/genreName`; film ve dizi aynı TMDB tür kimliğinde birleşir, raf içi sıra en yeni eklenen.
- `GenreShelvesModel` (`Library.genreShelves`): her türün poster modeli yenilemelerde korunur. `Library.openGenre(id)`, `openGenreItem(id, satır)`.
- Tür ızgarası: `Router.openBrowse("genre", "<tmdb tür kimliği>")`; ad `Browse.genreName` (dil değişimini izler), başlık önünde Geri düğmesi.
- `Shelf`: "Tümünü gör" varken başlık da tıklanır; bağlantının taban çizgisi hizası düzeltildi (ilk kez kullanıldı).
- 2.300 öğede ana sayfa raflarının tamamı 62 ms (`tst_library_perf`).
- **Elle doğrulama:** gerçek arşivde tür adları ve raf sırası; dil değişince adların yenilenmesi.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

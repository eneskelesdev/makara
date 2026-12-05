# T-027: Elle izlendi işaretleri, rozetler, sezonu işaretle, N/M bölüm

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 6
- **Story:** US-017, US-008 (menüler)
- **Bağımlılık:** T-026, T-020, T-021

## Hedef
Kullanıcı film ve bölümleri elle izlendi/izlenmedi işaretleyebilsin; poster, bölüm satırı ve dizi posterinde durum görünsün.

## Kabul kriterleri
- [ ] Film detayında ve bölüm satırı menüsünde "İzlendi olarak işaretle" öğeyi izlendi yapar ve varsa kayıtlı konumu siler; "İzlenmedi olarak işaretle" işareti kaldırır; değişiklik anında (≤300 ms) sayfa, raflar ve ızgarada görünür (QML testi model sinyalleri).
- [ ] Sezon menüsündeki "Sezonu izlendi işaretle" o sezonun diskteki tüm bölümlerini izlendi yapar.
- [ ] Dizinin diskteki tüm bölümleri izlendiyse dizi posterinde izlendi rozeti; değilse dizi detayında "N/M bölüm izlendi" (`eps_watched`) görünür (test).
- [ ] İzlendi işareti olan öğenin posterinde onay rozeti, bölüm satırında onay işareti görünür (Theme.colorSuccess + ikon; yalnız renge dayanmaz).
- [ ] İşaret değişikliği ilgili `İzlemeye devam et` hesabını tetikler (sinyal; raf T-028'de).

## Teknik notlar
- Sorgular `LibraryQueries`/`PlaybackStateRepository`'de; QML yalnızca view-model metotlarını çağırır (`markWatched(fileId, bool)`, `markSeasonWatched(seriesId, season)`).
- Tasarım: `s04-movie.html` (izlendi, menü), `s05-series.html` (bölüm/sezon menüsü).

## Muhtemel dosyalar
- `src/library/WatchStateService.{h,cpp}`
- `src/ui/MovieDetailViewModel.cpp`
- `src/ui/SeriesDetailViewModel.cpp`
- `qml/pages/MovieDetailPage.qml`
- `qml/pages/SeriesDetailPage.qml`
- `tests/integration/tst_watch_state_service.cpp`
- `tests/qml/tst_WatchedMarks.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

# T-027: Elle izlendi işaretleri, rozetler, sezonu işaretle, N/M bölüm

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 6
- **Story:** US-017, US-008 (menüler)
- **Bağımlılık:** T-026, T-020, T-021

## Hedef
Kullanıcı film ve bölümleri elle izlendi/izlenmedi işaretleyebilsin; poster, bölüm satırı ve dizi posterinde durum görünsün.

## Kabul kriterleri
- [x] Film detayında ve bölüm satırı menüsünde "İzlendi olarak işaretle" öğeyi izlendi yapar ve varsa kayıtlı konumu siler; "İzlenmedi olarak işaretle" işareti kaldırır; değişiklik anında (≤300 ms) sayfa, raflar ve ızgarada görünür (QML testi model sinyalleri).
- [x] Sezon menüsündeki "Sezonu izlendi işaretle" o sezonun diskteki tüm bölümlerini izlendi yapar.
- [x] Dizinin diskteki tüm bölümleri izlendiyse dizi posterinde izlendi rozeti; değilse dizi detayında "N/M bölüm izlendi" (`eps_watched`) görünür (test).
- [x] İzlendi işareti olan öğenin posterinde onay rozeti, bölüm satırında onay işareti görünür (Theme.colorSuccess + ikon; yalnız renge dayanmaz).
- [x] İşaret değişikliği ilgili `İzlemeye devam et` hesabını tetikler (sinyal; raf T-028'de).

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
- 2026-12-15: `WatchStateService` (library; `AppContext::watchState()`) ve `PlaybackStateRepository::markFile/markMovie/markSeasonWatched`.
  QML `Details.markMovieWatched / markEpisodeWatched / markSeasonWatched` çağırır; sayfalardaki ara sinyaller kaldırıldı.
- Film işareti filmin eşleşmiş bütün dosyalarına uygulanır. Zaten izlenmiş bölüm "Sezonu izlendi işaretle"de eski tarihini korur.
- `WatchStateService::changed` ve `PlaybackSession::progressChanged` detay, ana sayfa ve ızgaraları yeniler (T-028 rafı da `HomeViewModel::refresh`'e girsin).
- `watched` / `progress` `GridItem`'dan `ShelfItem`'a taşındı; "Son eklenenler" posterleri de rozet ve ilerleme gösterir.
- Dizi detayının başlık posterinde, diskteki tüm bölümler izlendiyse onay rozeti; "N/M bölüm izlendi" her durumda görünür.
- Yolda düzeltilen hata: `ContextMenu` açıkken `actions` değişirse seçilen öğe siliniyor ve menü açık kalıyordu; yenileme kapanışa ertelendi.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

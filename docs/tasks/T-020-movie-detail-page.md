# T-020: Film detay sayfası

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-007, US-016 (buton), US-017 (işaret), US-021 (rozet yeri)
- **Bağımlılık:** T-017, T-018, T-005

## Hedef
Bir filme tıklayınca arka plan görseli, poster, bilgiler ve oynatma seçenekleriyle detay sayfası açılsın.

## Kabul kriterleri
- [x] Sayfa arka plan görseli (pencere yüksekliğinin %68'i, scrim'lerle), poster, başlık, yıl, süre (`Fmt.durationMinutes`), türler, puan, özet ve dosya bilgisi (dosya adı mono, çözünürlük varsa, disk adı + durum) gösterir (S-04).
- [x] Başlanmamış veya izlenmiş filmde birincil buton "Oynat"; kayıtlı konumu olan filmde birincil "Devam et (ss:dd:ss)" (`resume_at`, `Fmt.clock`), ikincil "Baştan başla" (DB fixture ile QML testi her üç durum).
- [x] "Oynat"/"Baştan başla" oynatıcıyı 0'dan, "Devam et" kayıtlı konumdan açar (`Router.play(PlayRequest)`; konum geri yükleme T-026'da tamamlanır, bu görevde istek doğru `mode` ile gönderilir — FakePlayerEngine `load(path, start)` çağrısıyla doğrulanır).
- [x] "…" menüsü: "İzlendi olarak işaretle" / "İzlenmedi olarak işaretle" (işlev T-027'de bağlanır; menü öğeleri ve sinyal burada) ve "Eşleşmeyi düzelt" (diyalog T-030'da; burada sinyal).
- [x] Esc veya geri butonu önceki sayfaya kaydırma konumu korunarak döner.
- [x] Arka plan görseli yoksa `surface-2 → bg-base` dikey gradient; poster yoksa yer tutucu.
- [x] 1024×640'ta iki dilde başlık/butonlar taşmaz (uzun başlık elide + tooltip).

## Teknik notlar
- Tasarım: `s04-movie.html` (devam edilebilir, başlanmamış, izlendi, menü). Çevrimdışı rozet ve "Diski takın" davranışı T-032/T-033'te.
- `MovieDetailModel` T-017'den.

## Muhtemel dosyalar
- `qml/pages/MovieDetailPage.qml`
- `qml/components/DetailHeader.qml`
- `qml/components/MetaRow.qml`
- `src/ui/MovieDetailViewModel.{h,cpp}`
- `src/ui/PlayRequest.h`
- `tests/qml/tst_MovieDetailPage.qml`

---
## Developer notları
- `DetailsViewModel` (QML `Details`) iki detay sayfasına da hizmet eder: `movie`, `series`, `playMovie/playNextEpisode/playEpisode`.
  Ayrı `MovieDetailViewModel`/`SeriesDetailViewModel` açılmadı.
- `Router.play(PlayRequest{fileId, mode, filePath, startSeconds})` → `PlayerScreen.startPosition` → `load(path, start)`.
  T-022/T-026 yolu ve konumu `fileId`'den çözünce son iki alan kalkar; `openPlayer` hâlâ var (Ana sayfa, "Dosya aç").
- Film dosyası seçimi: Online klasördeki dosyalar önce (T-017 notu). `firstPlayable` (Ana sayfa) T-022'de.
- Ortak parçalar: `DetailHeader`, `MetaRow`, `WatchProgress`; `AppPage.ensureVisible` artık `header` öğelerini de kapsar.
- Sapmalar: "İzlendi olarak işaretle" yalnız "…" menüsünde (prototipte ayrıca düğme var; istenirse T-027). Çözünürlük
  dosyadan okunmadığı için satırı gizli. İşaretleme ve "Eşleşmeyi düzelt" yalnız sinyal yayar (T-027, T-030).
- **Elle doğrulama:** gerçek kütüphanede arka plan/poster görünümü, Intel ve 1440+ pencere.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar
- (T-017 review) `MovieDetailModel.available` yalnız en büyük dosyanın klasörüne bakıyor, ızgara 'herhangi bir klasör Online' diyor. Film iki diskteyse ve büyük kopya çevrimdışıysa tutarsız. Oynatılacak dosya seçimi (`firstPlayable`) Online klasörleri öne alsın; T-022 ile birlikte netleştir.

# T-028: İzlemeye devam et: sorgu, raf, öne çıkan kuralı, Listeden kaldır, devam/baştan seçimi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 6
- **Story:** US-018, US-005 (öne çıkan kuralı), US-016 (raftan sormadan devam), US-007, US-008
- **Bağımlılık:** T-026, T-018

## Hedef
Ana sayfadaki "İzlemeye devam et" rafını, dizilerde sıradaki bölüm mantığıyla birlikte yap; öne çıkan alan kuralını
tamamla; detay sayfalarının devam/baştan seçimlerini kesinleştir.

## Kabul kriterleri
- [x] `ContinueWatching` sorgusu (birim/entegrasyon testli, fixture DB): yarıda kalmış (30 sn–%90) film → film kartı (ilerleme, "N dk kaldı"); bölümü yarıda kalmış dizi → tek kart, o bölümü hedefler ("S2 B5 · N dk kaldı"); bölüm izlendi ve diskte sonraki bölüm (aynı sezonda sonraki numara, yoksa sonraki sezonun ilk bölümü; Sezon 0 sıradaki bölüm hesabına girmez) varsa → "Sıradaki: S2 B6" kartı; dizinin son bölümü izlendiyse dizi rafta yok.
- [x] Raf son izlenme zamanına göre en yeni solda, en fazla 20 kart; boşsa raf gizli.
- [x] Kart bağlam menüsü: "Detaylar", "İzlendi olarak işaretle", "Listeden kaldır" — film için konum silinir; dizi için `series_continue_hidden` yazılır ve dizi yeni bir bölüm izlenene kadar rafta görünmez (test).
- [x] Çevrimdışı klasördeki öğenin kartı soluk + "Bağlı değil" rozetiyle yine görünür.
- [x] Öne çıkan alan kuralı: "İzlemeye devam et"teki en son izlenen öğe; raf boşsa "Son eklenenler"in ilk öğesi (belirlenimci; test). Buton metni kayıtlı konum varsa "Devam et", yoksa "Oynat".
- [x] Raftan veya öne çıkan alandan açılan öğe sormadan kayıtlı konumdan devam eder; sıradaki bölüm kartı baştan başlar (FakePlayerEngine `load(path, start)` testi).
- [x] Dizi detayındaki "sıradaki bölüm" (`isNext`, birincil buton, varsayılan sezon) bu kurala bağlanır (T-021 geçici kuralının yerine).
- [x] Bir dosyanın oynatılıp kapanmasından sonra ana sayfaya dönüldüğünde raf ≤500 ms içinde güncellenmiş olur (model sinyali testi).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek bir filmi 5 dk izleyip çık: ana sayfada rafta ilerleme çubuğuyla görünür; karttan açınca kaldığı yerden başlar.

## Teknik notlar
- Tasarım: `s02-home.html` (normal, kart bağlam menüsü), `docs/03-design.md` metin kararları 1-2 ("Devam et · S2 B5").
- Sorgu SQL'i `LibraryQueries`'de; 2.000 öğede ≤100 ms (perf testine eklenir).

## Muhtemel dosyalar
- `src/library/ContinueWatching.{h,cpp}`
- `src/ui/ContinueShelfModel.{h,cpp}`
- `src/ui/HomeViewModel.cpp`
- `qml/pages/HomePage.qml`
- `qml/components/ContinueCard.qml`
- `tests/integration/tst_continue_watching.cpp`
- `tests/qml/tst_ContinueShelf.qml`

---
## Developer notları
- 2026-12-15: `LibraryQueries::continueWatching()` + saf kural `ContinueWatching::target` (`src/library`); `ContinueShelfModel`
  (`Library.continueModel`), `HomeViewModel::playContinue / openContinueDetails / markContinueWatched / removeFromContinue`.
  Sorgu 2.000 öğede 11 ms (sınır 100 ms, `tst_library_perf`).
- Sıradaki bölüm: en son izlenen bölüm yarımsa o; izlendiyse ondan sonraki **izlenmemiş** ilk bölüm (aradaki izlenmişler
  atlanır). Sonrasında bölüm yoksa daha önce yarım kalmış bölüm. Yarım kalan özel bölüm kart olur, izlenen özel bölüm olmaz.
- Son izlenme = `last_played_at` ile `watched_at`'in büyüğü: elle "izlendi" işareti de diziyi rafta öne alır ve "Listeden
  kaldır"dan sonra geri getirir. Kaldırılan dizinin bölüm konumu silinmez; dizi detayı oradan devam eder.
- Kartın "İzlendi olarak işaretle"si filmde filmi, dizide kartın bölümünü işaretler.
- `LibraryQueries::nextEpisode` aynı kuralı kullanır; hiç izlenmemiş dizide ve bitmiş dizide T-021 davranışı sürer.
- Öne çıkan alan: "İzlemeye devam et" satırı, "Devam et · S2 B1" / "Devam et (01:12:40)", kalan süre, çevrimdışı rozeti. Sapma:
  prototipteki tür, puan ve bölüm adı eklenmedi; dar pencerede özet 2, başlık sarılırsa 1 satır (üst çubuğa taşmasın diye).
- `load(path, start)` zinciri iki testte: raf/öne çıkan → oynatıcı konumu `tst_ContinueShelf`, konum → `load` `tst_PlayerPage`.
- Çevrimdışı karta tıklamak şimdilik oynatıcıda hata verir; "Diski takın" penceresi T-033.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

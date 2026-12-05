# T-028: İzlemeye devam et: sorgu, raf, öne çıkan kuralı, Listeden kaldır, devam/baştan seçimi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 6
- **Story:** US-018, US-005 (öne çıkan kuralı), US-016 (raftan sormadan devam), US-007, US-008
- **Bağımlılık:** T-026, T-018

## Hedef
Ana sayfadaki "İzlemeye devam et" rafını, dizilerde sıradaki bölüm mantığıyla birlikte yap; öne çıkan alan kuralını
tamamla; detay sayfalarının devam/baştan seçimlerini kesinleştir.

## Kabul kriterleri
- [ ] `ContinueWatching` sorgusu (birim/entegrasyon testli, fixture DB): yarıda kalmış (30 sn–%90) film → film kartı (ilerleme, "N dk kaldı"); bölümü yarıda kalmış dizi → tek kart, o bölümü hedefler ("S2 B5 · N dk kaldı"); bölüm izlendi ve diskte sonraki bölüm (aynı sezonda sonraki numara, yoksa sonraki sezonun ilk bölümü; Sezon 0 sıradaki bölüm hesabına girmez) varsa → "Sıradaki: S2 B6" kartı; dizinin son bölümü izlendiyse dizi rafta yok.
- [ ] Raf son izlenme zamanına göre en yeni solda, en fazla 20 kart; boşsa raf gizli.
- [ ] Kart bağlam menüsü: "Detaylar", "İzlendi olarak işaretle", "Listeden kaldır" — film için konum silinir; dizi için `series_continue_hidden` yazılır ve dizi yeni bir bölüm izlenene kadar rafta görünmez (test).
- [ ] Çevrimdışı klasördeki öğenin kartı soluk + "Bağlı değil" rozetiyle yine görünür.
- [ ] Öne çıkan alan kuralı: "İzlemeye devam et"teki en son izlenen öğe; raf boşsa "Son eklenenler"in ilk öğesi (belirlenimci; test). Buton metni kayıtlı konum varsa "Devam et", yoksa "Oynat".
- [ ] Raftan veya öne çıkan alandan açılan öğe sormadan kayıtlı konumdan devam eder; sıradaki bölüm kartı baştan başlar (FakePlayerEngine `load(path, start)` testi).
- [ ] Dizi detayındaki "sıradaki bölüm" (`isNext`, birincil buton, varsayılan sezon) bu kurala bağlanır (T-021 geçici kuralının yerine).
- [ ] Bir dosyanın oynatılıp kapanmasından sonra ana sayfaya dönüldüğünde raf ≤500 ms içinde güncellenmiş olur (model sinyali testi).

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

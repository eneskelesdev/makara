# T-021: Dizi detay sayfası (sezon seçici, bölüm listesi)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-008, US-016 (buton), US-017 (işaret)
- **Bağımlılık:** T-017, T-018, T-005

## Hedef
Dizi detay sayfası sezon seçici ve bölüm listesiyle, sıradaki bölümü hedefleyen birincil butonla açılsın.

## Kabul kriterleri
- [x] Sayfa arka plan görseli, başlık, yıl aralığı ("2017–2020"), türler, özet, sezon seçici ve seçili sezonun bölüm listesini gösterir (S-05).
- [x] Bölüm satırı: numara, ad, süre, küçük resim (yoksa yer tutucu), kısa özet (2 satır elide), izlendi işareti, kısmen izlenmişse ilerleme çizgisi; sıradaki bölüm sol aksan çizgi + "Sıradaki" rozetiyle.
- [x] Açılışta seçili sezon "sıradaki bölüm"ün sezonudur; yoksa diskteki ilk sezon (Sezon 0 hariç). Sezon 0 varsa "Özel bölümler" adıyla seçicide en sonda.
- [x] Birincil buton sıradaki bölümü hedefler: "Oynat · S1 B3" / "Devam et · S1 B3" (`resume_ep` ve oynat karşılığı; G3 metin kararı).
- [x] Diskte olmayan bölümler listelenmez.
- [x] Bölüme tıklanınca: kayıtlı konum yoksa oynatılır; kayıtlı konum varsa "Devam et (ss:dd:ss)" / "Baştan başla" seçim diyaloğu açılır (`ep_choice_text`) (QML testi FakePlayerEngine `load` parametresiyle).
- [x] Bölüm satırı bağlam menüsü (sağ tık ve "…" butonu): "İzlendi olarak işaretle"/"İzlenmedi olarak işaretle"; sezon menüsünde "Sezonu izlendi işaretle" — menüler ve sinyaller burada, işlev T-027'de.
- [x] Klavye: sezon seçici ve bölüm listesi Tab/oklarla gezilir, Enter oynatır, Esc geri.

## Teknik notlar
- Tasarım: `s05-series.html` (normal, sezon seçici, sezon menüsü, bölüm menüsü, Devam/Baştan seçimi, özel bölümler).
- Sıradaki bölüm hesabı `ContinueWatching`'den gelir (T-028); bu görevde yoksa ilk izlenmemiş bölüm geçici kuralı kullanılabilir, T-028 kesinleştirir.

## Muhtemel dosyalar
- `qml/pages/SeriesDetailPage.qml`
- `qml/components/SeasonSelector.qml`
- `qml/components/EpisodeRow.qml`
- `qml/components/ResumeChoiceDialog.qml`
- `src/ui/SeriesDetailViewModel.{h,cpp}`
- `tests/qml/tst_SeriesDetailPage.qml`

---
## Developer notları
- Sıradaki bölüm geçici kuralı `LibraryQueries::nextEpisode`: ilk izlenmemiş bölüm (özel bölümler en sonda); hepsi izlendiyse
  ilk bölüm, "Sıradaki" işareti olmadan. T-028 kesinleştirir. Aynı bölümün iki dosyası varsa ve biri izlendiyse öteki
  "sıradaki" sayılır (T-028'de ele al).
- Bölüm listesi sayfanın kaydırıcısı olan `ListView` (uzun sezonlarda yalnız görünen satırlar). `EpisodeRow`, `SeasonSelector`,
  `ResumeChoiceDialog`; `AppDialog`'a üçüncü düğme, `ContextMenu`'ye seçili öğe + sağ ipucu eklendi. Yeni kimlikler: `play_ep`, `item_gone`.
- T-017 notları uygulandı: ızgara toplamları yalnız eşleşmiş bölümleri sayar; `EpisodeListModel` yerinde güncellenir.
- Düzeltilen hata (T-018'den): `ContextMenu` öğeleri ebeveynsiz oluşturulduğu için çöp toplayıcıyla silinip menü yeniden
  kurulurken (ör. dil değişimi) çökme oluyordu.
- Sapmalar: dizi puanı yok (şemada alan yok). Adı bilinmeyen bölüm "S1 B2" diye görünür. Menüler yalnız sinyal yayar (T-027, T-030).
- **Elle doğrulama:** gerçek bir dizide bölüm görselleri, uzun sezonda kaydırma akıcılığı.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar
- (T-017 QA/review) Dizi ızgarasının watched/progress değeri eşleşmiş diziye katılmış bekleyen bölümleri de sayıyor; dizi detayındaki N/M yalnız eşleşmişleri. Izgara toplamlarında yalnız `match_state='matched'` dosyaları say (US-017 N/M ile birebir).
- (T-017 QA/review) `EpisodeListModel.load()` aynı sezonda dosya kümesi değişince reset ediyor (kaydırma kaybolur). T-018'deki ortak yerinde güncelleme yardımcısını burada da kullan.

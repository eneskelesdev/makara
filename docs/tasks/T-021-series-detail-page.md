# T-021: Dizi detay sayfası (sezon seçici, bölüm listesi)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-008, US-016 (buton), US-017 (işaret)
- **Bağımlılık:** T-017, T-018, T-005

## Hedef
Dizi detay sayfası sezon seçici ve bölüm listesiyle, sıradaki bölümü hedefleyen birincil butonla açılsın.

## Kabul kriterleri
- [ ] Sayfa arka plan görseli, başlık, yıl aralığı ("2017–2020"), türler, özet, sezon seçici ve seçili sezonun bölüm listesini gösterir (S-05).
- [ ] Bölüm satırı: numara, ad, süre, küçük resim (yoksa yer tutucu), kısa özet (2 satır elide), izlendi işareti, kısmen izlenmişse ilerleme çizgisi; sıradaki bölüm sol aksan çizgi + "Sıradaki" rozetiyle.
- [ ] Açılışta seçili sezon "sıradaki bölüm"ün sezonudur; yoksa diskteki ilk sezon (Sezon 0 hariç). Sezon 0 varsa "Özel bölümler" adıyla seçicide en sonda.
- [ ] Birincil buton sıradaki bölümü hedefler: "Oynat · S1 B3" / "Devam et · S1 B3" (`resume_ep` ve oynat karşılığı; G3 metin kararı).
- [ ] Diskte olmayan bölümler listelenmez.
- [ ] Bölüme tıklanınca: kayıtlı konum yoksa oynatılır; kayıtlı konum varsa "Devam et (ss:dd:ss)" / "Baştan başla" seçim diyaloğu açılır (`ep_choice_text`) (QML testi FakePlayerEngine `load` parametresiyle).
- [ ] Bölüm satırı bağlam menüsü (sağ tık ve "…" butonu): "İzlendi olarak işaretle"/"İzlenmedi olarak işaretle"; sezon menüsünde "Sezonu izlendi işaretle" — menüler ve sinyaller burada, işlev T-027'de.
- [ ] Klavye: sezon seçici ve bölüm listesi Tab/oklarla gezilir, Enter oynatır, Esc geri.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar
- (T-017 QA/review) Dizi ızgarasının watched/progress değeri eşleşmiş diziye katılmış bekleyen bölümleri de sayıyor; dizi detayındaki N/M yalnız eşleşmişleri. Izgara toplamlarında yalnız `match_state='matched'` dosyaları say (US-017 N/M ile birebir).
- (T-017 QA/review) `EpisodeListModel.load()` aynı sezonda dosya kümesi değişince reset ediyor (kaydırma kaybolur). T-018'deki ortak yerinde güncelleme yardımcısını burada da kullan.

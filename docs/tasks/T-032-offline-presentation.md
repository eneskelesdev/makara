# T-032: Çevrimdışı görünüm: disk ve UUID çakışma şeritleri, örtü ve rozetler

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-021, US-033, US-007 (çevrimdışı rozet), US-018 (soluk kart)
- **Bağımlılık:** T-028, T-019

## Hedef
Diski bağlı olmayan klasörlerin öğeleri tüm göz atma yüzeylerinde tutarlı biçimde soluk ve rozetli görünsün; ana sayfada
bilgi şeridi ve disk kimliği çakışması uyarısı çıksın. Gezinme ve detay normal çalışmaya devam etsin.

## Kabul kriterleri
- [ ] Bir klasörün diski bağlı değilken uygulama çökmeden ≤2 sn içinde ana sayfayı açar; o klasörün tüm öğeleri önbellekteki poster ve bilgilerle görünür (FakeVolumeSource + fixture DB, perf zamanlamalı QML testi).
- [ ] Ana sayfada üst çubuğun altında "'<disk adı>' bağlı değil…" bilgi şeridi (`banner_offline`) görünür; birden fazla çevrimdışı disk varsa her disk için ayrı satır ya da birleşik metin (tasarımdaki gibi). Şerit kapatılabilir; kapatma durumu disk durumu değişmedikçe yeni açılışta da geçerli değildir — yani yeni açılışta şerit tekrar görünür (US-021).
- [ ] Disk adı kuralı: son bilinen etiket; yoksa son bilinen bağlama noktası adı; yolla tanınan klasörde klasör yolu (T-007 kuralı); UUID göz atma yüzeylerinde görünmez.
- [ ] Çevrimdışı öğeler raflarda, ızgaralarda, İzlemeye devam et kartlarında, Eşleşmeyenler'de ve detay sayfalarında (backdrop + poster örtüsü, başlık üstünde "<disk> bağlı değil" rozeti, dosya bilgisinde "<disk> · ● Bağlı değil") gösterilir; detay ve gezinme normal çalışır.
- [ ] İki klasörden biri çevrimdışıyken yalnızca o klasörün öğeleri soluk görünür (test).
- [ ] Klasörün eski bağlama yoluna kimliği farklı başka disk bağlıyken klasör çevrimdışı görünür (US-033; FakeVolumeSource testi).
- [ ] Aynı UUID iki farklı cihazda bağlıyken ana sayfada mercan uyarı şeridi "Disk kimliği birden fazla diskte bulundu: <disk>…" (`banner_uuid`) + "Detaylar" (Ayarlar > Kütüphane) görünür; ilgili klasörler çevrimdışı davranır, hiçbir kayıt silinmez (test).
- [ ] Disk durumu değişince (FakeVolumeSource `changed`) şerit ve örtüler ≤5 sn içinde (testte anında) güncellenir.

## Teknik notlar
- Tasarım: `docs/03-design.md` "Harici disk durumlarının görsel dili", `s02-home.html#offline`, `#uuid`, `s03-browse.html` (çevrimdışı), `s04-movie.html` (çevrimdışı).
- `Library.banners` modeli (tür, disk adı, eylem) C++'ta; kapatılan şeritler bellek içi (oturum boyunca) tutulur.

## Muhtemel dosyalar
- `src/ui/BannerModel.{h,cpp}`
- `qml/components/Banner.qml`
- `qml/pages/HomePage.qml`
- `qml/pages/MovieDetailPage.qml`
- `qml/pages/SeriesDetailPage.qml`
- `tests/qml/tst_OfflinePresentation.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

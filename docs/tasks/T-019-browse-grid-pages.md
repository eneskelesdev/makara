# T-019: Filmler ve Diziler ızgara sayfaları

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-006, US-017 (rozet), US-021 (örtü)
- **Bağımlılık:** T-017, T-018

## Hedef
Üst gezinmedeki Filmler ve Diziler sekmeleri tüm kütüphaneyi poster ızgarası olarak, sıralama seçenekleriyle göstersin.

## Kabul kriterleri
- [x] "Filmler" tüm filmleri, "Diziler" her diziyi tek poster olarak ızgarada listeler; başlıkta sayı ("N film" / "N dizi", çoğul ID'leri).
- [x] Sıralama menüsü: "Başlık (A–Z)" (varsayılan), "Son eklenen", "Yıl"; seçim anında uygulanır ve sayfa oturum boyunca hatırlanır.
- [x] Izgara sütun sayısı pencere genişliğine göre uyarlanır (`GridView` hücre genişliği poster boyutu + 16 aralık); poster oranı 2:3 bozulmaz (QML testi 1024 ve 1920 genişlikte sütun sayısı ve oran).
- [x] İzlenmiş filmde onay rozeti, kısmen izlenmişte ilerleme çizgisi görünür; çevrimdışı klasördeki öğeler örtü + rozetle görünür.
- [x] Film/dizi yoksa "Henüz film yok" / "Henüz dizi yok" boş durumu + "Klasörleri yönet" (Ayarlar > Kütüphane).
- [x] Yükleme sırasında skeleton ızgara.
- [x] 2.000 öğede sayfa açılışı ≤1 sn (QML perf testi: `Router.openBrowse` → `GridView.count` doluyken geçen süre).
- [x] Klavye: ok tuşlarıyla ızgarada gezinme, Enter detay, Esc geri; posterden detaya gidip geri dönünce kaydırma konumu korunur.

## Teknik notlar
- Tasarım: `s03-browse.html` (filmler, diziler, sıralama menüsü, çevrimdışı, yükleniyor, boş).
- `BrowsePage.qml` tek sayfa, `mode` özelliğiyle; T-040 (tür) ve T-041 (arama) aynı sayfayı kullanacak.

## Muhtemel dosyalar
- `qml/pages/BrowsePage.qml`
- `qml/components/SortMenu.qml`
- `qml/components/EmptyState.qml`
- `src/ui/BrowseViewModel.{h,cpp}`
- `tests/qml/tst_BrowsePage.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

**Ne yapıldı**
- `src/ui/BrowseViewModel.{h,cpp}` (yeni, QML singleton `Browse`): film ve dizi ızgarası için oturum boyu yaşayan iki
  `GridModel` (`movies`, `series`; ilk dolumdan önce `null`, `modelsChanged`). `load(mode)` ilk dolumu kuyruğa atar
  (`Options::loadDelayMs`, varsayılan 0: sayfa önce skeleton ızgarayı ve push geçişini çizer), aynı mod tekrar
  istenirse yeni dolum yok. Sıralama sayfanın modelinde durduğu için oturum boyunca hatırlanır; her sayfanın kendi
  sıralaması var. `open(mode, row)` film/dizi detayına gider (bekleyen öğe, aralık dışı satır, bilinmeyen mod: `false`).
  Home ile aynı kütüphane sinyallerini izler (klasör değişimi, tarama partisi, eşleştirme) ve dolu ızgaraları bir olay
  döngüsü turunda birleşmiş tek `reload()` ile yerinde günceller; hiç açılmamış ızgara dolmaz. `AppContext::browse()`,
  `UiRegistration.h` `BrowseSingletonRegistration` (QML_FOREIGN kalıbı).
- `qml/pages/BrowsePage.qml`: yer tutucu yerine gerçek ızgara. `GridView` sayfanın kaydırıcısıdır (aşağıda AppPage
  değişikliği), böylece yalnız görünen satırların delegesi var; `reuseItems: true`; yuvarlak köşe maskesi ızgara başına
  tek (`PosterMask`, `Poster.sharedMask`). Sütun sayısı = sığan (poster genişliği 148/184 + 16 aralık) adedi, posterler
  satırı doldurmak için genişler, oran 2:3. Poster altında başlık + yıl (s03 `.under`; çevrimdışıda %55 opaklık),
  ızgarada posterin üstüne başlık örtüsü yok (`Poster.captionEnabled: false`). Sayfa başı (h1, "N film"/"N dizi",
  sıralama seçicisi) ızgarayla birlikte kayar. Yüklenirken 18 hücrelik skeleton ızgara; boşken "Henüz film yok" /
  "Henüz dizi yok" + "Klasörleri yönet" (`Router.openSettings("library")`). Tür/arama modları T-040/T-041'e kadar
  "Yakında" yer tutucusu (ShellQa'nın uzun arama başlığı testi için `pageTitle` aynı kaldı).
- Klavye: ızgara tek Tab durağı (sıra: üst çubuk → sıralama → ızgara); oklar (Yukarı/Aşağı bir satır, kısa son satıra
  Aşağı son öğeye gider), Home/End, Page Up/Down, Enter/Return/Space detay, Esc geri (kabuk). Geçerli poster üst
  çubuğun altında ve odak halkasıyla görünür kalacak şekilde kaydırılır (Motion.reduced değilse yumuşak). Fareyle
  kaydırıldıktan sonra Tab ile gelen odak görünen ilk postere gelir. Sekme değişimi yeni sayfa açar (en üstte,
  geçerli 0); detay → Geri aynı sayfa örneğine döner: kaydırma, geçerli poster ve klavye odağı korunur.
- `qml/components/SortMenu.qml` (yeni): s03 `.select` + `.menu` (radyo öğeler, seçili olan aksan rengi + onay);
  Enter/Space açar, oklar, Enter seçer, Esc kapatır (geri gitmez), odak seçiciye döner. `Accessible.role: ComboBox`.
- `qml/components/EmptyState.qml`: prototipe yaklaştırıldı (80 px surface-2 daire içinde ikon, h2 başlık, en fazla
  520 px açıklama) + isteğe bağlı ikincil düğme (`actionText`, `actionTriggered`). Yer tutucu sayfalar da bunu
  kullanıyor (görünüm değişti, metinler aynı).
- `qml/components/AppPage.qml`: `flickable` artık yazılabilir (varsayılan yerleşik flickable) ve yeni `body` yuvası:
  kendi görünümünü getiren sayfa (BrowsePage) onu `body`'ye koyup `flickable: grid` der; yerleşik flickable gizlenir.
  `scrolled` `contentY - originY` ile hesaplanır. Diğer sayfalarda davranış aynı.
- `assets/icons/chevron-down.svg` (Lucide 1.8.0 yerel paketten, README kuralıyla) + `qml/CMakeLists.txt`.
- Theme: ızgara/sayfa başı/seçici/boş durum ölçüleri (`grid*`, `pageHead*`, `select*`, `empty*`).
- Çeviri: kullanılan tüm kimlikler (`sort`, `sort_title`, `sort_added`, `sort_year`, `movie_count`, `series_count`,
  `no_movies`, `no_series`, `no_items_hint`, `manage_folders`) iki `.ts`'te zaten bitmiş çeviriyle vardı;
  `update_translations` değişiklik üretmedi.

**Aktarılan notlar**
- (T-018 review) Poster katman/maske maliyeti: `reuseItems: true` + ızgara başına tek paylaşılan maske (Poster'a
  `sharedMask`; kendi maskesi artık bir Loader, paylaşılan verilince oluşmuyor). Ölçüm (`tst_BrowsePerf`, 1920x1080,
  2.000 film / yarısı posterli yarısı yer tutucu, yazılım arka ucu): sayfa açılışı ilk 87-92 ms, tekrar 43-77 ms;
  tüm ızgarayı ekran ekran kaydırma (76 ekran) `reuseItems: true` ile ekran başına ~12 ms, `false` ile ~42 ms.
  GPU/FPS ölçümü (MultiEffect yazılım arka ucunda çizilmiyor) elle doğrulamada.
- (T-008/T-016) Yer tutucu posterdeki `AppIcon` MultiEffect'i: CPU tarafı yukarıdaki ölçümde (yarı yer tutucu) sorun
  göstermedi; GPU maliyeti elle doğrulamada ölçülmeli, gerekirse önceden renklendirilmiş SVG (takip işi).
- (T-018 nit) `Shelf.qml`: `contentY: -list.topMargin`; odaklanınca ilk görünen öğe `indexAt(..., itemHeight / 2)`;
  `Theme.shelfPaddingTop` artık en uzun raf posterinin (184x276) hover büyümesinin yarısı + halka payından türetiliyor
  (10 → 11; 1440 px'teki ~1 px kırpılma); hover bulanıklığı için `Poster` yüz katmanı büyütülmüşken
  `layer.textureSize` = boyut x 1,05 x DPR (ContinueCard'da aynı düzeltme yapılmadı, takip işi).

**Değişen / yeni dosyalar**
- Yeni: `src/ui/BrowseViewModel.{h,cpp}`, `qml/components/SortMenu.qml`, `qml/components/PosterMask.qml`,
  `assets/icons/chevron-down.svg`, `tests/integration/tst_browse_view_model.cpp`, `tests/qml/tst_BrowsePage.qml`,
  `tests/qml/tst_BrowsePerf.qml`.
- Değişen: `qml/pages/BrowsePage.qml`, `qml/components/{AppPage,EmptyState,Poster,Shelf}.qml`, `qml/Theme.qml`,
  `qml/CMakeLists.txt`, `qml/registration/UiRegistration.h`, `src/CMakeLists.txt`, `src/app/AppContext.{h,cpp}`,
  `tests/CMakeLists.txt`, `tests/support/QmlTestEnvironment.{h,cpp}` (`addVolumeFolder`, `buildLibrary`,
  `setMoviePlayback`; `refreshLibrary` Browse'u da yeniler), `tests/qml/tst_Router.qml`.

**Testler**
- `tst_browse_view_model` (integration, 7): kuyruklu tek ilk dolum, bilinmeyen modlar, sayfa başına hatırlanan
  sıralama, kütüphane değişiminde yerinde ve birleşik yeniden yükleme, `open()` gezinmesi (bekleyen/aralık dışı yok).
- `tst_BrowsePage` (qml, 15): skeleton (oturumun ilk dolumu), sayılar ve dizi başına tek poster (TR/EN çoğul),
  1024 (5 sütun) ve 1920 (9 sütun) genişlikte sütun sayısı + 2:3 oran + kenar boşlukları, sıralama menüsü fare ve
  klavye ile + oturum boyu hatırlama, izlendi/ilerleme/çevrimdışı (disk çıkarılınca)/bekleyen poster, boş durumlar +
  "Klasörleri yönet" klavyeyle, ok/Home/End/PageDown gezinmesi + Enter/Space/tık detay + Esc ile konum/odak korunması,
  fareyle kaydırma sonrası Tab odağı, sekme değişiminde en üst, TR/EN metin sığması.
- `tst_BrowsePerf` (qml + perf): 2.000 öğe açılış ≤1 sn (ölçülen ~90 ms), tüm ızgarayı kaydırma.
- `ctest --preset dev`: 111/111 geçti (`-j8`). `cmake --build --preset dev` uyarısız, `tools/lint.sh` temiz.

**Sapmalar**
- Mevcut testler güncellendi (davranış bilerek değişti): `tst_Router` `test_placeholderPagesShowTitleAndEmptyState`
  Filmler/Diziler için artık "Henüz film/dizi yok" bekliyor; `test_backKeepsScrollPosition` içerik sütununa 4000 px
  öğe eklemek yerine 100 filmlik kütüphane kuruyor ve ızgarayı (sayfanın `flickable`'ı) kaydırıyor.
- Dizi ızgarasında alt satırda prototipteki yıl aralığı/sezon sayısı yok, ilk yayın yılı var (model bu alanları
  taşımıyor; T-021 sonrası takip işi olabilir).
- İlk dolum hatası (veritabanı) olursa film ızgarası boş durumu gösterir (log `makara.ui`), ayrı hata ekranı yok.
- Sütun genişliği tam piksele yuvarlandığı için son sütun sağ kenar boşluğundan sütun sayısından az piksel (1920'de
  6 px) içeride kalabiliyor.

**Önerilen takip işleri**
- `ContinueCard` için de `layer.textureSize` (hover bulanıklığı) ve paylaşılan maske.
- GPU ölçümüne göre yer tutucu `AppIcon` MultiEffect'i yerine önceden renklendirilmiş SVG.

**Elle doğrulama (kullanıcı, gerçek GPU / Wayland)**
- 2.000+ öğeli gerçek kütüphanede Filmler sayfasında hızlı kaydırma akıcı mı (takılma yok), posterlerin yuvarlak
  köşeleri doğru mu, hover'da poster keskin mi (bulanıklık yok), Intel ve `tools/run-nvidia.sh` ile.
- Disk çıkarılınca ilgili posterlerde örtü + "Bağlı değil" rozeti, takılınca kalkması.
- 1024x640 ve 1440+ pencerede düzen (sütunlar, sağ kenar hizası), TR/EN.

**Kapanış (2026-12-15):** yarım kalan QA testleri geçti; buldukları tek kusur düzeltildi (sıralama menüsü klavyeyle
kapanınca odak halkası geri geliyor, `SortMenu.qml`). Ayrı QA/review yapılmadı (yeni çalışma düzeni, `CLAUDE.md`).

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-008 review) `AppIcon` her ikon için bir `MultiEffect` kullanıyor; poster ızgarasında yüzlerce örnekte maliyetli olabilir, ölç.
- (T-016 review) Yer tutucu posterdeki `AppIcon` her örnekte bir `MultiEffect` kullanıyor; yüzlerce posterlik ızgarada ölç, gerekirse tek paylaşılan efekt ya da önceden renklendirilmiş SVG kullan.
- (T-018 review, minor) Her Poster/ContinueCard delegesi iki ekran dışı doku (kendi `layer` + aynı maske katmanı) ve bir `MultiEffect` taşıyor; delegeler yeniden kullanılmıyor. 2.000 öğelik ızgarada takılma riski: GridView'de `reuseItems: true`, maskeyi ızgara başına tek öğe olarak paylaş ya da katmanı yalnız görsel hazırken aç. Perf/FPS ölçümüyle karar ver.
- (T-018 review, nit) `Shelf.qml`: `contentY: -Theme.shelfPaddingTop` → `-list.topMargin`'e bağla; `indexAt`'e verilen y `shelf.itemHeight / 2` olmalı (satır ~232); 1440 px'te odak halkası üstten ~1 px kırpılıyor, `shelfPaddingTop`'u poster yüksekliği ve halka payından türet; hover'da katman dokusu 1,05 büyütüldüğü için hafif bulanıklık (`layer.textureSize`).

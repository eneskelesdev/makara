# T-018: Poster, ContinueCard ve Shelf bileşenleri + klavye gezinmesi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-005, US-006, US-017 (rozet), US-021 (örtü), NFR-11
- **Bağımlılık:** T-016

## Hedef
Göz atma ekranlarının yapı taşlarını tasarımdaki tüm durumlarıyla tamamla: poster (hover, odak, izlendi, ilerleme,
bağlı değil, yer tutucu, eşleşme bekliyor, yükleniyor), 16:9 "İzlemeye devam et" kartı ve ok butonlu, klavyeyle
gezilebilen yatay raf.

## Kabul kriterleri
- [ ] Poster: hover'da `scale 1.05` (200 ms OutCubic) + `shadow-1` + başlık; odakta 2 px aksan halka; izlendi → yeşil onay rozeti; kısmen izlendi → alt ilerleme çizgisi; `available=false` → `colorOfflineVeil` örtü + sol altta "Bağlı değil" rozeti (ikon + metin); görsel yok → yer tutucu; `matchPending` → "Eşleşme bekliyor" rozeti; görsel yüklenirken skeleton. `Accessible.name` = başlık + durum (ör. "Yörünge 7, Bağlı değil").
- [ ] ContinueCard (16:9, kompakt 264×149, geniş 300×169): arka plan/still görseli, başlık, alt satır ("S2 B5 · 18 dk kaldı" / "Sıradaki: S3 B1" / "52 dk kaldı" — çeviri ID'leri `cw_ep`, `cw_next`, `min_left`), ilerleme çizgisi, hover'da oynat ipucu, sağ tık/menü tuşu bağlam menüsü sinyali.
- [ ] Shelf: başlık (h2), yatay `ListView`; kenar okları yalnızca hover/odakta ve kaydırılabilir yönde görünür (başta sol, sonda sağ gizli); Shift+tekerlek ve yatay touchpad rafı kaydırır, düz dikey tekerlek sayfayı kaydırır (G3 kararı); `Tümünü gör` opsiyonel bağlantı.
- [ ] Klavye: Tab/Shift+Tab bölgeler arasında (üst çubuk → hero butonları → her raf), raf içinde ←/→ poster değiştirir, odaklanan poster görünür alana kaydırılır, Enter detay açar (QML testi `keyClick` dizisiyle).
- [ ] Pencere genişliği <1440 → kompakt ölçüler (poster 148×222, kenar boşluğu 32), ≥1440 → 184×276, 56 (QML testi iki genişlikte).
- [ ] Sistem animasyonları kapalıysa (`Qt.styleHints` / ayar okunabiliyorsa) ölçek animasyonu kapanır, yalnızca opaklık kalır.
- [ ] Bileşen testleri her durum için görsel özellikleri doğrular (ör. `available:false` iken örtü `visible` ve rozet metni `qsTrId("not_connected")`).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] 2.000 öğelik demo kütüphanede rafları ve sayfayı kaydır: gözle takılma yok (hedef ≥50 FPS; `QSG_RENDER_TIMING=1` ile kare süreleri ≤20 ms).

## Teknik notlar
- Tasarım: `s10-components.html` (Poster, Yatay kart, Raf), `s02-home.html#hover`, `docs/03-design.md` QML aktarım kuralları 3-5.
- T-016'daki `Poster.qml`/`Shelf.qml` genişletilir; API'yi kıran değişiklikte HomePage güncellenir.
- Bağlam menüsü içeriği (Detaylar, İzlendi olarak işaretle, Listeden kaldır) T-027/T-028'de bağlanır; bu görev menü bileşenini (`ContextMenu.qml`) ve sinyali sağlar.

## Muhtemel dosyalar
- `qml/components/Poster.qml`
- `qml/components/ContinueCard.qml`
- `qml/components/Shelf.qml`
- `qml/components/ContextMenu.qml`
- `qml/components/OfflineBadge.qml`
- `tests/qml/tst_Poster.qml`
- `tests/qml/tst_Shelf.qml`

---
## Developer notları
**Ne yapıldı**
- `Poster.qml` tüm durumlarıyla: hover'da `scale 1.05` (`Behavior`, `Theme.motionBase`, OutCubic) + `shadow-1` (yalnız hover'da
  `Loader` ile `ElevationShadow level 1`) + başlık/yıl altyazısı (siyah %88 → 0 fade); klavye odağında 2 px halka (+ ölçek ve
  altyazı, prototipteki `.is-focus` gibi); izlendi → 24 px yeşil onay noktası; kısmen izlendi → alt ilerleme çizgisi (siyah %55
  iz); `available:false` → `colorOfflineVeil` düz örtü + sol altta `OfflineBadge` (ilerleme varsa 20 px yukarı); görsel yok/okunamıyor
  → yer tutucu; `matchPending` → yer tutucuda "Eşleşme bekliyor" rozeti (`clock`), el imleci yok; görsel yüklenirken `Skeleton`.
  Köşe yuvarlatması: tüm yüz `layer` + `MultiEffect` maskesiyle (radiusSm). `Accessible.name` = başlık + durumlar
  ("Yörünge 7, Bağlı değil", "…, %42 izlendi"). Sağ tık → `contextMenuRequested(x, y)`.
- `ContinueCard.qml` (yeni): 16:9 (264×149 / 300×169), still görseli ya da surface-2 → base gradient (kural 8), alt gölge, başlık +
  ikinci satır (`cw_ep` · `min_left` / `cw_next` / `min_left`, sayılar `Fmt.count`), tam genişlik ilerleme çizgisi, hover/odakta
  oynat ipucu, hover'da ölçek + gölge, odakta halka, çevrimdışı örtü + sağ üstte rozet, sağ tık sinyali.
- `ContextMenu.qml` (yeni, `T.Menu`): `actions` verisinden öğeler/ayraçlar, tehlikeli öğe kırmızı, ↑/↓/Enter/Esc, `triggered(actionId)`;
  başlık `ctx_menu`. İçerik T-027/T-028'de bağlanacak.
- `OfflineBadge.qml` (yeni): `not_connected` rozeti (ikon `unplug`).
- `Shelf.qml`: `variant` ("poster" | "landscape"), `itemWidth/itemHeight` kompakt/geniş; isteğe bağlı "Tümünü gör" bağlantısı
  (`seeAllVisible`, `seeAllClicked`, Tab ile erişilir); kenar okları yalnız hover/odakta ve kaydırılabilir yönde (opaklık
  geçişi, Tab durağı değil, tık %80 genişlik); Shift+tekerlek ve yatay tekerlek/touchpad rafı kaydırır, düz dikey tekerlek sayfaya
  bırakılır (rafın üstünde `NoButton` `MouseArea`; `ListView.interactive: false`, fareyle sürükleme yok); klavye ←/→/Home/End,
  odaklanan öğe kenar boşluğu payıyla görünür alana kaydırılır (yumuşak, `Motion.reduced` ise anında), Enter/Return/Space
  `activated`, Menü tuşu / Shift+F10 `contextMenuRequested(index, item, x, y)`; odak rafa gelince görünürdeki öğe seçilir
  (fareyle kaydırılmışsa). Pencere kompakt↔geniş geçişinde baştaki raf yeni boşluğa hizalanır. Model rolleri `model.x ?? varsayılan`
  ile okunur (eksik rol = varsayılan).
- Azaltılmış hareket: yeni `MotionPreference` (`src/platform`, QML singleton `Motion`, `PlatformRegistration.h`). Qt'de bu ayar
  için stil ipucu yok; `main.cpp`'deki örnek GNOME `org.gnome.desktop.interface enable-animations` değerini XDG Settings portalı
  (`ReadOne`, yoksa `Read`) üzerinden asenkron okur ve `SettingChanged`'i izler. Kurulu örnek yoksa (testler) motor başına D-Bus'a
  dokunmayan, `reduced`'ı yazılabilir bir örnek. `Motion.reduced` iken poster/kart ölçeği ve raf kaydırma animasyonu kapanır,
  opaklık geçişleri kalır.
- T-017 review notu: `GridModel::updateTo`'daki yerinde güncelleme `src/ui/InPlaceListModel.h`'ye (`updateRowsInPlace`, şablon,
  %50 üstü değişimde `false` → çağıran reset eder) taşındı; `GridModel` ve `RecentShelfModel` bundan türer. `RecentShelfModel`
  artık yeni öğe önde/eski öğe sonda gibi değişimlerde reset etmiyor (insert/remove/move). `kindName` ve `itemKey`
  `LibraryPresentation`'a taşındı.
- `ProgressLine`: `trackColor` ve `rounded` özellikleri. `Theme.qml`: QML'e özgü bölüme raf oku, poster rozet/altyazı/ilerleme,
  kart, oynat ipucu ve menü ölçüleri (`proto.css` değerleri).
- Yeni ikonlar (Lucide 1.8.0, STATE.md'deki yerel paketten üretildi): `clock`, `chevron-left`, `chevron-right`, `unplug`, `eye-off`.

**Değişen/eklenen dosyalar**
`qml/components/{Poster,Shelf,ProgressLine}.qml`, yeni `qml/components/{ContinueCard,ContextMenu,OfflineBadge}.qml`,
`qml/Theme.qml`, `qml/CMakeLists.txt`, `qml/registration/PlatformRegistration.h`, yeni `src/platform/MotionPreference.{h,cpp}`,
yeni `src/ui/InPlaceListModel.h`, `src/ui/{GridModel,RecentShelfModel,LibraryPresentation}.{h,cpp}`, `src/ui/HomeViewModel.cpp`,
`src/app/main.cpp`, `src/CMakeLists.txt`, `assets/icons/{clock,chevron-left,chevron-right,unplug,eye-off}.svg`,
testler: yeni `tests/unit/tst_motion_preference.cpp`, `tests/unit/tst_in_place_list_model.cpp`, `tests/qml/tst_Poster.qml`,
`tests/qml/tst_Shelf.qml`; güncellenen `tests/integration/tst_library_home.cpp` (rol adı + yerinde güncelleme),
`tests/qml/tst_HomePage.qml` (Shift+Tab bölgeler, init'te raf odağını temizleme, altyazı başlığı kısaltmaya izinli),
`tests/CMakeLists.txt`.

**Testler:** `ctest --preset dev` 105/105 geçti (`-j8`); `tools/lint.sh` temiz; derleme uyarısız.

**Sapmalar / kararlar**
- `RecentShelfModel` rolü `pending` → `matchPending` (GridModel ile aynı ad; Poster özelliği). C++ enum `MatchPendingRole`.
- Prototipteki `disk-off` ikonunun Lucide karşılığı yok; `unplug` kullanıldı.
- Poster altyazısı placeholder'da da (prototip gibi) hover/odakta görünür. Kart klavye odağında ölçeklenmez (prototip
  `.land-item:focus-visible`), poster ölçeklenir (`.is-focus`).
- Raf okları Tab durağı değildir (klavyede ←/→ var); erişilebilir adları `scroll_left`/`scroll_right`.
- "Recently added" modeli henüz `available/watched/progress` rolü vermiyor (LibraryQueries::recentlyAdded `ShelfItem` döner);
  Poster varsayılanları kullanılır. Bkz. önerilen takip işi.
- Kenar okları `IconButton` değil, raf içi `ShelfArrow` (prototipteki %92 yüzey + kenarlık + 44 px).
- Yeni bağımlılık yok (Qt DBus zaten bağlıydı).

**Elle doğrulama**
- 2.000 öğede kaydırma akıcılığı (görev kriteri; `QSG_RENDER_TIMING=1`). Not: her poster/kart yuvarlak köşe için bir katman +
  `MultiEffect` maskesi kullanıyor; takılma görülürse paylaşılan maske ya da önceden yuvarlatılmış görsel düşünülmeli.
- GNOME Ayarlar > Erişilebilirlik > "Animasyonları azalt" (enable-animations) açıp kapatınca hover ölçeğinin kapanıp açıldığı
  (uygulama açıkken `SettingChanged` ile).
- Gerçek fare tekerleği/touchpad: Shift+tekerlek ve iki parmak yatay kaydırma rafı, düz tekerlek sayfayı kaydırıyor mu.
- Ekran okuyucu (Orca) ile poster adları ("…, Bağlı değil").

**Önerilen takip işi**
- `LibraryQueries::recentlyAdded` / `RecentShelfModel`'e `available`, `watched`, `progress` rolleri (Ana sayfa rafında çevrimdışı
  örtü ve izlendi rozeti; T-020/T-028 civarı).
- `docs/04-architecture.md` batch sonu senkronu: `Motion` singleton'ı (`MotionPreference`), `InPlaceListModel`, `RecentShelfModel`
  rol adı `matchPending`.

**Düzeltme turu 1** (QA FAIL'e göre; `tests/qml/tst_ShelfQa.qml` değiştirilmedi)
- Hata 1: Yatay `ListView` `topMargin`'e göre içeriği kaydırmıyordu; `Shelf.qml`'de `contentY: -Theme.shelfPaddingTop` ile öğeler
  listenin üstünden 10 px aşağıda başlıyor. Böylece ölçeklenen poster ve odak halkası artık kırpılmıyor (üstte 10, altta 14 px
  pay; yanlarda kenar boşluğu). Kenar okları da poster/kartın dikey ortasında.
- Hata 2: Yeni `Shelf.clampCurrent()`: model boşalınca `currentIndex = -1`, mevcut indeksin altına küçülünce son satır, odaklı
  rafa satır gelince 0. ListView `countChanged`'i yalnız bir sonraki yerleşimde yayıyor, bu yüzden modelin
  `rowsRemoved/rowsInserted/modelReset` sinyalleri de izleniyor. Enter/Return/Space ve Menü/Shift+F10 için `currentIndex < count`
  denetimi eklendi.
- İsteğe bağlı: raf oklarına `shadow-1` (`ElevationShadow level 1`) eklendi.
- Sonuç: `ctest --preset dev -j8` 108/108 (`tst_ShelfQa` 16/16), derleme uyarısız, `tools/lint.sh` temiz.

## QA sonucu
**Sonuç:** FAIL
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev -j8` → 107/108 (tek kırmızı `tst_ShelfQa`: 12/16 alt test) ·
`tools/lint.sh` temiz. Developer'ın kendi testleri (`tst_Poster`, `tst_Shelf`, `tst_HomePage`, `tst_in_place_list_model`,
`tst_motion_preference`) yeşil.

QA testleri (yeni): `tests/qml/tst_PosterQa.qml` (26/26), `tests/qml/tst_ShelfQa.qml` (12/16),
`tests/unit/tst_in_place_list_model_qa.cpp` (19/19 dahil init/cleanup; 15 tohum × 300 rastgele ekle/sil/taşı/değiştir turu,
`QAbstractItemModelTester` Fatal, kalıcı indeks takibi, %50 sınırı), `tests/CMakeLists.txt`'e kayıtlı.

| Kriter | Sonuç | Test |
|---|---|---|
| Poster: hover ölçek 1.05 / 200 ms OutCubic, shadow-1, başlık; durumlar (izlendi, ilerleme, bağlı değil + rozet, yer tutucu, eşleşme bekliyor, skeleton); `Accessible.name` TR/EN | PASS (bileşen) | `tst_Poster` (tümü), `tst_PosterQa::test_accessibleNames` (10 durum kombinasyonu TR/EN, ilerleme sınırları), `test_progressBoundaries`, `test_compactBadgesFit` (TR/EN 148 px), `test_longTitlesAreElidedInside`, `test_hoverShadowOnlyOnHover` |
| Poster: odakta 2 px aksan halka | **FAIL (rafta)** | Bileşende halka doğru (`tst_PosterQa::test_focusRingIsTwoPixelAccent`); rafta halkanın üstü ve ölçeklenen posterin üst kenarı kırpılıyor: `tst_ShelfQa::test_posterRoomForScaleAndFocusRing` (Hata 1) |
| ContinueCard: 264×149 / 300×169, still/gradient, ikinci satır `cw_ep`/`cw_next`/`min_left`, ilerleme, oynat ipucu, bağlam menüsü sinyali | PASS | `tst_Poster::test_card*`, `test_contextMenu`, `tst_PosterQa::test_cardBoundaries`, `test_cardHoverShadowAndScale`, `test_cardSkeletonWhileLoadingAndUnreadableImage`, `test_compactBadgesFit` |
| Shelf: h2 başlık, kenar okları yalnız hover/odakta ve kaydırılabilir yönde, Tab durağı değil; Shift+tekerlek / yatay tekerlek rafı, düz tekerlek sayfayı; `Tümünü gör` | PASS (ok dikey konumu hariç) | `tst_Shelf::test_arrows*`, `test_wheel`, `test_titleAndSeeAll`; `tst_ShelfQa::test_arrowsAreNeverTabStops` (hover'da tam Tab/Shift+Tab turu), `test_arrowClickKeepsTheListFocus`, `test_plainWheelMidScrollGoesToThePage` (orta konum, çapraz tekerlek, Shift+yatay), `test_emptyShelf`, `test_longTitleAndSeeAllFit`, `test_arrowNamesInTurkish`. Ok posterin ortasında değil, 10 px aşağıda: `test_arrowsCenteredOnCards` (Hata 1 ile aynı kök) |
| Klavye: Tab/Shift+Tab bölgeler, ←/→, görünür alana kaydırma, Home/End, Enter/Space, Menu/Shift+F10 | PASS (kenar durumu hariç) | `tst_Shelf::test_tab*`, `test_arrowKeys*`, `test_menuKeyAndRightClick`; `tst_HomePage::test_heroButtonsAreReachedByTab`, `test_postersAndDetailsOpenDetailPages`; `tst_ShelfQa::test_upDownGoOnToThePage`, `test_cardShelfKeyboard`, `test_modelChangesWhileFocused`. Model küçülünce bayat indeks: `test_shrinkBelowTheCurrentIndexWhileFocused`, `test_emptiedWhileFocusedDoesNotActivate` (Hata 2) |
| <1440 kompakt (148×222, 32), ≥1440 geniş (184×276, 56) | PASS | `tst_Shelf::test_compactAndWideSizes`, `tst_HomePage::test_compactAndWideSizes` |
| Azaltılmış hareket: ölçek kapalı, yalnız opaklık | PASS | `tst_Poster::test_reducedMotionKeepsOnlyOpacity`, `tst_Shelf::test_smoothScrollingAndReducedMotion`, `tst_PosterQa::test_reducedMotionCaptionStillFades`, `test_reducedMotionSwitchedWhileHovered`, `test_reducedMotionCard`, `tst_ShelfQa::test_reducedMotionKeyboardScrollsAtOnce` |
| Bileşen testleri her durumu doğrular | PASS | yukarıdakiler |
| (Ek) `InPlaceListModel` doğruluğu | PASS | `tst_in_place_list_model_qa` (rastgele turlar, sessiz özdeş güncelleme, %50 sınırı) |
| (Ek) `pending` → `matchPending` | PASS | QML/C++'ta eski rol adına başvuru yok (grep); `tst_library_home`, `tst_Shelf::test_rolesBecomePosterStates` |
| (Ek) i18n / Theme | PASS | Yeni ID'ler (`scroll_left`, `scroll_right`, `see_all`, `ctx_menu`, `awaiting_match`, `not_connected`, `pct_watched`, `cw_ep`, `cw_next`, `min_left`) i18n.js'te ve iki .ts'te bitmiş; `i18n_check` temiz; yeni QML'de renk/ölçü Theme'den |
| (Ek) `MotionPreference` testlerde D-Bus'a dokunmuyor | PASS | `followSystem()` yalnız `main.cpp`'de; `create()` kurulu örnek yoksa D-Bus'suz örnek döner (kod incelemesi + `tst_motion_preference`) |

**Bulunan hatalar:**

1. **(Orta, NFR-11 / kriter 1) Rafta posterler listenin en üstünde duruyor; ölçeklenen poster ve odak halkası üstten kırpılıyor, kenar okları 10 px aşağıda.**
   `Shelf.qml`'de `ListView.topMargin: Theme.shelfPaddingTop` yatay bir ListView'de öğeleri aşağı kaydırmıyor (`contentY` 0 kalıyor);
   öğeler y=0'da, `clip: true` olduğundan üstteki 10 px pay kullanılmıyor, 24 px'lik boşluk altta toplanıyor.
   Yeniden üretme: `./build/dev/tests/tst_ShelfQa ShelfQa::test_posterRoomForScaleAndFocusRing` (raf odaklı, ilk poster 1.05 ölçekte).
   Beklenen: poster listenin üstünden `shelfPaddingTop` (10) px aşağıda, halka tamamen liste içinde (proto.css `.rail-track` padding 10/14).
   Gerçekleşen: poster y=0, halkanın üstü −9.75 px (kırpılıyor; ekran görüntüsünde odaklı posterin üst kenarı ve halkası kesik).
   Aynı kök: `ShelfArrow.y` `shelfPaddingTop` ekliyor, ok posterin dikey ortasından 10 px aşağıda (`test_arrowsCenteredOnCards`: 115 vs 105).
   Ana sayfadaki "Son eklenenler" rafı aynı bileşeni kullanır.

2. **(Düşük) Model mevcut indeksin altına küçülünce `currentIndex` bayat kalıyor; Enter var olmayan satırı bildiriyor, odak halkası kayboluyor.**
   Yeniden üretme: rafa odaklan, End (indeks 29), modeli 3 öğeye düşür (clear + append) ya da tamamen boşalt; Enter'a bas.
   Beklenen: geçerli bir mevcut öğe (halka görünür) ya da sinyal yok.
   Gerçekleşen: `list.currentIndex` 29 kalıyor (3 satır), halkalı öğe yok; boş rafta Enter `activated(1)` yayıyor
   (`Keys.onPressed` yalnız `currentIndex >= 0` kontrol ediyor). `HomeViewModel::openRecent` sınırı kontrol ettiği için bugün zararsız;
   ama T-027/T-028 tüketicileri için tuzak. Testler: `test_shrinkBelowTheCurrentIndexWhileFocused`, `test_emptiedWhileFocusedDoesNotActivate`.

**Notlar (hata değil):**
- Prototipte hover gölgesi `shadow-2` ve raf okunda `shadow-1` var; kriter `shadow-1` dediği için poster doğru, okta gölge yok (küçük görsel sapma).
- Boş bir raf hâlâ Tab durağı (`activeFocusOnTab: true`); Ana sayfa boş rafı göstermediği için şimdilik etkisiz.
- Developer'ın `tst_HomePage` init'indeki `recentShelf.list.focus = false` yalnızca test yalıtımı.
- `MotionPreference::setCurrent(&motion)` çıkışta sıfırlanmıyor (yığın nesnesi, motor ondan önce yıkılıyor; sorun gözlenmedi).

### Tur 2 (düzeltme turu 1 sonrası)
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev -j8` → 108/108 (iki tam koşu) · `tools/lint.sh` temiz.
QA testleri: `tst_ShelfQa` 20/20 (4 yeni), `tst_HomeQa` 12/12 (1 yeni, iki veri satırı), `tst_PosterQa` 26/26, `tst_in_place_list_model_qa` 19/19.

| Kriter / kontrol | Sonuç | Test |
|---|---|---|
| Hata 1: posterler `shelfPaddingTop` altında, halka/ölçek üstten kesilmiyor, oklar dikey ortada | PASS | `tst_ShelfQa::test_posterRoomForScaleAndFocusRing`, `test_arrowsCenteredOnCards`, `test_cardRingInsideTheTrack` (kart halkası ve hover ölçeği) |
| Hata 2: küçülme/boşalmada indeks sınırlanıyor, Enter/Menu/Shift+F10 sinyal vermiyor, satırlar dönünce 0 seçiliyor | PASS | `test_shrinkBelowTheCurrentIndexWhileFocused`, `test_emptiedWhileFocusedDoesNotActivate`, `test_menuKeyAfterEmptying` |
| Regresyon: `contentY` → ←/→, Home/End, ok tıklaması, Shift+tekerlek, `positionViewAtIndex`, model yeniden doldurma | PASS | `tst_ShelfQa::test_offsetSurvivesScrolling` |
| Regresyon: 1440 geniş ölçü + 56 px gutter, sonra 1024'e dönüşte 32 px gutter ve dikey ofset | PASS | `tst_ShelfQa::test_offsetAndGutterAtWideWidth`, `tst_Shelf::test_compactAndWideSizes` |
| Ana sayfa "Son eklenenler": ilk/orta/son odaklı posterde üst/alt/sol/sağ kesilme yok (1024×640, 1440×900) | PASS | `tst_HomeQa::test_recentShelfNothingClipped` + ekran görüntüleri (gözle: halka tam görünür) |
| Önceki tüm kriterler | PASS | Tur 1 tablosu; developer ve QA testleri yeşil |

**Notlar (engelleyici değil):**
- 1440 px'te odaklı posterin halkasının üstünden ~1.1 px kırpılıyor (276 × 0,025 + 4 px halka = 10,9 px > 10 px pay). proto.css'te de
  aynı geometri var (~0,9 px); ekran görüntüsünde halka görünür. Testler 1,5 px pay tanıyor. İstenirse geniş ölçüde `shelfPaddingTop` 11-12.
- Model boşaldığında `currentIndex` -1'e bir sonraki yerleşimde iniyor (yük altında bir an eski değer görülebiliyor); Enter/Menu
  koruması `currentIndex < count` olduğundan sinyal çıkmıyor. QA testi bunu `tryCompare` ile bekliyor (test düzeltmesi).
- `tst_database_perf` bir `-j8` koşusunda bir kez kırmızı, tek başına 3/3 ve sonraki iki tam koşuda yeşil (yük kaynaklı, T-018 dışı).

**Elle doğrulama (otomatik test edilemez):**
- 2.000 öğede raf/sayfa kaydırma akıcılığı (`QSG_RENDER_TIMING=1`, ≥50 FPS); her poster/kart için `layer` + `MultiEffect` maskesi maliyeti.
- GNOME "Animasyonları azalt" açıp kapatınca (`SettingChanged`) hover ölçeğinin canlı kapanıp açılması; portal `ReadOne`/`Read` yanıtı.
- Gerçek fare tekerleği / touchpad iki parmak yatay kaydırma, Shift+tekerlek.
- Orca ile poster/kart adları ve raf adı ("…, Bağlı değil").
- Hata 1 düzeltildikten sonra odaklı/hover posterin üst/alt kenarının 1440+ genişlikte de kırpılmadığının gözle kontrolü.

## Review sonucu
**Sonuç:** APPROVE
**Doğrulama:** `cmake --build --preset dev` (iş yok, uyarısız) · `ctest --preset dev -j8` 108/108 · `tools/lint.sh` temiz.
**Bulgular:**
- [minor] `src/ui/InPlaceListModel.h:49,67`: T-017 review notu (taşımalar eşiğe sayılmıyor, `keys.indexOf` doğrusal)
  yalnızca ortak yardımcıya taşındı, çözülmedi. Öğe sona doğru kayınca (ör. ilk satırın başlığı değişip en sona sıralanırsa)
  n-1 ayrı `beginMoveRows` + O(n²) çıkar; T-031 meta veri dili değişiminde ~2.000 taşıma. Raf (20 öğe) için önemsiz,
  `GridModel` için risk → T-031'deki aktarılmış not geçerli: taşınan satırları eşiğe kat (ya da sıra değişen satır > %50 ise
  reset), konumları `QHash<QString,int>` ile tut. Bu görevde düzeltme şart değil.
- [minor] `qml/components/Poster.qml:115,302`, `qml/components/ContinueCard.qml:95,234`: her delege iki ekran dışı doku
  (`face` katmanı + her posterde aynı olan `faceMask` katmanı) ve bir `MultiEffect` taşıyor; `Shelf.qml:215` ListView
  `reuseItems` kullanmıyor, kaydırmada her yeni delege iki FBO ayırıyor. Rafta (görünür ~8-10 öğe) sorun beklenmez; T-019
  ızgarasında 2.000 öğede takılma riski. → Elle FPS ölçümünde takılma görülürse: maskeyi raf/ızgara başına tek bir öğe
  (`ShaderEffectSource`) olarak paylaş, `reuseItems: true` (+ `ListView.onReused`'da durum sıfırlama), ya da katmanı yalnız
  görsel hazırken etkinleştir. T-019'a not.
- [nit] `qml/components/Poster.qml:115` / `ContinueCard.qml:95`: katman dokusu ölçeklenmemiş boyutta üretilip `frame` ile 1,05
  büyütülüyor; hover/odakta görsel ve altyazı hafif yumuşar. → İstenirse `layer.textureSize` ölçek payıyla.
- [nit] QA notu, 1440 px'te halka ~1,1 px kırpılıyor: `Theme.shelfPaddingTop` (10) geniş ölçüde gereken
  `ceil(276 × 0,025) + focusRingOffset + focusRingWidth` = 11'den küçük. Prototip de aynı geometride ve halka görünür; görsel
  etki ihmal edilebilir. Düzeltilecekse sabiti 12 yapmak yerine rafta `itemHeight` ve `FocusRing.outset`'ten türet (kompakt
  ölçüde de doğru kalır); alt pay 14 zaten yeterli.
- [nit] `qml/components/Shelf.qml:206`: `contentY: -Theme.shelfPaddingTop` doğru (Flickable'ın geçerli alt sınırı
  `-topMargin`, fixup bozmuyor; QA genişlik/yeniden doldurma regresyonlarını doğruladı), ama `-list.topMargin`'e bağlanırsa
  iki değer ayrışamaz.
- [nit] `qml/components/Shelf.qml:232`: `indexAt`'in y'si içerik koordinatında (öğeler y=0'da); `Theme.shelfPaddingTop + 1`
  tesadüfen öğenin içinde kalıyor. → `shelf.itemHeight / 2`.
- [nit] `src/platform/MotionPreference.cpp:4`: `src/platform` `ui/UiLog.h`'ye bağlanıyor (katman yönü ters). → Platform'a ait
  bir kategori (ya da `lcUi` tanımını ortak bir log başlığına taşı).
- [nit] `src/app/main.cpp:72`: `MotionPreference::setCurrent(&motion)` çıkışta sıfırlanmıyor (diğer `setCurrent`'lerle aynı
  desen, motor önce yıkıldığı için zararsız).

**İncelenen ve sorun bulunmayanlar:** `MotionPreference` (asenkron `ReadOne` → `UnknownMethod`'da `Read`, iç içe
`QDBusVariant` açma derinlik sınırlı, hata/oturum veriyolu yok yolları yalnız log, D-Bus'a yalnız `followSystem()` dokunuyor,
o da yalnız `main.cpp`'de; testler D-Bus'suz) · QML_FOREIGN kayıt deseni (`MotionRegistration`) · `clampCurrent()` (model
sinyalleri + `countChanged`; Enter/Menu `currentIndex < count` korumalı) · `RecentShelfModel` `pending` → `matchPending`
(QML'de eski role başvuru yok; `Hero`'nun `pending`'i ayrı `HomeHero` alanı) · `LibraryPresentation::itemKey/kindName` taşıması
· Theme'den renk/ölçü, i18n (`qsTrId` + `//%`, `i18n-allow`'lar gerekçeli ve kendi satırında), `Accessible.name`/odak
  halkası/oklar Tab durağı değil · kapsam (görev dışı değişiklik yok; `AGENTS.md` bu görevin parçası değil).

**Kullanıcının dikkatine:**
- Yeni bağımlılık yok. Yeni QML singleton `Motion` (`MotionPreference`, XDG Settings portalı üzerinden GNOME
  `enable-animations`); `04-architecture.md` batch sonu senkronunda eklenmeli (`InPlaceListModel`, `matchPending` rol adı ile).
- Tasarım sapmaları: `disk-off` yerine Lucide `unplug`; kenar okları `IconButton` değil raf içi bileşen; poster hover gölgesi
  `shadow-1` (prototip `shadow-2`, kriter `shadow-1`).
- Teknik borç: `InPlaceListModel` taşıma eşiği (T-031'de), poster/kart katman + maske maliyeti (T-019 ızgarası ve elle
  2.000 öğe FPS ölçümü bunu karara bağlamalı).
- Elle doğrulama bekleyenler: 2.000 öğede kaydırma akıcılığı, GNOME "Animasyonları azalt" canlı değişimi, gerçek
  tekerlek/touchpad, Orca.

## Önceki görevlerden aktarılan notlar

- (T-016 review, karar 3) Bekleyen poster: "Eşleşme bekliyor" rozeti (`awaiting_match`), el imlecini kaldır (tıklama bir şey yapmaz; rozet geri bildirim), `Accessible.name`'e durum ekle. Poster köşe yuvarlatması burada.
- (T-017 review) `GridModel::updateTo`'daki yerinde güncellemeyi ortak bir yardımcıya çıkar ve `RecentShelfModel`'de kullan (bugün sıra değişince reset ediyor). `KindRole` için `RecentShelfModel::kindName` `LibraryPresentation`'a taşınabilir.

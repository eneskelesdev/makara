# T-008: Uygulama kabuğu: temel bileşenler, üst çubuk, Router, pencere geometrisi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-005 (gezinme), US-019 (rozet yeri), NFR-11, NFR-14
- **Bağımlılık:** T-003

## Hedef
Tüm ekranların üzerine oturacağı kabuğu kur: üst gezinme çubuğu, sayfa yönlendirme (`Router` + `StackView`, geri yığını
ve kaydırma konumu koruma), tasarım sistemindeki temel bileşenler ve pencere boyut/konumunun kalıcılığı.

## Kabul kriterleri
- [x] Üst çubuk (S-02 prototipi): wordmark (→ Ana sayfa), Ana sayfa, Filmler, Diziler, Eşleşmeyenler (sayı rozeti: 0'da gizli), arama alanı yeri (işlevi T-041), Ayarlar ikonu; aktif sekme aksan alt çizgiyle; metinler `qsTrId` (`nav_*`).
- [x] `Router` (C++ singleton) `goHome()`, `openBrowse(mode)`, `openMovie(id)`, `openSeries(id)`, `openUnmatched()`, `openSettings(section)`, `back()` sunar; QML `StackView` ile bağlıdır; `back()` önceki sayfaya kaydırma konumunu koruyarak döner (QML testi: ızgarada kaydırıp detay açıp geri gelince `contentY` aynı).
- [x] Henüz yapılmamış sayfalar için yer tutucu sayfalar (başlık + boş durum) bulunur; tüm sekmeler tıklanabilir ve Esc/geri çalışır.
- [x] Bileşenler (S-10 prototipi, durumlarıyla): `AppButton` (primary/secondary/outline/ghost/danger; sm/md/lg; hover, basılı ölçek 0,97, odak halkası, disabled %40, loading), `IconButton` (ipucu + `Accessible.name`), `Badge`, `Banner` (bilgi/uyarı/hata, kapatılabilir, eylemli), `Toast` (alt orta, 5 sn, üzerine gelince durur), `AppDialog` (480 px, Esc = İptal, ilk odak güvenli eylemde, odak diyalog içinde döner), `ProgressLine`, `Spinner`, `Skeleton` (1200 ms opaklık nabzı).
- [x] Odak göstergesi: her etkileşimli bileşende 2 px `Theme.colorAccent` halka + 2 px zemin boşluğu, yalnızca klavye odağında (`activeFocus && focusReason` klavye); QML testi Tab ile odaklanınca halkanın görünür olduğunu doğrular.
- [x] Pencere boyutu ve konumu QSettings'te saklanır ve açılışta geri yüklenir; asgari 1024×640 (QML testi geometri kaydetme/yükleme fonksiyonunu doğrular).
- [x] Lucide ikonları (kullanılan alt küme) `assets/icons/` altında, `LICENSE-lucide.txt` ile; ikonlar `Image { sourceSize }` ile HiDPI'da net (SVG).
- [x] Tüm bileşenler için `tests/qml/tst_Components.qml` en az şu durumları doğrular: disabled butona tıklama sinyal üretmez; loading butonu tıklanamaz; Toast 5 sn sonra kapanır (kısaltılmış süreyle); AppDialog Esc ile `rejected` yayar.

## Teknik notlar

> **T-001 review notu (orkestratör):** `organizationName` bilinçli olarak boş. QSettings varsayılan kurucusu `~/.config/makara.local/` altına yazar; QSettings her yerde AppPaths'ten gelen açık yol + `QSettings::IniFormat` ile kurulmalı (ADR-003: `~/.config/makara/makara.conf`). ~~QML'e açılan C++ sınıfları `makara_qml` hedefine eklenmeli~~ **(T-003 review ile değişti)**: sınıflar `makara_services`'te kalır; `makara_qml`'de yalnızca ince `QML_FOREIGN` + `QML_SINGLETON` + `create()` kayıt struct'ları olur. Bkz. T-046.

- Tasarım: `docs/03-design.md` (Bileşen listesi, Erişilebilirlik), `docs/design/prototype/s10-components.html`, `s02-home.html` (üst çubuk). Değerler yalnızca `Theme`.
- Üst çubuk saydam/opak geçişi (`--color-topbar-solid`) sayfa kaydırmasına bağlı: `Router` geçerli sayfanın `scrolled` özelliğini okur.
- `Router` QML'den `StackView`'a sayfa URL'si + özellik nesnesi itmek için sinyal yayar; navigasyon mantığı C++'ta test edilebilir.
- Gölgeler `MultiEffect` (`qml6-module-qtquick-effects`) ile tek katman.

## Muhtemel dosyalar
- `qml/Main.qml`
- `qml/components/TopBar.qml`
- `qml/components/AppButton.qml`
- `qml/components/IconButton.qml`
- `qml/components/Badge.qml`
- `qml/components/Banner.qml`
- `qml/components/Toast.qml`
- `qml/components/AppDialog.qml`
- `qml/components/ProgressLine.qml`
- `qml/components/Skeleton.qml`
- `qml/components/FocusRing.qml`
- `src/ui/Router.{h,cpp}`
- `assets/icons/*`
- `tests/qml/tst_Components.qml`
- `tests/qml/tst_Router.qml`

---
## Developer notları

### Ne yapıldı
- **Router** (`src/ui/Router.{h,cpp}`, QML singleton `Router`, `qml/registration/UiRegistration.h`): sayfa yığını C++'ta.
  `start(initialFile)`, `goHome()`, `openBrowse(mode, argument)`, `openMovie(id)`, `openSeries(id)`, `openUnmatched()`,
  `openSettings(section)`, `openPlayer(filePath)`, `back()`; özellikler `activeTab`, `currentPage`, `depth`,
  `canGoBack`, `topBarVisible`. StackView'a yalnızca iki sinyal gider: `popRequested(depth)` ve
  `pushRequested(url, properties)` (URL: `qrc:/qt/qml/Makara/pages/*.qml`). Yığın kuralı: kök her zaman Home; bölüm
  (Filmler/Diziler/Eşleşmeyenler/Ayarlar) doğrudan Home'un üstüne oturur (ortak taban korunur, yalnızca değişen kısım
  pop/push edilir); detay sayfaları ve oynatıcı açık olanın üstüne push edilir; aynı sayfayı tekrar açmak no-op;
  oynatıcı üstteyken yeni dosya oynatıcıyı değiştirir. `activeTab` sayfanın açıldığı bölümdür (Filmler ızgarasından
  açılan film detayında "movies"); arama/tür ızgarasında ve oynatıcıda boş.
- **Kaydırma konumu:** StackView alttaki sayfaları canlı tutar; `back()` aynı sayfa örneğine döner, `contentY` korunur
  (tst_Router `test_backKeepsScrollPosition`). Router ayrıca konum saklamıyor.
- **Kabuk** (`qml/AppShell.qml`, `Main.qml`): TopBar (z: 1, Tab zincirinde önce) + `T.StackView` (opaklık geçişi,
  `motion-slow`) + Router `Connections` + geri: Esc, Alt+Sol, fare geri tuşu + Toast yuvası (`shell.toast`). Oynatıcı
  sayfasında üst çubuk gizli. `Main.qml` → `WindowGeometry.restore(root)`, `visible = true`, `Router.start(Launch.initialFile)`.
- **Sayfalar** (`qml/pages/`): Home (yer tutucu + Batch 1 "Dosya aç" girişi ve FileDialog buraya taşındı), Browse
  (mode/argument; başlık filmler/diziler/arama/tür), MovieDetail/SeriesDetail (`itemId`), Unmatched, Settings
  (`section`), `PlayerScreen` (T-005 `PlayerPage`'i sarar; geri → `Router.back()`, tam ekran pencere durumunda, çıkarken
  tam ekran kapanır ve önceki büyütülmüş durum geri gelir). Yer tutucular `AppPage` + `EmptyState` (başlık + boş durum).
- **Bileşenler** (`qml/components/`): `ControlBase` (T.Control tabanlı ortak tıklama/klavye/odak davranışı), `AppButton`,
  `IconButton`, `NavTab`, `TopBar`, `Badge` (count varyantı dahil), `Banner`, `Toast`, `AppDialog` (T.Popup), `ProgressLine`,
  `Spinner` (Shape yay), `Skeleton` (OpacityAnimator), `FocusRing`, `AppIcon`, `AppToolTip`, `AppText` (elide + kısaldıysa
  ipucu), `AppPage`, `AppScrollBar`, `EmptyState`, `ElevationShadow` (MultiEffect, tek katman). Stil modülü
  kullanılmadı; yalnızca `QtQuick.Templates` (sistem Fusion stili karışmasın diye).
- **Odak halkası:** `FocusRing` = 2 px aksan + 2 px `colorBgBase` boşluk, yalnızca `T.Control.visualFocus` (Tab/Backtab/
  kısayol nedeni) iken; fare ve programatik odakta görünmez.
- **Pencere geometrisi** (`src/ui/WindowGeometry.{h,cpp}`, singleton `WindowGeometry`; saf kural
  `src/core/WindowGeometryPolicy.{h,cpp}`): `QSettings(AppPaths::settingsFile(), IniFormat)` (batch-01 review notu),
  grup `window/` (width, height, x, y, maximized). Açılışta pencerenin asgari boyutundan (1024×640) küçük olamaz,
  ekrandan büyükse ekrana sığdırılır (asgari kazanır), ekran dışındaki konum atılır; ilk açılış 1440×900 (ekrana sığdırılmış).
  Normal geometri her değişimde kaydedilir, pencere gizlenince (kapanınca) dosyaya yazılır; tam ekran hiç saklanmaz.
- **İkonlar:** `assets/icons/` altında Lucide 1.8.0 alt kümesi (12 SVG) + `LICENSE-lucide.txt` + `README.md`;
  `qrc:/icons/<ad>.svg` olarak gömülü, `AppIcon` `Image { sourceSize }` + MultiEffect renklendirme ile çiziyor.
- **Log kategorisi:** `makara.ui` (`src/ui/UiLog.h`): bilinmeyen gezinme modu uyarısı, geometri geri yükleme bilgisi.
- **i18n:** yeni ID'ler `placeholder_title`, `placeholder_text`, `search_shortcut_hint` (TR/EN bitmiş çeviri). Diğer tüm
  metinler mevcut ID'ler (`nav_*`, `unmatched_count`, `search_*`, `close`, `cancel`, `open_file`, `movie`, `series`, ...).

### Değişen / yeni dosyalar
- Yeni C++: `src/ui/Router.{h,cpp}`, `src/ui/WindowGeometry.{h,cpp}`, `src/ui/UiLog.{h,cpp}`,
  `src/core/WindowGeometryPolicy.{h,cpp}`; değişen: `src/CMakeLists.txt`, `qml/registration/UiRegistration.h`.
- Yeni QML: `qml/AppShell.qml`, `qml/components/*.qml` (20 dosya), `qml/pages/*.qml` (7 dosya); değişen: `qml/Main.qml`,
  `qml/Theme.qml`, `qml/CMakeLists.txt` (QML dosyaları + `makara_icons` kaynakları).
- Tasarım token'ları: `docs/design/tokens.css` (yeni "Bileşen değerleri (T-008)" bölümü) ↔ `qml/Theme.qml`.
- `assets/icons/*` (yeni), `i18n/makara_{tr,en}.ts`.
- Testler: `tests/unit/tst_router.cpp` (19), `tests/unit/tst_window_geometry.cpp` (12), `tests/qml/tst_Components.qml` (22),
  `tests/qml/tst_Router.qml` (17), `tests/qml/tst_WindowGeometry.qml` (4); `tests/CMakeLists.txt`.
  `tests/integration/tst_lint_tools.sh`: QML hata enjeksiyonunun çapası `visible: true` satırıydı, Main.qml'de artık yok;
  çapa `color: Theme.colorBgBase` satırına alındı (testin anlamı değişmedi).

### Sapmalar / varsayımlar
- **Yeni token'lar:** proto.css'te doğrudan yazılmış bileşen değerleri (secondary/ghost/danger renkleri, arama alanı,
  rozet, wordmark, toast, spinner, buton dolgu/boyları, ikon boyları, `opacity-disabled`, `press-scale`,
  `compact-breakpoint` 1440, `topbar-solid-threshold` 24 ...) tokens.css'e eklendi ve Theme'e birebir aktarıldı
  (tst_theme_tokens otomatik doğruluyor). Yeni tasarım değeri uydurulmadı; prototipte karşılığı olmayan tek değer
  `--tooltip-delay: 600ms` (prototip tarayıcının `title` ipucunu kullanıyor). Designer onayı gerekebilir.
  Batch 1'in "QML-only" oynatıcı değerlerine dokunulmadı.
- **Üst çubuk saydam/opak:** Teknik notta "Router geçerli sayfanın `scrolled` özelliğini okur" deniyordu; bu bir sunum
  bağlaması olduğu için QML'de yapıldı: `AppShell` → `solid: !page.transparentTopBar || page.scrolled`. Router'a
  sayfa nesnesi taşımak gereksiz bağımlılık olurdu. Yer tutucu sayfalarda üst çubuk opak (kahraman alan T-016 ile gelecek).
- **Yığın kuralı** (yukarıda) story'de tanımlı değildi; bölüm sekmesi yığını [Home, bölüm] yapar, böylece Esc her bölümde
  Ana sayfaya döner ve yığın sınırsız büyümez.
- **`openPlayer(filePath)`** görev listesinde yoktu; Batch 1 oynatıcısının (`makara <video>`, "Dosya aç") kabukta
  çalışması için eklendi. T-022'nin `play(request)`'i yerine geçecek.
- **Pencere konumu Wayland'de** istemci tarafından okunamaz/ayarlanamaz; saklanıyor ama bileşik yönetici yok sayar (X11'de çalışır).
- **Esc önceliği:** açık AppDialog Esc'i kendisi tüketir (İptal); oynatıcı Esc'i kendisi işler (T-005 davranışı);
  diğer sayfalarda Esc = `Router.back()`. Ek olarak Alt+Sol ve fare geri tuşu.
- **Diyalog ilk odağı** güvenli eylemde ama halka gösterilmeden (`ActiveWindowFocusReason`); kullanıcı Tab'a basınca
  halka görünür. Kapanınca odak açan öğeye döner.
- **Toast:** üzerine gelince geri sayım durur, fare çıkınca süre baştan başlar.
- **Banner** kendini gizlemez; `dismissed` sinyali verir (kapatma durumunun saklanması ADR-003 ile sahibi olan göreve ait).
- **`prefers-reduced-motion`** karşılığı uygulanmadı (Qt'de sistem ayarı okunmuyor; tasarım "okunabiliyorsa" diyor).
- **İkon çizgi kalınlığı** tasarım gereği 1,8 (Lucide 2), stroke beyaz (renklendirme için) — README'de yazılı.
- Yeni bağımlılık yok (QtQuick.Templates / Effects / Shapes / Dialogs zaten kurulu Qt modülleri).

### Elle doğrulama (görsel / insan algısı / gerçek oturum)
- Wayland oturumunda `./build/dev/makara`: üst çubuk, sekmeler, aktif sekme alt çizgisi, hover renkleri, ikonların
  HiDPI'da (ör. %200 ölçek) netliği, gölgelerin (diyalog/toast) görünümü S-10 / s02 prototipiyle karşılaştırılmalı.
  (Otomatik testler `QT_QUICK_BACKEND=software` ile koşuyor; orada MultiEffect çizilmediği için ikon ve gölge görünmez.
  Geliştirici, offscreen OpenGL ile alınan ekran görüntülerinde ikon, halka, diyalog ve toast görünümünü kontrol etti.)
- Pencereyi yeniden boyutlandır / büyüt / kapat → yeniden aç: boyut ve büyütülmüş durum geri gelmeli
  (`~/.config/makara/makara.conf` `[window]`). Konumun X11 oturumunda geri gelmesi.
- `./build/dev/makara <video>` doğrudan oynatıcıda açılıyor; Esc/geri ile Ana sayfaya dönülüyor; tam ekrandan
  geri dönüşte pencere eski (normal/büyütülmüş) durumunda. (Geliştirici offscreen OpenGL ile `--diag-run=2` ile ilk
  karenin geldiğini doğruladı: 243 ms.)
- Ekran okuyucu (Orca) ile sekmelerin adı/seçili durumu, Eşleşmeyenler sayısının açıklaması, ikon butonların adları.

### Düzeltme turu 1
- **Hata 1 (tam ekrandan Alt+Sol / fare geri ile çıkınca pencere tam ekranda kalıyordu):** kök nedende düzeltildi.
  `qml/pages/PlayerScreen.qml` pencereyi artık sayfa yığından çıkarılınca (`T.StackView.onRemoved`, yedek olarak
  `Component.onDestruction`) eski durumuna (normal/büyütülmüş) döndürüyor; böylece Esc, Geri butonu, Alt+Sol, fare geri
  tuşu ve her programatik Router gezinmesi (`goHome()`, sekmeler) aynı yoldan geçiyor. Kaldırılma anında
  `Window.window` boşalabildiği için son bilinen pencere saklanıyor. `onBackRequested` artık yalnızca `Router.back()`.
  `AppShell.qml`'e değişiklik gerekmedi.
- `THIRD_PARTY.md`: Lucide sürümü 1.8.0 (assets/icons/README.md ile aynı).
- Doğrulama: `tst_shell_player_gpu` 8/8 (CTest ile 4 koşu + 10 doğrudan koşu temiz). Düzeltmenin ilk iki denemesinde
  birer kez geri tuşu gezinmedi (sayfa playerScreen'de kaldı; `esc-from-fullscreen` / `alt-left`), sonra tekrarlanmadı.
  Wayland'de tam ekran geçişi sırasında pencere etkinliğinin gecikmesiyle ilgili olabilir; QA tekrar görürse ayrı bakılmalı.

### Önerilen takip işi
- Designer: tokens.css'e eklenen "Bileşen değerleri (T-008)" bölümünü ve `--tooltip-delay` değerini onaylasın.
- Oynatıcıdaki `PlayerButton` (T-005) T-023'te `IconButton`/`AppButton`'a geçirilebilir.
- AppContext (ADR-010) geldiğinde `Router` ve `WindowGeometry` tek örnek olarak oradan verilmeli (şimdilik motor başına bir
  `Router`; C++ servisleri henüz Router'a erişmiyor).

## QA sonucu

### Yeniden kontrol (fix turu 1)
**Sonuç:** PASS

**Komutlar:**
- `cmake --build --preset dev` → uyarısız
- `ctest --preset dev` → 54/54
- `tools/lint.sh` → temiz
- `ctest --test-dir build/dev -L gpu -R tst_shell_player_gpu --output-on-failure`: sağlamlaştırmadan önce 5 koşuda 1 FAIL
  (developer'ın gördüğü aralıklı hata), sağlamlaştırmadan sonra 5/5 yeşil. Doğrudan koşuda 12/12 veri satırı (8 → 12).

| Kontrol | Sonuç | Test |
|---|---|---|
| Hata 1: tam ekrandan Alt+Sol / fare geri → Home, tam ekran kapanır | PASS | `back(alt-left-from-fullscreen)`, `back(mouse-back-from-fullscreen)` |
| Programatik gezinme (tuş/sinyal yok) tam ekranı kapatır | PASS | yeni: `back(router-home-from-fullscreen)` (`Router.goHome()`), `back(router-back-from-fullscreen)` (`Router.back()`) |
| Büyütülmüş pencere: oynatıcıda tam ekran → çıkınca yine büyütülmüş | PASS | yeni: `maximizedIsRestored(esc/alt-left/router-home)` (Esc ile önce Maximized'a döner ve oynatıcıda kalır; Home'da 1 sn sonra da Maximized) |
| THIRD_PARTY.md Lucide sürümü | PASS | `1.8.0`, README ile tutarlı |

**Aralıklı "tuş düştü" hatası: test zamanlaması, ürün hatası değil.**
- Kanıt: tanı amaçlı günlüklemeyle, başarısız koşularda tuş gönderildiği anda pencerenin `isActive() == false` ve
  `activeFocusItem == null` olduğu görüldü. QTest tuşu doğrudan pencereye enjekte ediyor; etkin olmayan pencereye giden tuş
  Qt tarafından teslim edilmiyor (Keys hedefi yok, `Shortcut` WindowShortcut bağlamı etkin pencere ister). Gerçek bir tuş ise
  bileşik yöneticiden yalnızca odaklı yüzeye gelir; yani uygulama, almadığı bir tuşu "düşürmüş" olmuyor.
- Uygulamadan bağımsız karşılaştırma: düz bir Qt Quick penceresinde (qmltestrunner, OpenGL) 80 kez tam ekran aç/kapa yapıldı,
  etkinlik hiç kaybolmadı. Makara'da 30 tam ekran satırlık ayrı bir zorlama koşusunda da hepsi etkindi. Kaybın yaşandığı tek
  örnekte pencere 5 sn içinde kendiliğinden ya da `requestActivate()` ile geri gelmedi. Bu, odağın paylaşılan canlı oturumda
  başka bir yüzeyde olmasıyla (GNOME odak çalma koruması, xdg-activation belirteci olmadan `requestActivate` reddedilir) tutarlı;
  tam ekran geçişinin kendisiyle değil.
- Sağlamlaştırma (maskeleme değil): `waitActive()` her tuş gönderiminden önce (başlangıç, tam ekrana girdikten sonra, tam
  ekrandan çıktıktan sonra) pencerenin etkin olmasını ve `activeFocusItem` bulunmasını bekliyor. Etkinlik gelmezse test,
  gezinme hatası gibi değil, açık bir ön koşul mesajıyla ("window not active ...") düşüyor. Böylece ileride gerçek bir odak kaybı
  olursa görünür kalır.
- Not: insan elle denerken tam ekrandan sonra tuşların çalışmadığını görürse bu bulgu yeniden açılmalı (Elle doğrulama listesine eklendi).

**Elle doğrulama (kullanıcı) ek:** Wayland oturumunda oynatıcıda `F` → Alt+Sol / fare geri → Home normal/büyütülmüş pencerede
açılmalı; tam ekrana girip çıktıktan sonra klavye kısayolları ilk basışta çalışmalı.

### İlk tur
**Sonuç:** FAIL (1 orta önemde hata; varsayılan set yeşil, hata `gpu` etiketli QA testinde)

**Komutlar:**
- `cmake --build --preset dev` → uyarısız
- `ctest --preset dev` → 54/54 (53 mevcut + yeni `tst_ShellQa`, 14 fonksiyon/veri satırı; ayrıca `tst_ShellQa|tst_Components|tst_Router` 2 kez daha tekrar: kararlı)
- `tools/lint.sh` → temiz
- `./build/dev/tests/tst_shell_player_gpu` (Wayland oturumu, `gpu` etiketi, varsayılan sette yok) → 6/8 (2 FAIL = Hata 1)
- `./build/dev/makara --diag-run=2 build/dev/fixtures/short_5s.mp4` (Wayland, izole profil) → JSON, ilk kare 54 ms, vaapi, 320×240

| Kriter | Sonuç | Test |
|---|---|---|
| Üst çubuk: wordmark, sekmeler, Eşleşmeyenler rozeti (0'da gizli), arama yeri, Ayarlar, aktif alt çizgi, `nav_*` | PASS | tst_Router `test_startShowsHome`, `test_unmatchedCountBadgeHiddenAtZero`, `test_wordmarkAndHomeTabGoHome`; QA: tst_ShellQa `test_topBarFitsAtMinimumSize(en/tr)` |
| Router API + StackView; `back()` kaydırma konumunu korur | PASS | tst_router (19), tst_Router `test_backKeepsScrollPosition`; QA: `test_clickingTheCurrentTabKeepsThePage`, `test_escapeUnwindsDetailThenSection` |
| Yer tutucu sayfalar; tüm sekmeler tıklanabilir, Esc/geri çalışır | FAIL (Hata 1) | tst_Router `test_everyTabNavigates`, `test_altLeftGoesBack`; QA: `test_mouseBackButton`, `test_escapeInDialogDoesNotNavigate`, tst_shell_player_gpu `back(*)` |
| Bileşenler ve durumları (AppButton, IconButton, Badge, Banner, Toast, AppDialog, ProgressLine, Spinner, Skeleton) | PASS | tst_Components (22); QA: `test_bannerKeyboard`, `test_disabledButtonSkippedByTab`, `test_toastRestartsAfterHover`, `test_longTextsElide` |
| Odak halkası yalnızca klavye odağında; Tab ile görünür | PASS | tst_Components `test_focusRingOnlyForKeyboardFocus`; QA: `test_tabChainHasVisibleFocusOnEveryPage` (7 sayfada tüm Tab zinciri, halka görünür, odak kaybolmuyor, zincir başa dönüyor) |
| Pencere boyut/konumu QSettings'te; asgari 1024×640 | PASS (otomatik kısım) | tst_window_geometry (12), tst_WindowGeometry (4), tst_main_window `enforcesMinimumSize` |
| Lucide alt kümesi + `LICENSE-lucide.txt`; SVG `sourceSize` | PASS | Elle inceleme: 12 SVG, ISC + Feather MIT metni, THIRD_PARTY.md satırı var; QML'de kullanılan her ikon adı dosya olarak mevcut |
| tst_Components zorunlu durumları (disabled sinyal yok, loading tıklanamaz, Toast kısaltılmış sürede kapanır, AppDialog Esc → `rejected`) | PASS | tst_Components `test_disabledButtonDoesNotClick`, `test_loadingButtonIsNotClickable`, `test_toastClosesAfterItsDuration`, `test_toastStopsWhileHovered`, `test_dialogEscapeRejects`, `test_dialogFocus` |
| NFR-11: her etkileşimli öğede `Accessible.name` | PASS | QA: `test_everyInteractiveItemHasAnAccessibleName` (7 sayfa, üst çubuk + sayfa içeriği, ad + rol) |
| 1024×640'ta taşma yok, uzun metin elide | PASS | QA: `test_topBarFitsAtMinimumSize(en/tr)` (sayaç 1234 ile, öğeler çubuk içinde ve çakışmasız, sekme etiketleri sıkışmıyor), `test_longTextsElide` (arama başlığı tek satır elide, uzun buton etiketi elide + tam metin `Accessible.name`'de, uzun toast en fazla `toastMaxWidth`, pencere içinde) |
| `makara <video>` doğrudan oynatma, oynatıcıdan Esc ile Home | PASS | tst_shell_player_gpu `back(esc)`, `back(alt-left)`, `back(mouse-back)`, `back(esc-from-fullscreen)`; `--diag-run=2` |
| tokens.css ↔ Theme.qml birebir; QML'de sihirli renk/sayı yok | PASS | tst_theme_tokens (her CSS token'ı Theme'de aynı değerle); yeni 52 Theme özelliğinin tümü CSS'te (yalnızca `topbarFade` bileşik gradient, `--color-topbar-fade`'den); yeni QML'de hex renk yok; kalan sayılar geometrik (Spinner 270°/360°, Toast `z: 10`) |

**Bulunan hatalar:**

1. **(Orta) Tam ekran oynatıcıdan Alt+Sol veya fare geri tuşuyla çıkınca pencere tam ekranda kalıyor; Ana sayfa tam ekranda açılıyor.**
   Yeniden üretme: `./build/dev/makara build/dev/fixtures/short_5s.mp4` → `F` (tam ekran) → ~1 sn bekle → Alt+Sol (ya da farenin geri tuşu).
   Beklenen: oynatıcıdan çıkarken tam ekran kapanır, pencere önceki (normal/büyütülmüş) durumuna döner (Developer notu "çıkarken tam ekran
   kapanır"; Esc ve oynatıcıdaki Geri butonu bunu yapıyor). Gerçekleşen: Router Home'a döner (depth 1, üst çubuk görünür) ama
   `window.visibility` `FullScreen` kalır. Neden: tam ekrandan çıkış yalnızca `PlayerPage.onBackRequested` yolunda
   (`PlayerScreen.setFullScreen(false)`); `AppShell` Alt+Sol / `Qt.BackButton` doğrudan `Router.back()` çağırıyor, PlayerScreen
   kaldırılırken (`StackView.onRemoved` / `Component.onDestruction`) tam ekran kapatılmıyor. Aynı durum ileride `Router.goHome()` vb.
   herhangi bir programatik gezinmede de oluşur.
   Test: `tests/integration/tst_shell_player_gpu.cpp` `back(alt-left-from-fullscreen)`, `back(mouse-back-from-fullscreen)` (FAIL).

**Notlar (hata değil / görev dışı):**
- `QT_QPA_PLATFORM=offscreen ./build/dev/makara --diag-run=2 <video>` 30 sn'de bitmedi (zaman aşımı, çıktı yok); Wayland oturumunda
  sorunsuz. offscreen'de MpvQt render bağlamı hazır olmuyor; `gpu` testleri zaten offscreen'de QSKIP ediyor. Batch 1 davranışı, T-008'e ait değil.
- Wayland'de `F`'den hemen sonra (<~100 ms) Esc basılırsa bileşik yöneticinin geç gelen configure'ı pencereyi yeniden tam ekrana
  alabiliyor; insan hızında oluşmuyor, testte 1 sn bekleme ile karşılandı.
- THIRD_PARTY.md'de Lucide sürümü "—"; `assets/icons/README.md` 1.8.0 diyor (küçük tutarsızlık).

**QA'nın eklediği testler:**
- `tests/qml/tst_ShellQa.qml` (qml etiketi, varsayılan sette): a11y adı taraması, 7 sayfada Tab zinciri + halka, 1024×640 TR/EN sığma,
  elide, diyalogda Esc/Alt+Sol gezinmez, fare geri tuşu, detay→bölüm→Home Esc zinciri, aynı sekmeye tekrar tıklama, toast hover
  sonrası süre baştan, Banner klavye, disabled Tab'da atlanır / loading Enter'a tepkisiz.
  Not: toast testinde, önceki uzun mesajdan sonra kart bir kare boyunca eski yükseklikte kaldığı için fare konumlanmadan önce
  `waitForRendering` eklendi (test kaynaklı sıralama bağımlılığı, ürün hatası değil).
- `tests/integration/tst_shell_player_gpu.cpp` (gpu etiketi, elle: `ctest --test-dir build/dev -L gpu --output-on-failure`):
  gerçek `Main.qml` + komut satırı dosyası → oynatıcı, üst çubuk gizli, oynuyor; Esc / Alt+Sol / fare geri → Home; tam ekrandan da.

**Elle doğrulama (kullanıcı):**
- Wayland oturumunda üst çubuk, sekme alt çizgisi, hover renkleri, ikonların %200 ölçekte netliği, diyalog/toast gölgeleri S-10 / s02
  prototipiyle karşılaştırılmalı (yazılım backend'inde MultiEffect çizilmediği için otomatik testler ikon/gölge görselini doğrulamaz).
- Odak halkasının görünümü (2 px aksan + 2 px boşluk) gerçek ekranda.
- Pencereyi yeniden boyutlandır / büyüt / kapat → yeniden aç: boyut ve büyütülmüş durum geri gelmeli; konum X11 oturumunda.
- Orca ile sekmelerin adı/seçili durumu, Eşleşmeyenler sayısının açıklaması, ikon butonların adları okunuyor mu.

## Review sonucu
**Sonuç:** APPROVE

**Doğrulama (reviewer):** `cmake --build --preset dev` (iş yok, uyarısız) · `ctest --preset dev` 54/54 · `tools/lint.sh` temiz.
`git diff` + tüm untracked dosyalar (Router, WindowGeometry(+Policy), UiLog, AppShell, 20 bileşen, 7 sayfa, ikonlar, testler) okundu.

**Bulgular:** (blocker 0, major 0)
- [minor] `qml/components/Toast.qml:27` + `:56`: `show()` içindeki `timer.restart()` imleç zaten toast'un üzerindeyken de
  sayacı başlatır (`running` bağlaması `hover.hovered` false olmadan çalışmaya geçer). Üzerindeyken gelen yeni mesaj 5 sn sonra
  imleç hâlâ üzerindeyken kapanır; "üzerine gelince durur" kuralı ihlal edilir. → `restart()` yerine `timer.stop()` +
  `if (!hover.hovered) timer.start()` (ya da yalnızca `running` bağlamasına bırakıp `stop()`); tst_Components'e "hover
  sırasında show()" durumu eklensin.
- [minor] `qml/player/PlayerPage.qml:106-107` (T-005 kodu, T-008 entegrasyonu): ilerleme çubuğu klavye odağındayken
  `Keys.onLeftPressed` değiştiriciye bakmıyor; Alt+Sol kabuğa ulaşmadan −5 sn sarmaya dönüşüyor (Esc ve fare geri çalışıyor).
  → `if (event.modifiers & Qt.AltModifier) { event.accepted = false; return; }`. T-023 (oynatıcı kontrolleri) içinde
  düzeltilebilir; bu görevi geri göndermeye değmez.
- [minor] `qml/Theme.qml:278,282`: `topbarFade` gradyanı `colorTopbarFade` değerini hex olarak tekrar yazıyor; tst_theme_tokens
  yalnızca `colorTopbarFade`'i doğruluyor, iki değer ileride ayrışabilir. → `color: root.colorTopbarFade` ve bitiş için
  `Qt.rgba(r, g, b, 0)` bağlaması (ya da test gradyan duraklarını da karşılaştırsın).
- [nit] `qml/components/IconButton.qml:22-23`: `Accessible.checkable: control.highlighted` öğenin "işaretlenebilir" olmasını
  duruma bağlıyor; Ayarlar ikonu yalnızca Ayarlar açıkken "işaretli düğme" olarak okunur. → Ayrı bir `checkable` özelliği
  (oynatıcıdaki aç/kapa düğmeleri için true), `checked: highlighted`.
- [nit] `qml/components/TopBar.qml:159`: arama yeri `Accessible.EditableText` diyor ama odak almıyor, düzenlenemiyor
  (T-041'e kadar). Ekran okuyucu için yanıltıcı; T-041'e kadar `StaticText` daha doğru olurdu.
- [nit] `qml/components/AppScrollBar.qml:10,18`: kaydırma çubuğu genişliği `space2`, pasif opaklık `skeletonOpacityMin`; anlamsal
  olarak ilgisiz token'ların yeniden kullanımı (değer doğru, isim yanlış yere bağlı). İleride skeleton değeri değişirse
  kaydırma çubuğu da değişir.
- [nit] `qml/components/TopBar.qml:26`: saydam→opak geçişinde gradyan katmanı anında gizleniyor, opak katman `motionBase` ile
  geliyor; geçişte kısa bir "boşluk" karesi olabilir. Gradyan da opaklıkla sönebilir (T-016 hero gelince görünür olur).
- [nit] `src/ui/WindowGeometry.cpp:122`: Wayland'de `position()` her zaman (0,0) ve dosyaya yazılıyor; zararsız (Wayland
  setPosition'ı yok sayar) ama aynı profil X11'de açılırsa pencere sol üst köşeye konur. `:75` konum yalnızca pencerenin
  ekranına karşı denetleniyor (ikinci monitördeki konum X11'de atılır). İkisi de düşük öncelik.

**Developer kararlarının değerlendirmesi:**
- *Yığın kuralı (bölüm her zaman Home üstünde, Esc bölümden Home'a):* makul ve test edilmiş; yığın sınırsız büyümüyor, ortak
  taban korunduğu için Home'un kaydırma konumu da kalıyor. Story tanımlamadığı için kabul ediyorum; Product'a bilgi olarak geçilsin.
- *`Router.openPlayer(filePath)`:* Batch 1 oynatıcısının kabukta yaşaması için gerekli, kapsam sapması küçük ve belgelenmiş.
  T-022'de `play(request)` ile değiştirilmeli (aşağıda not).
- *Üst çubuk saydam/opak bağlamasının QML'de olması:* doğru karar. Bu saf sunum (sayfanın kendi kaydırma durumu → çubuğun
  görünümü); Router'a sayfa nesnesi taşımak ADR-010 katmanlamasını bozardı. Eşik token'dan geliyor, iş kuralı değil.
- *Reduced-motion yok:* tasarım "okunabiliyorsa" diyor; Qt 6.10 GNOME `enable-animations` ayarını açmıyor. T-008'de etkilenen
  tek ölçek animasyonu buton basılı 0,97. Kabul; ileride poster hover ölçeği (T-016/T-019) gelirken tek noktadan
  (`Theme.reduceMotion`) kapatılabilecek bir anahtar planlanmalı.
- *Yeni token bölümü:* değerleri proto.css'le tek tek karşılaştırdım (secondary/hover, danger, toast, arama, wordmark, 0,97,
  900 ms, 520 px ...): hepsi prototipte var, uydurma yok. Yalnızca `--tooltip-delay: 600ms` kaynaksız. Designer onayı
  **asenkron** alınsın; bu görevi bekletmeye gerek yok (değer tek token, değiştirmesi bir satır).
- *Lucide ikonları:* ADR-001 ikon setini açıkça istisna sayıyor ("Lucide SVG'leri repoya dosya olarak kopyalanır"); çelişki yok.
  `LICENSE-lucide.txt` ISC + Feather MIT metinlerini içeriyor (kullanılan `x`, `info`, `search`, `tv` Feather listesinde),
  README değişiklikleri (stroke 1,8, beyaz stroke) yazıyor, THIRD_PARTY.md sürümle güncel. Kaynağın yerel bir npm önbelleği
  olması lisansı değiştirmez; yalnızca sürümün (1.8.0) gerçekten upstream ile aynı olduğu README'deki bilgiye dayanıyor.
- *Tam ekran düzeltmesi:* sağlam. Çıkış tek noktada (`StackView.onRemoved`), `Component.onDestruction` yedeği ikinci kez
  çağrılırsa erken dönüyor (durum zaten FullScreen değil). Kapanışta pencere zaten gizli olduğu için (`visibility` Hidden)
  `onDestruction` pencereyi yeniden göstermiyor; kontrol ettim. `WindowGeometry` tam ekranı hiç kaydetmediği için kapanışta
  tam ekrandayken de doğru durum yazılıyor. Oynatıcı değiştirildiğinde (openPlayer üstüne openPlayer) eski sayfa tam ekrandan
  çıkıyor, yeni oynatıcı pencere modunda açılıyor: kabul edilebilir.
- *QA `waitActive` sağlamlaştırması:* maskeleme değil. Etkinlik ya da `activeFocusItem` gelmezse test açık bir ön koşul mesajıyla
  düşüyor; gezinme doğrulamaları gevşetilmemiş. Tek çekince: `requestActivate()` çağrısı, uygulamanın tam ekrandan sonra
  etkinliği kendiliğinden geri alamadığı gerçek bir hatayı örtebilir. QA'nın "elle doğrulama"ya eklediği madde (tam ekrandan
  sonra ilk tuş basışı) bunu karşılıyor; elle denemede tuşlar düşerse bulgu yeniden açılmalı.

**Mimari / kurallar:** QML'de iş kuralı yok (gezinme kararları Router'da, birim testli); QML_FOREIGN deseni (T-046) doğru;
`src/core/WindowGeometryPolicy` yalnızca Qt Core; QSettings açık yol + IniFormat; yeni QML'de hex renk ve sihirli ölçü yok
(kalanlar geometrik: 270°/360°, `z`); blur yok, gölge MultiEffect tek katman; i18n yeni 3 kimlik iki `.ts`'te bitmiş;
NFR-11 QA testiyle 7 sayfada taranmış. Yeni bağımlılık yok.

**Sonraki görevlere aktarılacak notlar:**
- T-022: `Router.openPlayer` → `play(request)`. Ayrıca `pushDetail` oynatıcının üstüne detay sayfası itebiliyor
  (`src/ui/Router.cpp` `pushDetail`); StackView alttaki sayfaları canlı tuttuğu için oynatıcı arkada çalmaya devam eder.
  Oynatıcı üstteyken detay/oynatıcı dışı gezinme oynatıcıyı yığından çıkarmalı (ya da önce `back()`).
- T-023: `PlayerPage` ilerleme çubuğunda Alt+Sol (yukarıdaki minor); `PlayerButton` → `IconButton`/`AppButton`.
- T-016/T-019 (poster kartları): `AppIcon` her ikon için bir `MultiEffect` (ayrı shader geçişi) kullanıyor. Kart başına rozet
  ikonları yüzlerce örnek olursa maliyetli olabilir; ızgarada ölçülmeli, gerekirse renk başına önceden boyanmış SVG ya da
  `ShaderEffect` paylaşımı. Hero gelince TopBar gradyan/opak geçişi (nit) gözden geçirilsin.
- ADR-010 log kategorisi listesine `makara.ui` eklenmeli (CLAUDE.md "Kod stili" satırı da); Architect/doküman sahibi.
- `docs/04-architecture.md` Router satırı "kaydırma konumu" diyor; uygulama bunu StackView'ın sayfaları canlı tutmasıyla
  sağlıyor (Router konum saklamıyor). Ağır sayfalarda bellek gerekirse Router'a konum saklama eklenir; mimari metni güncellensin.
- AppContext geldiğinde `RouterRegistration`/`WindowGeometryRegistration::create()` `AppContext::current()`'a bağlanmalı.

**Kullanıcının dikkatine:**
- Tasarım sapması (designer onayı, asenkron): `docs/design/tokens.css` yeni "Bileşen değerleri (T-008)" bölümü (52 token;
  proto.css'ten birebir) ve kaynağı olmayan tek değer `--tooltip-delay: 600ms`.
- Story'de tanımsız ürün kararı: bölüm sekmeleri yığını [Home, bölüm] yapar, Esc/geri bölümden her zaman Ana sayfaya döner.
- Görev dışı küçük ekleme: `Router.openPlayer(filePath)` (T-022'de `play(request)` ile değişecek).
- Reduced-motion karşılığı yok (Qt sistem ayarını okumuyor); şimdilik yalnızca buton basılı ölçeği etkileniyor.
- Repoya kopyalanan üçüncü taraf varlık: Lucide 1.8.0 alt kümesi (12 SVG, ISC + Feather MIT, ADR-001'in tanımlı istisnası).
- Elle doğrulama listesi (Wayland): görsel karşılaştırma, %200 ölçekte ikon netliği, gölgeler, pencere geometrisi geri yükleme,
  tam ekrandan çıktıktan sonra klavyenin ilk basışta çalışması, Orca.

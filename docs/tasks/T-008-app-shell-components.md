# T-008: Uygulama kabuğu: temel bileşenler, üst çubuk, Router, pencere geometrisi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-005 (gezinme), US-019 (rozet yeri), NFR-11, NFR-14
- **Bağımlılık:** T-003

## Hedef
Tüm ekranların üzerine oturacağı kabuğu kur: üst gezinme çubuğu, sayfa yönlendirme (`Router` + `StackView`, geri yığını
ve kaydırma konumu koruma), tasarım sistemindeki temel bileşenler ve pencere boyut/konumunun kalıcılığı.

## Kabul kriterleri
- [ ] Üst çubuk (S-02 prototipi): wordmark (→ Ana sayfa), Ana sayfa, Filmler, Diziler, Eşleşmeyenler (sayı rozeti: 0'da gizli), arama alanı yeri (işlevi T-041), Ayarlar ikonu; aktif sekme aksan alt çizgiyle; metinler `qsTrId` (`nav_*`).
- [ ] `Router` (C++ singleton) `goHome()`, `openBrowse(mode)`, `openMovie(id)`, `openSeries(id)`, `openUnmatched()`, `openSettings(section)`, `back()` sunar; QML `StackView` ile bağlıdır; `back()` önceki sayfaya kaydırma konumunu koruyarak döner (QML testi: ızgarada kaydırıp detay açıp geri gelince `contentY` aynı).
- [ ] Henüz yapılmamış sayfalar için yer tutucu sayfalar (başlık + boş durum) bulunur; tüm sekmeler tıklanabilir ve Esc/geri çalışır.
- [ ] Bileşenler (S-10 prototipi, durumlarıyla): `AppButton` (primary/secondary/outline/ghost/danger; sm/md/lg; hover, basılı ölçek 0,97, odak halkası, disabled %40, loading), `IconButton` (ipucu + `Accessible.name`), `Badge`, `Banner` (bilgi/uyarı/hata, kapatılabilir, eylemli), `Toast` (alt orta, 5 sn, üzerine gelince durur), `AppDialog` (480 px, Esc = İptal, ilk odak güvenli eylemde, odak diyalog içinde döner), `ProgressLine`, `Spinner`, `Skeleton` (1200 ms opaklık nabzı).
- [ ] Odak göstergesi: her etkileşimli bileşende 2 px `Theme.colorAccent` halka + 2 px zemin boşluğu, yalnızca klavye odağında (`activeFocus && focusReason` klavye); QML testi Tab ile odaklanınca halkanın görünür olduğunu doğrular.
- [ ] Pencere boyutu ve konumu QSettings'te saklanır ve açılışta geri yüklenir; asgari 1024×640 (QML testi geometri kaydetme/yükleme fonksiyonunu doğrular).
- [ ] Lucide ikonları (kullanılan alt küme) `assets/icons/` altında, `LICENSE-lucide.txt` ile; ikonlar `Image { sourceSize }` ile HiDPI'da net (SVG).
- [ ] Tüm bileşenler için `tests/qml/tst_Components.qml` en az şu durumları doğrular: disabled butona tıklama sinyal üretmez; loading butonu tıklanamaz; Toast 5 sn sonra kapanır (kısaltılmış süreyle); AppDialog Esc ile `rejected` yayar.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

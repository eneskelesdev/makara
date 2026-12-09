# T-010: Ayarlar sayfası iskeleti + Genel > Dil

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-034
- **Bağımlılık:** T-008

## Hedef
Ayarlar sayfasını (sol gezinme: Genel · Kütüphane · TMDB · Altyazılar · Hakkında) kur ve Genel > Dil seçimini bağla:
"Sistem dili" / "Türkçe" / "English", yeniden başlatmadan anında geçiş, kalıcı.

## Kabul kriterleri
- [x] Ayarlar sayfası sol gezinmeli tek sayfadır (S-08): Genel, Kütüphane, TMDB, Altyazılar, Hakkında bölümleri; henüz yapılmamış bölümler yer tutucu; `Router.openSettings(section)` ilgili bölümü açar.
- [x] Genel > Dil: üç seçenek (radio satırı); dil adları her zaman kendi dillerinde ("Türkçe", "English"; "Sistem dili" metni arayüz dilinde); varsayılan seçim "Sistem dili".
- [x] Seçim yapılınca ≤1 sn içinde görünür tüm metinler (üst çubuk, ayarlar, açık diyalog) yeni dile geçer; açık sayfa yeniden yüklenmez ve kaydırma konumu korunur (QML testi: dil değişiminden önce/sonra aynı sayfa nesnesi, `contentY` aynı).
- [x] Seçim QSettings'te kalıcıdır; uygulama yeniden başlatıldığında (sistem dili farklı olsa bile) korunur (test: `LANG=de_DE.UTF-8` ile `tr` seçili profil Türkçe açılır).
- [x] "Sistem dili" seçiliyken etkin dil T-003 kuralına göre belirlenir; seçenek satırında etkin dil bilgisi gösterilir (ör. "Sistem dili (Türkçe)").
- [x] `LanguageManager.languageChanged` sinyali yayılır (T-031 metadata yenilemesi buna bağlanacak); bu görevde sinyal yayıldığı testle doğrulanır.

## Teknik notlar
- Tasarım: `docs/design/prototype/s08-settings.html` (Genel bölümü).
- `LanguageManager` T-003'te hazır; bu görev yalnızca UI ve kalıcılık entegrasyonu.
- Altyazı dil tercih sırası (US-026) Altyazılar bölümünde, T-038'de; arayüz dilinden bağımsızdır.

## Muhtemel dosyalar
- `qml/pages/SettingsPage.qml`
- `qml/pages/settings/GeneralSection.qml`
- `qml/components/RadioRow.qml`
- `tests/qml/tst_SettingsLanguage.qml`

---
## Developer notları
**Ne yapıldı**
- `SettingsPage.qml` yeniden yazıldı: sol gezinme (s08 `.s-nav`: "Ayarlar" başlığı + Genel · Kütüphane · TMDB · Altyazılar · Hakkında; ikon + etiket, geçerli bölümde `colorBgSurface2` + 3 px kehribar şerit) ve sağda geçerli bölüm (`.s-main`, en fazla 900 px). Bölümler aynı anda oluşturulur, yalnızca geçerli olan görünür (Kütüphane'nin durumu bölüm değişince kaybolmaz). TMDB/Altyazılar/Hakkında: bölüm başlığı + "Yakında" boş durumu (`placeholder_title/text`). Bölüm değişince sayfa en üste kayar; dil değişimi kaydırmaya dokunmaz.
- `Router::openSettings(section)`: Ayarlar zaten en üstteyse sayfa yeniden yüklenmez; yalnızca yığın girdisinin `section`'ı güncellenir ve yeni `settingsSectionChanged(section)` sinyali yayılır (sayfa `Connections` ile dinler). Gezinme öğeleri tıklanınca/Space/Enter ile `Router.openSettings(key)` çağırır; böylece Router yığını ile sayfa hep tutarlı. Başka sayfadan (ör. oynatıcıdan) çağrı eskisi gibi yığını yeniden kurar.
- `GeneralSection.qml` (yeni): başlık, açıklama, "Arayüz dili" kartı, üç `RadioRow`: "Sistem dili" (açıklama "Şu an: <sistem dilinin kendi dilindeki adı>"), "Türkçe", "English". Seçim `LanguageManager.setLanguage()` → QSettings'e yazılır, anında uygulanır (T-003 mekanizması; QML'de kural yok).
- `RadioRow.qml` (yeni ortak bileşen, `ControlBase` tabanlı): proto.css `.radio-row`; `Accessible.role: RadioButton`, `checkable/checked`, odak halkası, hover kenarlığı, Space/Enter.
- `LanguageManager`: `systemLanguage` (CONSTANT; sistem yerel ayarının T-003 kuralına göre karşılığı) ve `nativeLanguageName(code)` ("Türkçe"/"English", çevrilmez) eklendi. `resolveEffective()` artık `systemLanguage()`'ı kullanır (davranış aynı).
- `AppPage.titleVisible` (varsayılan true): Ayarlar başlığı prototipteki gibi gezinme sütununda; `title` sayfanın erişilebilir adı olarak kalır.
- Aktarılan notlar: (1) Kütüphane bölümü iskelete bağlandı; `tst_Router.qml` ve `tst_ShellQa.qml` beklentileri güncellendi (Ayarlar varsayılan olarak Genel'i açar). (2) `Toast.show()` işaretçi toast üzerindeyken sayacı başlatmıyor (`hover.hovered` ise `timer.stop()`); test eski kodda düşüyor, yenisinde geçiyor. (3) `Theme.topbarFade` durakları `colorTopbarFade`'e bağlı (ikinci durak aynı renk, alfa 0); kök `QtObject`'e `id: theme` eklendi.
- Kütüphane bölüm başlığı H2 → H1 boyutu (prototipte `.s-main h2` = `--type-h1-size`; Genel ile tutarlılık), `objectName: "sectionTitle"`.

**Değişen / yeni dosyalar**
- Yeni: `qml/components/RadioRow.qml`, `qml/pages/settings/GeneralSection.qml`, `assets/icons/{folder,key,captions}.svg` (Lucide, README kurallarıyla: stroke 1.8, beyaz), `tests/qml/tst_SettingsLanguage.qml`, `tests/unit/tst_settings_language.cpp`.
- Değişen: `qml/pages/SettingsPage.qml`, `qml/pages/settings/LibrarySection.qml`, `qml/components/AppPage.qml`, `qml/components/Toast.qml`, `qml/Theme.qml` (QML-only: `settingsNavItemHeight` 40, `settingsNavIndicatorWidth` 3, `settingsNavIconGap` 10, `radioRowPaddingH` 14, `radioSize` 18, `radioBorderWidth` 2, `radioDotSize` 8; topbarFade), `qml/CMakeLists.txt`, `src/platform/LanguageManager.{h,cpp}`, `src/ui/Router.{h,cpp}`, `tests/CMakeLists.txt`, `tests/unit/tst_router.cpp`, `tests/qml/{tst_Router,tst_ShellQa,tst_Components,tst_Theme}.qml`.
- Yeni bağımlılık yok. i18n: yeni kimlik yok (tümü i18n.js/.ts'te vardı: `set_*`, `gen_lead`, `ui_language(_sub)`, `system_language(_sub)`, `placeholder_*`).

**Testler**
- `tst_settings_language` (unit, 9): süreç `LANG=de_DE.UTF-8` ile çalışır (main() QCoreApplication'dan önce ayarlar; CTest ENV de verir): sistem dili Almanca → "system" = English; `tr` seçili profil yeniden başlatmada Türkçe açılır (QSettings `ui/language=tr`, `qtTrId` Türkçe); en/system kalıcılığı; `languageChanged` her yeni seçimde bir kez (aynı seçim/desteklenmeyen dil sinyalsiz); `systemLanguage` seçimden bağımsız; dil adları çevrilmez.
- `tst_SettingsLanguage.qml` (11 test + init): beş bölüm gezinmesi ve erişilebilir adları/rolleri, tıklamayla yerinde bölüm değişimi (aynı sayfa nesnesi), yer tutucular, `Router.openSettings(section)`, bölüm değişince en üst, klavye (odak halkası, Aşağı/Yukarı, Space/Enter, uçlarda durur), varsayılan "Sistem dili", üç satır metni/açıklaması/rolü, dil adları her dilde aynı, tıklama + `languageChanged`, dil değişimi ≤1 sn'de üst çubuk + ayarlar metinlerini çevirir, aynı sayfa nesnesi, `contentY` aynı, odak korunur; açık diyalog (AppDialog) başlık/İptal metni çevrilir.
- `tst_router`: `settingsSectionChangesInPlace`. `tst_Components`: `test_toastShownAgainWhileHoveredKeepsWaiting`. `tst_Theme`: `test_topbarFadeFollowsColorTopbarFade`.

**Sonuç:** `cmake --build --preset dev` uyarısız; `ctest --preset dev` 61/61 geçti; `tools/lint.sh` temiz (`--tidy` çalıştırılmadı).

**Varsayımlar / sapmalar**
- "Sistem dili (Türkçe)" bilgisi prototipteki gibi satırın alt metninde: "Şu an: Türkçe" (`system_language_sub`). Alt metin her zaman sistem dilinin karşılığını gösterir (başka dil seçiliyken de; prototipteki `gen-refresh` durumu gibi).
- Bölüm geçişi sayfayı yeniden oluşturmaz (Router'da yerinde güncelleme, yeni sinyal). Bölümler arasında Aşağı/Yukarı oklarla gezinme eklendi (Tab da çalışır).
- Sayfanın üst boşluğu AppPage'in ortak değeri (üst çubuk + space8); prototipteki `.settings` space6 iç boşluğundan 8 px fazla.
- `--lang` oturum geçersiz kılması açıkken satırların işaretlenmesi kaydedilmiş seçimi gösterir (`LanguageManager.language`); seçim yapılınca geçersiz kılma kalkar (T-003 davranışı).

**Elle doğrulama**
- Ayarlar ekranının prototiple görsel karşılaştırması (s08 Genel): gezinme öğeleri, geçerli öğe şeridi, kart, radio satırı (işaretli: kehribar kenarlık + accent-subtle zemin + nokta), hover ve odak halkası; 1024×640 ve ≥1440 genişlikte.
- Gerçek uygulamada dil değişiminde gözle titreme/yeniden yükleme olmaması; yeni ikonların (folder, key, captions) çizimi.
- Ekran okuyucu (Orca): gezinme "sekme", dil satırları "radyo düğmesi, işaretli" olarak okunuyor mu.

**Önerilen takip işi**
- Radio grubu için ok tuşlarıyla seçim (WAI-ARIA radiogroup deseni) ortak bir `RadioGroup` ile yapılabilir; şu an her satır Tab ile odaklanır.

## QA sonucu
**Sonuç:** PASS (1 minor bulgu, 1 öneri; kabul kriterlerini engellemiyor)
**Komut:** `cmake --build --preset dev` → uyarısız · `ctest --preset dev` → 63/63 · `tools/lint.sh` → temiz
(yeni QA testleri: `tst_SettingsQa` 12 test fonksiyonu + 1 XFAIL, `tst_settings_language_qa` 3 test fonksiyonu / 6 satır veri)

| Kriter | Sonuç | Test |
|---|---|---|
| Sol gezinmeli tek sayfa; 5 bölüm; yer tutucular; `Router.openSettings(section)` | PASS | `tst_SettingsLanguage` (gezinme, yer tutucu, router); QA: `tst_SettingsQa::test_escAfterSwitchingSectionsGoesHomeOnce` (bölüm değişimi yığına girdi eklemiyor, Router.depth = StackView.depth = 2, tek Esc → Home, ikinci Esc Home'da kalır), `test_altLeftAfterSwitchingSectionsGoesHome`, `test_topBarSettingsTabWhileOpen` (aynı sayfa, push yok), `test_tabFromNavigationReachesVisibleSectionOnly` (gizli bölüm Tab zincirinde yok) |
| Genel > Dil: 3 radyo satırı, dil adları kendi dilinde, varsayılan "Sistem dili" | PASS | `tst_SettingsLanguage::initTestCase/test_threeLanguageRows/test_languageNamesStayInTheirOwnLanguage`; QA: `test_tabWalksLanguageRowsAndSelects` (Tab/Shift+Tab sırası, odak halkası, Enter/Space seçer, `Accessible.checked`, seçimden sonra odak yerinde) |
| ≤1 sn'de tüm görünür metin yeni dile; sayfa yeniden yüklenmez; kaydırma korunur | PASS | `tst_SettingsLanguage::test_switchRetranslatesWithoutReload/test_openDialogIsRetranslated`; QA: `test_switchRetranslatesLibraryRows` (Kütüphane satırı durum/düğme/öğe sayısı/erişilebilir adları, üst çubuk; aynı sayfa, bölüm, contentY, odak korunur), `test_switchRetranslatesOpenDialogWithNumber` (açık kaldırma diyaloğu başlık/gövde/not/düğmeler; `Fmt.count` EN "1,234" → TR "1.234"; diyalog açık kalır), `test_fmtBindingFollowsLanguage` ("1.3x\|+0.3 s\|1,380" ↔ "1,3x\|+0,3 sn\|1.380"), `test_openToastFollowsLanguage` (XFAIL, bkz. bulgu 1) |
| QSettings'te kalıcı; yeniden başlatmada korunur (`LANG=de_DE`'de `tr` → Türkçe) | PASS | `tst_settings_language`; QA: `tst_settings_language_qa::explicitChoiceWinsOverEverySystem` (tr: en_US/de_DE/C sistemlerinde, en: tr_TR sisteminde) |
| "Sistem dili" seçiliyken T-003 kuralı; satırda etkin dil bilgisi | PASS | `tst_settings_language`, `tst_language_manager`; QA: `systemChoiceFollowsTheSystemOfEachStart` ("system" kaydı her açılışta o anki sistem diline göre çözülür: tr_TR/tr_CY → tr; de_DE, en_GB, fr_FR, C → en; açılış kaydı değiştirmez). Satırdaki bilgi "Şu an: Türkçe" alt metni (sapma kabul edilebilir) |
| `LanguageManager.languageChanged` yayılır | PASS | `tst_settings_language::languageChangedIsEmittedForEveryNewChoice`, `tst_SettingsLanguage::test_clickSelectsAndPersistsTheChoice`; QA: `fmtFollowsTheSelection` (Fmt `revisionChanged`) |
| (US-034/NFR-13 g) 1024×640'ta iki dilde taşma yok | PASS | QA: `test_nothingCutOffAtMinimumSize(en\|tr)` (yatay taşma yok; ayarlar başlığı, 5 gezinme etiketi, 5 bölüm başlığı, 3 radyo etiketi/açıklaması kesilmiyor ve pencere içinde; üst çubuk sekmeleri pencere içinde) |

**Bulunan hatalar / bulgular (önem sırasıyla):**
1. **Minor (gizli, şu an kullanıcıya ulaşmıyor): açık Toast dil değişiminde çevrilmiyor.** `Toast.show(message, kind)` çevrilmiş
   hazır metni `toast.text`'e yazıyor; bağlama yok, `retranslate()` etkilemiyor. US-034 "hata mesajları, OSD bildirimleri"
   dahil tüm görünür metnin geçmesini istiyor. Şu an uygulamada `show()` çağıran yer yok, bu yüzden T-010 kriterini
   engellemiyor; ilk Toast kullanan görevde (ör. T-009 hata akışları, altyazı) gerçek hataya dönüşür.
   Yeniden üretme: AppShell açık → `shell.toast.show(qsTrId("err_folder_read"), "error")` → `LanguageManager.setLanguage("tr")`.
   Beklenen: "Klasör okunamıyor". Gerçekleşen: "Folder can’t be read" (toast kapanana kadar).
   Test: `tst_SettingsQa::test_openToastFollowsLanguage` `expectFail` ile işaretli; düzeltilince XPASS verip düşer, o zaman
   `expectFail` satırı kaldırılmalı. Öneri: `show()` kimlik + argüman alsın ya da metin bağlaması `LanguageManager.revision`'a bağlı
   bir fonksiyonla kurulsun.
2. **Öneri / düşük (NFR-11 ihlali değil): radyo grubunda ok tuşu yok.** NFR-11 "yalnızca klavyeyle kullanılabilir + görünür odak"
   istiyor; her satır Tab ile odaklanıyor, Space/Enter seçiyor, odak halkası görünüyor (`test_tabWalksLanguageRowsAndSelects`) →
   kriter karşılanıyor. Ancak satırlar `Accessible.RadioButton` olarak duyurulduğu için ekran okuyucu kullanıcısı grup içinde
   ok tuşu bekler (WAI-ARIA radiogroup) ve aynı sayfadaki gezinme listesinde Yukarı/Aşağı çalışırken radyo grubunda çalışmaması
   tutarsız. Önerilen takip işi (ortak `RadioGroup`) uygun.
3. Bilgi: `systemLanguage` CONSTANT; uygulama açıkken sistem dili değişirse "Sistem dili" yeni dili bir sonraki açılışta alır
   (sistem dili değişimi zaten oturum yeniden başlatmayı gerektirir; kabul edilebilir).
4. Bilgi: Ayarlar açıkken üst çubuktaki Ayarlar sekmesi bölümü Genel'e döndürür (yeni sayfa açmaz). Beklenen davranış olarak kabul edildi.
5. Test notu: `tst_SettingsQa`'da Kütüphane satırı öğe sayısı gelince büyüdüğü için kaldır düğmesine tıklamadan önce
   `waitForRendering` gerekiyor (aksi halde tıklama boşa düşüyordu; uygulama hatası değil, test zamanlaması).

**Elle doğrulama (kullanıcı):**
- s08 Genel/Kütüphane/yer tutucu bölümlerinin prototiple görsel karşılaştırması (1024×640 ve ≥1440): gezinme şeridi, kart, radyo
  satırı durumları (işaretli, hover, odak halkası), yeni ikonlar (folder, key, captions).
- Gerçek uygulamada dil değişiminde titreme/yeniden yükleme olmadığı; Kütüphane satırları açıkken geçiş.
- `LANG=de_DE.UTF-8 MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara` ile Türkçe seç → kapat/aç → Türkçe açılıyor.
- Orca: gezinme öğeleri "sekme, seçili", dil satırları "radyo düğmesi, işaretli/işaretsiz" ve "Şu an: …" açıklaması okunuyor mu.

## Review sonucu
**Sonuç:** APPROVE (blocker 0, major 0)
**Doğrulama:** `cmake --build --preset dev` → iş yok/uyarısız · `ctest --preset dev` → 63/63 · `tools/lint.sh` → temiz (i18n_check: 85 kimlik).

**Değerlendirme**
- Kabul kriterlerinin tamamı kodda ve testlerde karşılanıyor. QML'de iş kuralı yok: seçim/kalıcılık/çözümleme `LanguageManager`'da,
  QML yalnızca `setLanguage()` çağırıyor ve `language`/`systemLanguage`/`nativeLanguageName()` gösteriyor.
- Router davranış değişikliği (`Router.cpp:102-116`): Ayarlar en üstteyken `openSettings(section)` yığını değiştirmeden girdinin
  `section`'ını günceller, `settingsSectionChanged` + `currentChanged` yayar; aynı bölümde sinyal yok. Yığın C++'ta tek doğruluk
  kaynağı olarak kalıyor (gezinme öğeleri doğrudan `page.section` yazmıyor, `Router.openSettings` çağırıyor), sayfa yalnızca sinyali
  yansıtıyor. Mevcut sözleşmeyle tutarlı: `settingsSections` testi (yalnızca özellik ve derinlik doğrular) hâlâ geçerli; başka sayfadan
  (oynatıcı, detay) çağrı eskisi gibi `setStack` ile yeniden kurar (`tst_Router.qml::test_seriesDetailAndSettingsSection`). Bölüm
  değişimi geçmişe girmiyor (Esc/Alt+Sol → Home); S-08 "tek sayfa" ile uyumlu ve QA testli. Kabul.
- `AppPage.titleVisible`: küçük, geriye uyumlu (varsayılan true), `title` erişilebilir ad olarak kalıyor; prototipteki `.s-nav h1` ile uyumlu. Kabul.
- Kütüphane başlığı H2 → H1: doğru düzeltme (`proto.css:378` `.s-main h2 { font-size: var(--type-h1-size) }`); Genel ve yer tutucularla tutarlı.
- Üst boşluk (+8 px, `AppPage.qml:75` `topbarHeight + space8` vs `.settings` `space6`): tüm sayfalarda ortak değer; Ayarlar'a özel
  istisna eklemek sayfalar arası başlık hizasını bozar. Kabul edilebilir sapma (nit), elle görsel karşılaştırmada not edilsin.
- `systemLanguage` CONSTANT: doğru. Değer kurucuda verilen `m_options.systemLocale`'den türetiliyor, nesne ömrü boyunca değişmez;
  sistem dili değişimi zaten oturum yeniden başlatması ister. NOTIFY eklemek yanlış bir canlılık izlenimi verirdi.
- `nativeLanguageName()` revision'a bağlı değil; dil adları çevrilmediği için doğru.
- Toast sayaç düzeltmesi: `timer.stop()/restart()` C++ setter üzerinden çalışır, `running` bağlamasını koparmaz; test eski kodda düşüp yenisinde geçiyor. T-008 aktarılan notları (Toast, topbarFade) ve T-009 notu (Kütüphane'yi iskelete bağlama) kapatıldı.
- Tasarım ölçüleri proto.css ile birebir (nav 40 px / 10 px boşluk / 3 px şerit; radio 18/2/8 px, 12×14 dolgu, 8 px satır arası; lead→kart space6, c-sub→satırlar space4). Renk/ölçü yalnızca Theme'den; ikonlar Lucide, stroke 1.8.
- Erişilebilirlik: gezinme `PageTabList`/`PageTab` + `selected`, satırlar `RadioButton` + `checkable/checked` + açıklama, odak halkası, Space/Enter; gizli bölümler Tab zincirinde değil.

**Bulgular:**
- [minor] `qml/components/Toast.qml:22-33`: `show(message, kind)` çevrilmiş metni sabit yazıyor; açık toast dil değişiminde çevrilmiyor (QA bulgu 1, `tst_SettingsQa.qml:278` XFAIL). Bu görevin kriterlerinde Toast yok ve şu an `show()` çağıran yer yok → bu görevde düzeltilmesi gerekmiyor; Toast'u ilk kullanacak **T-016**'ya aktarılmalı (aşağıda).
- [nit] `src/ui/Router.h:10-19`: sınıf yorumu "Main.qml mirrors it ... through two signals" diyor; üçüncü sözleşme (`settingsSectionChanged`, Ayarlar en üstteyken bölüm değişimi push/pop yapmaz, geçmişe girmez) burada da bir satırla anılmalı. Metot yorumu (`Router.h:69-70`) zaten doğru.
- [nit] `qml/pages/SettingsPage.qml:38`: `spacing: Theme.space3 + Theme.space6` = `.s-nav` sağ dolgu + `.s-main` sol dolgu; kaynağı yorumla belirtilirse okunabilirlik artar.
- [nit] `tests/unit/tst_router.cpp:285`: `QVERIFY(pushed.size() >= 1)` zayıf; oynatıcıdan dönüşte beklenen tam push sayısı (ve `section` sinyalinin yayılmadığı, zaten doğrulanıyor) karşılaştırılabilir.
- [nit] `qml/components/AppPage.qml:75`: Ayarlar üst boşluğu prototipten 8 px fazla (yukarıda; kabul edilen sapma).
- [nit] `qml/components/RadioRow.qml:83-90`: açıklama tek satır + elide (AppText varsayılanı). Bugünkü kısa metinler için doğru; ileride uzun açıklamalı bir radyo satırı gelirse `wrapMode` gerekir.

**Sonraki görevlere aktarılacak notlar**
- **T-016** (Batch 3; `err_folder_dup`/`err_folder_read` toast'larıyla `Toast.show()`'u ilk kullanan görev): açık toast dil değişiminde çevrilmeli (US-034). Öneri: `show(textId, kind, args)` kimlik + argüman alsın ve metin `LanguageManager.revision`'a bağlı bir bağlamayla `qsTrId(id).arg(...)` olarak kurulsun (ya da çağıran bir `function` bağlaması versin). Düzeltilince `tests/qml/tst_SettingsQa.qml:278` `expectFail` satırı kaldırılmalı (XPASS olarak düşer). T-025 ("Altyazı yüklenemedi") aynı API'yi kullanır.
- **T-036** (i18n/yerleşim denetimi; NFR-11 ve "ayarlar tüm bölümler" kapsamında): radyo grubunda ok tuşlarıyla gezinme/seçim (WAI-ARIA radiogroup: Yukarı/Aşağı seçimi taşır, grup tek Tab durağı) ortak bir `RadioGroup`/`RadioRow` davranışı olarak eklensin; şu an yalnızca Genel > Dil kullanıyor (prototipte başka radyo grubu yok). Ayarlar gezinmesinde Yukarı/Aşağı zaten var, tutarlılık için gerekli.

**Kullanıcının dikkatine:**
- Davranış değişikliği: Ayarlar açıkken bölüm değiştirmek (gezinme ya da üst çubuktaki Ayarlar sekmesi) sayfayı yeniden yüklemez ve geri geçmişine girmez; Esc/Alt+Sol doğrudan Ana sayfaya döner. Üst çubuktaki Ayarlar sekmesi açık Ayarlar'da bölümü Genel'e döndürür.
- Tasarımdan küçük sapmalar: "Sistem dili" satırında etkin dil "Şu an: Türkçe" alt metniyle gösteriliyor (prototipteki gibi; kriterdeki "Sistem dili (Türkçe)" örneğinin karşılığı); Ayarlar üst boşluğu prototipten 8 px fazla.
- `--lang` oturum geçersiz kılması açıkken radyo seçimi kaydedilmiş tercihi gösterir; bir seçim yapmak geçersiz kılmayı kaldırır (T-003 davranışı).
- Yeni bağımlılık yok. Yeni ikonlar: `folder`, `key`, `captions` (Lucide, ISC). Elle doğrulama maddeleri (s08 görsel karşılaştırma, Orca, `LANG=de_DE` ile yeniden başlatma) kullanıcıda.

## Önceki görevlerden aktarılan notlar

- (T-008 review, minor) `qml/components/Toast.qml:27,56`: işaretçi zaten toast üzerindeyken `show()` çağrılırsa sayaç yine başlıyor; yalnızca `!hover.hovered` iken başlat ve test ekle.
- (T-008 review, minor) `qml/Theme.qml:278,282`: `topbarFade` gradient'i `colorTopbarFade` değerini literal hex olarak tekrarlıyor; özelliğe bağla.
- (T-009 review) Kütüphane bölümünü (`qml/pages/settings/LibrarySection.qml`; T-009'da SettingsPage geçici olarak yalnız onu gösteriyor) ayarlar iskeletine bağla; `tst_Router.qml` ve `tst_ShellQa.qml` beklentilerini güncelle.

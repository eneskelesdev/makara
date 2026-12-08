# T-003: i18n altyapısı: i18n.js → .ts aktarımı, LanguageManager, Fmt, i18n_check

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** US-034, NFR-13 (altyapı; ADR-008)
- **Bağımlılık:** T-001, T-002

## Hedef
Qt'nin çeviri sistemini ID tabanlı (`qsTrId`) kur: prototipteki 287 TR/EN metni `.ts` dosyalarına aktar, dili çalışma
anında yeniden başlatmadan değiştiren `LanguageManager`'ı, dile duyarlı sayı/süre biçimlendiren `Fmt`'yi ve eksik çeviriyi
yakalayan kontrol aracını ekle. Sonraki tüm UI görevleri bu altyapıyı kullanır.

## Kabul kriterleri
- [ ] `tools/i18n_import.py docs/design/prototype/assets/i18n.js` `i18n/makara_tr.ts` ve `i18n/makara_en.ts` üretir: her `a('key', tr, en)` çağrısı bir `<message id="key">` olur; `{x}` yer tutucuları `%1, %2…` olur (anahtar içinde soldan sağa ilk görülme sırası); `key_one/key_other` çiftleri tek bir `numerus="yes"` mesajında birleşir (`{n}` → `%n`; TR tek biçim, EN iki biçim). Script idempotenttir: ikinci çalıştırma mevcut `.ts` içeriğini değiştirmez (QA dosya hash'ini karşılaştırır).
- [ ] Üretilen her iki `.ts` dosyasında i18n.js'teki tüm anahtarlar (çoğul gövdeler birleştirildikten sonra) bitmiş (`type="unfinished"` olmayan) çeviriye sahiptir; ek olarak `app_name` (`Makara`) kimliği bulunur.
- [ ] CMake `qt_add_translations` `-idbased` ile `.qm` üretir ve kaynak olarak gömer; `cmake --build --preset dev --target update_translations` kaynak koddaki yeni `qsTrId` kimliklerini `.ts`'e ekler, mevcut çevirileri bozmaz.
- [ ] `LanguageManager` (C++ QML singleton): `language` ∈ {`system`,`tr`,`en`} (QSettings `ui/language`, varsayılan `system`), `effectiveLanguage` ∈ {`tr`,`en`}, `locale`, `revision` (her değişimde artar). Sistem dili kuralı birim testlidir: `tr_TR` → tr, `en_US`/`en_GB` → en, `de_DE` → en, `C`/boş → en.
- [ ] `setLanguage()` çağrısı EN çevirmenini taban, TR seçiliyse TR'yi üstüne yükler ve `QQmlEngine::retranslate()` çağırır; Qt Quick testi: `qsTrId("nav_home")` bağlı bir `Text`'in değeri `Ana sayfa` → `Home` → `Ana sayfa` olarak, sayfa yeniden yüklenmeden ≤1 sn içinde değişir.
- [ ] TR çevirisi olmayan bir kimlik (test için yalnızca EN'de tanımlı test kimliği) TR modunda İngilizce metni gösterir; hiçbir durumda kimlik adı görünmez (birim test).
- [ ] `Fmt` (C++ QML singleton, `LanguageManager.locale`'e bağlı) birim testleri: `speed(1.3)` → TR `1,3x` / EN `1.3x`; `signedSeconds(0.3)` → `+0,3 sn` / `+0.3 s`, `signedSeconds(-1.2)` → `-1,2 sn` / `-1.2 s`; `clock(1720)` → `00:28:40`; `durationMinutes(124)` → `2 sa 4 dk` / `2 h 4 min`, `durationMinutes(52)` → `52 dk` / `52 min`; `count(1380)` → `1.380` / `1,380`.
- [ ] Pencere başlığı `qsTrId("app_name")` ile gelir; `--lang=tr|en` komut satırı seçeneği bu çalıştırma için dili geçersiz kılar (kalıcı ayarı değiştirmez).
- [ ] `tools/i18n_check.py` CTest testi olarak (`unit` etiketi) çalışır ve şu durumlarda başarısız olur: kaynakta (`src/`, `qml/`) kullanılan bir `qsTrId/qtTrId` kimliği iki `.ts`'den birinde yok ya da bitmemiş; QML'de `text:`, `title:`, `placeholderText:`, `ToolTip.text:` özelliklerine düz string literal atanmış (izin listesi: `""`, `"…"`, `"·"`, ve `i18n-allow` yorumlu satırlar). QA bu iki durumu kasıtlı bir dosyayla tetikleyip testin kırmızıya döndüğünü doğrular.

## Teknik notlar

> **T-001 review notu (orkestratör):** `organizationName` bilinçli olarak boş. QSettings varsayılan kurucusu `~/.config/makara.local/` altına yazar; QSettings her yerde AppPaths'ten gelen açık yol + `QSettings::IniFormat` ile kurulmalı (ADR-003: `~/.config/makara/makara.conf`). QML'e açılan C++ sınıfları (QML_ELEMENT/QML_SINGLETON) `makara_qml` hedefine eklenmeli; `makara_services`'e konursa tip kaydı oluşmaz.

- ADR-008. lupdate/lrelease seçenekleri: `LUPDATE_OPTIONS -locations none`, `LRELEASE_OPTIONS -idbased`. `.qm` dosyaları `:/i18n/makara_<lang>.qm`.
- QML'de biçimlendirme bağlaması dil değişince yeniden değerlenmeli: `text: (LanguageManager.revision, Fmt.speed(Player.speed))` kalıbı ya da Fmt'nin `revision`'a bağlı NOTIFY'lı özellikleri. Hangisi seçilirse QML testiyle kanıtlanmalı.
- `i18n.js` JS sözdizimi basit: `a('key', 'tr', 'en')` çağrıları; tek tırnak içi kaçışlar (`\'`, tipografik `’`) dikkate alınmalı. Python 3 stdlib yeterli (regex), harici paket yok.
- TR numerus: Qt Türkçe için tek çoğul biçim kullanır; EN için iki (`%n episode`, `%n episodes`).
- TMDB atıf cümlesi çevrilmez (ADR-008 istisna) — bu görevde yalnızca izin listesi mekanizması gerekir.

## Muhtemel dosyalar
- `tools/i18n_import.py`
- `tools/i18n_check.py`
- `i18n/makara_tr.ts`
- `i18n/makara_en.ts`
- `src/platform/LanguageManager.{h,cpp}`
- `src/platform/Fmt.{h,cpp}`
- `src/app/CommandLine.{h,cpp}`
- `tests/unit/tst_language_manager.cpp`
- `tests/unit/tst_fmt.cpp`
- `tests/qml/tst_Retranslate.qml`
- `CMakeLists.txt`

---
## Developer notları
**Ne yapıldı**
- `tools/i18n_import.py` (+ ortak `tools/i18n_lib.py`): i18n.js → `i18n/makara_{tr,en}.ts`. 287 `a()` çağrısı → 269 kimlik
  (11 `_one/_other` çifti numerus mesajda birleşti, yanındaki düz `key` emildi) + uygulamaya özgü 4 kimlik (`app_name`,
  `fmt_duration_hm/h/m`) = 273 mesaj. Yer tutucu sırası: önce EN metni, sonra (yalnızca orada geçen adlar için) TR metni
  soldan sağa. Numerus: `{n}`→`%n`, TR tek biçim (`_other`), EN iki biçim. TR'deki `%{n}` → `%%1` (arg() ile `%50`).
  Idempotent: mevcut mesajlar/çeviriler aynen korunur, eksik kimlik sona eklenir, yalnızca boş+unfinished olanlar doldurulur;
  .ts yazımı lupdate ile birebir aynı biçimde (lupdate sonrası diff yok).
- CMake: `qt_add_translations(TARGETS makara_qml ... RESOURCE_PREFIX /i18n LUPDATE_OPTIONS -locations none
  LRELEASE_OPTIONS -idbased NO_GENERATE_PLURALS_TS_FILE)` → `:/i18n/makara_{en,tr}.qm` (makara_qml'e gömülü).
  `update_translations` lupdate'i uygulama hedefleri üzerinde çalıştırır (testler hariç).
- **lupdate "vanished" sorunu:** lupdate kodda kullanılmayan kimlikleri `type="vanished"` yapar, lrelease bunları atar →
  update_translations 268 çeviriyi sessizce silerdi. Çözüm: `tools/i18n_catalog.py` lupdate'ten hemen önce
  (`makara_lupdate_catalog` hedefi) EN .ts'teki tüm kimlikleri `//% "kaynak"` + `qsTrId()` olarak
  `build/dev/i18n/lupdate_catalog.js`'e yazar ve lupdate'e ek kaynak verilir (derlenmez). Gerçek ağaçta update_translations
  sonrası .ts hash'leri değişmedi; yeni kod kimliği `unfinished` olarak eklenir (tst_i18n_tools Lupdate testleri).
- `LanguageManager` (src/platform, makara_qml hedefinde, QML singleton): `language/effectiveLanguage/locale/revision`,
  `setLanguage()`, `setSessionOverride()` (--lang, kalıcı değil), `attachEngine()` (QPointer, `retranslate()`),
  `current()/setCurrent()` + `create()`. QSettings her yerde `AppPaths::settingsFile()` açık yolu + `IniFormat`.
  EN çevirmeni taban, TR seçiliyse üstüne yüklenir. `QLocale::setDefault()` da güncellenir. `revision` hem `language`
  hem `effectiveLanguage` değişiminde artar.
- `Fmt` (src/platform, makara_qml, QML singleton): `speed`, `signedSeconds`, `clock`, `durationMinutes`, `count`,
  `revision` (LanguageManager'dan iletilir). Birimler çeviriden (`sec_short`, `fmt_duration_*`).
- `AppPaths` (minimal: `configDir()`, `settingsFile()`; MAKARA_CONFIG_DIR > `~/.config/makara`) makara_services'te;
  T-006 veri dizinleriyle genişletecek. `PlatformPlaceholder.cpp` silindi (`git rm --cached` ile index'ten de çıkarıldı;
  aksi halde `git ls-files` tabanlı format/lint silinmiş dosyayı arıyordu).
- `CommandLine` (`parseCommandLine()` → `std::expected<CommandLineOptions, QString>`; `--lang=tr|en`, konumsal argümanlar)
  yeni `makara_app` statik kütüphanesinde. main.cpp: geçersiz argümanda stderr + çıkış kodu 2; LanguageManager QML'den önce
  kurulur, `--lang` → `setSessionOverride`. `Main.qml` başlığı `qsTrId("app_name")`.
- `tools/i18n_check.py` (CTest `tst_i18n_check`, unit; lint.sh de çağırır): kullanılan kimlik iki .ts'de var ve bitmiş
  (unfinished/vanished/obsolete/boş değil); numerus biçim sayısı (TR 1, EN 2); QML'de `text/title/placeholderText/ToolTip.text`
  özelliğine string literal ile başlayan atama (tek/çift tırnak, birleştirme dahil). İzin: `""`, `"…"`, `"·"`, `i18n-allow`
  yorumlu satır; `//` yorum satırları yok sayılır. QA için: `python3 tools/i18n_check.py --root <kök> [ek dosyalar]`.
- `TestAppContext` artık geçici profilde bir LanguageManager kurar, `current` yapar ve motora bağlar (önceki current'ı geri yükler).

**Sapmalar / kararlar**
- ADR-008'deki `(LanguageManager.revision, Fmt.speed(x))` virgül kalıbı qmllint `[comma]` uyarısı veriyor (MaxWarnings=0 →
  lint kırılır). Seçilen kalıp (Fmt.h'te belgeli, tst_Retranslate.qml ile kanıtlı, qmllint temiz):
  `text: { Fmt.revision; return Fmt.speed(x); }`. Testte bağımlılıksız bağlamanın güncellenmediği de gösterildi.
- `-idbased` AC gereği verildi; Qt 6.10 lrelease bunun için "deprecated, not required" bildirimi basıyor (derleyici uyarısı
  değil; derleme `-Werror` ile temiz). İstenirse seçenek kaldırılabilir.
- `signedSeconds` AC'ye uygun ASCII `-` kullanır (prototip oynatıcıda `−` U+2212 kullanıyordu); 0 → `0,0 sn`.
  `speed` prototip gibi gerekirse 2 ondalık (`0,25x`), aksi halde 1 (`1,0x`). `durationMinutes(0)` → `0 dk`.
- Komut satırı yardım/hata metinleri İngilizce (geliştirici/QA yüzü, arayüz değil).
- Test kimliği (yalnız EN) gerçek .ts'e konmadı; `tests/fixtures/i18n/` altında ayrı test katalogları `qt_add_lrelease` ile derlenir.
- `tst_main_window` artık main.cpp gibi bir LanguageManager kurar (başlık çeviriden geldiği için) ve iki dilde başlığı doğrular.

**Değişen / eklenen dosyalar**
- Yeni: `tools/i18n_import.py`, `tools/i18n_lib.py`, `tools/i18n_catalog.py`, `tools/i18n_check.py`, `i18n/makara_en.ts`,
  `i18n/makara_tr.ts`, `src/platform/{LanguageManager,Fmt,AppPaths}.{h,cpp}`, `src/app/CommandLine.{h,cpp}`,
  `tests/unit/{tst_language_manager,tst_fmt,tst_command_line}.cpp`, `tests/unit/tst_i18n_tools.py`,
  `tests/qml/tst_Retranslate.qml`, `tests/fixtures/i18n/makara_{en,tr}.ts`
- Değişen: `CMakeLists.txt`, `src/CMakeLists.txt`, `qml/CMakeLists.txt`, `qml/Main.qml`, `src/app/main.cpp`,
  `tests/CMakeLists.txt`, `tests/support/TestAppContext.{h,cpp}`, `tests/integration/tst_main_window.cpp`
- Silinen: `src/platform/PlatformPlaceholder.cpp`
- Yeni bağımlılık yok (Qt6 LinguistTools bileşeni zaten kurulu `qt6-l10n-tools`/`qt6-tools-dev`; Python yalnız stdlib).

**Doğrulama:** `cmake --build --preset dev` (temiz, -Werror) · `ctest --preset dev` 21/21 geçti · `tools/lint.sh` temiz ·
`update_translations` sonrası .ts hash'leri değişmedi · import ikinci çalıştırmada hash aynı.

**Önerilen takip işi**
- LanguageManager makara_qml'de olduğu için makara_services (ör. TMDB dil seçimi, ADR-004) ona bağlanamaz; AppContext
  geldiğinde dil bilgisini servislere arayüzle vermek ya da QML_FOREIGN ile kaydı ayırmak düşünülmeli.
- AppContext oluşturulunca `LanguageManager::current()/create()` AppContext'e taşınmalı (ADR-010).
- T-005 `CommandLine`'a dosya/`--hwdec`/`--diag-run` ekleyecek; mevcut `parseCommandLine()` genişletilmeli.
- `remainingMinutes()` (mimari tablosunda) bu görevde yok; ilgili ekran görevinde eklenmeli.

## QA sonucu
**Sonuç:** PASS
**Komut:** `build/` olmadan kopyada `cmake --preset dev && cmake --build --preset dev` (0 uyarı, -Werror) → `ctest --preset dev` → 22/22
(21 developer + 1 QA testi; asıl ağaçta da 22/22) · `tools/lint.sh` → temiz · i18n testleri `--repeat until-fail:10` → 8/8, flaky yok.

| Kriter | Sonuç | Test |
|---|---|---|
| i18n_import: `.ts` üretimi, `%1..`, numerus birleşimi, idempotans | PASS | `tst_i18n_tools` (Import) + elle: iki kez import → md5 aynı (`119b67a1…` / `93cf7532…`). 287 `a()` çağrısı, 9 `_one/_other` çifti; düz kardeş anahtarlar `_other` ile birebir aynı metinde, birleşimde kayıp yok |
| Tüm i18n.js anahtarları + `app_name` iki `.ts`'de bitmiş | PASS | `tst_i18n_tools` (Import), `tst_language_manager::noIdIsShownAsItsName`; lrelease: 273/273 bitmiş (iki dil) |
| `qt_add_translations` `-idbased`, `.qm` gömülü; `update_translations` yeni kimliği ekler, mevcut çevirileri bozmaz | PASS | `tst_i18n_tools` (Lupdate) + elle (CMake hedefi): değişiklik yokken hash'ler aynı kaldı. `Main.qml`'e `qsTrId("qa_new_id")` eklenince 274 mesaj oldu, yeni kimlik `unfinished` olarak geldi, diğer 273 çeviri aynen kaldı (diff'te yalnızca 4 satır eklendi) |
| LanguageManager özellikleri + sistem dili kuralı (tr_TR→tr, en_US/en_GB/de_DE/C/boş→en) | PASS | `tst_language_manager::systemLanguageRule`, `tst_i18n_acceptance::backToSystemFollowsSystemLocale` + elle: gerçek ikili `LANG=tr_TR/en_US/en_GB/de_DE/C` ile çalıştırıldı, sırasıyla tr/en/en/en/en |
| Seçimin kalıcılığı (`~/.config/makara/makara.conf`, açık INI yolu) | PASS | `tst_i18n_acceptance::defaultSettingsFileIsUnderXdgConfigMakara` / `choicePersistsInDefaultSettingsFile` (MAKARA_CONFIG_DIR yokken `$XDG_CONFIG_HOME/makara/makara.conf`, `makara.local` değil; yazılır, sonraki açılışta sistem dilinin önüne geçer). Elle: ikili `$XDG_CONFIG_HOME/makara/makara.conf` dosyasındaki `ui/language` değerini okuyor. Test çalışması sonrası gerçek `~/.config/makara` ve `~/.config/makara.local` yok |
| Yeniden başlatmasız değişim ≤1 sn (QML) | PASS | `tst_Retranslate` (aynı nesne, `Ana sayfa`→`Home`→`Ana sayfa`, süre ölçümlü), `tst_language_manager::retranslatesAttachedEngines` |
| TR'de eksik kimlikte EN'e düşüş, kimlik adı görünmez | PASS | `tst_language_manager::missingTurkishFallsBackToEnglish`, `tst_i18n_acceptance::missingTurkishCatalogFallsBackToEnglish` (TR `.qm` hiç yüklenemese bile EN gösteriliyor) |
| Fmt biçimleri (TR virgül / EN nokta, süre, sayı) | PASS | `tst_fmt` (AC değerleri ve sınırlar: 0, negatif, NaN, 0,25x), `tst_Retranslate::test_fmtBindingsFollowLanguage` |
| Çoğul biçimler (NFR-13 f) | PASS | `tst_i18n_acceptance::pluralFormsOfEveryNumerusId` (9 numerus kimliğinin hepsi; n=0,1,2,5,21,1000; EN'de yalnızca n=1 tekil, TR'de tek biçim, `%n` kalmıyor), `turkishPluralExamplesFromProduct` |
| Başlık `qsTrId("app_name")`; `--lang` kalıcı ayarı değiştirmez | PASS | `tst_main_window::titleIsTranslated`, `tst_command_line`, `tst_language_manager::sessionOverrideIsNotPersisted` + elle: kayıtlı `tr` + `--lang=en` → bu çalıştırmada en, dosyada `tr` kaldı. `--lang=de` → stderr'e hata, çıkış kodu 2 |
| i18n_check (CTest `unit`) eksik/bitmemiş kimlikte ve düz literalde kırmızı | PASS | `tst_i18n_check`, `tst_i18n_tools` (Check) + elle, kasıtlı dosyalarla: iki `.ts`'de de olmayan kimlik, yalnız TR'de eksik C++ kimliği (`sec_short`), `unfinished` kimlik, tek biçimli EN numerus, `text:`/`title:`/`placeholderText:`/`ToolTip.text:` literalleri (birleştirme dahil). Hepsinde çıkış 1 ve CTest `tst_i18n_check` Failed. İzin listesi (`""`, `"…"`, `"·"`, `i18n-allow`, yorum satırı) geçiyor |

**Eklenen QA testi:** `tests/unit/tst_i18n_acceptance.cpp` (`tests/CMakeLists.txt`'e `unit` etiketiyle kaydedildi).

**Bulunan hatalar:** Kabul kriterini bozan hata yok. Engellemeyen gözlemler:
1. `i18n_check` yalnızca string literal ile *başlayan* atamaları yakalıyor. Şunlar sessizce geçiyor: `text: c ? "Yes" : "No"` (ternary içindeki literaller), `` text: `template` `` (JS template literal), `qsTr("...")` (ID tabanlı olmayan çağrı, ADR-008'e aykırı ama kontrol edilmiyor). Satır kırılımlı `text:\n "literal"` biçimi de i18n_check'ten geçiyor, ama `tools/lint.sh` içindeki qmlformat kontrolü bunu tek satıra indirdiği için yine yakalanıyor. Yeniden üretmek için `qml/` altına `Text { text: c ? "Yes" : "No" }` içeren bir dosya koyup `python3 tools/i18n_check.py --root .` çalıştırın. Beklenen çıkış 1, gerçekleşen 0. Sonraki UI görevlerinden önce kapsamın genişletilmesi önerilir.
2. Developer notunda "11 `_one/_other` çifti" yazıyor; i18n.js'te 9 çift var (sayısal sonuç 269/273 doğru, yalnızca not hatalı).
3. lrelease `-idbased` için "deprecated" bildirimi basıyor (zaten notta). Derleme uyarısı değil.

## Review sonucu
**Sonuç:** APPROVE
**Doğrulama:** `cmake --build --preset dev` (iş yok, temiz) · `ctest --preset dev` 22/22. Ek deney: scratch kopyada,
`.ts`'teki kaynak metinle çelişen `//%` yorumu içeren bir QML dosyasıyla lupdate + katalog çalıştırıldı (aşağıda 2. bulgu).

**Bulgular:**
- [minor] src/platform/LanguageManager.{h,cpp} + qml/CMakeLists.txt:19-27: LanguageManager ve Fmt `src/platform/`
  altında duruyor ama `makara_qml` hedefinde derleniyor. `makara_qml` → `makara_services` bağımlılığı PUBLIC olduğu için
  servisler (ör. ADR-004'teki TMDB dil seçimi, `MatchService` dil yenilemesi) LanguageManager'a bağlanamıyor; bağlanırsa
  hedefler arasında döngü oluşur. Bu görev, T-001'de ADR-010'a eklenen güncelleme notuna ("QML'e açılan tüm C++ sınıfları
  makara_qml'e") uyuyor, yani developer hatası değil. Ama aynı kural Router, Library, Folders ve Player singleton'larına
  da uygulanırsa `makara_services` boşalır, ADR-010'daki katmanlama da anlamını yitirir. → Öneri: ADR-010 güncellensin.
  Sınıflar `makara_services`'te kalsın; `makara_qml`'de yalnızca `QML_FOREIGN(X)` + `QML_SINGLETON` +
  `QML_NAMED_ELEMENT(X)` + `create()` içeren ince kayıt struct'ları olsun (Qt 6 "foreign singleton" deseni). LanguageManager
  bu desene ilk taşınacak sınıf olmalı. Taşıma en geç T-006 / AppContext görevinden önce, ilk QML singleton servisinden
  önce yapılmalı.
- [minor] tools/i18n_catalog.py:30-35: "vanished" sorununun çözümü sağlam: deterministik çıktı, yalnızca değişince
  yazma, lupdate'ten önce her seferinde yeniden üretim; ayrıca `tst_i18n_tools.Lupdate` ile test ediliyor. Kalan iki zayıf
  nokta var. (a) Koddaki `//%` metni `.ts`'teki `<source>` ile çelişirse lupdate yalnızca "Contradicting source strings"
  uyarısı veriyor ve 0 ile çıkıyor. Bu durumda çeviri `type="unfinished"` oluyor, `<oldsource>` ekleniyor ve kaynak metin
  dosya sırasına göre gidip geliyor. Deneyde TR `nav_home` → `unfinished`, sonraki çalıştırmada EN `nav_home` de
  `unfinished` oldu. Sessiz bir kayıp değil, çünkü `i18n_check` bitmemiş kimliği yakalıyor. Yine de kafa karıştırıcı.
  (b) Katalog `.ts`'teki her kimliği sonsuza kadar canlı tutuyor; artık kullanılmayan kimlikler hiçbir zaman "vanished"
  olmuyor ve elle silinmeleri gerekiyor. → Öneri: `i18n_check` koddaki `//% "..."` metnini `.ts`'teki EN `<source>` ile
  karşılaştırsın; CLAUDE.md'deki i18n kuralına "kimliği silmek için iki `.ts`'ten elle kaldır" notu eklensin.
- [minor] tools/i18n_check.py:70-72 + tools/i18n_lib.py:163: QA'nın kapsam bulgusu geçerli. Ternary/`||` içindeki
  literaller, JS template literal ve `qsTr()`/`qtTr()`/`tr()` (metin tabanlı, ADR-008'e aykırı) çağrıları yakalanmıyor.
  Bunlara ek olarak: kontrol edilen özellik listesi dar (`Accessible.name`, `label`, `subtitle`, özel
  `property string caption: "..."` kaçıyor); `QT_TRID_NOOP("x")` kimlikleri `ID_CALL`'a girmiyor, yani ADR-010'daki
  `errorMessageId()` tablosu gibi ertelenmiş kimlikler denetlenmeyecek; C++'tan QML'e dönen düz metinlere hiç bakılmıyor.
  AC'deki vakaların hepsi karşılanıyor, bu yüzden bu görev için engel değil. → Öneri: Batch 2 UI görevlerinden önce
  küçük bir takip işi açılsın (ya da T-005'e eklensin). İçerik: `qsTr(`/`qtTr(`/`QT_TR_NOOP` yasağı; bu özelliklerin
  sağ tarafında tırnaklı literal veya template literal geçmesinin her konumda yakalanması (yalnızca satır başında değil);
  `QT_TRID_NOOP` desteği; özellik listesinin genişletilmesi. Gerekçe: UI görevleri başladıktan sonra yapılırsa toplu
  temizlik gerekir.
- [nit] src/platform/Fmt.h:16-21 + tests/qml/tst_Retranslate.qml: `{ Fmt.revision; return ...; }` deseni anlam olarak
  virgül kalıbıyla aynı, qmllint temiz ve karşı örneğiyle (`unboundLabel`) kanıtlanmış. ADR-008 belirli bir sözdizimi
  dayatmıyor ("revision bağımlılık olarak kullanılır" diyor), dolayısıyla gerçek bir sapma yok; virgül kalıbı yalnızca
  görev notlarında geçiyordu. Asıl risk, bu disiplinin otomatik denetiminin olmaması. → Öneri: ADR-008'e desen ve
  gerekçesi (qmllint `[comma]`) için güncelleme notu eklensin; CLAUDE.md i18n bölümüne tek satır örnek konsun.
- [nit] docs/adr/ADR-010 (madde 5) Fmt'yi `src/core` altında gösteriyor; docs/04-architecture.md ve uygulama ise
  `src/platform` altında. Fmt çeviriye ve LanguageManager'a bağlı olduğu için doğru yer platform. → ADR-010 metni
  düzeltilsin.
- [nit] qml/CMakeLists.txt:28: `target_include_directories(makara_qml PUBLIC src/platform)` yüzünden aynı başlık iki
  biçimde dahil ediliyor: `"LanguageManager.h"` (tst_main_window, TestAppContext) ve `"platform/LanguageManager.h"`
  (main.cpp). → Tek biçim seçilsin; 1. bulgudaki taşıma bunu kendiliğinden çözer.
- [nit] CMakeLists.txt:94: Qt 6.10'da `LRELEASE_OPTIONS -idbased` için "deprecated" bildirimi basılıyor. AC bu seçeneği
  açıkça istediği için kalsın; ADR-008'e not düşülsün.
- [nit] Developer notu "11 `_one/_other` çifti" diyor; doğrusu 9 (QA da belirtti). Sayısal sonuç (273) doğru.

**Olumlu:** LanguageManager'da EN taban + TR katman sırası, `QPointer` ile zayıf motor takibi, destructor'da
`s_current` temizliği, main.cpp'de yaşam süresi sırası (LanguageManager motordan önce kuruluyor, sonra yok ediliyor) ve
`--lang`'in kalıcı ayara yazılmaması doğru. QSettings her yerde açık INI yolu ile kuruluyor (T-001 notu uygulanmış).
Testler gerçek davranışı doğruluyor: aynı nesne üzerinde yeniden çeviri, revision'sız bağlamanın güncellenmediğini
gösteren karşı örnek, `.ts` hash idempotansı, lupdate sonrası çevirilerin korunması.

**Kullanıcının dikkatine:**
- **Mimari karar gerekli (T-006 / AppContext'ten önce):** ADR-010'daki "QML'e açılan her sınıf makara_qml'e" kuralı
  QML'e açılan servisleri (LanguageManager, Router, Library, Folders, Player) diğer servislerin erişemeyeceği bir yere
  koyuyor. Önerilen çözüm: `QML_FOREIGN` kayıt struct'ları ile sınıfları `makara_services`'te tutmak ve ADR-010'u buna
  göre güncellemek. LanguageManager ilk taşınacak sınıf olur.
- **i18n_check'in kapsamı** (ternary/template/`qsTr`/`QT_TRID_NOOP`/ek özellikler) UI görevleri başlamadan genişletilmeli.
  Küçük bir takip görevi ya da T-005'e ek kriter olarak eklenebilir.
- **Bilinçli tasarım kararları:** `.ts` dosyaları tek doğruluk kaynağı; kullanılmayan kimlikler otomatik silinmiyor
  (lupdate kataloğu). Kod-`.ts` kaynak metni çelişkisi lupdate'te yalnızca uyarı üretiyor; `i18n_check` bitmemiş çeviri
  olarak yakalıyor.
- Yeni dış bağımlılık yok (Qt LinguistTools zaten kurulu, Python yalnızca stdlib). Yeni statik hedef `makara_app`
  (CommandLine) eklendi; ADR-010'da adı geçmiyor, güncelleme notuna eklenmeli.
- ADR-008/ADR-010 için doküman güncellemeleri: binding deseni, `-idbased` deprecated notu, Fmt'nin konumu.

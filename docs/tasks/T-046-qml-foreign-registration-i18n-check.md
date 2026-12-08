# T-046: QML kayıt deseni (QML_FOREIGN) ve i18n_check kapsamı

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-034 (altyapı), NFR-13
- **Bağımlılık:** T-003
- **Kaynak:** T-003 review (orkestratör tarafından eklendi; G5'te kullanıcı onayına sunulur)

## Hedef
Batch 2'deki ilk servis/singleton görevlerinden (T-006 vd.) önce iki altyapı düzeltmesi:
1. Katmanlamayı korumak için QML'e açılan C++ sınıfları `makara_services`'te kalsın; `makara_qml`'de yalnızca ince kayıt struct'ları (`QML_FOREIGN` + `QML_SINGLETON`/`QML_NAMED_ELEMENT` + `create()`) olsun. LanguageManager ve Fmt bu desene taşınır.
2. `i18n_check` kaçırdığı çevrilmemiş metin kalıplarını yakalasın.

## Kabul kriterleri
- [x] `LanguageManager` ve `Fmt` sınıf tanımları `makara_services` hedefinde; `makara_qml`'de yalnızca kayıt struct'ları var. QML'den `LanguageManager` / `Fmt` singleton'ları eskisi gibi erişilebilir; mevcut tüm testler geçer.
- [x] `makara_services` içindeki bir sınıf (test amaçlı) LanguageManager'a hedef döngüsü olmadan bağlanabilir (CMake configure + build başarılı; bunu doğrulayan test veya CMake kontrolü).
- [x] ADR-010'a güncelleme notu: QML_FOREIGN deseni, Fmt'nin `platform` altında olduğu, `makara_app` hedefi.
- [x] ADR-008'e güncelleme notu: `{ Fmt.revision; return ... }` binding deseni ve `-idbased` deprecation bildirimi. CLAUDE.md'ye tek satırlık binding örneği.
- [x] `i18n_check` şunları hata olarak raporlar: ternary içinde string literal (`text: c ? "A" : "B"`), template literal, `qsTr(`/`tr(` çağrıları, `QT_TRID_NOOP` ile yazılıp `.ts`'te olmayan/bitmemiş ID'ler, `Accessible.name` ve `label` özelliklerine literal atama. Her kalıp için `tst_i18n_tools` içinde kırmızı/yeşil test.
- [x] `i18n_check`, koddaki `//%` kaynak metni EN `.ts` kaynağıyla çelişirse hata verir.
- [x] LanguageManager başlığı tek bir include yoluyla dahil edilir.

## Teknik notlar
Ayrıntı: docs/tasks/T-003-i18n-infrastructure.md → Review sonucu (madde 1, 3, 4 ve nit'ler).

## Muhtemel dosyalar
qml/CMakeLists.txt, src/CMakeLists.txt, src/platform/LanguageManager.*, src/platform/Fmt.*, qml/registration/*.h (yeni), tools/i18n_check.py, tests/unit/tst_i18n_tools.py, docs/adr/ADR-008*, docs/adr/ADR-010*, CLAUDE.md

---
## Developer notları
**Ne yapıldı**
- `LanguageManager` ve `Fmt` artık `makara_services` kaynakları (src/CMakeLists.txt); sınıflardan `QML_ELEMENT`/`QML_SINGLETON`
  ve `qqmlintegration.h` kaldırıldı. Yeni `qml/registration/PlatformRegistration.h`: `LanguageManagerRegistration` ve
  `FmtRegistration` (`QML_FOREIGN` + `QML_NAMED_ELEMENT` + `QML_SINGLETON` + `create()`; `create()` sınıfların mevcut
  statik `create()` fabrikalarına devreder, davranış aynı). `makara_qml`'in SOURCES'ı yalnızca `registration/*.h`;
  `target_include_directories(makara_qml PUBLIC src/platform)` kaldırıldı.
- Tek include yolu: her yerde `#include "platform/LanguageManager.h"` / `"platform/Fmt.h"` / `"platform/AppPaths.h"`
  (kök `src/`, makara_services'in PUBLIC include dizini). Yalnızca `LanguageManager.cpp`/`Fmt.cpp` kendi başlıklarını
  aynı dizinden dahil eder (projedeki MpvEngine.cpp vb. ile aynı kalıp).
- Döngüsüz bağlantı kanıtı (AC2): (a) tests/CMakeLists.txt'te configure zamanı kontrolü: `makara_services`
  `LINK_LIBRARIES`'inde `makara_qml`/`makara_qmlplugin` varsa `FATAL_ERROR`; (b) `tst_services_layering` yalnızca
  `makara_services`'e bağlanır, bir servis sınıfı (Fmt) LanguageManager'ı kullanır ve sınıfların QML'e kendiliğinden
  kaydolmadığı (`qmlTypeId(...) == -1`) doğrulanır; (c) `tst_project_config.py`'ye statik kontrol: makara_qml SOURCES
  yalnızca `registration/*Registration.h`, `src/platform/*.h`'de `QML_ELEMENT/NAMED_ELEMENT/SINGLETON` yok.
- `tools/i18n_check.py` genişletildi: kontrol edilen özellikler `text, title, placeholderText, ToolTip.text,
  Accessible.name, Accessible.description, label, subtitle, description, caption` (`property <tip> x:` ve
  `readonly property` dahil); satır `;`, `{`, `}` ve üst düzey `,`'de parçalanıp her parçada aranır (satır başı şartı yok,
  JS nesne literal'lerindeki `label:` da yakalanır). Değer konumundaki literal (değerin tamamı, `?`/`:` dalı, `+`, `||`,
  `??`, `&&` işleneni) hata; `==`/`===` karşılaştırma işleneni ve fonksiyon argümanı (`.arg("x")`, `f("x")`) değil.
  Kontrol edilen özellikte her template literal hata. `qsTr`, `qsTranslate`, `qtTr`, `tr`, `X::tr`, `QT_TR_NOOP`,
  `QT_TR_N_NOOP`, `QT_TRANSLATE_NOOP(3)`, `Q*Application::translate` çağrıları (C++ ve QML/JS) hata. `ID_CALL`
  (`tools/i18n_lib.py`) artık `QT_TRID_NOOP`/`QT_TRID_N_NOOP`'u da sayar. `//% "..."` (ardışık satırlar ve
  `"a" "b"` birleştirilir) bir sonraki kimlik çağrısına ait sayılır ve `makara_en.ts` `<source>`'u ile karşılaştırılır.
- `tst_i18n_tools.py`: `Check` ortak kurulumu `CheckFixture`'a alındı; yeni `CheckPatterns` sınıfında 13 test (her kalıp
  için kırmızı + yeşil). 30/30 geçiyor.
- Doküman: ADR-010'a T-046 güncellemesi (QML_FOREIGN deseni, T-001 notunun geçersizliği, Fmt'nin `platform`'da olduğu,
  `makara_app` hedefi, tek include yolu); ADR-008'e güncelleme (`{ Fmt.revision; return ... }` deseni + qmllint `[comma]`
  gerekçesi, `-idbased` deprecation bildirimi: "The flag -idbased is deprecated and not required anymore", i18n_check
  kapsamı). CLAUDE.md: QML'e açma satırı yeni desene göre, i18n bölümüne tek satır binding örneği ve "kimliği silmek
  için iki `.ts`'ten elle kaldır" notu (review 2b önerisi).

**Değişen dosyalar:** CLAUDE.md, docs/adr/ADR-008-i18n-qt-idbased.md, docs/adr/ADR-010-layering-threading.md,
qml/CMakeLists.txt, qml/registration/PlatformRegistration.h (yeni), src/CMakeLists.txt, src/platform/{Fmt,LanguageManager}.{h,cpp},
tests/CMakeLists.txt, tests/unit/tst_services_layering.cpp (yeni), tests/unit/tst_i18n_tools.py,
tests/integration/tst_project_config.py, tests/integration/tst_main_window.cpp, tests/support/TestAppContext.cpp,
tests/unit/{tst_fmt,tst_i18n_acceptance,tst_language_manager}.cpp (yalnızca include yolu), tools/i18n_check.py, tools/i18n_lib.py.

**Doğrulama:** `cmake --build --preset dev` uyarısız (-Werror) · `ctest --preset dev` 33/33 · `tools/lint.sh` temiz.

**Sapmalar / varsayımlar**
- `LanguageManager::create()` / `Fmt::create()` statik fabrikaları sınıflarda kaldı (tst_fmt bunları doğrudan çağırıyor);
  kayıt struct'ları bunlara devreder. Adları QML'e bağlı değil, sadece fabrika.
- `tst_fmt`, `tst_language_manager`, `tst_i18n_acceptance` hâlâ `makara_qml`'e bağlı: çeviri `.qm` kaynakları
  (`:/i18n`) `qt_add_translations(TARGETS makara_qml)` ile o hedefe gömülü. Bu görevde taşınmadı.
- Literal kontrolü satır bazlı: çok satırlı bloklardaki `return "x"` ya da birden çok satıra bölünmüş ifadeler
  yakalanmaz; C++'tan QML'e dönen düz metinler de kapsam dışı (review'de geçiyordu, AC'de yok).
- Yeni bağımlılık yok.

**Önerilen takip işi**
- Çeviri kaynaklarını (`.qm`) `makara_services`'e (veya ayrı bir kaynak hedefine) taşımak, böylece LanguageManager
  testleri QML modülüne bağlanmadan çalışır.
- docs/04-architecture.md'nin QML_FOREIGN desenine ve Fmt konumuna göre güncellenmesi (architect).

## QA sonucu
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` → uyarısız (0 uyarı/hata) · `ctest --preset dev` → 34/34 (ikinci koşu; ilk koşuda
`tst_lint_tools` 1 kez düştü, aşağıda bulgu 3) · `tools/lint.sh` → temiz (i18n_check: ok, 33 ID) ·
`tests/unit/tst_i18n_tools.py` → 38/38 (1 beklenen hata: bilinen boşluğu belgeleyen test).

| Kriter | Sonuç | Test |
|---|---|---|
| LanguageManager/Fmt `makara_services`'te, `makara_qml`'de yalnızca kayıt struct'ları; QML'den singleton'lar erişilebilir; mevcut testler geçer | PASS | tst_project_config `test_qml_module_holds_only_registration_structs`; **QA:** `tst_qml_platform_singletons` (tipler eski adlarla kayıtlı, `*Registration` adları QML'de yok, QML `LanguageManager` singleton'ı == `LanguageManager::current()` ve `CppOwnership`, `{ Fmt.revision; return Fmt.decimal(..) }` bağlaması QML'den `setLanguage` ile 23,98 → 23.98); tst_Retranslate.qml, tst_PlayerPageBasic.qml, tst_main_window |
| Servis sınıfı LanguageManager'a döngüsüz bağlanabilir (configure + build + kontrol) | PASS | tests/CMakeLists.txt configure kontrolü (`makara_services` LINK_LIBRARIES'te makara_qml/makara_qmlplugin yok); `tst_services_layering` (yalnızca makara_services'e bağlı, derlenip geçiyor, `qmlTypeId == -1`) |
| ADR-010 güncelleme notu (QML_FOREIGN, Fmt `platform`'da, `makara_app`) | PASS | Elle inceleme: ADR-010 "Güncelleme (2026-12-08, T-046)"; `qt_extract_metatypes(makara_services ...)` iddiası src/CMakeLists.txt ile tutarlı |
| ADR-008 notu (`{ Fmt.revision; return ... }`, `-idbased` deprecation) + CLAUDE.md tek satır örnek | PASS | Elle inceleme: ADR-008 "Güncelleme (T-046)", CLAUDE.md i18n bölümü |
| i18n_check: ternary, template literal, qsTr/tr, QT_TRID_NOOP eksik/bitmemiş, Accessible.name/label literal; her kalıp için kırmızı/yeşil | PASS | tst_i18n_tools `CheckPatterns` (13); **QA:** `QaT046Patterns` tek tırnaklı ternary, ToolTip.text/placeholderText/title, kaçışlı tırnak, çeviriye `+` ile eklenen literal (kırmızı); karşılaştırma, metot argümanı, metin dışı özellik/template, yorumdaki `qsTr(`/`tr(` (yeşil); gerçek `qml/` ağacı tek başına temiz ve taranıyor |
| `//%` kaynak metni EN `.ts` ile çelişirse hata | PASS | `CheckPatterns.test_source_comment_*`; **QA:** `QT_TRID_NOOP` + çelişen `//%` (kırmızı), dosya sonunda sarkan `//%` sonraki dosyaya sızmıyor (yeşil) |
| LanguageManager başlığı tek include yoluyla | PASS | grep: `src/ qml/ tests/` içinde `"platform/..."` dışı tek kullanım LanguageManager.cpp/Fmt.cpp'nin kendi başlığı (proje kalıbı) |

**Bulunan hatalar:** Kabul kriterini bozan hata yok. Gözlemler (önem sırasıyla):
1. (Düşük, bilinen sınırlama) i18n_check satır bazlı: birden çok satıra bölünmüş ternary (`text: busy` / `? "Loading"` /
   `: "Done"`; qmlformat uzun ifadeleri böyle bölebilir) ve parantezli dal (`c ? qsTrId("x") : ("Done")`) yakalanmaz.
   `QaT046Patterns.test_known_gap_multiline_ternary` `expectedFailure` olarak belgeliyor; kontrol çok satırlı olunca
   işaret kaldırılmalı. Yeniden üretme: Probe.qml'e çok satırlı ternary yaz → `tools/i18n_check.py --root <kopya>` rc=0
   (beklenen 1).
2. (Düşük) `TEXT_BASED_CALL` C++ blok yorumlarını ve string literal içeriğini atlamıyor: `/* tr("x") */` ve
   `auto s = "use qsTr( in docs";` hata olarak raporlanır (yanlış pozitif); `obj->tr("x")` ise `>` lookbehind yüzünden
   yakalanmaz (yanlış negatif). Gerçek kodda örneği yok.
3. (Düşük, T-046 dışı olabilir) İlk `ctest --preset dev` koşusunda `tst_lint_tools` 1 kez başarısız oldu (çıktı
   kaybedildi); `--rerun-failed`, ikinci tam koşu ve 3 tekil koşuda geçti. Yeniden üretilemedi; muhtemel flaky
   (kaynak ağacını `tar` ile kopyalarken değişen dosya vb.). İzlenmeli.

**QA'nın eklediği testler:** tests/integration/tst_qml_platform_singletons.cpp (+ tests/CMakeLists.txt kaydı, etiket
`integration`), tests/unit/tst_i18n_tools.py `QaT046Patterns` (8 test, biri `expectedFailure`).

## Review sonucu
**Sonuç:** APPROVE
**Doğrulama (reviewer):** `cmake --build --preset dev` uyarısız · `ctest --preset dev` 34/34 · `tools/lint.sh` temiz.
Ek elle denemeler: sahipsiz `//%` + uzak satırdaki `qtTrId` çelişkisi yakalanıyor; JS nesne literal'indeki `label: "Raw"`
ve `property string description: "..."` hata veriyor; parantezli dal `: ("Done")` kaçıyor (QA bulgusu 1 ile aynı sınıf).

**Kabul kriterleri:** 7/7 karşılanmış. Katmanlama doğru: `makara_services` QML modülüne bağlanmıyor (yalnızca Qt6::Qml/Quick),
`qt_extract_metatypes(makara_services ...)` mevcut, `PlatformRegistration.h` mevcut `PlayerRegistration.h`/`UiRegistration.h`
desenini birebir izliyor, davranış (LanguageManager `current()` + `CppOwnership`, Fmt motor başına örnek) değişmemiş.
Tüm include'lar `platform/...` yoluna geçmiş; `makara_qml`'in `src/platform` PUBLIC include dizini kaldırılmış.

**Bulgular:**
- [minor] docs/adr/ADR-010-layering-threading.md:60-61: "Singleton `create()` nesneyi `X::current()` / `AppContext::current()`'ten
  döndürür ve `CppOwnership` uygular" genellemesi `Fmt` için doğru değil: `FmtRegistration::create()` → `Fmt::create()` her
  motor için yeni, motorun sahip olduğu bir örnek döndürür (src/platform/Fmt.cpp:85-88, Fmt.h yorumu da böyle diyor).
  Sonraki servis görevleri bu cümleyi kalıp olarak kopyalayacağı için → "... ya da durumsuz yardımcılar için (Fmt) motor
  başına yeni, JS-sahipli örnek" diye bir yan cümle eklenmeli. Sonraki doküman dokunuşunda (architect/T-006) düzeltilebilir.
- [minor] tools/i18n_check.py:186-218 (satır bazlı tarama): çok satıra bölünmüş ternary ve parantezli dal (`: ("Done")`)
  yakalanmaz (QA bulgusu 1; `QaT046Patterns.test_known_gap_multiline_ternary` `expectedFailure` ile belgeli). AC'deki
  kalıpların tek satırlık hâli yakalandığı için bu görevi engellemez. **Sonraya:** QML ekranları çoğalmadan (batch 2/3'teki
  ilk sayfa görevlerinden önce) ifade bazlı (bağlama değerinin tamamını `:`'dan sonraki dengeli parantez/blok sonuna kadar
  toplayan) bir tarama için takip görevi açılmalı; qmlformat uzun ifadeleri böldüğü için bu boşluk gerçek kodda ortaya çıkar.
- [minor] tools/i18n_check.py:55-58 (`TEXT_BASED_CALL`): C++ blok yorumları (`/* tr("x") */`) ve string içerikleri
  (`"qsTr("`) yanlış pozitif; `obj->tr(` yanlış negatif (QA bulgusu 2). Yanlış pozitif yönünde güvenli (gürültü, kaçak değil),
  gerçek kodda örnek yok. **Sonraya:** yukarıdaki takip işinde ortak bir "yorum/string'siz kod" ön işlemesiyle birlikte ele
  alınabilir; ayrı iş açmaya gerek yok.
- [nit] tests/unit/tst_services_layering.cpp:31-35: `classesDoNotSelfRegisterWithQml` totolojik; test QML modülüne
  bağlanmadığı için sınıflarda `QML_ELEMENT` kalsa bile `qmlTypeId` yine -1 döner. Gerçek koruma
  tst_project_config.py'deki statik kontrol (`src/platform/*.h`'de `QML_*` yok). Silinebilir ya da yorumu "duman testi" diye
  düzeltilebilir.
- [nit] tests/CMakeLists.txt:322-327: `makara_services` → QML modülü bağlantı kontrolü yalnızca testler yapılandırıldığında
  çalışır ve yalnızca doğrudan `LINK_LIBRARIES`'e bakar. Bugünkü hedef grafiği için yeterli; istenirse kök/`src` CMakeLists'e
  taşınabilir.
- [nit] tools/i18n_check.py:32-43: `label`/`description`/`caption`/`subtitle` JS nesne anahtarlarında da eşleşir; ileride
  görünmeyen veri anahtarları (ör. model rolleri) yanlış pozitif verebilir. `i18n-allow` kaçış yolu var, şimdilik kabul.

**QA bulgularının değerlendirmesi:** 1 ve 2 bu görevde düzeltilmeyecek (AC kapsamında değil, belgelenmiş, güvenli
yönde); 1 için takip görevi öneriliyor. 3 (`tst_lint_tools` tek seferlik düşüş): T-046 bu testi ya da lint araçlarının
kopyalama mantığını değiştirmiyor, reviewer koşusunda da geçti; görevle ilişkilendirilmiyor, batch boyunca izlenmeli
(tekrar ederse `--output-on-failure` çıktısı saklanarak ayrı iş).

**CLAUDE.md / ADR değişiklikleri:** Doğru ve kodla tutarlı. CLAUDE.md'deki yeni "QML'e açma" satırı ve
`{ Fmt.revision; return ... }` örneği uygulamayla (tst_qml_platform_singletons bağlaması) aynı; "kimliği iki `.ts`'ten elle
sil" notu T-003 review 2b ile uyumlu. ADR-008 notu (`[comma]` gerekçesi, `-idbased` deprecation, i18n_check kapsamı)
doğru. ADR-010 notu T-001 sonucunu açıkça geçersiz kılıyor, Fmt'nin `platform`'da olduğunu ve `makara_app`'i
(src/CMakeLists.txt ile tutarlı) belgeliyor; tek eksik yukarıdaki minor (Fmt sahipliği).

**Kullanıcının dikkatine:**
- Tasarım/süreç kuralı değişti: QML'e açılan her yeni sınıf artık `makara_services`'te `QML_*` makrosuz yazılır ve
  `qml/registration/*Registration.h` içine `QML_FOREIGN` kayıt struct'ı eklenir (CLAUDE.md ve ADR-010 güncellendi).
- Teknik borç: `tst_fmt`, `tst_language_manager`, `tst_i18n_acceptance` çeviri `.qm` kaynakları `makara_qml`'e gömülü
  olduğu için hâlâ QML modülüne bağlı (Developer takip önerisi). i18n_check satır bazlı; çok satırlı ifadeler için takip
  görevi önerilir.
- docs/04-architecture.md / ADR-010 madde 5'teki "Fmt `src/core`'da" ifadesi ADR notuyla geçersiz sayıldı ama metin
  yerinde düzeltilmedi (architect işi).
- Yeni bağımlılık yok.

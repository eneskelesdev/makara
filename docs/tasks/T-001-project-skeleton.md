# T-001: Proje iskeleti, CMake preset'leri, boş pencere, lint/format

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** NFR-14, NFR-15 (altyapı; ADR-001, ADR-009, ADR-010)
- **Bağımlılık:** -

## Hedef
Derlenen, çalışan ve lint'ten geçen boş bir Qt 6 / QML uygulaması kur: `makara` yürütülebilir dosyası tasarımın
zemin renginde (#0B0D12), asgari 1024×640 boyutlu bir pencere açar. Sonraki tüm görevler bu iskelet üzerine kurulur.

## Kabul kriterleri
- [ ] `cmake --preset dev && cmake --build --preset dev` temiz bir checkout'ta uyarısız başarılı olur (Qt 6.10.2, Ninja).
- [ ] `CMakePresets.json` en az `dev` (Debug, `-Werror`, `build/dev`), `asan` (ASan+UBSan, `build/asan`) ve `release` (`build/release`) yapılandırma + build + test preset'lerini içerir; `ctest --preset dev` varsayılan olarak `-LE "gpu|live"` ve `--output-on-failure` kullanır.
- [ ] Hedef yapısı ADR-010'a uygundur: `makara_core` (yalnızca Qt6::Core'a bağlı), `makara_data`, `makara_services` statik kütüphaneleri (şimdilik boş/yer tutucu kaynakla) ve `makara` yürütülebilir dosyası; QML modülü URI `Makara`, `qt_add_qml_module` ile.
- [ ] `./build/dev/makara` Wayland oturumunda bir pencere açar: başlık `Makara`, zemin `#0B0D12`, `minimumWidth: 1024`, `minimumHeight: 640`; pencere kapatılınca süreç 0 koduyla çıkar.
- [ ] `main.cpp` QML yüklemeden önce `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)` çağırır (ADR-002) ve `QGuiApplication` organizasyon/uygulama adını `makara.local` / `makara` olarak ayarlar.
- [ ] `qml/Theme.qml` singleton'ı `docs/design/tokens.css` içindeki tüm renk, tipografi, boşluk, köşe, gölge ve hareket token'larını `Theme.colorBgBase`, `Theme.space4` gibi adlarla içerir (yarı saydam renkler `#AARRGGBB`); pencere zemini `Theme.colorBgBase`'den gelir.
- [ ] `tools/format.sh` C++ (`.clang-format`) ve QML (`qmlformat`, `.qmlformat.ini`) dosyalarını yerinde biçimlendirir; `tools/lint.sh` değişiklik yapmadan kontrol eder ve biçim farkı ya da `all_qmllint` uyarısı varsa sıfır olmayan kodla çıkar; `tools/lint.sh --tidy` ek olarak `.clang-tidy` ile `clang-tidy` çalıştırır (compile_commands.json'dan).
- [ ] Kasıtlı biçim hatası olan bir dosyayla `tools/lint.sh` başarısız olur, `tools/format.sh` sonrası başarılı olur (QA dener).
- [ ] Kökte `LICENSE` (GPL-3.0 tam metni), `THIRD_PARTY.md` (ADR-009'daki bileşen/lisans listesi), `.gitignore` (`build/`, `*.user`, `secrets.ini`, `.env*`, `tests/fixtures/generated/`, `compile_commands.json`) bulunur; tüm kaynak dosyalarda `SPDX-License-Identifier: GPL-3.0-or-later` başlığı vardır.
- [ ] `src/app/AppInfo.h` uygulama adını (`Makara`) ve sürümü (`0.1.0`, CMake `project(VERSION)`'dan) tek yerde tutar.

## Teknik notlar
- ADR-001 (stack), ADR-009 (lisans), ADR-010 (katmanlar). CMake: `cmake_minimum_required(VERSION 3.28)`, `qt_standard_project_setup(REQUIRES 6.8)`, `qt_policy(SET QTP0001 NEW)`, `CMAKE_EXPORT_COMPILE_COMMANDS ON`, `CMAKE_CXX_STANDARD 23`.
- Bulunacak paketler: `find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Qml Sql Network DBus Svg)`. MpvQt/libmpv bu görevde bağlanmaz (T-004).
- `.clang-format`: `BasedOnStyle: LLVM`, `IndentWidth: 4`, `ColumnLimit: 120`, `PointerAlignment: Right` gibi Qt'ye yakın ayarlar. `.clang-tidy`: `bugprone-*, performance-*, modernize-* (use-trailing-return-type hariç), readability-identifier-naming` gibi makul küme; `WarningsAsErrors` boş (sadece `--tidy`'de bilgi).
- `tools/*.sh` bash, `set -euo pipefail`, repo kökünden bağımsız çalışır (`cd "$(dirname "$0")/.."`).
- Theme.qml için tasarım dokümanındaki "QML'e aktarım kuralları" birebir uygulanır. Font ailesi `Ubuntu Sans` (sistemde yüklü), yedek `Noto Sans`.
- Henüz kullanıcı metni yok; pencere başlığı bile T-003'te `qsTrId("app_name")`'e taşınacak (bu görevde sabit `Makara` kabul).

## Muhtemel dosyalar
- `CMakeLists.txt`
- `CMakePresets.json`
- `src/CMakeLists.txt`
- `src/app/main.cpp`
- `src/app/AppInfo.h`
- `qml/Main.qml`
- `qml/Theme.qml`
- `.clang-format`
- `.clang-tidy`
- `.qmlformat.ini`
- `.gitignore`
- `LICENSE`
- `THIRD_PARTY.md`
- `tools/lint.sh`
- `tools/format.sh`

---
## Developer notları
**Ne yapıldı**
- CMake iskeleti: `cmake_minimum_required(3.28)`, `project(makara VERSION 0.1.0)`, C++23, `qt_standard_project_setup(REQUIRES 6.8)`,
  `qt_policy(SET QTP0001 NEW)`, `CMAKE_EXPORT_COMPILE_COMMANDS ON`, `find_package(Qt6 6.8 ... Core Gui Quick QuickControls2 Qml Sql Network DBus Svg Test)`.
  Uyarı politikası `-Wall -Wextra -Wpedantic` (+ `MAKARA_WERROR` → `-Werror`), `MAKARA_SANITIZE` → ASan+UBSan.
- `CMakePresets.json` (v6): configure/build/test preset'leri `dev` (Debug, -Werror), `asan` (ASan+UBSan, -Werror), `release`; çıktı `build/<preset>`.
  Test preset'leri `outputOnFailure` + `exclude.label = "gpu|live"`.
- Hedefler (ADR-010): `makara_core` (yalnızca Qt6::Core), `makara_data` (core + Sql), `makara_services` (core+data+Network/DBus/Qml/Quick/Svg) —
  yer tutucu kaynaklı statik kütüphaneler; `makara_app_info` (INTERFACE: `AppInfo.h` include yolu + `MAKARA_VERSION` = `PROJECT_VERSION`);
  QML modülü `Makara` (`qml/CMakeLists.txt`, `qt_add_qml_module`); `makara` yürütülebilir dosyası `build/dev/makara`.
- `src/app/main.cpp`: QML'den önce `QQuickWindow::setGraphicsApi(OpenGL)`; `organizationDomain=makara.local`, `applicationName=makara`,
  `applicationDisplayName=Makara`, `applicationVersion=0.1.0`; `loadFromModule("Makara","Main")`; QML yüklenemezse çıkış kodu 1.
  Wayland'da çalıştırıldı: `qt.scenegraph.general: Creating QRhi with backend OpenGL` (Intel Mesa) doğrulandı.
- `qml/Main.qml`: `Window`, başlık `Makara`, `color: Theme.colorBgBase`, min/başlangıç boyutu `Theme.windowMinWidth/Height` (1024×640).
- `qml/Theme.qml` singleton: tokens.css'teki tüm token'lar (renkler `#AARRGGBB`, tipografi, boşluk, boyut, köşe, gölge, odak, hareket).
  Gradient scrim'ler paylaşılabilir `Gradient` nesneleri (`Rectangle { gradient: Theme.scrimLeft }`); CSS `0deg` gradient'leri QML konumuna
  aynalandı. Gölgeler `shadow1Color/Blur/VerticalOffset` olarak düzleştirildi; easing'ler `Easing.OutCubic/InOutCubic`;
  font ailesi `fontFamilyUi: "Ubuntu Sans"` + `fontFamilyUiFallback: "Noto Sans"` (mono için aynı kalıp).
- Araçlar: `tools/format.sh` (clang-format + qmlformat `-s .qmlformat.ini`, yerinde), `tools/lint.sh` (salt-okunur: clang-format `--dry-run --Werror`,
  qmlformat diff, SPDX başlık kontrolü, `all_qmllint`, varsa `tools/i18n_check.py`; herhangi biri başarısızsa çıkış 1), `tools/lint.sh --tidy`
  (+ `clang-tidy -p build/dev`, dosya başına paralel; bulgular bilgi amaçlı, derleme hatası başarısız sayılır). Ortak yardımcılar `tools/common.sh`
  (Qt araçlarını `qtpaths6 --query QT_HOST_BINS` / `/usr/lib/qt6/bin`'de bulur; dosya listesi git'ten, git yoksa `find`).
- `.qmllint.ini` `MaxWarnings=0`: `all_qmllint` normalde uyarıda 0 döner; bu ayarla her qmllint uyarısı lint'i düşürür (denendi).
- Elle doğrulanan senaryo: Main.qml'e biçimsiz satır + `undefinedThing` ve main.cpp'ye biçimsiz imza eklendi → `tools/lint.sh` çıkış 1
  (clang-format, qmlformat, qmllint); `tools/format.sh` sonrası biçim hataları gitti, qmllint uyarısı kalınca yine 1; geri alınınca 0.
- `LICENSE` (`/usr/share/common-licenses/GPL-3` tam metni), `THIRD_PARTY.md` (ADR-009 listesi + FFmpeg + TMDB atfı), `.gitignore`.
  Tüm C++/QML/CMake/shell dosyalarında SPDX başlığı var (lint bunu denetler).

**Testler** (`tests/CMakeLists.txt`, geçici; T-002 `makara_add_test()` ile değiştirecek)
- `tests/unit/tst_app_info.cpp` (`unit`): ad `Makara`, yürütülebilir ad, `makara.local`, URI, sürüm = CMake `PROJECT_VERSION` = `0.1.0`.
- `tests/integration/tst_main_window.cpp` (`integration`, offscreen + software): Main yüklenir; başlık, zemin = `#0B0D12` = `Theme.colorBgBase`,
  min 1024×640, görünür pencerenin orta pikseli `#0B0D12`, son pencere kapanınca `exec()` 0 döner.
- `tests/integration/tst_theme_tokens.cpp` (`integration`): `docs/design/tokens.css` ayrıştırılır; her token için Theme'de camelCase özellik var mı,
  renk/sayı değerleri birebir aynı mı (rgba → #AARRGGBB yuvarlama dahil, `var()` referansları çözülür); bileşik token listesi (gradient, font,
  gölge, easing) sabit listeyle karşılaştırılır ve ayrıca doğrulanır. Theme'den bir token silmek/değiştirmek testi düşürür (denendi).

**Sapmalar**
- QML modülü yürütülebilir dosyaya değil, statik destek kütüphanesi `makara_qml` + statik eklenti `makara_qmlplugin`'e bağlandı
  (`main.cpp`'de `Q_IMPORT_QML_PLUGIN(MakaraPlugin)`). Sebep: yürütülebilir dosyaya bağlı modülün qmldir'i `prefer :/qt/qml/Makara/` içerdiğinden
  testler aynı modülü build dizininden yükleyemiyordu; şimdi testler `makara_qmlplugin`'e bağlanıp modülü birebir kullanıyor (T-002'nin
  `qml_test_main.cpp`'si de aynı yolu kullanabilir). URI `Makara`, `qt_add_qml_module` ile; modül çıktısı `build/dev/qml/Makara/`.
- `makara` hedefinde `QT_QML_MODULE_NO_IMPORT_SCAN TRUE`: Ubuntu Qt paketleri QML eklenti CMake hedeflerini otomatik yüklemediğinden
  qmlimportscanner "qtquick2plugin ... does not exist" uyarıları veriyordu; paylaşımlı Qt'de içe aktarma taraması gereksiz.
- `CMAKE_CXX_SCAN_FOR_MODULES OFF`: CMake 4 + C++23 GCC'ye `-fmodules-ts`/`-fdeps-format` ekliyor, clang-tidy compile_commands.json'ı okuyamıyordu.
- `organizationName` boş bırakıldı (yalnızca `organizationDomain=makara.local`): böylece `QStandardPaths::AppDataLocation` = `~/.local/share/makara`
  (T-006) olur; `organizationName="makara.local"` olsaydı yol `~/.local/share/makara.local/makara` olurdu.
- `ServicesPlaceholder` yerine yer tutucu `src/platform/PlatformPlaceholder.cpp` (CLAUDE.md klasör yapısında `src/services/` yok).
- `.gitignore`'da `.env*` ile birlikte `!.env.example` istisnası var (gizli bilgi örnek dosyası için).
- `setDesktopFileName` eklenmedi: GNOME portalına "app ID" kaydı denemesi uyarı üretiyordu; `.desktop` işi T-045'te.

**Eklenen bağımlılıklar:** yok (yalnızca Qt6::Test bileşeni `find_package`'e eklendi; apt paketlerinde mevcut).

**Elle doğrulama (QA):** `./build/dev/makara` Wayland'da pencereyi açar, başlık `Makara`, koyu `#0B0D12` zemin, 1024×640'tan küçültülemez;
pencere kapatılınca `echo $?` → 0.

**Önerilen takip işleri**
- T-002: `tests/CMakeLists.txt`'yi `makara_add_test()` ile yeniden yazarken buradaki üç test korunmalı/taşınmalı.
- T-003: `tools/lint.sh` `tools/i18n_check.py` varsa otomatik çalıştırıyor; pencere başlığı `qsTrId("app_name")`'e taşınacak.
- tokens.css'teki `prefers-reduced-motion` bloğu Theme'e yansıtılmadı (Qt'de sistem ayarı okunmuyor); erişilebilirlik görevinde ele alınabilir.

## QA sonucu
**Sonuç:** PASS
**Komut:** temiz kopyada (`build/` yok) `cmake --preset dev && cmake --build --preset dev` → 0 uyarı; `ctest --preset dev` → 6/6;
`cmake --preset asan && cmake --build --preset asan && ctest --preset asan` → 6/6 (0 uyarı); `release` preset → 3/3 (QA testleri eklenmeden önce);
`tools/lint.sh` → 0; `tools/lint.sh --tidy` → 0 (repo ve temiz kopya).

| Kriter | Sonuç | Test |
|---|---|---|
| Temiz checkout'ta uyarısız build (dev, Ninja, Qt 6.10.2) | PASS | Elle: rsync ile `build/` olmadan kopya, configure + build çıktısında 0 `warning` (dev ve asan, `-Werror`) |
| Presets: dev/asan/release configure+build+test; test `-LE gpu\|live` + output-on-failure | PASS | `tst_project_config` (Presets.*); elle: `gpu`/`live` etiketli sahte başarısız testler `ctest --preset dev`'de çalışmadı, `-L gpu` ile çalıştı |
| Hedef yapısı: makara_core yalnızca Qt6::Core, data, services, makara; QML URI `Makara` (`qt_add_qml_module`) | PASS | `tst_project_config` (BuildStructure.*: compile_commands'ta core yalnızca QtCore görür, qmldir `module Makara`); elle: `cmake --graphviz` makara_core → yalnızca Qt6::Core |
| Pencere: başlık, zemin #0B0D12, min 1024×640, kapatınca 0 | PASS (offscreen) / Elle doğrulama gerekli (Wayland'da kapatma) | `tst_main_window` (offscreen). Elle kısmi: Wayland'da 4 sn çalıştırıldı, çökme yok. Wayland'da gerçek pencere boyutlandırma ve kapatma → `echo $?` = 0 insan tarafından denenmeli |
| main.cpp: QML'den önce OpenGL RHI; org domain/app name | PASS | `tst_project_config` (MainCpp); elle: Wayland'da `qt.scenegraph.general: Creating QRhi with backend OpenGL` |
| Theme.qml tüm token'lar, #AARRGGBB, zemin Theme'den | PASS | `tst_theme_tokens`, `tst_main_window::backgroundIsThemeBgBase`, QA: `tst_theme_scrims` (scrim gradient yön + stop konum/renk, shadow blur, font yedekleri/ağırlıkları, focusRingColor = accent) |
| format.sh yerinde biçimler; lint.sh salt-okunur, biçim/qmllint hatasında ≠0; `--tidy` clang-tidy çalıştırır | PASS | QA: `tst_lint_tools` (baseline geçer; lint dosyayı değiştirmez; qmllint uyarısı → yalnızca qmllint düşer; SPDX eksik → düşer; bilinmeyen seçenek → ≠0); elle: `--tidy` kasıtlı `Bad_Name_Fn` için `readability-identifier-naming` bildirdi |
| Kasıtlı biçim hatası: lint düşer, format sonrası geçer | PASS | QA: `tst_lint_tools` (C++ ve QML ayrı ayrı; format.sh temiz dosyalarda idempotent); elle: git'li kopyada da aynı sonuç |
| LICENSE (GPL-3 tam), THIRD_PARTY.md, .gitignore, SPDX başlıkları | PASS | `tst_project_config` (RepoFiles.*: LICENSE `/usr/share/common-licenses/GPL-3` ile birebir (elle `cmp`), ADR-009 bileşen/lisansları, `.gitignore` girdileri + `git check-ignore` ile etkinliği, SPDX) |
| AppInfo.h ad + sürüm tek yerde, sürüm CMake'ten | PASS | `tst_app_info`; `tst_project_config::test_version_single_source` (AppInfo.h'de sürüm literali yok) |

**QA'nın eklediği testler** (`tests/CMakeLists.txt` sonuna "QA (T-001)" bloğu; T-002 `makara_add_test()`'e taşırken korunmalı):
- `tests/integration/tst_theme_scrims.cpp`: `tst_theme_tokens` gradient'lerin yalnızca var olduğunu denetliyordu; bir stop konumu değiştirilince
  yalnızca bu test düştü (mutasyonla denendi).
- `tests/integration/tst_project_config.py` (Python stdlib; `find_package(Python3)`): preset, katman, main.cpp sırası, repo dosyaları.
- `tests/integration/tst_lint_tools.sh`: kaynakların geçici kopyasında (git'siz, `find` yolu) lint/format senaryoları (~2.5 sn).
- Not: ad kuralı `tst_<konu>.cpp` dışında `.py`/`.sh` kullanıldı (araç/yapılandırma testleri). İlk denemede kendi test hatalarım düzeltildi:
  `QQuickGradient` yön enum'u (Horizontal=1, Vertical=2) ve preset `hidden` alanının miras alınmadığı.

**Bulunan hatalar:** yok.
**Gözlemler (hata değil):** `tools/lint.sh` `build/dev` yoksa `cmake --preset dev` çalıştırır (yan etki; build dizini oluşturur).
tokens.css `prefers-reduced-motion` bloğu Theme'e yansımadı (Developer notlarında takip işi olarak belirtilmiş).

## Review sonucu
**Sonuç:** APPROVE
**Doğrulama:** `build/` olmadan geçici kopyada `cmake --preset dev && cmake --build --preset dev` → 0 uyarı/hata; `ctest --preset dev` → 6/6;
`tools/lint.sh` → passed. Ayrıca küçük bir Qt programıyla `organizationName` boş + `organizationDomain=makara.local` + `applicationName=makara`
durumunda yollar ölçüldü: `AppDataLocation` = `~/.local/share/makara`, `AppConfigLocation` = `~/.config/makara`,
**varsayılan `QSettings()` dosyası = `~/.config/makara.local/makara.conf`**.

**Bulgular:**
- [minor] src/app/main.cpp:20 / src/app/AppInfo.h:18: `organizationName` boşken Linux'ta varsayılan `QSettings()` organizasyon adı yerine
  alanı kullanıyor ve `~/.config/makara.local/makara.conf`'a yazıyor (ölçüldü). ADR-003/mimari `~/.config/makara/makara.conf` bekliyor.
  Bu görevde QSettings kullanılmadığı için hata değil, ama T-003 (`ui/language`) ve T-008 (pencere geometrisi) varsayılan kurucuyu kullanırsa
  yanlış yola yazar. → QSettings her yerde `AppPaths`'ten gelen açık yol + `QSettings::IniFormat` ile kurulmalı (zaten `MAKARA_CONFIG_DIR`
  geçersiz kılması bunu gerektiriyor); T-003/T-006 görev notlarına eklenmeli. Domain/boş ad seçiminin kendisi doğru: ADR-001 "organizasyon
  alanı `makara.local`" diyor ve T-006'nın `~/.local/share/makara` beklentisini sağlıyor.
- [minor] qml/CMakeLists.txt:5-17, CMakeLists.txt:52-73: QML modülü ADR-010'daki gibi `makara` yürütülebilir dosyasında değil, `makara_qml` +
  `makara_qmlplugin` statik hedeflerinde. Gerekçe (testlerin aynı modülü yükleyebilmesi) sağlam ve test edilmiş; ancak sonuç olarak ileride
  `QML_NAMED_ELEMENT`/`QML_SINGLETON` içeren C++ sınıfları (T-003 LanguageManager, `src/ui/` view-model'leri) aynı URI'ye kaydolmak için
  `makara_qml` hedefinin kaynaklarına eklenmeli (ya da ayrı bir URI'li modül açılmalı); `makara_services`'e konursa tip kaydı oluşmaz.
  → ADR-010 "Statik kütüphane hedefleri" maddesi bu yapıya göre güncellenmeli ve kural T-003'e not edilmeli.
- [nit] tools/lint.sh:64-66, 80-82: `MAKARA_BUILD_DIR` `build/dev` dışını gösterdiğinde ve yoksa betik yine `cmake --preset dev` çalıştırıyor
  (yanlış dizini yapılandırır, ardından build adımı düşer). Ayrıca lint'in build dizini oluşturması yan etki (QA da not etmiş).
  → `cmake -S . -B "$BUILD_DIR" -G Ninja` ya da build dizini yoksa açık hata mesajı.
- [nit] tests/integration/tst_project_config.py:289-297: main.cpp kontrolleri metin araması (`find`) ile yapılıyor; yeniden biçimlendirme veya
  yardımcı fonksiyona taşıma testleri kırar. İskelet için kabul edilebilir; T-002'de davranışsal teste (ör. `--version` çıktısı) dönüştürülebilir.
- [nit] tests/CMakeLists.txt:36: `find_package(Python3 REQUIRED ...)` artık yapılandırma için Python 3 şartı getiriyor (Ubuntu'da hazır,
  i18n araçları da Python). `.py`/`.sh` testleri `tst_<konu>.cpp` ad kuralının dışında; QA notlamış, T-002'de kurala eklenmeli.
- [nit] CMakeLists.txt:60: `QT_QML_MODULE_NO_IMPORT_SCAN TRUE` paylaşımlı dağıtım Qt'si için doğru; ileride statik Qt/paketleme (Flatpak
  bundling) yapılırsa yeniden değerlendirilmeli. `CMAKE_CXX_SCAN_FOR_MODULES OFF` C++ modülü kullanılmadığı sürece sorunsuz.

Kontrol edilip sorun bulunmayanlar: OpenGL RHI çağrısı `QGuiApplication`'dan önce; QML yüklenemezse çıkış 1; katman bağımlılıkları
(core → yalnızca Qt6::Core, data → core+Sql, services → core+data+…) ADR-010'a uygun; preset'ler (dev/asan/release, `-LE gpu|live`,
`outputOnFailure`); ASan/UBSan bayrakları (`-fno-sanitize-recover`); `.gitignore` gizli dosyaları kapsıyor; gizli bilgi, ağ erişimi veya
yeni harici bağımlılık yok; lint gerçekten salt-okunur ve hata durumunda ≠0 (mutasyon testli); Theme token testleri tokens.css'i
ayrıştırarak birebir karşılaştırıyor (sabit kopya değil), yani testler gerçek bir şey doğruluyor.

**Kullanıcının dikkatine:**
- Mimariden sapma: QML modülü statik `makara_qml`/`makara_qmlplugin` kütüphanesinde (ADR-010 güncellenmeli). Sonuç: QML'e açılan C++
  sınıfları `makara_qml` hedefine eklenmeli.
- `organizationName` bilinçli olarak boş; bu yüzden varsayılan `QSettings()` `~/.config/makara.local/` altına yazar. Sonraki görevlerde
  QSettings açık yol ile kurulmalı (T-003, T-006, T-008).
- Yeni yapılandırma şartı: Python 3 (testler için `find_package(Python3 REQUIRED)`); `tst_lint_tools` clang-format ve qmlformat'ın kurulu
  olmasını gerektiriyor (CLAUDE.md apt listesinde var).
- Elle doğrulama bekliyor: Wayland'da pencereyi küçültmeyi dene (1024×640 altına inmemeli), kapat ve `echo $?` → 0 olmalı.
- Teknik borç: tokens.css'teki `prefers-reduced-motion` bloğu Theme'e aktarılmadı (takip işi olarak not edilmiş).

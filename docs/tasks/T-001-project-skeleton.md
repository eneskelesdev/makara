# T-001: Proje iskeleti, CMake preset'leri, boş pencere, lint/format

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

# ADR-001: Ana stack: Qt 6.10 / QML + C++23, CMake + Ninja, Ubuntu paketleri

- **Durum:** Önerildi (G4'te kabul edilecek)
- **Tarih:** 2026-12-05

## Bağlam
G1'de kullanıcı Qt6/QML + C++ ve libmpv kararını verdi. Hedef makine Ubuntu 26.04.1 LTS (GNOME, Wayland,
Intel UHD (Comet Lake) + NVIDIA RTX 2070 Super Mobile, `prime-select on-demand`). Dağıtım yalnızca kendi makine
(yerel derleme). Kod AI ajanlar tarafından yazılacak; bu yüzden en çok örneği ve belgesi olan, distro paketinden
kurulabilen sürümler tercih edilmeli.

Makinede yapılan kontrol (2026-12-05): Ubuntu 26.04 depolarında Qt **6.10.2**, CMake **4.2.3**, libmpv **0.41.0**,
MpvQt **1.1.1**, QtKeychain **0.15.0** bulunuyor. Qt 6.10, ihtiyaç duyulan her özelliği (QML type registration
makroları, `qt_add_qml_module`, `qt_add_translations`, `QQmlEngine::retranslate()`, `MultiEffect`, `QHttpServer`,
qmllint/qmlformat) fazlasıyla karşılıyor. Asgari gereksinim Qt 6.8 olarak konur (6.8 LTS'te de çalışsın).

## Karar
- **Dil:** C++23 (GCC 15.2, Ubuntu varsayılanı; `std::expected` için). clang-tidy/clang-format 21. UI: QML (Qt Quick + Qt Quick Controls, `Basic` stil üzerine özel bileşenler).
- **Qt modülleri:** Core, Gui, Quick, QuickControls2, Qml, Sql, Network, DBus, Svg, Test, QuickTest, HttpServer (sadece testlerde), LinguistTools.
- **Build:** CMake (≥3.28, makinede 4.2) + Ninja, `CMakePresets.json` ile `dev`, `asan`, `release` preset'leri. `qt_standard_project_setup(REQUIRES 6.8)`.
- **Bağımlılıklar yalnızca apt paketlerinden** gelir (vendoring yok, FetchContent yok). Tek istisna: ikon seti (Lucide SVG'leri, ISC) repoya dosya olarak kopyalanır.
- **Grafik API:** Qt Quick OpenGL RHI ile çalışır (`QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)`), çünkü libmpv render API'si ve MpvQt OpenGL ister (ADR-002).
- **Uygulama kimliği:** çalışma adı "Makara" (G3), ikili adı `makara`, QML URI `Makara`, ortam değişkeni öneki `MAKARA_`, organizasyon alanı `makara.local`. Görünen ad tek bir yerde (`src/app/AppInfo.h` + çeviri ID'si `app_name`) tutulur.

## Değerlendirilen alternatifler
- **Qt 6.8 LTS'i kaynaktan/aqtinstall ile kurmak:** Distro Qt'si zaten daha yeni; ek kurulum yükü gereksiz.
- **Meson:** KDE/Qt ekosistemi ve `qt_add_qml_module` CMake'e bağlı; Meson ile QML modül desteği zayıf.
- **qmake:** Qt 6'da bakım modunda.
- **Qt Widgets:** Tasarım (poster rafları, animasyon, sinematik görünüm) QML'e çok daha uygun.

## Sonuçlar (artı/eksi)
- Artı: Tüm bağımlılıklar tek `apt install` ile kurulur; sürümler tutarlı; MpvQt/Haruna ile aynı yol.
- Artı: QML hızlı UI iterasyonu, C++ iş mantığı Qt Test ile test edilebilir.
- Eksi: Distro Qt sürümü Ubuntu yükseltmesiyle değişir; 6.8 asgari tutularak tampon bırakıldı.
- Eksi: Flatpak paketleme ileride ayrı iş (MVP dışı).

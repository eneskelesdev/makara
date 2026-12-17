# CLAUDE.md: Makara (masaüstü video player)

Linux (Ubuntu GNOME, Wayland) için, harici diskteki film/dizi arşivini poster rafları ile gösteren, sunucusuz,
libmpv tabanlı video oynatıcı. Çalışma adı **Makara** (ikili: `makara`, QML URI: `Makara`, ortam değişkeni öneki: `MAKARA_`).

> **`docs/` klasörü pipeline dokümanlarıdır, uygulama kodu değildir.** Ürün kuralları `docs/02-product.md` (story ve
> kabul kriterleri), görsel kurallar `docs/03-design.md` + `docs/design/tokens.css` + `docs/design/prototype/`,
> mimari `docs/04-architecture.md` + `docs/adr/`, görevler `docs/tasks/`. Süreç: `~/.claude/pipeline/PROCESS.md`.
> Dokümanlar Türkçe; kod, tanımlayıcılar, commit mesajları İngilizce.

## Çalışma düzeni (2026-12-15'ten itibaren; `PROCESS.md`'deki build akışının yerine geçer)
Öncelik hız ve düşük kredi tüketimi.
- **Alt ajan kullanma** (developer, qa, reviewer, architect vb.). Her iş ana oturumda yapılır.
- **Ayrı QA ve review aşaması yok**: QA/review turu, `*_qa` test dosyası, görev dosyasında "QA sonucu"/"Review sonucu" yazılmaz.
- Görev akışı: `docs/tasks/T-NNN` oku → uygula + görevin kendi testleri → derle, test et, lint → görevi `Durum: done` yap,
  "Developer notları"na birkaç satır (yapılan, sapma, elle doğrulama) → commit → `docs/STATE.md` Devam notu → sıradaki görev.
- Geliştirirken yalnızca ilgili testleri (`ctest --preset dev -R ...`), tüm seti commit'ten önce bir kez çalıştır.
- Kapsam dışı iyileştirme yapma; gerekiyorsa görev dosyasına tek satır not düş.

## Stack (özet)
Qt 6.10 (QML + C++23) · libmpv 0.41 + MpvQt 1.1 (OpenGL RHI) · SQLite (Qt SQL) · Qt Network · QtKeychain ·
libudev · CMake + Ninja · Qt Test + Qt Quick Test (CTest) · clang-format/clang-tidy/qmlformat/qmllint · GPL-3.0-or-later.
Tüm bağımlılıklar Ubuntu 26.04 apt paketlerinden gelir; vendoring/FetchContent yok (ADR-001).

## Geliştirme makinesi kurulumu (bir kez)
```bash
sudo apt install \
  cmake ninja-build ccache \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
  qt6-svg-dev qt6-httpserver-dev qt6-websockets-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates qml6-module-qtquick-effects qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtqml-models qml6-module-qtcore qml6-module-qttest \
  libmpv-dev libmpvqt-dev qtkeychain-qt6-dev libudev-dev \
  clang-format clang-tidy gcovr \
  ffmpeg mpv intel-media-va-driver vainfo
```
Doğrulama: `cmake --version` (≥3.28) · `pkg-config --modversion mpv` · `qmake6 -query QT_VERSION` (6.10.x) · `vainfo`.
Zaten kurulu olanlar (2026-12-05 kontrolü): g++ 15.2, build-essential, pkg-config, gdb, NVIDIA 595 sürücüsü (nvdec/CUDA dahil),
qt6-wayland ve Qt 6.10.2 çalışma kitaplıkları, libsecret-1-0, udisks2, libva2.

## Klasör yapısı
```
src/app/       main.cpp, AppContext (composition root), CommandLine, AppInfo
src/core/      saf mantık (yalnızca Qt Core): parser, matcher, policy'ler, biçimlendirme, Error
src/data/      Database, migrations/*.sql, repositories/
src/platform/  VolumeSource, FolderLocator, SecretStore, SleepInhibitor, LanguageManager, Fmt, AppPaths
src/net/       HttpClient, TmdbClient, OpenSubtitlesClient, ImageCache
src/library/   FolderService, ScanService, MatchService, LibraryQueries
src/player/    PlayerEngine (arayüz), MpvEngine, MpvVideoItem, PlayerController, PlaybackSession
src/ui/        Router, view-model'ler, QAbstractListModel'ler
qml/           Main.qml, Theme.qml, components/, pages/, player/
i18n/          makara_en.ts, makara_tr.ts (ID tabanlı)
assets/        icons/ (Lucide, ISC), tmdb/
tests/         unit/, integration/, qml/, support/ (sahteler), fixtures/
tools/         lint.sh, format.sh, make_fixtures.sh, run-nvidia.sh, i18n_import.py, i18n_check.py
packaging/     makara.desktop, makara.svg (cmake --install)
docs/          pipeline dokümanları
```

## Komutlar
| Amaç | Komut |
|---|---|
| Yapılandır | `cmake --preset dev` (çıktı: `build/dev`) |
| Derle | `cmake --build --preset dev` |
| Çalıştır | `./build/dev/makara [video-dosyası]` |
| Kullanıcıya kur (GNOME menüsü) | `cmake --preset release && cmake --build --preset release --target makara && cmake --install build/release --prefix ~/.local` |
| NVIDIA'da çalıştır (PRIME offload) | `tools/run-nvidia.sh ./build/dev/makara [video]` |
| hwdec'i zorla | `./build/dev/makara --hwdec=nvdec <video>` ya da `MAKARA_HWDEC=vaapi ./build/dev/makara <video>` |
| Ubuntu paketi (.deb) | `cmake --preset release -DMAKARA_BUILD_TESTS=OFF && cmake --build --preset release && cpack --preset deb` (çıktı: `build/release/packages/`) |
| Teşhis ölçümü | `./build/dev/makara --diag-run=60 <video>` (JSON'u stdout'a yazar, çıkar) |
| İzole profil ile çalıştır | `MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara` |
| Sahte TMDB/OpenSubtitles ile dene | `./build/dev/tests/fake_services --port 8099 &` sonra `MAKARA_TMDB_BASE_URL=http://127.0.0.1:8099/tmdb/3 MAKARA_TMDB_IMAGE_BASE_URL=http://127.0.0.1:8099/tmdb-img/ MAKARA_OPENSUBTITLES_BASE_URL=http://127.0.0.1:8100/api/v1 MAKARA_TMDB_API_KEY=test-key-0000 ./build/dev/makara` |
| **Test (varsayılan)** | `ctest --preset dev` (= `--output-on-failure -LE "gpu\|live"`) |
| Tek etiket | `ctest --preset dev -L unit` · `-L integration` · `-L qml` · `-L perf` |
| Tek test | `ctest --preset dev -R tst_media_name_parser` ya da `./build/dev/tests/tst_media_name_parser -v2` |
| GPU testleri (Wayland oturumunda, elle) | `ctest --test-dir build/dev -L gpu --output-on-failure` |
| Test fixture'ları | `tools/make_fixtures.sh build/dev/fixtures` (CTest bunu otomatik çağırır; ffmpeg gerekir) |
| **Lint** | `tools/lint.sh` (clang-format kontrol, qmlformat kontrol, qmllint, i18n_check) · `tools/lint.sh --tidy` (+clang-tidy, yavaş) |
| **Format** | `tools/format.sh` (clang-format + qmlformat yerinde) |
| Çevirileri güncelle | `cmake --build --preset dev --target update_translations` (lupdate; `.ts`'e yeni ID'ler eklenir) |
| ASan/UBSan | `cmake --preset asan && cmake --build --preset asan && ctest --preset asan` |

Bir görev "bitti" sayılmadan önce: `cmake --build --preset dev` uyarısız, `ctest --preset dev` yeşil, `tools/lint.sh` temiz.

## Kod stili ve kurallar
### Genel
- C++23, Qt 6 idiyomları. `.clang-format` (LLVM tabanlı, 4 boşluk, 120 sütun) ve `.clang-tidy` geçerlidir; elle biçim tartışılmaz, `tools/format.sh` çalıştır.
- Her kaynak dosyanın başında `// SPDX-License-Identifier: GPL-3.0-or-later` (QML'de de aynı yorum).
- Adlandırma: sınıflar `PascalCase`, metot/değişken `camelCase`, üye `m_` öneki, sabitler `kPascalCase`, dosya adı = sınıf adı.
  QML dosyaları `PascalCase.qml`, id'ler `camelCase`.
- Uyarılar hata gibi ele alınır (`-Wall -Wextra -Wpedantic`; dev preset'te `-Werror`).
- İş akışında istisna fırlatma yok; başarısız olabilen işlemler `std::expected<T, Error>` döner (ADR-010).
- `qDebug` yerine kategori logları: `qCInfo(lcScan) << ...` (`makara.player`, `.scan`, `.net`, `.volume`, `.db`, `.i18n`, `.ui`, `.secrets`).

### Mimari kuralları (ADR-010)
- QML'de iş kuralı yazma. QML yalnızca C++ view-model/singleton'ları çağırır ve gösterir.
- `src/core/` yalnızca Qt Core'a bağlıdır; ağ, DB, dosya sistemi, mpv yok → saf ve birim testli.
- Dış dünyaya dokunan her şey arayüz arkasında: `PlayerEngine`, `VolumeSource`, `SecretStore`, `SleepInhibitor`, `Clock`,
  HTTP taban URL'leri. Testler `tests/support/` sahtelerini kullanır.
- QML'e açma (ADR-010 T-046 notu): sınıf `makara_services`'te kalır, `QML_*` makrosu taşımaz; `makara_qml`'de `qml/registration/*Registration.h`
  içine `QML_FOREIGN(X)` + `QML_NAMED_ELEMENT(X)` + `QML_SINGLETON` + `static create()` → `AppContext::current()` kayıt struct'ı yazılır. Context property kullanma.
- DB yalnızca ana thread'de; worker thread'ler DB'ye ve QObject'lere dokunmaz, değer tipi döner.
- Süre kuralları (10 sn kayıt, 3 sn gizleme, 5 sn algılama) parametre/`Clock` ile enjekte edilir; testler kısaltır.

### Ürün kuralları (ihlal etme)
- **Arşive asla yazma (NFR-08):** kütüphane klasörlerine dosya oluşturma/değiştirme/silme yok. Her şey `~/.local/share/makara/` altında.
- **Çevrimdışı klasörün kaydını asla silme/"Bulunamadı" işaretleme** (US-021, US-030, US-033). Yalnızca `FolderStatus::Online` klasörlerde dosya varlığı değerlendirilir.
- **Gizli bilgiler** (TMDB anahtarı, OpenSubtitles bilgileri) repoya, loga, hata mesajına girmez; logda en fazla son 4 karakter (`redactSecret`). Testlerde sahte anahtar `test-key-0000`.
- Kişisel bilgi içeren User-Agent yok; TMDB/OpenSubtitles dışında hiçbir sunucuya istek yok, telemetri yok.

### UI ve tasarım
- Renk/ölçü/süre değerleri yalnızca `qml/Theme.qml`'den (`docs/design/tokens.css` birebir karşılığı). QML'de sihirli renk/sayı yok.
- Blur/backdrop-filter yok; görsel üstü metin için scrim gradient'leri (tasarım "QML'e aktarım kuralları").
- Her etkileşimli öğe klavyeyle erişilebilir, odak halkası görünür, `Accessible.name` dolu (NFR-11).
- Asgari pencere 1024×640; uzun metin `elide: Text.ElideRight` + tooltip.
- Ekranı yaparken ilgili prototip dosyasını (`docs/design/prototype/sNN-*.html`) referans al.

### i18n (ADR-008)
- Kullanıcıya görünen **her** metin `qsTrId("anahtar")` (QML) / `qtTrId("anahtar")` (C++) ile; üstüne `//% "English text"` yorumu.
- Anahtarlar `docs/design/prototype/assets/i18n.js` ile aynıdır; önce orada var mı bak. Yeni metin → hem `i18n/makara_tr.ts` hem `makara_en.ts`'e bitmiş çeviri olarak ekle.
- Çoğul: `qsTrId("ep_count", n)` + `.ts`'te numerus. Sayı/süre biçimi yalnızca `Fmt` singleton'ı ile (TR virgül, EN nokta).
- `Fmt` çağıran bağlama dil değişimini `revision` ile izler: `text: { Fmt.revision; return Fmt.speed(x); }` (virgül ifadesi değil; ADR-008).
- Artık kullanılmayan bir kimliği silmek için iki `.ts` dosyasından elle kaldır (lupdate kataloğu kimlikleri kendiliğinden silmez).
- `i18n_check` handler içi atamaları (`text = "x"`), `Binding { value: ... }` ve metin adı taşımayan özellikleri taramaz; bunları yazarken elle kontrol et. `i18n-allow` gerekçeli olmalı ve mümkünse literal'in kendi satırında durmalı.
- Rozetlerde büyük harf dönüşümü yok (`font.capitalization` kullanma).
- İstisna: TMDB atıf cümlesi İngilizce sabit kalır (US-025).

### Test
- Her görev kendi testleriyle gelir (kabul kriterlerini kapsayan kadar, fazlası değil); ayrıca QA testi yazılmaz.
- Dosya adları: `tests/unit/tst_<konu>.cpp`, `tests/integration/tst_<konu>.cpp`, `tests/qml/tst_<Konu>.qml`.
- Video fixture'ları repoya konmaz; `tools/make_fixtures.sh` üretir. ffmpeg yoksa test `QSKIP` eder (sessizce geçmez).
- GPU/gerçek disk/insan algısı gerektiren kriterler görev dosyasında "Elle doğrulama" olarak listelenir.
- Doğrudan çalıştırılan test ikilisi (`./build/dev/tests/tst_x`) kendini `$TMPDIR/makara-<test>.*` altında izole eder ve
  çıkışta siler (`MAKARA_TEST_DIRECT=1`); dizini saklamak için `MAKARA_KEEP_TEST_DIRS=1`. CTest zaman aşımında önce SIGTERM gönderir.

## mpv notları
- Qt Quick OpenGL RHI ile çalışmak zorunda (`main.cpp`'de `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)`).
- Varsayılan `hwdec=auto-safe`; etkin değer `hwdec-current`. Seçenek listesi ADR-002'de.
- MpvQt ayrıca `~/.config/mpvqt/mpvqt.conf` dosyasını okur; bu dosya varsa davranış değişebilir (teşhiste kontrol et).
- Hibrit GPU: makine `prime-select on-demand`; varsayılan render Intel'de. NVIDIA için `tools/run-nvidia.sh`.

## Git
- Dal: `batch-NN`; commit mesajı `T-NNN: <başlık>` (İngilizce). Push yok.
- `build/`, `*.user`, `secrets.ini`, `.env*`, `tests/fixtures/generated/` git'e girmez.

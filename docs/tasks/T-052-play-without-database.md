# T-052: Profil açılamasa da komut satırındaki videoyu oynat (DB'siz oynatıcı)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 5 (son görev; T-023'ten sonra, mümkünse T-024/T-025'ten de sonra)
- **Story:** US-009, US-010, US-032 (komut satırıyla dosya açma); NFR-11, US-034
- **Bağımlılık:** T-023, T-047
- **Kaynak:** T-047 developer notu "Önerilen takip işi" ve T-047 review notu (T-023'e aktarıldı); Batch 3 G5 kararı 3
  (kullanıcı 2026-12-13: DB açılamazsa da `makara <video>` oynatsın)

## Hedef
Bugün (T-047) profil dizini oluşturulamaz ya da veritabanı açılamazsa `makara <video>` videoyu oynatmaz, yalnız başlangıç
hata penceresini gösterir. Gerekçe o gün kabuğun ve oynatıcının `AppContext`'e bağlı olması ve `PlayerController`'ın
olmamasıydı. T-022/T-023'ten sonra oynatıcı tek başına çalışabilir: komut satırıyla video verildiyse DB'siz bir "yalnız
oynatıcı" penceresi açılsın, video oynasın; kullanıcı profilin açılamadığını ve kalınan yerin kaydedilmeyeceğini görsün.

## Davranış (bağlayıcı)
| Durum | Davranış |
|---|---|
| Profil açılamadı, video **yok** | Değişmez: T-047 hata penceresi, çıkış 1 |
| Profil açılamadı, video **var** | Yalnız oynatıcı penceresi açılır, video oynar; T-047 penceresi gösterilmez. Pencere kapanınca (Geri, Esc, dosya sonu, pencere X'i) süreç **1** ile çıkar (profil hatası sürüyor; T-047 ile aynı kod) |
| Profil açılamadı, video var ama oynatılamıyor / yok | Oynatıcının US-010 hata ekranı ("Bu dosya oynatılamıyor" + yol + "Geri"); Geri pencereyi kapatır, çıkış 1 |
| Profil açılamadı, `--diag-run` | Değişmez: pencere yok, log satırı + çıkış 1 (gözetimsiz ölçüm aracı) |
| Profil açıldı | Değişmez (normal kabuk + oynatıcı) |

## Kabul kriterleri
- [x] `main.cpp`: `AppContext::createDefault()` başarısız + komut satırında dosya var + `--diag-run` yok → T-047 penceresi
      yerine yalnız oynatıcı penceresi açılır (`StandalonePlayerWindow` ya da benzeri). Videosuz ve `--diag-run` yolları
      değişmez (`tst_startup_error`'daki ilgili testler yeşil kalır; `executableShowsTheWindow(video file)` yeni davranışa
      göre güncellenir).
- [x] Yalnız oynatıcı modu `AppContext`, `Database`, `Router`, `Library`, `Folders`, `Scanner`, `Matcher` ve TMDB/anahtarlık
      kullanmaz: QML'de bu singleton'lara erişim yok (qmllint temiz, `AppContext::current() == nullptr` iken QML testi
      hatasız yüklenir). Anahtarlığa dokunulmaz (`makara.secrets` logu yok), ağ isteği yok.
- [x] `Player` singleton'ı (T-022 `PlayerController`) AppContext olmadan da elde edilir: kayıt struct'ının `create()`'i
      AppContext varsa onun nesnesini, yoksa `main.cpp`'nin kurduğu bağımsız örneği döndürür (`LanguageManager::current()`
      / `LaunchContext::current()` deseni, ADR-010). Uyku engelleme (`SleepInhibitor`) bu modda da çalışır.
- [x] Oynatıcı sayfası (`PlayerPage`) çıkışı kendisi yapmaz, bir çıkış isteği yayar (ör. `closeRequested()`); kabukta
      `Router.back()`, yalnız oynatıcı penceresinde pencereyi kapatma olarak bağlanır. Esc önceliği (T-023: önce menü/panel,
      sonra tam ekran, sonra çıkış) iki modda aynıdır (QML testi iki ev sahibiyle).
- [x] Kalınan yer, izlendi, iz/gecikme kaydı yapılmaz: `PlaybackSession` (T-026) bu modda kurulmaz. Başarısız açılışta DB
      dosyası bayt bayt değişmeden kalır (sha256 öncesi/sonrası, bozuk DB ve `user_version = 999` için) ve veri dizinine
      `ensureDataDirs()`'in zaten yaptıkları dışında dosya yazılmaz; arşive hiçbir şey yazılmaz (NFR-08).
- [x] Pencerenin üstünde, oynatıcı overlay'i görünürken görünen uyarı şeridi (`Banner`, `kind: "warning"`): "Profil açılamadı.
      Bu oynatmada kalınan yer kaydedilmeyecek." + "Detaylar" (`details`). "Detaylar" T-047'nin metinleriyle
      (`startupErrorText()`: sebep, yol etiketi, seçilebilir mono yol) bir `AppDialog` açar; dialog başlığı
      `profile_error_title`. Şerit overlay ile birlikte gizlenir (videoyu sürekli örtmez); açılışta overlay görünür olduğu
      için kullanıcı en az bir kez görür (QML testi: açılışta görünür, overlay gizlenince gizli).
- [x] DB'ye ya da profile bağlı oynatıcı özellikleri bu modda kullanılamaz ve bunu söyler, çökmeden: internetten altyazı
      (T-039) gizli; "Dosyadan altyazı yükle" (T-025) varsa yalnız bu oturum için orijinal dosyayı mpv'ye verir (kopya ve
      `external_subtitles` kaydı yok, arşive yazma yok). Bu görevden sonra yazılan oynatıcı özellikleri aynı bayrağa uyar
      (ör. `Player.persistent == false`; adı developer seçer, görev notlarına yazar).
- [x] Ses düzeyi (T-022, QSettings) yazılamazsa sessizce varsayılanla devam eder; yazılabiliyorsa bugünkü gibi saklanır.
- [x] Teknik log: T-047'deki `makara.db` critical satırı (`cannot open the profile in …`) bu modda da yazılır; ek olarak
      bir info satırı "playing without a profile" (gizli bilgi yok).
- [x] i18n: yeni metinler `qsTrId`/`qtTrId` ile, iki `.ts`'e bitmiş çeviri. Önerilen kimlikler (i18n.js'te karşılığı yok):
      `profile_error_title` "Profil açılamadı" / "Couldn’t open your profile";
      `standalone_no_profile_notice` "Profil açılamadı. Bu oynatmada kalınan yer kaydedilmeyecek." /
      "Couldn’t open your profile. Your position won’t be saved for this playback.".
      Var olanlar: `details`, `close`, `back`, `startup_error_profile_dir`, `startup_error_database_file`, `err_*`.
- [x] Erişilebilirlik: şerit ve "Detaylar" klavyeyle erişilebilir, `Accessible.name` dolu, dialog'da ilk odak "Kapat".
- [x] Testler: (1) entegrasyon, gerçek `makara` ikilisi offscreen + bozuk DB + `tools/make_fixtures.sh` videosu (ffmpeg
      yoksa `QSKIP`): yalnız oynatıcı penceresi açılır (T-047 penceresi yok), stderr'de `makara.db` satırı, `makara.secrets`
      yok, pencere kapatılınca çıkış 1, DB dosyası değişmemiş; (2) QML testi `FakePlayerEngine` ile: şerit, "Detaylar"
      dialog'u, Esc/Geri → kapanma isteği, AppContext yokken yükleme; (3) videosuz ve `--diag-run` yollarının değişmediği.

### Elle doğrulama
- [ ] Bozuk DB ile (`MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara ~/Videos/x.mkv`, T-047
      "Elle doğrulama" 1'deki hazırlık) video donanım hızlandırmalı oynar, uyarı şeridi okunur, "Detaylar" yolu gösterir,
      Esc ile çıkınca `echo $?` → 1.
- [ ] Aynı ortamda videosuz açılış hâlâ T-047 penceresini gösterir.

## Teknik notlar
- Kompozisyon: `src/app/` altında AppContext'siz küçük bir parça (ör. `StandalonePlayback`): `PlayerController` +
  `SleepInhibitor` + mevcut `LaunchContext`; `main.cpp` onu kurar, `QQmlApplicationEngine` ile
  `qml/StandalonePlayerWindow.qml`'i yükler (T-047'nin `showStartupErrorWindow` yüklemesine benzer: initial property ile
  `StartupErrorText`). `AppShell`/`Main.qml` yüklenmez. `PlayerController` sahipliği T-022'de AppContext'e konduysa bu
  görev onu AppContext'ten bağımsız kurulabilir hale getirir (kurucu AppContext'e bağlı olmamalı).
- `WindowGeometry` AppContext'siz motor başına örnek döndürür (bugünkü kayıt); pencere boyutu geri yüklenebilir, gerekmez.
- `--diag-run` bu modda bilerek değişmez (T-047 kararı); istenirse ayrı iş.
- Dil: `LanguageManager` zaten AppContext'ten önce kurulu (T-047); `--lang` geçerli.
- Tasarım: özel prototip yok; oynatıcı `s06-player.html`, şerit `Banner` (S-10, uyarı tonu), dialog `AppDialog` (S-10).
  Yeni renk/ölçü eklenmez (Theme).

## Muhtemel dosyalar
src/app/main.cpp, src/app/StandalonePlayback.{h,cpp} (yeni), src/app/StartupError.{h,cpp}, qml/StandalonePlayerWindow.qml
(yeni), qml/player/PlayerPage.qml, qml/registration/PlayerRegistration.h, qml/CMakeLists.txt, src/CMakeLists.txt,
i18n/makara_tr.ts, i18n/makara_en.ts, tests/integration/tst_startup_error.cpp, tests/qml/tst_StandalonePlayer.qml

---
## Developer notları
- `src/app/StandalonePlayer` + `qml/StandalonePlayerWindow.qml`. `PlayerController::current()` eklendi; `Player` singleton'ı sırasıyla
  AppContext'inkini, `main.cpp`'nin kurduğunu, yoksa motor başına bir tane döndürür.
- Bayrağın adı `Player.persistent`: sonraki oynatıcı özellikleri (T-026, T-039) DB'ye dokunmadan önce buna bakar.
- Şerit `PlayerPage.notice`/`noticeAction` ile overlay'in parçası; hata dialogunun içeriği `ProfileErrorDetails.qml`'e çıkarıldı,
  T-047 penceresi de onu kullanır.
- Wayland oturumunda gerçek ikiliyle denendi: bozuk DB + `short_5s.mp4` → görüntüyle oynadı, dosya sonunda kapandı, çıkış 1, DB aynı.
- Testler: `tst_startup_error` (gerçek ikili ve pencere), `tst_StandalonePlayer.qml`.

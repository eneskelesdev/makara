# T-047: Başlangıç hata penceresi (profil / veritabanı açılamazsa)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** NFR-11 (erişilebilirlik), US-034 (TR/EN metin); kaynak: T-009 review "kullanıcının dikkatine"
- **Bağımlılık:** T-009, T-010
- **Kaynak:** Batch 2 raporu, karar 1 (kullanıcı 2026-12-09'da "hata penceresi eklenmeli" dedi; orkestratör tarafından eklendi)

## Hedef
Bugün profil dizini oluşturulamaz ya da veritabanı açılamazsa (bozuk dosya, şema daha yeni, izin yok, disk dolu)
`main.cpp` yalnızca stderr'e yazıp kod 1 ile çıkıyor; masaüstünden açan kullanıcı hiçbir şey görmüyor. Bunun yerine
anlaşılır bir hata penceresi gösterilsin.

## Kabul kriterleri
- [ ] `AppContext::createDefault()` başarısız olursa uygulama çıkmadan önce bir hata penceresi gösterir: kısa başlık,
      sebebin kullanıcı dilinde açıklaması (hata türüne göre: profil dizini oluşturulamadı / veritabanı bozuk ya da
      okunamıyor / veritabanı bu sürümden daha yeni), etkilenen dosya yolu (mono yazı, seçilebilir) ve "Kapat" düğmesi.
- [ ] Hata türünden kullanıcı metnine eşleme C++'ta (ADR-010'daki `errorMessageId(ErrorCode)`; T-006'da eksik kalmıştı),
      birim testli. QML yalnızca gösterir.
- [ ] Pencere kütüphane veritabanına ve `AppContext`'e bağımlı değildir (DB yokken de açılır); dil `LanguageManager`
      tercihinden ya da sistem dilinden gelir. Tüm metinler `qsTrId`/`qtTrId`, iki `.ts`'te bitmiş çeviri.
- [ ] `makara <video>` ile açıldığında DB açılamasa bile video oynatılabilir (oynatıcı DB'siz çalışır; ilerleme
      kaydı yapılmaz) ya da — bu mümkün değilse — hata penceresi gösterilir ve sebebi görev notlarına yazılır.
      Seçilen davranış testli.
- [ ] stderr'e yazılan teknik log satırı korunur (`makara.db` kategorisi); gizli bilgi yok.
- [ ] Erişilebilirlik: pencere açıldığında odak "Kapat"tadır, Esc/Enter kapatır, `Accessible.name` dolu; 1024×640
      asgari boyut kuralına uymasına gerek yok ama uzun yol elide + tooltip ya da sarılır.
- [ ] Testler: bozuk DB dosyası, oluşturulamayan veri dizini ve `DatabaseSchemaTooNew` için entegrasyon/QML testleri
      (pencere gösterilir, doğru metin, Kapat çıkış kodu 1 ile kapatır). Arşive hiçbir şey yazılmaz (NFR-08).

## Teknik notlar
- Tasarım: prototipte özel ekran yok; `AppDialog` görünümü (S-10) ve Theme token'ları kullanılır, yeni renk eklenmez.
- `main.cpp`'deki mevcut "stderr + exit 1" yolu (T-009) bu pencereye bağlanır.
- QA notu (T-009): bozuk DB ve oluşturulamayan veri dizini durumları zaten elle denenmişti; testler bunları otomatikleştirsin.

## Muhtemel dosyalar
src/app/main.cpp, src/app/AppContext.*, src/core/Error.h (veya yeni ErrorMessages), qml/StartupErrorWindow.qml (yeni),
qml/CMakeLists.txt, i18n/makara_tr.ts, i18n/makara_en.ts, tests/integration/tst_startup_error*.cpp, tests/qml/

---
## Developer notları
**Ne yapıldı**
- `errorMessageId(ErrorCode)` (ADR-010) eklendi: `src/core/ErrorMessages.{h,cpp}` (yalnız Qt Core, `QT_TRID_NOOP` + `//%`).
  Her `ErrorCode` bir kullanıcı cümlesine eşlenir; başlangıç türleri ayrı metinler: `IoError` → `err_io`,
  `DatabaseOpenFailed` → `err_db_open` ("Veritabanı bozuk ya da okunamıyor."), `DatabaseSchemaTooNew` → `err_db_too_new`,
  `DatabaseMigrationFailed` → `err_db_migration`; ağ kodları da (ileride toast'lar kullanabilir) eşlendi.
- `src/app/StartupError.{h,cpp}` (makara_app): `startupErrorText(Error)` pencere metinlerini C++'ta kurar (başlık, sebep =
  `qtTrId(errorMessageId(code))`, yol etiketi "Profil klasörü"/"Veritabanı dosyası", yol: `IoError`'da oluşturulamayan ilk veri
  dizini, diğerlerinde `AppPaths::databaseFile()`); `logStartupError()` stderr'e `makara.db` kategorisinde critical satır yazar
  (`makara.db: cannot open the profile in <dataDir>: <Code> (<detail>)`; eski fprintf satırının içeriği korunur, gizli bilgi yok);
  `showStartupErrorWindow(engine, text)` QML penceresini initial property'lerle yükler; `runStartupErrorWindow(Error)` =
  log + pencere + event loop, her zaman `kStartupErrorExitCode` (1) döner.
- `qml/StartupErrorWindow.qml` (yeni, Makara modülü): kendi `Window`'u içinde `AppDialog` (S-10 görünümü, `tone: "error"`,
  `circle-x` ikonu, `alert: true`, scrim/dim yok, yalnız "Kapat" = `qsTrId("close")`). AppContext singleton'ı kullanmaz;
  yalnızca `Theme` ve bileşenler. Yol `TextEdit` (readOnly, selectByMouse, mono `Theme.fontFamilyMono`, `WrapAnywhere`
  ile sarılır, Tab zincirinde değil). Odak açılışta "Kapat"ta; Esc (AppDialog CloseOnEscape), Enter/Return/keypad Enter
  (ControlBase), tık ve pencerenin X'i kapatır → `quitOnLastWindowClosed` → `main` 1 döner. Yeni renk/ölçü yok.
- `main.cpp`: `createDefault()` hatasında `runStartupErrorWindow()`. Dil: LanguageManager AppContext'ten önce kurulu
  olduğundan metinler tercih edilen/sistem dilinde (`--lang` da geçerli).
- i18n: 16 yeni ID (`startup_error_title`, `startup_error_profile_dir`, `startup_error_database_file`, `err_unknown`,
  `err_not_found`, `err_io`, `err_db_open`, `err_db_migration`, `err_db_too_new`, `err_db_query`, `err_offline`,
  `err_timeout`, `err_unauthorized`, `err_rate_limited`, `err_server`, `err_parse`) iki `.ts`'e bitmiş çeviri olarak
  eklendi (i18n.js'te karşılıkları yoktu; "Kapat" için mevcut `close` kullanıldı). `update_translations` sonrası `.ts` değişmiyor.

**Karar: `makara <video>` + DB açılamıyor → hata penceresi gösterilir (oynatılmaz).** Gerekçe: kabuk (Main.qml/AppShell)
ve oynatıcı sayfası `Router`/`Library`/`Folders`/`WindowGeometry` singleton'larını AppContext'ten alır; AppContext'siz
yüklendiğinde Router.back() ana sayfaya, oradan `Library == null` olan sayfalara düşer. DB'siz bir "yalnız oynatıcı" modu ayrı
bir pencere/akış gerektirir ve asıl oynatıcı (`PlayerController`/`PlaybackSession`, T-022) henüz yok; ilerleme kaydı da
zaten yapılamaz. Bu davranış `executableShowsTheWindow(video file)` ile testli. T-022 sonrası "DB'siz oynatma" istenirse
takip işi olarak eklenebilir (aşağıda).
**Ek karar: `--diag-run` + DB açılamıyor →** pencere gösterilmez, yalnızca log satırı + çıkış 1 (gözetimsiz ölçüm aracı
pencerede takılmasın; `tst_diag_run_gpu` vb.). Testli: `executableDiagRunExitsWithoutWindow`.

**Değişen / eklenen dosyalar**
- Yeni: `src/core/ErrorMessages.{h,cpp}`, `src/app/StartupError.{h,cpp}`, `qml/StartupErrorWindow.qml`,
  `tests/unit/tst_error_messages.cpp`, `tests/integration/tst_startup_error.cpp`
- Değişen: `src/app/main.cpp`, `src/core/Error.h` (yorum), `src/CMakeLists.txt`, `qml/CMakeLists.txt`,
  `tests/CMakeLists.txt`, `i18n/makara_tr.ts`, `i18n/makara_en.ts`
- Bağımlılık eklenmedi.

**Testler**
- `tst_error_messages` (unit): her kodun ID'si (tablo), üç başlangıç türünün farklı metni, her ID'nin iki `.ts`'te bitmiş
  çevirisi var.
- `tst_startup_error` (integration): bozuk DB dosyası / oluşturulamayan veri dizini (yolun bir parçası düz dosya) /
  `user_version = 999` → doğru `ErrorCode`, TR ve EN başlık/sebep/etiket/yol; pencere bu metinleri gösterir, "Kapat" TR/EN;
  başarısız açılış DB dosyasını değiştirmez; pencere AppContext olmadan açılır; odak "Kapat"ta, Tab'da orada kalır;
  `Accessible.name` (diyalog = başlık, buton = "Close", yol = etiket); uzun yol sarılır; Esc/Enter/keypad Enter/tık kapatır;
  `runStartupErrorWindow` "Kapat" tıklanınca 1 döner ve `makara.db` critical satırı yazılır; gerçek `makara` ikilisi
  (offscreen) videosuz ve videolu açılışta pencereyi gösterip bekler, stderr'de `makara.db: cannot open the profile in …:
  DatabaseOpenFailed` var, `makara.player`/`makara.secrets` yok (anahtarlığa dokunulmaz); `--diag-run` pencere açmadan 1 ile çıkar.
  Tüm profiller geçici (`TempDataDir`, `MAKARA_DATA_DIR`/`MAKARA_CONFIG_DIR`); kütüphane klasörü yok, arşive yazma söz konusu değil.
- Not: offscreen/software render'da `AppIcon` (MultiEffect) çizilmez; ikonun görünümü elle doğrulamada kontrol edilmeli.

**Elle doğrulama** (gerçek oturumda, gerçek profile dokunmadan)
1. Bozuk DB: `rm -rf /tmp/mk && mkdir -p /tmp/mk/data /tmp/mk/conf && head -c 4096 /dev/urandom > /tmp/mk/data/library.sqlite`
   sonra `MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara; echo $?` → "Makara açılamadı /
   Veritabanı bozuk ya da okunamıyor." + yol, kırmızı daire içinde x ikonu, odak halkası "Kapat"ta; Enter → pencere kapanır,
   çıkış kodu 1; terminalde `makara.db: cannot open the profile in /tmp/mk/data: DatabaseOpenFailed (...)`.
2. Aynı komut `--lang=en` ile → İngilizce metinler; Esc ile kapat → 1.
3. Videolu: aynı ortamla `./build/dev/makara ~/Videos/herhangi.mkv` → oynatıcı değil aynı hata penceresi açılır.
4. Veri dizini oluşturulamıyor: `rm -rf /tmp/mk && mkdir -p /tmp/mk && touch /tmp/mk/blocker` sonra
   `MAKARA_DATA_DIR=/tmp/mk/blocker/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara` → "Bir klasör ya da dosya
   oluşturulamadı…", etiket "Profil klasörü", yol `/tmp/mk/blocker/data`.
5. Şema daha yeni: `rm -rf /tmp/mk && mkdir -p /tmp/mk/data /tmp/mk/conf && python3 -c "import sqlite3; c=sqlite3.connect('/tmp/mk/data/library.sqlite'); c.execute('PRAGMA user_version=999'); c.commit()"`
   (rollback-journal kipinde bir DB), `sha256sum /tmp/mk/data/library.sqlite` not al, sonra 1'deki komut → "Veritabanı
   Makara’nın daha yeni bir sürümüyle oluşturulmuş. Açmak için Makara’yı güncelle."; kapattıktan sonra `sha256sum` aynı,
   `ls -a /tmp/mk/data` yalnızca `library.sqlite` (+ `images/`, `subtitles/`) gösterir (düzeltme turu 1'den beri; sürüm
   kontrolü WAL'dan önce). Yalnızca "şema daha yeni" ve bozuk dosya için geçerli: migration hatasında dosya değişmiş olabilir.
6. Yol metni fareyle seçilip Ctrl+C ile kopyalanabiliyor; Orca açıksa pencere uyarı olarak "Makara açılamadı" okunuyor.

**Önerilen takip işi**
- T-022 (PlayerController) sonrası: DB açılamadığında `makara <video>` için DB'siz "yalnız oynatıcı" modu (ilerleme kaydı
  yok) istenirse ayrı görev; bugün pencere gösteriliyor.
- `FolderService::errorMessageId(AddError)` gibi servis-özel eşlemeler ileride `errorMessageId(ErrorCode)` ile
  birleştirilebilir (kapsam dışı bırakıldı).
- docs/04-architecture.md "Başlangıç sırası" adım 4 ve ADR-010 "henüz yazılmadı" notu güncellenmeli (doküman işi, orkestratör).

### Düzeltme turu 1
- **[major] `src/data/Database.{h,cpp}`:** `configure()` ikiye bölündü; `open()` sırası artık: `enableForeignKeys()` →
  `checkSchemaVersion(migrationsDir)` (`PRAGMA user_version` okunur, `latestVersion()` ile karşılaştırılır: daha yeni →
  `DatabaseSchemaTooNew`, okunamıyor/dosya DB değil → `DatabaseOpenFailed`, migration listesi hatalı → `DatabaseMigrationFailed`;
  bugünkü kodlar korundu) → `configureJournal()` (WAL + synchronous) → `migrate()`. WAL'dan önce dosyaya hiçbir şey yazılmaz;
  daha yeni şemalı rollback-journal DB başarısız açılışta bayt bayt aynı kalır, profile `-wal`/`-shm`/`-journal` eklenmez.
  `migrate()` kendi sürüm kontrolünü (çift kontrol, zararsız) koruyor. Yeni log satırı: `makara.db: database version check failed`.
- **Testler:** `tst_startup_error_qa::newerRollbackJournalDatabaseIsNotModified` içindeki `QEXPECT_FAIL` kaldırıldı ve
  profil dizini girdilerinin değişmediği kontrolü eklendi; `tst_startup_error::newerRollbackJournalDatabaseStaysByteIdentical`
  (journal_mode=delete DB, `user_version=999` → hash ve dizin listesi aynı) eklendi.
- **[minor] `err_db_migration`:** "The file was left unchanged / Dosya değiştirilmedi" yerine "Your library data was not
  deleted. / Kütüphane verilerin silinmedi." (`//%` + iki `.ts`, ID aynı). Elle doğrulama 5 yalnız doğru olan durumu iddia
  edecek şekilde güncellendi.
- Önerilen takip işi (isteğe bağlı, review): tüm bekleyen migration'ları tek transaction'da uygulamak.

## QA sonucu
**Sonuç:** PASS (1 engelleyici olmayan veri güvenliği hatası + 1 metin notu, aşağıda)
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev -j1` → 97/97 · `tools/lint.sh` → temiz
(`./build/dev/tests/tst_startup_error_qa` → 12/12, 1 XFAIL hata belgesi)

| Kriter | Sonuç | Test |
|---|---|---|
| Hata penceresi: başlık, türe göre sebep, yol (mono, seçilebilir), "Kapat" | Uygun | `tst_startup_error::profileErrorGivesTheRightText` (3 tür × TR/EN); QA: `unreadableDatabaseFile`, `databasePathIsADirectory`, `truncatedDatabaseIsLeftAlone`, `uncreatableSubDirectoryIsNamed` (yol = `images/`) |
| `errorMessageId(ErrorCode)` C++'ta, birim testli; QML yalnız gösterir | Uygun | `tst_error_messages`; QML'de iş kuralı yok (elle inceleme) |
| AppContext/DB'den bağımsız; dil tercihten ya da sistemden; `.ts` bitmiş | Uygun | `windowNeedsNoAppContext`; QA `savedPreferenceSelectsTheLanguage` (kayıtlı en/sistem tr, kayıtlı tr/sistem en, system tr, system de→en), `executableUsesSavedPreferenceAndLeaksNoSecret` (LANG=tr + `ui/language=en` → "interface language en (setting: en)"); 16 ID iki `.ts`'te bitmiş; handler içi literal yok |
| `makara <video>` + DB açılamıyor → pencere (gerekçe notlarda) | Uygun (izin verilen ikinci seçenek; gerekçe makul, testli) | `executableShowsTheWindow(video file)` |
| `--diag-run` + DB açılamıyor → pencere yok, log + çıkış 1 | Uygun (ek karar, testli) | `executableDiagRunExitsWithoutWindow`; elle: rollback-journal yeni DB ile de exit=1 |
| stderr `makara.db` satırı korunur, gizli bilgi yok | Uygun | `runReturnsExitCodeOneAfterClose`; QA: `MAKARA_TMDB_API_KEY=test-key-0000` ile stderr'de anahtar yok, `secrets.ini` oluşmuyor |
| Erişilebilirlik: odak Kapat'ta, Esc/Enter kapatır, `Accessible.name`, uzun yol sarılır | Uygun | `focusStartsOnCloseAndIsAccessible`, `keysAndButtonCloseTheWindow` (Esc/Return/Enter/tık), `accessibleNamesAreFilled`, `longPathWraps` |
| Testler: 3 durum, Kapat → çıkış 1; arşive yazma yok (NFR-08) | Uygun | yukarıdakiler; kütüphane klasörü yok, profil dışı yazma yok. Theme dışı değer yok (elle inceleme) |

**Bulunan hatalar:**
1. **Veri güvenliği (engelleyici değil, T-009'dan kalma; `src/data/Database.cpp:258`):** `Database::configure()` `PRAGMA journal_mode = WAL`'ı
   `migrate()` `user_version`'a bakmadan önce çalıştırıyor. Rollback-journal kipindeki (ör. sqlite3/python ile yazılmış ya da
   başka araçla kopyalanmış) "şema daha yeni" bir DB, başarısız açılışta değiştiriliyor: başlık baytları 18-19 `01 01` → `02 02`,
   SHA-256 değişiyor. İçerik ve `user_version` korunuyor (migration yok). Geliştiricinin testi DB'yi `Database::open` ile
   (zaten WAL) ürettiği için bunu görmüyor; elle doğrulama 5 yalnız `user_version`'a bakıyor.
   Yeniden üretme: geliştirici notlarındaki elle doğrulama 5'teki python komutu → `xxd -s 18 -l 2 library.sqlite` = `0101`
   → `MAKARA_DATA_DIR=… MAKARA_CONFIG_DIR=… ./build/dev/makara --diag-run=5 /x.mkv` (exit 1) → `0202`, hash farklı.
   Beklenen: başarısız açılış dosyanın baytlarına dokunmaz. Test: `tst_startup_error_qa::newerRollbackJournalDatabaseIsNotModified`
   (`QEXPECT_FAIL`; düzeltilince XPASS verip uyaracak, o zaman `QEXPECT_FAIL` kaldırılmalı). Öneri: sürüm kontrolünü WAL'dan
   önce yapmak ya da önce salt-okunur açıp kontrol etmek (takip işi).
2. **Metin notu (`src/core/ErrorMessages.cpp`, `err_db_migration`):** "The file was left unchanged / Dosya değiştirilmedi"
   her durumda doğru değil: her migration ayrı transaction'da commit edildiği için (`Database.cpp:309`) N. betik başarısız
   olursa önceki betikler uygulanmış kalır; WAL dönüşümü de yapılmış olur. Metin yumuşatılmalı ya da davranış garanti edilmeli.

Not: bozuk sayfalı (ortası rastgele) ama başlığı sağlam bir DB SQLite tarafından açılabiliyor ve uygulama normal başlıyor;
bu SQLite davranışı, T-047 kapsamı dışında.

## Review sonucu
**Sonuç:** CHANGES_REQUESTED (1 major, 1 minor; ikisi de küçük, aynı turda düzeltilmeli)
**Bulgular:**
- [major] src/data/Database.cpp:123-127 + :258 (T-009'dan kalma, QA bulgusu 1): `open()` önce `configure()` (içinde
  `PRAGMA journal_mode = WAL`), sonra `migrate()` (`user_version` kontrolü) çağırıyor; rollback-journal kipindeki "şema daha
  yeni" bir DB başarısız açılışta değiştiriliyor (başlık bayt 18-19 `01 01` → `02 02`). Bu görev tam da başarısız DB açılışı
  hakkında ve kendi Developer notları/elle doğrulama 5 "dosya değişmeden kalır" diyor; geliştirici testi (tst_startup_error:145/336)
  DB'yi zaten WAL olan `Database::open` ile ürettiği için bunu göremiyor. Daha yeni bir Makara'nın DB'sini (yedekten/başka
  araçla kopyalanmış) eski sürümün kurcalaması tam olarak kaçınılması gereken şey.
  → Sürüm kontrolünü WAL'dan önceye al: `configure()`'u ikiye böl (foreign_keys | journal_mode+synchronous) ve `open()`'da
  sıra: foreign_keys → `PRAGMA user_version` oku + `latestVersion(migrationsDir)` ile karşılaştır (>latest → `DatabaseSchemaTooNew`,
  okuma hatası → `DatabaseOpenFailed`, bugünkü kodlar korunur) → WAL/synchronous → migrate. Okuma pragma'ları dosyaya yazmaz.
  Salt-okunur ön açılış gereksiz (ikinci bağlantı + daha fazla kod). Değişiklik ~20 satır; `tst_database*` ve
  `tst_startup_error_qa::newerRollbackJournalDatabaseIsNotModified`'deki `QEXPECT_FAIL` kaldırılır (XPASS uyarısı verir).
- [minor] src/core/ErrorMessages.cpp:31 + iki `.ts` (`err_db_migration`, QA bulgusu 2): "The file was left unchanged / Dosya
  değiştirilmedi" garanti edilmiyor: her migration ayrı commit (Database.cpp:309-323) ve WAL dönüşümü migrate'ten önce yapılıyor,
  yukarıdaki düzeltmeden sonra da öyle kalacak. → Metni yumuşat: ikinci cümleyi kaldır ya da "Kütüphane verilerin silinmedi."
  gibi doğru kalan bir cümleyle değiştir (`//%`, iki `.ts`; ID aynı kalabilir). Tüm migration'ları tek transaction'a almak
  mümkün (migration'larda PRAGMA yok) ama WAL dönüşümü yüzünden "dosya değişmedi" yine doğru olmaz; o yüzden metin düzeltmesi
  yeterli, tek-transaction iyileştirmesi isteğe bağlı takip.
- [nit] src/app/StartupError.cpp:121-129 `missingDataDir()`: `IoError` başka bir kaynaktan gelirse (ör. ileride AppContext'in
  başka bir adımı) etiket "Profil klasörü"/`dataDir()` olur; bugün tek IoError kaynağı `ensureDataDirs`/`Database::open` mkpath
  olduğundan doğru. Düzeltme gerekmez.
- [nit] qml/StartupErrorWindow.qml:209-210 `app_name` için `//% "Makara"` yorumu mevcut ID'yi tekrar ediyor; zararsız.

Diğer kontroller (sorun yok): ErrorMessages yalnız Qt Core (`QT_TRID_NOOP`), switch tüm `ErrorCode`'ları kapsıyor
(`-Wswitch` ile yeni kodlar derlemede yakalanır); QML yalnız initial property gösteriyor, AppContext singleton'ı yok; renk/ölçü
yalnız Theme; odak "Kapat"ta, Esc/Enter/X kapatır, `Accessible.name` dolu, yol `WrapAnywhere` + seçilebilir; log `makara.db`
critical, eski fprintf içeriği korunmuş, gizli bilgi yok; handler içi literal yok; 16 ID iki `.ts`'te bitmiş. İki davranış kararı
(video + DB yok → pencere; `--diag-run` → pencere yok, çıkış 1) gerekçeli, kabul kriterinin izin verdiği seçenek ve testli; onaylıyorum.
QA'nın `tools/format.sh` çalıştırması beklenmeyen dosya değiştirmemiş (`git status` yalnızca görev dosyalarını gösteriyor).
Review sırasında: `cmake --build --preset dev` temiz, `ctest -R "startup_error|error_messages"` 3/3, `tst_startup_error` 20/20.

**Düzeltme listesi:**
1. `Database::open`: `user_version` kontrolünü `journal_mode = WAL`'dan önceye al; `QEXPECT_FAIL`'i kaldır; geliştirici testine
   rollback-journal + `user_version=999` vakasını (hash karşılaştırması) eklemek yeterli (QA testi zaten var).
2. `err_db_migration` metnini doğru olacak şekilde yumuşat (EN `//%`, `makara_en.ts`, `makara_tr.ts`).

**Kullanıcının dikkatine:**
- `makara <video>` DB açılamazsa oynatmıyor, hata penceresi gösteriyor (kabul kriterinin ikinci seçeneği; DB'siz oynatıcı modu yok).
- `--diag-run` DB açılamazsa pencere açmadan çıkış 1.
- Düzeltme 1, T-009'dan kalan bir veri güvenliği açığını kapatıyor (daha yeni şemalı DB'nin başlığı değişiyordu); `Database.cpp`
  bu görevin "Muhtemel dosyalar" listesinde yok ama kapsamla doğrudan ilgili.
- Yeni bağımlılık yok.

**Sonraki görevler için notlar:**
- T-022 (PlayerController/PlaybackSession) sonrası: DB açılamadığında `makara <video>` için DB'siz "yalnız oynatıcı" modu
  (ilerleme kaydı yok) istenirse yeni görev.
- Doküman (orkestratör): docs/04-architecture.md "Başlangıç sırası" adım 4'ü (hata → pencere, `--diag-run` istisnası, sürüm
  kontrolü WAL'dan önce) ve ADR-010'daki "`errorMessageId` henüz yazılmadı" notunu güncelle.
- İsteğe bağlı: tüm bekleyen migration'ları tek transaction'da uygulamak; `FolderService::errorMessageId(AddError)` gibi
  servis-özel eşlemeleri `errorMessageId(ErrorCode)` ile birleştirmek.

### Yeniden inceleme (tur 1 sonrası)
**Sonuç:** APPROVE
- Düzeltme 1 tamam: `Database::open` (src/data/Database.cpp:124-139) sırası `enableForeignKeys` → `checkSchemaVersion` →
  `configureJournal` → `migrate`. Hata kodları korunmuş (TooNew / OpenFailed; migrations dizini okunamazsa MigrationFailed, eskisiyle aynı).
  Doğrulandı: düzeltme geri alınınca (Database.{h,cpp} HEAD'e döndürülüp derlendi) `tst_startup_error::newerRollbackJournalDatabaseStaysByteIdentical`
  ve `tst_startup_error_qa::newerRollbackJournalDatabaseIsNotModified` FAIL veriyor; düzeltme geri konunca (sha256 ile aynı içerik, touch + yeniden derleme) geçiyor.
  Elle: rastgele baytlı dosya → `checkSchemaVersion`'da "file is not a database" → `DatabaseOpenFailed`, çıkış 1, dosya hash'i aynı, yan dosya oluşmuyor;
  boş profil → `journal_mode=wal`, `user_version=2` (migration'lar uygulanıyor).
- Düzeltme 2 tamam: `err_db_migration` ikinci cümlesi "Your library data was not deleted." / "Kütüphane verilerin silinmedi." (`//%` + iki `.ts`).
- [nit] Database.cpp:332-341 `migrate()` içindeki TooNew kontrolü artık `checkSchemaVersion` ile tekrar ediyor (ve `listMigrations` iki kez çağrılıyor);
  savunma amaçlı zararsız, düzeltme gerekmez.
- Komutlar: `cmake --build --preset dev` temiz, `ctest --preset dev` 97/97, `tools/lint.sh` temiz.

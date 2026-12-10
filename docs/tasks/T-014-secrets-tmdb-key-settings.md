# T-014: SecretStore + TMDB anahtarı ayarı + ortam değişkeni + uyarı şeridi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-001, NFR-07
- **Bağımlılık:** T-010, T-013

## Hedef
TMDB API anahtarını güvenli saklayan `SecretStore` katmanını (QtKeychain, 0600 dosya yedeği) ve Ayarlar > TMDB
ekranını yaz: "Kaydet ve test et", ortam değişkeni desteği, anahtar yokken ana sayfa uyarı şeridi.

## Kabul kriterleri
- [ ] `SecretStore` arayüzü + `KeychainSecretStore` (QtKeychain, servis `makara`, anahtar `tmdb/api_key`), `FileSecretStore` (`<config>/secrets.ini`, oluştururken ve her okumada `0600`; daha geniş izin bulunursa düzeltip uyarı loglar), `FallbackSecretStore` (keychain hata verirse dosyaya düşer), `InMemorySecretStore` (test). Dosya izin testi ve fallback testi geçer.
- [ ] Ayarlar > TMDB: anahtar alanı (maskeli gösterim), "Kaydet ve test et"; geçerli anahtarla ≤10 sn içinde "Doğrulandı" mesajı ve anahtar kalıcı (uygulama yeniden başlatılınca hâlâ tanımlı) — sahte sunucu ile QML+entegrasyon testi.
- [ ] Geçersiz anahtarda "Anahtar geçersiz" hatası, anahtar kaydedilmez (önceki değer korunur).
- [ ] Ağ yokken (sahte sunucu kapalı/ulaşılamaz) anahtar kaydedilir ve "Doğrulanamadı, ağ yok" uyarısı gösterilir.
- [ ] Ayarlarda anahtar yok ve `MAKARA_TMDB_API_KEY` dolu → o anahtar kullanılır, Ayarlar'da "Ortam değişkeninden okunuyor" ibaresi görünür; ikisi de doluysa ayardaki kullanılır (birim test: `TmdbKeyProvider` öncelik kuralı).
- [ ] Anahtar hiçbir kaynakta yokken ana sayfada "TMDB anahtarı yok" uyarı şeridi (`banner_nokey`) ve "Ayarlara git" butonu görünür (Ayarlar > TMDB'yi açar); uygulama çalışmaya devam eder.
- [ ] Anahtar yeni doğrulandığında `TmdbKeyProvider.keyBecameValid()` sinyali yayılır (T-015 bekleyen eşleştirmeleri buna bağlar).
- [ ] Hiçbir log satırında, hata mesajında veya QML'e açılan özellikte tam anahtar yoktur; QML yalnızca `maskedKey` (`••••abcd`) görür (LogCapture testi).
- [ ] Keychain kullanılamıyorsa Ayarlar'da "Anahtar zinciri kullanılamıyor; bilgiler yalnızca sizin okuyabileceğiniz bir dosyada saklanıyor" bilgisi gösterilir.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] GNOME'da anahtarı kaydet; `seahorse` (Parolalar ve Anahtarlar) içinde `makara` girdisi görünür; `~/.config/makara/` altında düz metin anahtar yoktur.

## Teknik notlar
- ADR-007. `find_package(Qt6Keychain REQUIRED)` (paket `qtkeychain-qt6-dev`), hedef `Qt6Keychain::Qt6Keychain`. QtKeychain işleri async (`QKeychain::ReadPasswordJob`).
- Açılışta anahtar okuma async; `AppContext` anahtar hazır olana kadar eşleştirmeyi başlatmaz.
- Tasarım: `s08-settings.html` (TMDB bölümü durumları), `s02-home.html#nokey`.
- Keychain'i testte kullanma (D-Bus oturumu yok); testler `InMemorySecretStore`/`FileSecretStore` ile.

## Muhtemel dosyalar
- `src/platform/SecretStore.h`
- `src/platform/KeychainSecretStore.{h,cpp}`
- `src/platform/FileSecretStore.{h,cpp}`
- `src/platform/FallbackSecretStore.{h,cpp}`
- `src/library/TmdbKeyProvider.{h,cpp}`
- `src/ui/TmdbSettingsViewModel.{h,cpp}`
- `qml/pages/settings/TmdbSection.qml`
- `tests/support/InMemorySecretStore.{h,cpp}`
- `tests/unit/tst_tmdb_key_provider.cpp`
- `tests/integration/tst_secret_store.cpp`
- `tests/qml/tst_TmdbSection.qml`

---
## Developer notları
**Ne yapıldı**
- `SecretStore` (src/platform): async, callback tabanlı arayüz (`read/write/remove(key, callback)`; sonuç
  `std::expected<std::optional<QString>, Error>` / `std::expected<void, Error>`), callback her zaman çağrıdan sonra (kuyruktan)
  gelir, depo yok edilirse düşer. `storage()` (Keychain/File/Memory) + `storageChanged()`. Anahtar adı `SecretStore::kTmdbApiKey`
  = `tmdb/api_key`.
  - `KeychainSecretStore`: QtKeychain, servis `makara`, QtKeychain'in kendi düz metin yedeği kapalı; `EntryNotFound` → değer yok,
    diğer hatalar `IoError` (detayda anahtar adı, değer asla).
  - `FileSecretStore`: `AppPaths::secretsFile()` = `<config>/secrets.ini` (QSettings INI). Dosya `QFile::open(NewOnly, 0600)` ile
    oluşturulur (hiçbir an geniş izinli değil), QSettings'in QSaveFile'ı mevcut modu korur; her okuma/yazmada mod kontrol edilir,
    genişse 0600'e daraltılıp `makara.secrets` uyarısı loglanır ("had mode 0644; narrowed to 0600"); daraltılamıyorsa yazmaz.
    Okuma dosya oluşturmaz.
  - `FallbackSecretStore`: önce keychain; ilk keychain hatasında oturum boyunca dosyaya geçer (uyarı + `storageChanged`). Keychain
    çalışırken boş okuma dosyaya da bakar (keychain yokken kaydedilmiş anahtar) ve başarılı keychain yazımı dosyadaki kopyayı siler
    (düz metin kopya kalmaz).
- `TmdbKeyProvider` (src/library): öncelik kuralı `resolve(stored, env)` (ayar > `MAKARA_TMDB_API_KEY` > yok, trim'li),
  `load()` (async; `isLoaded()`/`loadedChanged`), `saveAndTest(key)` → `QFuture<SaveOutcome>` (Verified / Invalid /
  SavedUnverified / StoreFailed). Aday anahtar, kullanılan anahtarı değiştirmeden doğrulanır (yeni `TmdbClient::validateKey(key)`
  aşırı yüklemesi); Invalid'da hiçbir şey yazılmaz, önceki anahtar kalır; ağ yoksa yazılır. Yazılan anahtar `TmdbClient::setApiKey()`
  ile kullanıma girer; Verified'da `keyBecameValid()` yayılır. `maskKey()` = `••••` + son 4. Loglarda yalnız `redactSecret` (…abcd).
- `TmdbSettingsViewModel` (src/ui) → QML singleton `TmdbSettings` (`qml/registration/UiRegistration.h`, QML_FOREIGN deseni):
  `loaded`, `hasKey`, `keySource` (none/settings/env), `maskedKey` (yalnız ayardaki anahtarın maskesi; ortam anahtarı hiç
  gösterilmez), `environmentVariable`, `keychainAvailable`, `state` (idle/testing/verified/invalid/offline/failed), `busy`,
  `saveAndTest(key)`, `resetState()`, sinyal `keySaved`.
- `AppContext`: `Parts.secrets` (zorunlu) + `Parts.tmdbEnvironmentKey` (nullopt → ortam); `secrets()`, `tmdbKeys()`,
  `tmdbSettings()`. `createDefault()` = `FallbackSecretStore(KeychainSecretStore, FileSecretStore(secretsFile()))`. Kurucu depoyu
  okumaz; `main.cpp` `tmdbKeys().load()` çağırır (testlerde kurulan grafik gerçek keychain'e dokunmaz).
- QML: `components/AppTextField.qml` (yeni; proto `.input`: hover/odak/hata/salt-okunur, `displayText` ile boş alanda maske, Esc
  alandan çıkar), `pages/settings/TmdbSection.qml` (s08 TMDB durumları: hint / testing / verified / invalid / offline / failed /
  env + keychain bilgisi), `SettingsPage` TMDB yer tutucusu yerine bu bölüm, `AppPage.header` (tam genişlik şerit yuvası, içerikle
  kayar), `HomePage` `banner_nokey` şeridi + "Ayarlara git" (`Router.openSettings("tmdb")`); şerit yalnız `loaded && !hasKey`.
- Theme: `fieldGap: 6` (QML-only; proto `.field`/`.help` boşluğu).
- i18n: mevcut anahtarlar kullanıldı; yeni: `tmdb_save_failed` ("Anahtar kaydedilemedi." / "Couldn’t save the key."),
  `keychain_unavailable` (ADR-007 metni) — iki `.ts`'e bitmiş çeviri.

**Kararlar / sapmalar**
- Yeni log kategorisi `makara.secrets` (`src/platform/SecretLog`); CLAUDE.md'deki listeye eklenmeli (mimari dokümanı da).
- `TmdbClient`'a `validateKey(const QString &key)` eklendi (T-013 kodu; `getJson`'a anahtar parametreli özel aşırı yükleme):
  doğrulama sırasında eşleştirme istekleri eski anahtarla devam eder.
- Mimari taslaktaki sinyal tabanlı `SecretStore` yerine ADR-007'deki callback'li async API seçildi (fallback zinciri için sade).
- Depo yazımı başarısızsa (keychain + dosya ikisi de) yeni "failed" durumu ve `tmdb_save_failed` metni (kriterlerde yoktu).
- `saveAndTest` aynı anda bir tane: sağlayıcı ikinciyi StoreFailed ile hemen bitirir; view-model meşgulken çağrıyı yok sayar.
- Anahtar alanında yazılan metin düz görünür (prototip `type="text"`); "maskeli gösterim" kayıtlı anahtarın `••••abcd` gösterimi.
  Alan boşken buton devre dışı.
- `TestAppContext` artık bir `FakeTmdbServer` (rastgele port) + `InMemorySecretStore` (başlangıçta `test-key-0000`, böylece mevcut
  QML testlerinde ana sayfa şeridi çıkmaz) kurar ve ortam anahtarını boş verir; `TestEnv`'e TMDB/secret betik metotları eklendi.
  `makara_qml_test_support` → `makara_test_servers` bağlandı.
- `tst_SettingsLanguage.test_placeholdersForUnbuiltSections` artık yalnız subtitles/about'u yer tutucu sayar (TMDB inşa edildi).
- Bağımlılık: `Qt6Keychain::Qt6Keychain` (`qtkeychain-qt6-dev`, ADR-007'de öngörülmüş, THIRD_PARTY.md'de zaten var).

**Testler** (`ctest --preset dev`)
- `tst_tmdb_key_provider` (unit): öncelik tablosu, ortam değişkeni okuma, maske, async load, depo hatası, ortam değişimi,
  keychain bilgisinin view-model'e yansıması, tüm loglarda ve tüm `TmdbSettings` özelliklerinde tam anahtar yok (LogCapture).
- `tst_secret_store` (integration): dosya 0600 oluşturma/yeniden yazma, 0644/0666 → 0600 + uyarı, okuma dosya yaratmaz, yazılamayan
  dizin hatası, callback'in depo ile düşmesi, fallback (keychain çalışırken / hata verince oturum boyu dosya / dosyadaki değeri bulma /
  keychain yazınca dosya kopyasının silinmesi / ikisi de hatalı), InMemory.
- `tst_tmdb_key_settings` (integration, FakeTmdbServer): geçerli anahtar ≤10 sn "verified" + kalıcı ("yeniden başlatma" =
  aynı profilde yeni grafik), geçersiz anahtar kaydedilmez/önceki kalır, ağ yok → kaydedilir + keyBecameValid yok, depo hatası,
  ayar > ortam (yeniden başlatmada da), aynı anda tek kayıt, keychain hatasında dosyaya düşme, tüm akışlarda log hijyeni.
- `tst_TmdbSection` (qml, kabukta 1024×640): şerit + "Ayarlara git" (klavye ve fare), ortam anahtarı varken şerit yok,
  verified/invalid/offline/failed durumları ve metinleri, ortam değişkeni ibaresi + placeholder, ayar > ortam, keychain bilgisi
  (TR/EN), QML'de yalnız maske, Tab/Esc/erişilebilir adlar, Türkçe metinler, TR/EN'de kesilme yok.
- Elle deneme (izole profil, `fake_services`): `MAKARA_TMDB_API_KEY` ile "TMDB key source: MAKARA_TMDB_API_KEY …0000";
  D-Bus yokken keychain hatası → dosyaya geçiş uyarısı; 0644 `secrets.ini` açılışta 0600'e daraltıldı ve ayardaki anahtar ortam
  değişkenini yendi. Gerçek anahtar zincirine yazılmadı.

**Elle doğrulama (kullanıcı)**
1. `./build/dev/tests/fake_services --port 8099 &`
2. `MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf MAKARA_TMDB_BASE_URL=http://127.0.0.1:8099/tmdb/3
   MAKARA_TMDB_IMAGE_BASE_URL=http://127.0.0.1:8099/tmdb-img/ ./build/dev/makara` → ana sayfada "TMDB anahtarı yok" şeridi;
   "Ayarlara git" Ayarlar > TMDB'yi açar.
3. Alana `test-key-0000` yazıp "Kaydet ve test et" → "Doğrulandı", alan `••••0000` gösterir, şerit kaybolur. `seahorse`'ta
   `makara` girdisi görünür; `/tmp/mk/conf/` altında `secrets.ini` yoktur (ya da anahtar içermez).
4. Uygulamayı kapatıp aynı komutla aç → şerit yok, Ayarlar > TMDB `••••0000`.
5. `fake_services`'i durdurup başka bir anahtarla kaydet → "Doğrulanamadı, ağ yok. Anahtar yine de kaydedildi."
6. İş bitince `seahorse`'tan `makara` girdisini silebilirsin (test anahtarı).

**Sonraki görevlere notlar**
- T-015: bekleyen eşleştirmeleri `AppContext::tmdbKeys()` `keyBecameValid()`'e bağla; açılışta `isLoaded()` (yoksa
  `loadedChanged`) ve `hasKey()` bekle.
- T-037 (OpenSubtitles bilgileri): aynı `SecretStore` (`AppContext::secrets()`), anahtar adları ADR-007'deki gibi.

**Önerilen takip işi**
- CLAUDE.md log kategorisi listesine ve `docs/04-architecture.md` (SecretStore imzası, `TmdbSettings` tablosu, `AppPage.header`,
  `MAKARA_TMDB_API_KEY` artık mevcut) güncellemesi.

### Düzeltme turu 1
- **[major] Başarısız yazım = değişiklik yok (QA #1):** `FileSecretStore` artık `QSettings` kullanmıyor; INI'yi kendisi okuyup
  yazıyor (`[group]` + `name=value`, değerde `\\`, `\n`, `\r` kaçışlı; tanımsız satırlar/çöp yok sayılır). Yazım/silme:
  `<dosya>.lock` (`QLockFile`, 5 sn) altında oku-değiştir-yaz, `QSaveFile` ile atomik değiştirme (mod 0600 korunur, symlink
  hedefine yazar). Süreç içi önbellek yok: başarısız `commit()` diskte ve bellekte hiçbir şeyi değiştirmez. `removeNow` aynı yolu
  kullanıyor. Geçersiz anahtar adı (`group/name` değil) hata döner. `tst_secret_store_qa.cpp`'deki iki `QEXPECT_FAIL` kaldırıldı.
- **[minor] Eşzamanlı ilk oluşturma (QA #2):** `createIfMissing`'de `open(NewOnly)` başarısız olur ama dosya artık varsa (EEXIST)
  başarı sayılıyor (sarkan symlink hâlâ hata). `concurrentFirstCreationDoesNotFail` 30 sabit denemeyle (4 süreç) her turda mod
  0600 ve sonunda `QCOMPARE(failures, 0)`; `QEXPECT_FAIL` ve `QSKIP` dalı kaldırıldı.
- **[minor] Bölüm yeniden açılınca durum:** `TmdbSection.qml` görünür olduğunda (`onVisibleChanged` + `Component.onCompleted`)
  `TmdbSettings.resetState()` çağırıyor (test sürerken `resetState` zaten etkisiz, "testing" korunur).
  `test_reopeningAfterInvalidStartsClean`: sayfa yeniden açılınca ve yalnız bölüm değişip dönünce `state == "idle"`, alan
  `error` değil.
- **[minor] Fallback okuma:** `FallbackSecretStore::read` keychain çalışırken her zaman dosyaya da bakıyor; dosyada değer varsa onu
  döndürüyor, keychain'e yazıyor, başarılıysa dosyadan siliyor (`migrateToKeychain`, `makara.secrets` bilgi logu, değer yok).
  Keychain yazımı başarısızsa değer dosyada kalıyor ve oturum dosyaya geçiyor (`switchToFallback`, diğer başarısız keychain
  işlemleriyle tutarlı). Testler: `tst_secret_store::fileValueNewerThanTheKeychainsIsPreferredAndMoved`,
  `fileValueStaysWhenTheKeychainRefusesIt`. Test sahtesine `InMemorySecretStore::setWritesFailing()` eklendi.
- Dokunulmayanlar (kullanıcı kararı bekliyor): config dizini izni, "anahtarı kaldır" butonu.
- Değişen dosyalar: `src/platform/FileSecretStore.{h,cpp}`, `src/platform/FallbackSecretStore.{h,cpp}`,
  `qml/pages/settings/TmdbSection.qml`, `tests/integration/tst_secret_store.cpp`, `tests/integration/tst_secret_store_qa.cpp`,
  `tests/qml/tst_TmdbSectionQa.qml`, `tests/support/InMemorySecretStore.{h,cpp}`.

## QA sonucu
**Sonuç:** PASS (kabul kriterlerinin hepsi sağlanıyor; kriter dışı 2 küçük hata `QEXPECT_FAIL` ile belgelendi, aşağıda)
**Komut:**
- `cmake --build --preset dev` → uyarısız
- `ctest --preset dev` (seri) → **86/86** geçti (developer'ın 83'ü + QA'nın 3 yeni testi)
- `tools/lint.sh` → `lint passed`
- Tekrar: `ctest --preset dev -j8` 5 kez → 3 kez 86/86; 2 kez 1 hata: bir kez `tst_http_client::rateLimiterPacesRequests`
  (T-013 testi, sunucu tarafı zaman damgası farkı yük altında 595 ms'nin altına iniyor), bir kez `tst_secret_store_qa`
  (yeni QA testindeki zamanlamaya bağlı yarış; testin kendisi QSKIP'li hale getirilerek düzeltildi, 24 paralel kopyada temiz).
  Hedefli tekrar (`-R "tst_database_perf|tst_scan_service$|tst_http_client$|tst_secret_store|tst_tmdb_key"`, seri) 5/5 yeşil.
  Değerlendirme: -j8 altındaki `tst_database_perf` / `tst_scan_service` / `tst_http_client` dalgalanmaları T-014 kodundan
  gelmiyor (bu testler `SecretStore`/`TmdbKeyProvider`'a dokunmuyor, `HttpClient` değişmedi); kök neden duvar saati eşikli
  T-013/T-012 testlerinin CPU yüküne duyarlılığı. T-014 yalnız yükü artırıyor (her QML testi artık bir `FakeTmdbServer` açıyor).
- QA testleri (yeni): `tests/integration/tst_secret_store_qa.cpp` (26 fonksiyon/satır, 3 XFAIL), `tests/integration/tst_tmdb_key_settings_qa.cpp` (13),
  `tests/qml/tst_TmdbSectionQa.qml` (24); `tests/CMakeLists.txt` sonuna kayıt.
- Elle (izole: `env -u DBUS_SESSION_BUS_ADDRESS XDG_RUNTIME_DIR=<boş scratch> MAKARA_DATA_DIR/MAKARA_CONFIG_DIR=<scratch>`,
  `fake_services`, `MAKARA_TMDB_API_KEY="  qa-env-key-test-1357  "`): keychain'e ulaşılamadı → dosyaya geçiş uyarısı; log'da
  yalnız `MAKARA_TMDB_API_KEY …1357`; tam anahtar 0 satırda; izole config dizinine dosya yazılmadı. Gerçek anahtar zincirine/profillere dokunulmadı.

| Kriter | Sonuç | Test |
|---|---|---|
| SecretStore katmanı; dosya 0600 (oluşturma + her okuma, geniş izin düzeltilip uyarı), fallback | PASS | `tst_secret_store` + QA: `createdOwnerOnlyEvenWithUmaskZero`, `widerModesAreNarrowed` (0640/0604/0660/0700/0777), `ownerReadOnlyFile…`, `unreadableFileIsAnErrorNotACrash`, `corruptFileIsReported`, `danglingSymlinkIsNotFollowedOnCreate`, `symlinkToAWideFileIsNarrowed`, `failedWriteKeepsThePreviousValueOnDisk`, `noTemporaryFilesAreLeft`, `concurrentProcessesDoNotLoseKeys` (fork'lu 4 süreç), `fallbackSwitchesOnceAndStopsAskingTheKeychain`, `fallbackKeychainWriteLeavesNoPlainTextCopy` |
| Ayarlar > TMDB: maskeli gösterim, geçerli anahtar ≤10 sn "Doğrulandı", yeniden başlatınca kalıcı | PASS | `tst_tmdb_key_settings::validKey…`, `tst_TmdbSection::test_validKey…`; QA: `bearerKeyIsVerifiedAndNeverLogged` (v4 token, yeniden başlatma), `rateLimitedValidationIsRetriedAndVerified`, QML `test_doubleClickAndEnterTwiceSaveOnce`, `test_fieldShowsAFocusRing` |
| Geçersiz anahtar: hata, kaydedilmez, önceki korunur | PASS | `tst_tmdb_key_settings::invalidKey…`, `tst_TmdbSection::test_invalidKeyIsNotStored`; QA: QML `test_reopeningAfterInvalidStartsClean` |
| Ağ yok: kaydedilir + "Doğrulanamadı, ağ yok" | PASS | `withoutNetworkTheKeyIsStoredAnyway`, `test_withoutNetwork…`; QA: `unansweredRequestTimesOutAsOfflineAndSaves` (zaman aşımı), `serverErrorIsOfflineAndSaves` (500) |
| Ortam değişkeni; "Ortam değişkeninden okunuyor"; ayar > ortam | PASS | `tst_tmdb_key_provider::resolve*`, `savedKeyWinsOverTheEnvironment`, `test_environmentKeyIsShown`; QA: `storedKeyRemovedOutsideFallsBackToTheEnvironment` (dışarıdan değişme/silinme/boşluk), `blankEnvironmentMeansNoKey` |
| Anahtar yokken `banner_nokey` + "Ayarlara git" → Ayarlar > TMDB; uygulama çalışır | PASS | `test_noKeyBannerOpensTmdbSettings`, `test_bannerByMouse…`; QA: `test_bannerDoesNotFlashWhileTheKeyIsReadAgain`, `test_bannerKeyboardFromHomeInTurkish` (Tab + Space), `test_leavingThePageWhileTesting` (kayıt bitince şerit kayboluyor) |
| `keyBecameValid()` yalnız yeni doğrulamada | PASS | `validKey…` (1 kez); QA: `keyBecameValidOnlyOnVerificationAndOncePerSave` (açılış/ortam/geçersiz/ağ yok/yeniden yükleme: 0; her doğrulanan kayıt: tam 1; yayıldığında yeni anahtar kullanımda) |
| Log / hata mesajı / QML özelliklerinde tam anahtar yok; QML yalnız `maskedKey` | PASS | `noFullKeyInLogsOrProperties`, `noFullKeyInAnyLogLine`, `test_qmlSeesOnlyTheMask`; QA: `noFullKeyAnywhereVisible` (tüm meta-özellikler, `keySaved` argümansız, depo hatası detayları, ortam anahtarı yalnız `…9876`), QML `test_noItemShowsTheFullKeyAfterASave` (pencere ağacındaki tüm `text`/`displayText`/`placeholderText`/`Accessible.name`/`description`, TR + ağ yok yolu), dosya testlerinde tüm uyarılar |
| Keychain yoksa "Anahtar zinciri kullanılamıyor…" bilgisi | PASS | `test_keychainNotice` (TR/EN), `keychainFailureFallsBackToTheFile`; elle izole çalıştırmada D-Bus yokken geçiş doğrulandı |
| i18n / erişilebilirlik / 1024×640 | PASS | `test_turkishTexts`, `test_nothingCutOffAtMinimumSize`; QA: `test_languageChangeWhileTesting` (test sürerken dil değişimi), `test_everyStateFitsAtMinimumSize` (TR/EN × hint/testing/verified/invalid/offline/failed/env + keychain bilgisi, kart dışına taşma yok) |
| Yarışlar: çift tık / Enter, test sürerken sayfadan çıkma, açılış okuması kayıttan sonra gelirse, test sürerken kapanma | PASS | QA: `test_doubleClickAndEnterTwiceSaveOnce`, `test_leavingThePageWhileTesting`, `slowStartUpReadDoesNotUndoAFinishedSave`, `providerDestroyedWhileSavingDoesNotCrash`, `stateCanBeResetOnlyWhenNotTesting` |
| Elle doğrulama (seahorse) | Kullanıcıya kalır | Adımlar "Developer notları > Elle doğrulama (kullanıcı)" altında açık (1–6, temizlik dahil) |

**Bulunan hatalar** (kabul kriterlerini bozmuyor; ikisi de `FileSecretStore`'da, `QEXPECT_FAIL` ile işaretli; düzeltilince XPASS → test kırmızı olur, işaret kaldırılmalı):
1. **Başarısız dosya yazımı süreç içinde geri okunuyor ve sonraki ilgisiz yazımla diske gidiyor** (`tst_secret_store_qa::failedWriteIsNotReadBackOrPersistedLater`).
   Neden: `QSettings` kaydedilemeyen değişikliği süreç geneli dosya önbelleğinde tutuyor.
   Yeniden üretme: `secrets.ini`'ye `tmdb/api_key=A` yaz → config dizinini salt-okunur yap (disk dolu benzetimi) → `writeNow(tmdb/api_key, B)` hata döner
   (doğru) → dizini yazılabilir yap → `readNow(tmdb/api_key)` **B** döner (beklenen A); ardından `writeNow(opensubtitles/username, x)` → diskte `api_key=B`
   (beklenen A). Uygulamadaki etkisi: "Anahtar kaydedilemedi" deyip önceki anahtar kullanılırken aynı oturumdaki bir `load()` ya da sonraki
   herhangi bir gizli bilgi yazımı (T-037) "kaydedilemedi" denen anahtarı etkin/kalıcı yapar. Öneri: hata durumunda değişikliği geri al
   (aynı `QSettings` nesnesinde `setValue(eski)`/`remove` + `sync` denemesi) ya da INI'yi `QSaveFile` ile kendin yaz.
2. **İlk oluşturmada eşzamanlı yazıcılardan biri "File exists" ile başarısız** (`tst_secret_store_qa::concurrentFirstCreationDoesNotFail`).
   Yeniden üretme: `secrets.ini` yokken 4 süreç aynı anda `writeNow` → biri `cannot create …/secrets.ini: File exists` ile hata alır
   (beklenen: dosya artık var, yazım sürmeli). `createIfMissing` `QFileInfo::exists` ile `open(NewOnly)` arasında yarışıyor; `EEXIST` başarı sayılmalı.
   Uygulamada iki örnek aynı anda ilk kez anahtar kaydederse görülür (nadir). Var olan dosyada eşzamanlı yazım sorunsuz (`concurrentProcessesDoNotLoseKeys`).

**Gözlemler (hata değil, karar/takip):**
- Kayıtlı anahtarı silmenin UI yolu yok (alan boşken buton kapalı): bir kez kaydedilen anahtar ortam değişkenini kalıcı olarak gölgeler; geri dönmek için
  seahorse/`secrets.ini` elle düzenlenmeli. Ürün kararı gerekebilir.
- Config dizini umask ile oluşturuluyor (bu makinede `0775`); `secrets.ini` her durumda `0600` (umask 000 dahil doğrulandı). Grup üyesi dosyayı
  okuyamaz ama dizine yazabildiği için değiştirebilir; Ubuntu'da kişisel grup olduğu için düşük risk. İstenirse dizin `0700` yapılabilir.
- 429 ile yanıt veren TMDB'de doğrulama `HttpClient` geri çekilmesiyle 10 sn'yi aşabilir (en çok ~31 sn + zaman aşımı); 10 sn kuralı normal yanıt için sağlanıyor.
- Symlink'li `secrets.ini`: hedefe yazılıyor ve hedef 0600'e daraltılıyor; sarkan symlink izlenmiyor (yazım güvenli şekilde başarısız). Başka kullanıcıya ait
  dosya senaryosu root gerektirdiği için test edilmedi (kod `setPermissions` başarısızsa yazmayı reddediyor).
- Yazılan anahtar alanda düz metin görünür (prototip `type="text"`); kayıttan sonra alan temizleniyor, geçersizde düzeltme için kalıyor, sayfa
  kapanınca kayboluyor. "Maskeli gösterim" kayıtlı anahtar için sağlanıyor.
- Developer'ın önerdiği doküman takibi (CLAUDE.md log kategorisi `makara.secrets`, `docs/04-architecture.md`) hâlâ açık.

## Review sonucu
**Sonuç:** CHANGES_REQUESTED (1 major; düzeltme turu 1/2)
**Doğrulama:** `cmake --build --preset dev` temiz; `ctest --preset dev -R "secret_store|tmdb_key|TmdbSection|SettingsLanguage"` 8/8 yeşil.
Kabul kriterlerinin hepsi kodda ve testte karşılanıyor; güvenlik (log/Error/QML özellikleri/Accessible'da tam anahtar yok,
0600 + `NewOnly` oluşturma, QSaveFile modu koruyor, QtKeychain `insecureFallback=false`, testte gerçek keychain yok, `load()` yalnız
`main.cpp`/`TestAppContext`'te), ADR-008 (qsTrId + `//%`, iki `.ts`'te bitmiş çeviri, Fmt gerektiren sayı yok), ADR-010
(QML_FOREIGN kayıt, AppContext composition, QML'de yalnız durum→metin eşlemesi) ve prototip (s08 TMDB durumları, s02 #nokey) uygun.

**Bulgular:**
- [major] `src/platform/FileSecretStore.cpp:107-116` (`writeNow`): QA hata #1. `sync()` başarısız olunca `setValue` ile verilen değer
  QSettings'in süreç geneli dosya önbelleğinde kalıyor; aynı süreçte sonraki `readNow` onu döndürüyor, sonraki ilgisiz bir yazım
  (T-037 OpenSubtitles bilgileri) onu diske yazıyor. UI "Anahtar kaydedilemedi, önceki kalır" derken reddedilen anahtar sessizce
  etkin/kalıcı olabiliyor; gizli bilgi deposunda "başarısız yazım = değişiklik yok" garantisi şart. → Hata yolunda değişikliği geri al
  (aynı `QSettings` nesnesinde önceki değeri `setValue`/yoksa `remove` edip önbelleği diskle eşitle) ya da daha sağlamı: INI'yi
  `QSaveFile` ile kendin yaz/oku (önbellek yok, mod kontrolü elinde). `removeNow` (satır 131-137) aynı desene sahip, birlikte düzelt.
  Düzeltilince `tests/integration/tst_secret_store_qa.cpp:375` ve `:382`'deki iki `QEXPECT_FAIL` kaldırılmalı.
- [minor] `src/platform/FileSecretStore.cpp:169-172` (`createIfMissing`): QA hata #2. `exists()` ile `open(NewOnly)` arasında yarış;
  başka süreç dosyayı yarattıysa `EEXIST` hata sayılıyor. → `open` başarısızsa ve dosya artık varsa (`QFileInfo::exists`) başarı say,
  `ensureOwnerOnly()` ile devam et. Düzeltme küçük olduğu için bu turda yapılsın. **Test notu:** `tst_secret_store_qa.cpp:426-438`
  (`concurrentFirstCreationDoesNotFail`) düzeltmeden sonra hiç hata görmeyeceği için her zaman `QSKIP` eder (sahte yeşil). `QEXPECT_FAIL`
  (`:436`) ile birlikte `if (failures == 0) QSKIP(...)` dalı da kaldırılıp sabit sayıda denemeden sonra `QCOMPARE(failures, 0)` yapılmalı.
- [minor] `qml/pages/settings/TmdbSection.qml` / `src/ui/TmdbSettingsViewModel.cpp`: `state` singleton'da kalıcı; "invalid" sonrası
  sayfadan çıkıp Ayarlar > TMDB yeniden açılınca alan boş ama kırmızı çerçeve + "Anahtar geçersiz. Kaydedilmedi." görünmeye devam ediyor
  (`test_reopeningAfterInvalidStartsClean` alanı kontrol ediyor, durumu değil). → Bölüm görünür olduğunda (`onVisibleChanged`) ya da
  sayfa açıldığında `TmdbSettings.resetState()`; teste `compare(TmdbSettings.state, "idle")` ekle. Bu turda yapılması önerilir.
- [minor] `src/platform/FallbackSecretStore.cpp:49-62` (`read`): keychain dolu ise dosyaya bakılmıyor. Senaryo: keychain'de A varken
  bir oturumda keychain hata verir (kilit isteği iptal, D-Bus sorunu), kullanıcı B'yi kaydeder → dosyaya gider; sonraki oturumda keychain
  çalışır ve eski A kullanılır, B düz metin olarak dosyada kalır. Başarılı keychain yazımı dosya kopyasını sildiği için dosyadaki değer
  her zaman daha yenidir. → Keychain çalışırken dosyada değer varsa onu tercih edip keychain'e taşı ve dosyadan sil (migrate). Bu turda
  ya da T-037 öncesi; T-037 (OpenSubtitles bilgileri) aynı yolu kullanacak.
- [nit] `tests/integration/tst_tmdb_key_settings_qa.cpp:171`: `clock.elapsed() < 4'000` (1 sn zaman aşımı) -j8 yükünde dar olabilir;
  dalgalanırsa eşiği kriterdeki 10 sn'ye yaklaştır.
- [nit] `src/platform/FileSecretStore.cpp:164`: config dizini umask ile (`0775`) oluşturuluyor; grup üyesi `secrets.ini`'yi symlink ile
  değiştirebilir (QSaveFile/`setPermissions` symlink'i izliyor). Ubuntu'da kişisel grup → düşük risk. `mkpath` sonrası yalnız yeni
  oluşturulan `makara` dizinini `0700` yapmak yeterli (bkz. kullanıcı kararı).

**Düzeltme listesi (bu tur):**
1. QA hata #1 (major): başarısız yazım/silme önbellekte kalmasın; `tst_secret_store_qa.cpp:375,382` `QEXPECT_FAIL` kaldır.
2. QA hata #2: `EEXIST` başarı; `tst_secret_store_qa.cpp:436` `QEXPECT_FAIL` ve `QSKIP` dalını kaldırıp testi kesin hale getir.
3. (önerilen) Bölüm yeniden açılınca `state` sıfırlansın + test.
4. (önerilen) Fallback okumada dosyadaki daha yeni değeri tercih et + keychain'e taşı + test.
Ardından `cmake --build --preset dev`, `ctest --preset dev`, `tools/lint.sh`.

**Kullanıcının dikkatine:**
- **Ürün kararı:** Kayıtlı anahtarı silmenin UI yolu yok (alan boşken buton kapalı). Bir kez kaydedilen anahtar `MAKARA_TMDB_API_KEY`'i
  kalıcı olarak gölgeler; geri dönüş yalnız seahorse/`secrets.ini` elle düzenlenerek. "Anahtarı kaldır" butonu (altyapı hazır:
  `SecretStore::remove`) istenip istenmediği kararlaştırılmalı (US-001 kapsamına mı, ayrı göreve mi).
- **Karar:** Config dizini (`~/.config/makara`) `0700` yapılsın mı (önerim: evet, ucuz).
- **Tasarımdan sapma / kabul:** Yazılan anahtar alanda düz metin görünür (prototip `type="text"`); "maskeli gösterim" kayıtlı anahtar
  için `••••abcd`. Kriter dışı yeni "kaydedilemedi" durumu ve `tmdb_save_failed` metni eklendi (i18n.js'te yok; makul). Yeni metin
  `keychain_unavailable` (ADR-007 öngörüyor).
- **Kriter sınırı:** 429 dönen TMDB'de doğrulama `HttpClient` geri çekilmesiyle 10 sn'yi aşabilir (normal yanıtta ≤10 sn sağlanıyor).
- **Bağımlılık:** `Qt6Keychain::Qt6Keychain` (`qtkeychain-qt6-dev`, ADR-007'de öngörülmüş).
- **T-013 koduna dokunuldu:** `TmdbClient::validateKey(const QString&)` + anahtar parametreli özel `getJson` aşırı yüklemesi (davranış
  değişmeden; eski aşırı yükleme yenisine yönleniyor).
- **Doküman borcu:** CLAUDE.md log kategorisi listesine `makara.secrets`; `docs/04-architecture.md` (callback'li `SecretStore` imzası,
  `TmdbSettings` singleton tablosu, `AppPage.header`, `MAKARA_TMDB_API_KEY`).
- **Sonraki görevlere notlar:** T-015: `tmdbKeys().keyBecameValid()`'e bağlan, açılışta `isLoaded()`/`loadedChanged` + `hasKey()` bekle.
  T-016: Home yeniden yazılırken `AppPage.header` + `noKeyBanner` korunmalı (offline/uuid şeritleri de aynı yuvaya). T-037: aynı
  `SecretStore`; FallbackSecretStore'daki "dosyadaki daha yeni değer" maddesi bu turda yapılmazsa T-037 öncesi kapatılmalı.
  T-034/test altyapısı: her QML testi artık bir `FakeTmdbServer` açıyor (-j8'de yük artışı); duvar saati eşikli T-012/T-013 testleri
  (`tst_http_client::rateLimiterPacesRequests`, `tst_database_perf`, `tst_scan_service`) -j8'de dalgalanıyor, ayrı bir sağlamlaştırma işi açılmalı.

### Yeniden inceleme (tur 1 sonrası)
**Sonuç:** APPROVE
**Doğrulama:** Orkestratör: build uyarısız, seri `ctest --preset dev -j1` 86/86, `tools/lint.sh` temiz. Reviewer:
`ctest --preset dev -R "secret_store|tmdb_key|TmdbSection|SettingsLanguage"` 8/8 yeşil.

**Düzeltme listesi kontrolü:**
1. (major, QA #1) Düzeltildi. `FileSecretStore` artık `QSettings` kullanmıyor; `updateFile` (`src/platform/FileSecretStore.cpp:163-189`)
   `QLockFile` altında oku-değiştir-yaz + `QSaveFile::commit()`; süreç içi önbellek yok, başarısız commit diskte/bellekte hiçbir şeyi
   değiştirmiyor. `removeNow` aynı yoldan. `tst_secret_store_qa.cpp:358-381` (`failedWriteIsNotReadBackOrPersistedLater`) artık
   `QEXPECT_FAIL`'siz, hem geri okumayı hem sonraki ilgisiz yazımı kesin doğruluyor. Dosyada başka `QEXPECT_FAIL` kalmadı.
2. (minor, QA #2) Düzeltildi. `createIfMissing` (`:302-307`) `NewOnly` başarısızsa ve dosya varsa başarı; sarkan symlink hâlâ hata.
   `concurrentFirstCreationDoesNotFail` (`tst_secret_store_qa.cpp:418-431`) `QEXPECT_FAIL` ve `QSKIP` dalı kaldırılmış, 30 sabit deneme,
   her turda mod 0600, sonunda `QCOMPARE(failures, 0)`; sahte yeşil yok. Kalan `QSKIP`'ler yalnız root koşulu (gerekçeli).
3. Düzeltildi. `TmdbSection.qml:31-38` görünür olunca `resetState()` (test sürerken etkisiz, `TmdbSettingsViewModel.cpp:81-86`);
   `test_reopeningAfterInvalidStartsClean` sayfa yeniden açılışı ve bölüm değişimi için `state == "idle"` + alan `error` değil kontrolü yapıyor.
4. Düzeltildi. `FallbackSecretStore::read` (`:39-70`) keychain çalışırken dosyaya da bakıyor, dosyadaki değeri döndürüp
   `migrateToKeychain` ile taşıyor; keychain reddederse değer dosyada kalıyor ve oturum dosyaya geçiyor. İki yeni test
   (`fileValueNewerThanTheKeychainsIsPreferredAndMoved`, `fileValueStaysWhenTheKeychainRefusesIt`) iki yolu ve logda değer olmadığını doğruluyor.

**Yeni bulgular (geri göndermez):**
- [nit] `src/platform/FallbackSecretStore.cpp:57-67`: Dar yarış: dosyada eski bir değer varken açılış okuması sürerken kullanıcı yeni
  anahtar kaydederse, okumanın göç yazımı (`m_primary->write(F)`) kaydın keychain yazımından sonra keychain'e ulaşıp yeni anahtarı
  ezebilir (provider bellekte doğru anahtarı tutar, sonraki açılışta eski gelir). Önkoşulu nadir (önceki oturumda keychain hatası +
  açılışın ilk saniyesinde kayıt). → T-037'de istenirse `FallbackSecretStore`'da anahtar başına bekleyen yazım varken göçü atla.
- [nit] `src/platform/FileSecretStore.cpp:101-129,174-188`: Yeniden yazımda tanınmayan satırlar (elle eklenmiş yorumlar) sessizce
  düşüyor; `isValidKey` `;`/`#` ile başlayan ad parçasına izin veriyor ama `parse` bu satırı yorum sayıyor. Anahtar adları kod içi
  sabitler olduğu için pratikte etkisiz. → İsterseniz `isValidKey`'de ad başında `;`/`#` reddedilsin.

**Kullanıcının dikkatine (ek):**
- `secrets.ini` artık `QSettings` yerine kendi basit INI okuyucu/yazıcısıyla (`[group]` + `name=value`, `\\`/`\n`/`\r` kaçışlı) işleniyor;
  yanına geçici `secrets.ini.lock` (QLockFile, içerik: pid/host, gizli bilgi yok) oluşturulup siliniyor. Henüz yayımlanmış sürüm olmadığı
  için eski biçimle uyumluluk sorunu yok.
- Keychain tekrar çalıştığında dosyadaki düz metin değer artık ilk okumada keychain'e taşınıp dosyadan siliniyor (log: "moved ... into the keychain").
- Önceki turdaki diğer "Kullanıcının dikkatine" maddeleri geçerli; "anahtarı kaldır" butonu ve config dizini 0700 kullanıcı kararıyla ayrı görev.

## Önceki görevlerden aktarılan notlar

- (T-013 review) Anahtarı `AppContext::tmdb().setApiKey()` ile ver; `MAKARA_TMDB_API_KEY` ortam değişkenini burada oku (T-013 AppContext'e anahtar koymadı; anahtarsız TMDB çağrıları istek göndermeden `Unauthorized` döner). Doğrulama `TmdbClient::validateKey()` → `QFuture<TmdbKeyStatus>` (Valid/Invalid/NetworkUnavailable).

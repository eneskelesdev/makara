# T-009: FolderService + Ayarlar > Kütüphane (ekle, kaldır, durum, ayrıntı)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-002, US-033, US-021 (Ayarlar görünümü), US-023 (durum güncelleme)
- **Bağımlılık:** T-006, T-007, T-008

## Hedef
Kullanıcı Ayarlar > Kütüphane'den klasör ekleyip kaldırabilsin; her klasör disk adı, güncel tam yol ve durumla
listelensin, disk takılıp çıkarıldığında veya farklı yola bağlandığında durum ≤5 sn'de güncellensin. Klasörler
disk kimliği + göreli yolla kaydedilir (US-033). Tarama bu görevde yok (T-012); "tarama başladı" kancası sinyal olarak bırakılır.

## Kabul kriterleri
- [x] "Kütüphane klasörü ekle" sistem klasör seçicisini açar; okunabilir klasör seçilince `FolderService::addFolder` klasörü `(identity_mode, volume_uuid, rel_path)` ile kaydeder, listeye ekler ve `scanRequested(folderId)` sinyalini ≤1 sn içinde yayar.
- [x] Zaten ekli klasör, ekli bir klasörün alt ya da üst klasörü seçilince "Bu klasör zaten kütüphanede" (`err_folder_dup`) hatası gösterilir ve liste değişmez; kontrol `(uuid, rel_path)` önekine göre yapılır — aynı disk farklı yola bağlıyken aynı klasör seçilse de hata verilir (FakeVolumeSource ile entegrasyon testi).
- [x] İzinsiz (okunamayan) klasör seçilince "Klasör okunamıyor" (`err_folder_read`) hatası gösterilir, eklenmez.
- [x] En az 5 klasör eklenip listelenebilir.
- [x] Her satırda disk adı (T-007 kuralı), güncel tam yol (mono yazı) ve durum: "Bağlı" / "Bağlı değil" / "Klasör diskte bulunamadı" / "Disk kimliği çakışıyor"; yolla tanınan klasörde "Yolla tanınıyor" rozeti; disk yeni yola bağlandıysa "Disk yeni yola bağlandı (önceki: …)" notu (S-08 prototip durumları).
- [x] Klasör ayrıntısı (i butonu) disk etiketi, disk kimliği (UUID), disk içindeki yol, bağlama noktası ve son tarama zamanını gösterir; UUID yalnızca burada görünür (US-021).
- [x] "Kaldır" yıkıcı onay diyaloğu (varsayılan odak İptal) açar; onaylanınca klasör ve tüm öğeleri/ilerleme kayıtları/altyazı kopyaları silinir, diskteki dosyalara dokunulmaz (test: arşiv dizininin dosya listesi öncesi/sonrası aynı); İptal'de hiçbir şey değişmez. Çevrimdışı klasör de kaldırılabilir.
- [x] `VolumeSource.changed` sonrası durumlar yeniden hesaplanır ve liste güncellenir; FakeVolumeSource ile: disk kaldır → "Bağlı değil", farklı yola tak → "Bağlı" + güncel yol yeni bağlama noktası + önceki yol notu, eski yola farklı UUID'li disk → "Bağlı değil" (QML + entegrasyon testleri).
- [x] Durum değişimi `Folders.statusChanged(folderId, status)` sinyaliyle diğer servislere duyurulur (T-012/T-032/T-034 kullanacak).
- [x] (T-007 review'dan eklendi) Path modundaki klasör yalnızca yolu okunabilir **ve** onu tutan en uzun mount'un UUID'i yoksa "Bağlı" olur; bağlı olmayan ağ paylaşımının sistem diskindeki boş bağlama dizini "Bağlı değil" sayılır (`FolderLocator::resolve`; birim + entegrasyon testi). Klasör eklenirken yol `canonicalFilePath()` ile çözülür (sembolik bağ testi).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek harici diskteki bir klasörü ekle; diski çıkar → ≤5 sn'de "Bağlı değil"; tak → "Bağlı"; GNOME Disks ile farklı bağlama noktasına bağla → güncel yol değişir, önceki yol notu görünür.

## Teknik notlar
- Tasarım: `docs/design/prototype/s08-settings.html` (Kütüphane bölümü durumları), `s09-dialogs.html`.
- Ayarlar sayfasının sol gezinmeli iskeleti T-010'da; bu görev "Kütüphane" bölüm bileşenini (`settings/LibrarySection.qml`) yazar. İki görev paralel yürürse T-010 iskeleti, T-009 bölümü bağlar; çakışmayı önlemek için bu görev geçici olarak bölümü doğrudan `SettingsPage` yer tutucusuna yerleştirebilir.
- Klasör seçici: `FolderDialog` (QtQuick.Dialogs), xdg portal üzerinden.
- `FolderListModel` (C++ `QAbstractListModel`) rolleri: `folderId, diskName, absPath, status, identityMode, uuid, relPath, mountPoint, previousPath, lastScanAt`.
- Yeni metinler (ör. "Yolla tanınıyor", "Disk yeni yola bağlandı (önceki: %1)") i18n.js'te varsa yeniden kullan, yoksa `.ts`'e ekle.

## Muhtemel dosyalar
- `src/library/FolderService.{h,cpp}`
- `src/ui/FolderListModel.{h,cpp}`
- `qml/pages/settings/LibrarySection.qml`
- `qml/pages/settings/FolderDetailsDialog.qml`
- `tests/integration/tst_folder_service.cpp`
- `tests/qml/tst_LibrarySection.qml`

---
## Developer notları
**Ne yapıldı**
- `FolderService` (`src/library/`): `addFolder(path)` → `std::expected<FolderInfo, AddError>` (Unreadable / Duplicate /
  Storage), `removeFolder(id)`, `refresh()` (`VolumeSource::changed`'e bağlı, senkron), sinyaller `foldersChanged`,
  `statusChanged(qint64, FolderStatus)` (yalnızca var olan klasörün durumu değişince), `scanRequested(qint64)` (ekleme
  dönmeden önce). QML için `addFromUrl(url)` / `remove(id)` (boş dize = başarı, değilse çevrilmiş hata) ve
  `duplicateDiskName`. Ekleme: `QFileInfo::canonicalFilePath()` → `probe.isReadableDir` → `identifyPath` → yinelenme
  kontrolü (aynı mod + UUID harfe duyarsız + rel_path öneki iki yönde; ayrıca erişilebilir klasörlerin güncel mutlak
  yoluyla örtüşme) → kayıt + `upsertVolume`. Çevrimiçi/MissingOnDisk klasörde yeni yol `updatePath` ile saklanır
  (önceki yol notu `previous_abs_path`'ten), disk etiketi/bağlama noktası `volumes` tablosuna yazılır (çevrimdışı
  diskin adı için). Kaldırma: tek işlemde `FolderRepository::remove` + `MetadataRepository::pruneOrphans`, sonra
  yalnızca `AppPaths::subtitlesDir()/<file_id>/` kopyaları silinir; arşive dokunulmaz.
- `FolderListModel` (`src/ui/`): T-009'daki rollerin hepsi (+ `name`, `label`, `itemCount`); aynı klasör kümesinde
  yalnızca değişen satıra `dataChanged`, aksi halde reset. `FolderInfo` değer tipi `src/library/FolderInfo.h`.
- `AppContext` (`src/app/`, `makara_app`): Database (`ensureDataDirs` + `Database::open(AppPaths::databaseFile())`),
  VolumeSource, Router, WindowGeometry, FolderService'in sahibi; `createDefault()` + `current()/setCurrent()`.
  `main.cpp`'deki geçici `LinuxVolumeSource` kaldırıldı; profil açılamazsa stderr'e yazıp 1 ile çıkar.
  `RouterRegistration` / `WindowGeometryRegistration` `create()`'leri `AppContext::current()`'i döndürür (yoksa eski
  davranış). Yeni `qml/registration/LibraryRegistration.h`: `Folders` singleton + `FolderListModel` (uncreatable).
  `makara_qml` artık `makara_app`'e bağlı (döngü yok: makara_app → makara_services).
- `FolderLocator::resolve` (önceki görev notları): path modunda klasör yalnızca okunabilir **ve** onu tutan en uzun
  mount'un UUID'i yoksa (ya da hiç mount listelenmiyorsa) Online; UUID karşılaştırması harfe duyarsız; diskten sonra
  klasör yoluna ya da bağlama noktası ile klasör arasına bağlanan başka mount → Offline (QA XFAIL'i kaldırıldı).
  `identifyPath` için kanonik yol ön koşulu `FolderLocator.h`'ye yazıldı.
- UI: `qml/pages/settings/LibrarySection.qml` (S-08 Kütüphane: başlık, açıklama, UUID çakışma uyarısı, "Kütüphane
  klasörü ekle" + `FolderDialog`, satır içi hata (ikon + mercan metin, alert), satırlar: ikon (disk / küre), ad, disk
  adı, durum noktası + metni, "Yolla tanınıyor" rozeti, mono yol, öğe sayısı, "Disk yeni yola bağlandı" notu, i ile
  açılan ayrıntı (etiket, UUID, disk içindeki yol, bağlama noktası, son tarama), çöp kutusu → yıkıcı onay diyaloğu
  (AppDialog, odak İptal'de). `SettingsPage` T-010'a kadar bölümü doğrudan gösterir.
- `Fmt::dateTime(epochSecs)` (son tarama, yerel kısa biçim), `MediaFileRepository::countByFolder`.
- Theme (QML'e özel, prototip değerleri): `settingsContentMaxWidth` 900, `listRowIconSize` 40, `statusDotSize` 8,
  `settingsDetailLabelWidth` 160. Lucide ikonları: `folder-plus`, `trash-2`, `hard-drive`, `globe`.
- i18n: yeni kimlikler `err_library_db`, `never_scanned` (iki `.ts`'e bitmiş çeviri). Diğerleri i18n.js'ten mevcuttu.
- Test altyapısı: `TestAppContext` artık sahte grafikle bir `AppContext` kurar (geçici DB, `FakeVolumeSource`, gerçek
  dosya sistemi) ve `current()` yapar; `QmlTestEnvironment` (`import MakaraTest` → `TestEnv`: mount/unmount, geçici
  dizin/dosya, izin, ağaç listesi, medya satırı ekleme, kütüphaneyi temizleme).

**Testler**
- `tests/integration/tst_folder_service.cpp` (13 senaryo: kimlikle kayıt + model rolleri + scanRequested, path modu,
  yinelenen/alt/üst klasör, yeni yola bağlanmış diskte aynı klasör (+ küçük harfli UUID), okunamayan/yok/dosya/uzak URL,
  sembolik bağ, 6 klasör, tak/çıkar/yeni yol/eski yola başka disk + statusChanged + dataChanged (reset değil),
  MissingOnDisk + DuplicateUuid, bağlı olmayan paylaşım, kaldırma (arşiv ağacı aynı, kopyalar/oynatma/altyazı satırları
  silinir, çevrimdışı klasör), açılışta çözümleme, addFromUrl).
- `tests/integration/tst_app_context.cpp`: createDefault profil açar / bozuk DB'de hata; QML singleton'ları
  (Router, WindowGeometry, Folders, Folders.model) AppContext nesneleri.
- `tests/qml/tst_LibrarySection.qml` (11 test): ekleme satırı, yinelenen/alt/üst + yeni yolda aynı klasör hatası,
  okunamayan, 5 klasör, yolla tanınan rozeti, durumun hacim değişimini izlemesi + `Folders.statusChanged`, UUID çakışma
  uyarısı, ayrıntıda UUID (başka yerde yok), kaldır: İptal/Esc hiçbir şeyi değiştirmez + odak İptal'de, onay yalnızca
  kaydı siler (arşiv ağacı aynı, çevrimdışı klasör), SettingsPage bölümü barındırır.
- `tst_folder_locator`: path modu paylaşım kuralı, UUID harf duyarsızlığı, sonradan bağlanan mount. `tst_fmt`:
  `dateTime`. `tst_folder_locator_qa`: QEXPECT_FAIL kaldırıldı.
- Güncellenen eski testler: `tst_Router.qml` ve `tst_ShellQa.qml` Settings sayfasında yer tutucu EmptyState yerine
  `librarySection` bekler (bilinçli davranış değişikliği).

**Sonuç:** `cmake --build --preset dev` uyarısız; `ctest --preset dev` 57/57 geçti; `tools/lint.sh` temiz.

**Sapmalar / varsayımlar**
- Klasör ayrıntısı ayrı `FolderDetailsDialog.qml` yerine prototipteki gibi satır içinde açılır (i butonu
  `aria-pressed` benzeri `highlighted`).
- Prototipteki "Yeniden tara" düğmesi, tarama ilerlemesi ve "Bulunamayanları temizle" kartı bu görevde yok (T-012 /
  T-034 kapsamı); `rescanAll()` eklenmedi.
- Disk çıkarıldığında satır ikonu `hard-drive` kalır, rengi `colorOffline` olur (Lucide'de "disk-off" karşılığı yok);
  anlam durum metninde de var.
- Path modundaki disk adı T-007 kuralı gereği klasör yoludur (prototipte "nas.local").
- "Disk yeni yola bağlandı" notu yalnızca disk bağlıyken (Online/MissingOnDisk) gösterilir; not bir sonraki yol
  değişimine kadar kalır (onaylama/kapatma yok).
- Ek periyodik yeniden denetim yok: durumlar `VolumeSource.changed` ile güncellenir (LinuxVolumeSource 300 ms
  debounce + 3 sn yoklama ⇒ ≤5 sn). Ağ paylaşımında periyodik `stat` ana thread'i bloklayabileceği için eklenmedi.
- tmpfs gibi geçici konumlar için "desteklenmeyen konum" kontrolü eklenmedi (opsiyonel): `LinuxVolumeSource` tmpfs'i
  listelemediğinden `/tmp` altındaki klasör kök diskin UUID'iyle kaydedilir.
- Yeni Lucide SVG'leri (folder-plus, trash-2, hard-drive, globe) Lucide 1.x yol verisinden elle yazıldı (ağdan indirme
  yapılmadı); review'da upstream ile karşılaştırılmalı.
- Eklenen bağımlılık yok.

**Düzeltme turu 1** (QA FAIL'in iki bulgusu)
- Bulgu 1 (NFR-11): `qml/components/AppPage.qml` artık pencerenin `activeFocusItem`'ini izliyor. Odaklanan öğe sayfa
  içeriğinin alt öğesiyse Flickable'ı kaydırıp öğeyi üst çubuğun altında `Theme.space4` boşlukla tam görünür yapıyor
  (`ensureVisible(item)`). Bu tüm sayfalarda geçerli. Test: `tst_LibrarySectionQa.qml` `test_tabReachesEveryRowAndScrollsIntoView`.
- Bulgu 2 (AC2): `FolderService::addFolder` path modundaki kaydın `rel_path`'ini (mutlak yol) seçilen yolla durumdan
  bağımsız karşılaştırıyor. Çevrimdışı paylaşım klasörü sistem diskinin UUID'iyle yeniden eklenemiyor. Test:
  `tst_folder_service_qa.cpp` `offlineShareChosenAgainIsDuplicate`.
- İkonlar (orkestratörün Lucide 1.8.0'dan ürettiği) olduğu gibi bırakıldı.
- Sonuç: derleme uyarısız, `ctest --preset dev` 59/59, `tools/lint.sh` temiz.

**Önerilen takip işi**
- T-010: Ayarlar iskeleti gelince `LibrarySection` sol gezinmedeki "Kütüphane" bölümüne bağlanmalı, `SettingsPage`
  yer tutucusu kaldırılmalı.
- T-012: `FolderService::scanRequested` / `statusChanged`'e bağlanmalı; tarama `FolderInfo.status == Online` olmayan
  klasörde kayıt silmemeli.
- Mimari dokümandaki `Folders` satırı (`addFolder(url)`, `removeFolder(id)`, `rescanAll()`) gerçek adlarla
  (`addFromUrl`, `remove`) güncellenebilir.

## QA sonucu
**Sonuç:** FAIL → fix turu 1 sonrası **PASS** (ilk turda 1 orta, 1 düşük hata; bkz. "Yeniden kontrol (fix turu 1)")
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev` → 57/59 (yalnızca iki QA testi kırmızı,
aşağıdaki hatalar) · `tools/lint.sh` temiz · elle: `ctest --test-dir build/dev -R "tst_shell_player_gpu|tst_diag_run_gpu"`
(Wayland) → 3/3 geçti.

| Kriter | Sonuç | Test |
|---|---|---|
| AC1 ekle → `(mode, uuid, rel_path)`, liste, `scanRequested` ≤1 sn | PASS | `tst_folder_service::addStoresDiskIdentityListsAndRequestsScan`; QA: `tst_folder_service_qa::realGraphIdentifiesTheHoldingDisk` (gerçek `LinuxVolumeSource`, ext4 kök disk → UUID modu, Online) |
| AC2 yinelenen / alt / üst, yeni yolda aynı klasör → `err_folder_dup` | **FAIL (kenar durum)** | Ana yollar PASS (`tst_folder_service`, QA `duplicateRuleEdgeCases`: `/Film`↔`/Filmler` önek kardeşi kabul, başka diskte aynı rel_path kabul, `.`/`..` yazımları, Unicode yol, üst klasöre ve alt klasöre işaret eden sembolik bağ reddi). Hata 2: `offlineShareChosenAgainIsDuplicate` |
| AC3 okunamayan → `err_folder_read` | PASS | `tst_folder_service::unreadableFolderIsRejected`; QA `unreadableVariants` (kırık sembolik bağ, yalnız `r`, yalnız `x`) |
| AC4 ≥5 klasör | PASS | `tst_folder_service::fiveFoldersAreListed`, `tst_LibrarySection::test_fiveFolders` |
| AC5 satır: disk adı, mono yol, 4 durum, "Yolla tanınıyor", "Disk yeni yola bağlandı (önceki: …)" | PASS | `tst_LibrarySection`; QA `tst_LibrarySectionQa::test_texts(tr/en)` (her durum, rozet, not, hatalar birebir TR/EN metinle; dil değişince satırlar yeniden çevriliyor) |
| AC6 ayrıntı (etiket, UUID, disk içi yol, bağlama noktası, son tarama); UUID yalnız burada | PASS | `tst_LibrarySection::test_detailsShowUuidOnlyThere` |
| AC7 kaldır: onay (odak İptal), yalnız Makara kayıtları, arşiv aynı, İptal'de değişiklik yok, çevrimdışı kaldırılabilir | PASS | `tst_folder_service::removeDeletesOnlyMakaraRecords`, `tst_LibrarySection::test_remove*`; QA `archiveIsNeverWritten` (salt okunur arşiv eklenebiliyor; ekle/çıkar/tak/kaldır sonrası her girdinin boyut+mtime+ctime+mod'u aynı), `removeKeepsOtherFoldersCopies`, `test_keyboardActivatesDetailsAndRemove` |
| AC8 `VolumeSource.changed` → çıkar "Bağlı değil", yeni yol "Bağlı"+not, eski yola başka UUID "Bağlı değil" | PASS | `tst_folder_service::statesFollowVolumeChanges`, `tst_LibrarySection::test_statusFollowsVolumes`; QA `stateChangeIsAnnouncedPromptly` (<1 sn; LinuxVolumeSource ≤5 sn T-007'de doğrulandı), `remountTwiceTracksTheLatestPath`, `otherDiskOnOldPathIsANewFolder` |
| AC9 `statusChanged(folderId, status)` | PASS | aynı testler + `tst_LibrarySection` (QML `Folders.statusChanged`) |
| AC10 path modu paylaşım kuralı + canonical path | PASS | `tst_folder_locator`, `tst_folder_service::unmountedShareIsOffline`, `symlinkIsCanonicalised` |
| US-021/030/033 çevrimdışı/bulunamayan klasörde kayıt silinmiyor, dosya "Bulunamadı" işaretlenmiyor | PASS | QA `offlineFolderKeepsRecordsAndNoFileIsMarkedMissing` (Offline, eski yolda başka disk, MissingOnDisk: klasör satırı + 3 dosya satırı, hepsi `Present`) |
| Yeniden başlatınca klasörler yerinde | PASS | QA `foldersSurviveRestart` (DB kapatılıp açılıyor; Makara kapalıyken yeni yola bağlanan disk yeni yolda + önceki yol notu; not sonraki açılışta da duruyor; disk yokken Offline + "ARSIV") |
| AppContext: DB açılamazsa düzgün çıkış | PASS | elle: bozuk `library.sqlite` → stderr `cannot open the profile … DatabaseOpenFailed`, çıkış 1, çökme yok; veri dizini oluşturulamıyor → `IoError`, çıkış 1; `tst_app_context` |
| `makara <video>` doğrudan oynatma | PASS | elle (Wayland, izole profil): `--diag-run=2 short_5s.mp4` → ilk kare 47 ms, vaapi; `tst_shell_player_gpu`, `tst_diag_run_gpu` geçti |
| Doğrudan çalıştırılan testler gerçek profile yazmıyor | PASS | elle: `tst_folder_service`, `tst_folder_service_qa`, `tst_app_context`, `tst_LibrarySection` doğrudan çalıştırıldı; `~/.local/share/makara`, `~/.config/makara`, `~/.cache/makara` öncesi/sonrası aynı (yoklar) |
| NFR-11 klavye / Accessible.name | **FAIL** | Sekme sırası (ekle → her satırın Ayrıntı, Kaldır), odak halkası, Space/Enter, diyalogda Tab, Esc sonrası odak dönüşü, erişilebilir adlar PASS (`test_accessibleNames`, `test_keyboardActivatesDetailsAndRemove`). Hata 1: `test_tabReachesEveryRowAndScrollsIntoView` |
| 1024×640 uzun ad / disk etiketi / yol | PASS | QA `test_longTextsAtMinimumSize`: uzun klasör adı `ElideRight` + üzerine gelince tam metinli tooltip; yol prototipteki gibi (`overflow-wrap:anywhere`) sarılıyor ve tam görünüyor; hiçbir öğe satırdan/pencereden taşmıyor, ad düğmelerin altına girmiyor |

**Bulunan hatalar (önem sırasıyla):**
1. **(Orta, NFR-11) Klavye odağı sayfa dışında kalıyor; Ayarlar sayfası odağı izleyerek kaydırmıyor.**
   Yeniden üretme: 1024×640 pencere, 6 kütüphane klasörü, Ayarlar > Kütüphane; "Kütüphane klasörü ekle"den Tab ile ilerle.
   Beklenen: odaklanan düğme (ve odak halkası) görünür alana kaydırılır. Gerçekleşen: 5. ve 6. satırın Ayrıntı/Kaldır
   düğmeleri odak alıyor ama görünür alanın altında kalıyor (y 678..718 ve 770..810; görünür alan 64..640); sayfa
   kaymıyor, kullanıcı odağı göremiyor. Kök neden `qml/components/AppPage.qml` (Flickable'da odak → `contentY` takibi
   yok); kaydırılabilir etkileşimli içeriği olan ilk sayfa bu görevle geldi. Test: `tests/qml/tst_LibrarySectionQa.qml`
   `test_tabReachesEveryRowAndScrollsIntoView` (sekme sırası ve halka kısmı geçiyor; yalnız görünürlük kontrolü kırmızı).
2. **(Düşük, AC2 kenar durumu) Çevrimdışı yol modlu (ağ paylaşımı) klasör yeniden seçilince ikinci kayıt oluşuyor.**
   Yeniden üretme (`tst_folder_service_qa::offlineShareChosenAgainIsDuplicate`): kök disk (UUID'li) + `nas` paylaşımı
   bağlı; `nas/Belgeseller` ekle (Path modu). Paylaşımı ayır (klasör Offline; boş bağlama dizini kök diskte kalır). Aynı
   yolu yeniden ekle. Beklenen: `err_folder_dup`, liste değişmez. Gerçekleşen: ekleme başarılı; aynı yer kök diskin
   UUID'i + `rel_path=/…/nas/Belgeseller` ile ikinci klasör olarak kaydediliyor (paylaşım dönünce ikisi aynı yeri
   gösterir). Neden: `FolderService::addFolder` ikinci döngüsü yalnız erişilebilir (Online/MissingOnDisk) klasörlerin
   mutlak yolunu karşılaştırıyor; ilk döngü kimlik modu farklı olduğu için eşleşmiyor. Path modlu kaydın `rel_path`'i
   (mutlak yol) durumdan bağımsız karşılaştırılmalı. Aynı sınıf: fstab ile sabit bağlama noktasında disk kökü klasörü
   çevrimdışıyken boş bağlama dizini seçilirse.

**Gözlemler (hata değil, bilgi):**
- Profil (DB) açılamazsa yalnızca stderr'e yazılıyor; masaüstünden açan kullanıcı hiçbir şey görmez ve bu durumda
  `makara <video>` doğrudan oynatma da çalışmaz. Ürün dokümanında kural yok; ileride bir hata penceresi düşünülebilir.
- `/tmp` bu makinede tmpfs ve `LinuxVolumeSource` tmpfs'i listelemiyor: `/tmp` altındaki klasör kök diskin UUID'iyle
  kaydediliyor (geliştirici notundaki opsiyonel "desteklenmeyen konum" maddesi açık kalıyor).
- "Elements" diski bu oturumda bağlı değildi (`lsblk`: yalnız nvme0n1); gerçek harici disk kontrolü elle doğrulamaya kaldı.

**Eklenen QA testleri:** `tests/integration/tst_folder_service_qa.cpp` (12 senaryo), `tests/qml/tst_LibrarySectionQa.qml`
(5 fonksiyon, 6 durum), `tests/CMakeLists.txt` kaydı.

### Yeniden kontrol (fix turu 1)
**Sonuç:** PASS
**Komut:** `cmake --build --preset dev` (uyarısız) · `ctest --preset dev` → 59/59 · `tools/lint.sh` temiz.

| Kontrol | Sonuç | Test |
|---|---|---|
| Hata 1: Tab ile odaklanan satır düğmeleri görünür alana kaydırılıyor | PASS | `tst_LibrarySectionQa::test_tabReachesEveryRowAndScrollsIntoView` |
| Regresyon: Shift+Tab geriye doğru her adımda yukarı kaydırıyor (aşağı kaydırmıyor), ekle düğmesine kadar odak görünür | PASS | `test_shiftTabScrollsBackUp` (yeni) |
| Regresyon: zaten görünür öğeye programatik odak sayfayı oynatmıyor; yarısı görünen düğmeye fare tıklaması sayfayı kaydırmıyor (tıklama düğmeye ulaşıyor) | PASS | `test_noJumpWhenAlreadyVisibleOrClicked` (yeni) |
| Regresyon: açık AppDialog içinde (overlay) odak hareketi sayfayı kaydırmıyor; Esc sonrası odak görünür Kaldır düğmesine dönüyor | PASS | `test_dialogFocusDoesNotScrollPage` (yeni) |
| Regresyon: AppPage kullanan diğer sayfalar | PASS | `tst_ShellQa`, `tst_Components`, `tst_Router`, `tst_LibrarySection` yeşil |
| Hata 2: çevrimdışı yol modlu klasör yeniden seçilince `err_folder_dup` | PASS | `tst_folder_service_qa::offlineShareChosenAgainIsDuplicate` (+ yeni: çevrimdışı paylaşımın alt klasörü reddediliyor, kardeş klasör `nas/Filmler` hâlâ eklenebiliyor) |

**Bulunan hatalar:** yok.

### Elle doğrulama (kullanıcı)
- [ ] "Elements" (ya da başka bir harici) diski tak; izole profille çalıştır
  (`MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara`), Ayarlar > Kütüphane'den diskteki bir
  klasörü ekle → durum "Bağlı", disk adı "Elements"; ayrıntıda UUID, disk içi yol, bağlama noktası doğru.
- [ ] Diski GNOME'dan çıkar → ≤5 sn'de "Bağlı değil", disk adı "Elements" kalır, kayıt silinmez.
- [ ] Diski tak → ≤5 sn'de "Bağlı".
- [ ] GNOME Disks ile farklı bir bağlama noktasına bağla → güncel yol değişir, "Disk yeni yola bağlandı (önceki: …)" notu görünür.
- [ ] Uygulamayı kapatıp aç → klasör listede, durum doğru.
- [ ] "Kütüphane klasörü ekle" xdg portal klasör seçicisini açıyor; İptal edilince hiçbir şey değişmiyor.

## Review sonucu
**Sonuç:** APPROVE (0 blocker, 0 major)

Reviewer tekrar çalıştırdı: `cmake --build --preset dev` (iş yok, uyarı yok) · `ctest --preset dev` 59/59 (seri) ·
`tools/lint.sh` temiz. Not: `ctest --preset dev -j8` ile `tst_database_perf` bir kez kırmızı oldu, seri koşuda geçti
(paralel yükte zamanlama eşiği; bu görevle ilgili değil).

İncelenen ve sorunsuz bulunanlar:
- Ürün kuralları: `FolderService` arşive yazmıyor (yalnızca DB + `AppPaths::subtitlesDir()/<file_id>/` siliniyor);
  çevrimdışı/MissingOnDisk/DuplicateUuid klasörde yalnızca okuma yapılıyor, kayıt silinmiyor, dosya işaretlenmiyor;
  `upsertVolume`/`updatePath` yalnızca erişilebilir durumda. Kaldırma yalnız `AppDialog` onayından sonra (`Folders.remove`),
  tek işlemde `remove` + `pruneOrphans`.
- `FolderLocator`: path modu kuralı (en uzun mount UUID'siz ya da mount yok → Online), harfe duyarsız UUID, sonradan
  bağlanan mount'un klasörü örtmesi (yalnız daha sonraki mount'lar; daha önceki derin mount'lar zaten örtülür, doğru).
  `identifyPath` ortak `containingMount`'a taşındı, davranış aynı; T-007 birim/QA testleriyle tutarlı (XFAIL kaldırıldı).
- Yinelenme kontrolü: canonical yol, UUID+rel_path önek iki yönde, path modlu kaydın durumdan bağımsız karşılaştırılması,
  erişilebilir klasörlerin mutlak yolu. `/Film`↔`/Filmler` gibi önek kardeşleri `isPathWithin` ile doğru ayrılıyor.
- Mimari: `AppContext` sahiplik/yıkım sırası doğru (servisler önce, DB ve VolumeSource sonra; `main.cpp`'de engine'den
  önce kurulup sonra yıkılıyor). `QML_FOREIGN` kayıtları `AppContext::current()` + `CppOwnership`. Hedef grafı döngüsüz
  (`makara_qml → makara_app → makara_services`). QML yalnız gösterim + enum→metin/renk eşlemesi; iş kuralı yok. DB
  yalnız ana thread'de (senkron `refresh`).
- `AppPage.ensureVisible`: yalnızca `column` altındaki öğeler (overlay/diyalog hariç), görünür sayfa, sınırlara kenetli;
  aşağı/yukarı ve "zaten görünür" durumları QA'nın regresyon testleriyle kapalı.

**Bulgular:**
- [minor] src/platform/FolderLocator.cpp:128-129: path modunda `result.mountPoint`, klasörü tutan mount paylaşım olmasa
  da (bağlı olmayan paylaşımda kök disk) atanıyor; `FolderService.cpp:137` boş olmadığı için bunu kullanıyor → çevrimdışı
  paylaşım klasörünün ayrıntısında "Bağlama noktası: /" görünür (yanıltıcı). → Yalnız `heldByShare` iken ata (ya da
  Offline'da boş bırak); birim testine bir satır ekle. T-012/T-034'e ertelenebilir.
- [minor] qml/pages/settings/LibrarySection.qml:500-501: `dlg_remove_text` çoğulsuz (`.arg(Fmt.count(n))`), EN'de 1 öğe
  için "The 1 items…". Anahtar i18n.js'ten birebir geliyor. → İleride numerus'lu kimliğe geçir (`qsTrId(id, n)`); şimdilik kabul.
- [nit] LibrarySection.qml:447-463: her satırın "Ayrıntılar"/"Kaldır" düğmesinin `Accessible.name`'i aynı; ekran okuyucu
  bağlamı ListItem'dan alıyor ama `"Kaldır: " + name` gibi bir ad daha açık olur.
- [nit] LibrarySection.qml:482 / 224: `folderId` QML'de `int` (DB `qint64`). Pratikte sorun değil.
- [nit] qml/CMakeLists.txt:82: `makara_qml`'in `makara_app`'e (CommandLine, DiagRun dahil) bağlanması döngü yaratmıyor ama
  `AppContext` ayrı küçük bir hedefte olsa katmanlama daha temiz olur. Değişiklik gerekmiyor.
- [nit] qml/Theme.qml:294-298: 4 QML'e özel değer (tokens.css'te karşılığı yok) prototipten alınmış ve yorumla kaynak
  gösterilmiş; mevcut `playerBarScrimHeight` emsaliyle tutarlı. Kabul.

**Sapmaların değerlendirmesi:** satır içi ayrıntı (prototiple uyumlu), yeniden tarama/temizleme kartının T-012/T-034'e
bırakılması, periyodik yoklama olmaması (VolumeSource 3 sn yoklama + debounce ≤5 sn'yi karşılıyor), path modunda disk
adı = yol (T-007 kuralı) ve tmpfs kontrolünün olmaması kabul edilebilir.

**Sonraki görevlere aktarılacak notlar:**
- T-010: `LibrarySection`'ı sol gezinmeli iskelete bağla; `SettingsPage` yer tutucusunu ve `tst_Router`/`tst_ShellQa`'daki
  `librarySection` beklentisini güncelle.
- T-012: `scanRequested`/`statusChanged`'e bağlan; dosya varlığını yalnız `FolderStatus::Online`'da değerlendir
  (MissingOnDisk dahil değil). GNOME gvfs SMB yolları (`/run/user/…/gvfs`) LinuxVolumeSource'ta listelenmediği için kök
  diskin UUID'iyle kaydedilir ve paylaşım yokken MissingOnDisk olur: bu yüzden Online kuralı kritik.
- T-012/T-034: path modunda çevrimdışı klasörün bağlama noktası ayrıntısı (yukarıdaki minor). "Yeniden tara" ve
  "Bulunamayanları temizle" kartı + `rescanAll()`.
- Mimari doküman `Folders` satırı (`docs/04-architecture.md:249`) gerçek API ile güncellenmeli: `addFromUrl(url)`,
  `remove(id)`, `duplicateDiskName`, sinyaller `statusChanged`/`scanRequested`.
- `dlg_remove_text` numerus'a geçirilmeli (i18n.js ile birlikte).

**Kullanıcının dikkatine:**
- Profil/DB açılamazsa uygulama yalnızca stderr'e yazıp 1 ile çıkıyor: masaüstünden açan kullanıcı hiçbir şey görmez ve
  bu durumda `makara <video>` doğrudan oynatma da çalışmaz. Ürün dokümanında kural yok; bir hata penceresi (ya da DB'siz
  doğrudan oynatma) isteyip istemediğinize karar verin.
- `/tmp` (tmpfs) ve GNOME'un gvfs ile bağladığı ağ paylaşımları altındaki klasörler kök diskin kimliğiyle kaydedilir
  ("desteklenmeyen konum" kontrolü yok). Gerçek NAS kullanıyorsanız paylaşımı gvfs yerine fstab/`mount.cifs` ile bağlamak
  path modunu (Yolla tanınıyor) doğru tetikler.
- Yeni bağımlılık yok. 4 Lucide ikonu (folder-plus, trash-2, hard-drive, globe) Lucide 1.8.0'dan (ISC).
- Gerçek harici diskle elle doğrulama listesi (QA bölümü) hâlâ açık.

## Önceki görevlerden aktarılan notlar

- (T-007 review) `main.cpp`'deki geçici, yalnızca loglayan `LinuxVolumeSource` kaldırılmalı; tek örnek AppContext'te oluşturulmalı.
- (T-007 QA 1 / review) Path modunda bağlı olmayan ağ paylaşımının boş bağlama dizini Online sayılıyor; tarama her şeyi "Bulunamadı" yapabilir (US-021). Kural `FolderLocator::resolve` içinde: path modunda klasör yalnızca yol okunabilir **ve** onu kapsayan en uzun mount'un UUID'si yoksa Online; aksi halde Offline. Kabul kriteri + birim testi ekle.
- (T-007 QA 2 / review) `FolderService::addFolder`, `identifyPath`'e ve yinelenen klasör kontrolüne (`err_folder_dup`) `QFileInfo::canonicalFilePath()` vermeli (sembolik bağ üzerinden eklenen klasör kök diskin UUID'sini almasın). `FolderLocator.h:62-64` yorumuna bu ön koşulu yaz.
- (T-007 QA 3, opsiyonel) Klasör yolunun içine/üstüne başka bir disk bağlanırsa Offline (`FolderLocator.cpp:25-34`, `isHidden`). `tst_folder_locator_qa`'daki XFAIL düzeltilince XPASS verir, işareti kaldır.
- (T-007, opsiyonel) tmpfs gibi geçici konumlar için "desteklenmeyen konum" kontrolünü değerlendir; UUID karşılaştırmasını harfe duyarsız yapmak ucuz bir sağlamlaştırma.
- (T-008 review) `RouterRegistration` ve `WindowGeometryRegistration` içindeki `create()` fonksiyonlarını AppContext oluşturulunca `AppContext::current()`'e taşı.

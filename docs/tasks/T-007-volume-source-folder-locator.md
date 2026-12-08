# T-007: VolumeSource (mountinfo + libudev + POLLPRI) ve FolderLocator

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-033, US-023, US-021 (algılama ve durum mantığı; ADR-006)
- **Bağımlılık:** T-002

## Hedef
Bağlı dosya sistemlerini UUID, etiket ve bağlama noktasıyla listeleyen, değişikliği ≤5 sn içinde bildiren
`LinuxVolumeSource`'u ve kayıtlı bir kütüphane klasörünün durumunu (Online / Offline / MissingOnDisk / DuplicateUuid)
hesaplayan saf `FolderLocator` mantığını yaz. US-033'ün tüm durum kuralları burada birim testlidir.

## Kabul kriterleri
- [x] `MountInfoParser::parse(QString)` `/proc/self/mountinfo` satırlarını ayrıştırır (bağlama kimliği, `major:minor`, `root`, bağlama noktası, fs türü, kaynak; `\040` gibi kaçışlı boşluklar çözülür). `tests/fixtures/mountinfo/` altındaki en az 4 örnekle (ext4 harici disk `/media/u/Arsiv`, boşluklu etiket, btrfs alt birimleri `@`/`@home`, nfs/cifs paylaşımı, snap squashfs) test edilir.
- [x] Sistem/sanal dosya sistemleri (`proc, sysfs, tmpfs, devtmpfs, devpts, overlay, squashfs, cgroup, cgroup2, autofs, securityfs, pstore, bpf, tracefs, debugfs, mqueue, hugetlbfs, configfs, fusectl, fuse.portal, fuse.gvfsd-fuse, efivarfs, binfmt_misc, ramfs, nsfs`) listeden elenir.
- [x] `LinuxVolumeSource` kaynak cihazı `/dev/...` olan her bağlama için libudev ile `ID_FS_UUID` ve `ID_FS_LABEL` okur; libudev değer vermezse `/dev/disk/by-uuid` sembolik bağlarından çözer; ağ fs'leri (`nfs, nfs4, cifs, smb3, fuse.sshfs`) için UUID boş kalır. Entegrasyon testi gerçek makinede kök dosya sisteminin UUID'sini `findmnt -no UUID /` (ya da `/dev/disk/by-uuid`) ile aynı bulur.
- [x] Değişiklik bildirimi: `/proc/self/mountinfo` üzerinde `QSocketNotifier(Exception)` + 300 ms debounce + 3 sn periyodik yoklama; liste gerçekten değiştiğinde (ve yalnızca o zaman) `changed()` yayılır (birim test: aynı içerikle iki okumada sinyal yok).
- [x] `FolderLocator::resolve(folder, volumes, probe)` kuralları birim testlidir (FakeVolumeSource + sahte `FileSystemProbe`): (a) UUID bağlı ve klasör var → `Online`, `absPath = mountPoint + relPath`; (b) UUID bağlı değil → `Offline`; (c) eski bağlama noktasına farklı UUID'li disk bağlı → `Offline`; (d) UUID farklı bağlama noktasında → `Online`, `remounted=true`, `previousPath` dolu; (e) UUID bağlı ama göreli klasör yok → `MissingOnDisk`; (f) aynı UUID iki farklı cihazda → `DuplicateUuid`; (g) aynı cihazın iki bağlaması (btrfs/bind) → çakışma DEĞİL; (h) `path` modunda yol erişilebilir → `Online`, değil → `Offline`.
- [x] Klasör eklerken kimlik çıkarma: `identifyPath(absPath, volumes)` en uzun önekli bağlama noktasını bulur, `rel_path = fsRoot + (absPath - mountPoint)` hesaplar; UUID yoksa `path` modu döner. Btrfs alt birimi örneğinde (`/home` = `@home`) doğru `rel_path` üretilir (birim test).
- [x] Disk adı kuralı birim testlidir: etiket varsa etiket; yoksa bağlama noktasının son bileşeni; bağlama noktası `/` ise `qtTrId("system_disk")` ("Sistem diski"/"System disk"); `path` modunda klasör yolu.
- [x] `tests/support/FakeVolumeSource` volume listesini programatik değiştirip `changed()` yayar; kendi birim testi vardır.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Uygulama açıkken harici USB diski tak/çıkar: `QT_LOGGING_RULES=makara.volume.debug=true` logunda ≤5 sn içinde değişiklik ve UUID görünür.

## Teknik notlar
- ADR-006. libudev: `udev_new`, `udev_device_new_from_devnum(udev, 'b', st_rdev)`, `udev_device_get_property_value(dev, "ID_FS_UUID")`; `pkg_check_modules(UDEV REQUIRED IMPORTED_TARGET libudev)`.
- Btrfs'te mountinfo `major:minor` anonim (0:NN) olabilir; cihaz kimliği için kaynak yolun `stat().st_rdev`'i kullanılır.
- `FileSystemProbe` arayüzü: `exists(path)`, `isReadableDir(path)` — testte sahte.
- `system_disk` yeni bir çeviri kimliğidir; `.ts`'e TR+EN ekle.

## Muhtemel dosyalar
- `src/core/MountInfoParser.{h,cpp}`
- `src/platform/VolumeSource.h`
- `src/platform/LinuxVolumeSource.{h,cpp}`
- `src/platform/FolderLocator.{h,cpp}`
- `src/platform/FileSystemProbe.h`
- `tests/support/FakeVolumeSource.{h,cpp}`
- `tests/fixtures/mountinfo/*.txt`
- `tests/unit/tst_mountinfo_parser.cpp`
- `tests/unit/tst_folder_locator.cpp`
- `tests/integration/tst_linux_volume_source.cpp`

---
## Developer notları
**Ne yapıldı**
- `src/core/MountInfoParser.{h,cpp}` (makara_core, yalnızca Qt Core): `parse()` (id, parent, major:minor, root,
  bağlama noktası, fs türü, kaynak; isteğe bağlı alanlar atlanır, bozuk satırlar sessizce geçilir), `unescape()`
  (`\NNN` sekizlik kaçışlar bayt olarak çözülür, UTF-8 okunur), `isSystemFsType()` (kriterdeki 25 tür),
  `isNetworkFsType()` (nfs, nfs4, cifs, smb3, fuse.sshfs), `userMounts()` (sistem fs'lerini eler, sırayı korur).
- `src/platform/VolumeSource.h`: `MountedVolume` (ADR-006 alanları + `operator==`) ve `VolumeSource` arayüzü.
- `src/platform/LinuxVolumeSource.{h,cpp}`: mountinfo fd'si açık tutulur, `QSocketNotifier(Exception)` (POLLPRI) →
  bildirici kapatılır → 300 ms debounce → yeniden okuma → bildirici açılır; 3 sn periyodik okuma. Ham tablo aynıysa
  hiçbir şey yapılmaz; liste farklıysa (ve yalnızca o zaman) `changed()`. `/dev/...` kaynaklarında `stat().st_rdev`
  → devNum (btrfs anonim 0:NN sorunu), libudev `ID_FS_UUID` + `ID_FS_LABEL_ENC` (çözülmüş; yoksa `ID_FS_LABEL`),
  boş kalırsa `/dev/disk/by-uuid` ve `/dev/disk/by-label` sembolik bağları. Ağ fs'leri ve `/dev` dışı kaynaklar: UUID
  boş. Süreler, dosya yolu, udev kullanımı ve cihaz tanıma (`identify`) `Options` ile enjekte edilir.
  Log kategorisi `makara.volume` (`src/platform/VolumeLog.{h,cpp}`): debug'da "volume mounted/gone: <yol> (fs, cihaz,
  uuid, label)" ve "mount table event".
- `src/platform/FileSystemProbe.h`: arayüz + `RealFileSystemProbe` (QFileInfo).
- `src/platform/FolderLocator.{h,cpp}`: `resolve()`, `identifyPath()`, `diskName()`, `isPathWithin()` (bileşen
  bazlı önek). Kurallar başlıkta belgeli. Disk adı `qtTrId("system_disk")` kullanır.
- `tests/support/FakeVolumeSource.{h,cpp}` (makara_test_fakes): `setVolumes/mount/unmount/clear`, yalnızca gerçek
  değişiklikte `changed()`; `volume()` / `share()` yardımcıları.
- Testler (hepsi yeni):
  - `tests/unit/tst_mountinfo_parser.cpp` (unit, 5 fixture: `tests/fixtures/mountinfo/{ext4_external,label_with_space,
    btrfs_subvolumes,network_shares,snap_squashfs}.txt`), kaçış tablosu, sistem fs türleri tablosu, bozuk satırlar.
  - `tests/unit/tst_folder_locator.cpp` (unit): (a)–(h) kuralları + btrfs/bind/overmount/başka alt birim, `identifyPath`
    tablosu (btrfs `@home` → `/@home/u/Filmler`), gidiş-dönüş, disk adı kuralı, `system_disk` TR/EN.
  - `tests/unit/tst_fake_volume_source.cpp` (unit).
  - `tests/unit/tst_linux_volume_source_refresh.cpp` (unit; geçici dosya + sahte `identify`): aynı içerikle iki
    okumada sinyal yok, yalnızca sistem fs değişiminde sinyal yok, debounce birleştirme, periyodik okuma, eksik dosya,
    ağ fs'inde UUID yok, `decodeUdevString`.
  - `tests/integration/tst_linux_volume_source.cpp` (integration, gerçek makine): kök fs UUID'si libudev ile ve
    by-uuid yedeğiyle `findmnt -no UUID /` ile aynı; kaynak ağacı için identifyPath → resolve gidiş-dönüşü; **POLLPRI uçtan
    uca:** test kendini `unshare -rm` ile özel kullanıcı+bağlama ad alanında yeniden çalıştırır, kaynak ağacını
    `build/dev/tests/volume-ns-XXXXXX`'e bind-mount eder (yalnızca o süreç görür; periyodik okuma kapalı) → `changed()`
    ≤5 sn, umount'ta tekrar. Kullanıcı ad alanı yoksa QSKIP; kök blok cihazı değilse (container) tüm test QSKIP.

**Değişen dosyalar:** `src/CMakeLists.txt` (MountInfoParser → makara_core; platform dosyaları + `PkgConfig::UDEV`
→ makara_services), `tests/CMakeLists.txt` (FakeVolumeSource + 5 test), `src/app/main.cpp` (bir `LinuxVolumeSource` örneği: yalnızca
değişiklikleri loglar; elle doğrulama "uygulama açıkken" istediği için. Klasör durumlarına bağlanması T-009'da).
Diğerleri yeni dosya.

**Bağımlılık:** `libudev` (pkg-config `libudev`, `IMPORTED_TARGET GLOBAL`: testler başka dizinden makara_services'e
bağlandığı için). Paket (`libudev-dev`) CLAUDE.md kurulum listesinde ve THIRD_PARTY.md'de zaten vardı.

**Sapmalar / varsayımlar**
- `system_disk` çeviri kimliği `.ts` dosyalarında (TR "Sistem diski", EN "System disk") ve i18n.js'te **zaten vardı**;
  `.ts`'e ekleme gerekmedi (eklenen kopyayı lupdate ile geri aldım; `.ts` dosyaları değişmedi).
- Mimari dokümandaki serbest fonksiyon `resolveFolder(...)` yerine görev dosyasındaki `FolderLocator::resolve(...)`
  (statik) kullanıldı. İsteğe bağlı 4. parametre `std::optional<VolumeRecord> lastSeen` yalnızca çevrimdışı klasörün
  disk adını (son görülen etiket / bağlama noktası) vermek için; yoksa disk adı son bilinen klasör yoludur.
- `FolderResolution`'a `mountPoint` ve `label` alanları eklendi (FolderService'in `volumes` tablosunu güncellemesi için).
- Aynı cihazın birden fazla bağlaması: `relPath`'i kapsayan en özgül `fsRoot` seçilir; eşitlikte son bilinen yolu veren
  bağlama tercih edilir. Dosya sistemi bağlı ama klasörü içeren alt birim/bind bağlı değilse → `Offline`
  (`MissingOnDisk` değil; içerik erişilemez, kayıt değerlendirilmez). Aynı bağlama noktasına sonradan başka bir
  bağlama yapılmışsa alttaki gizli sayılır → `Offline`.
- Çakışma kimliği `devNum` (0 ise `device` dizgesi). UUID karşılaştırması büyük/küçük harf duyarlı (değerler aynı
  kaynaktan, libudev'den gelir).
- `MissingOnDisk`/`Online` için `isReadableDir` kullanılır; `FileSystemProbe::exists` arayüzde var ama FolderLocator
  kullanmıyor (dosya düzeyi kontroller için).
- `CorePlaceholder.cpp` kaldırılmadı: `tests/integration/tst_lint_tools.sh` bu dosyaya kasıtlı biçim hatası
  ekleyerek çalışıyor (bkz. takip işi).

**Önerilen takip işi**
- `CorePlaceholder.cpp`'yi kaldırıp `tst_lint_tools.sh`'i gerçek bir core dosyasına (ör. `MountInfoParser.cpp`) taşımak.
- `identifyPath` sistem fs'leri elenmiş listeyle çalıştığı için tmpfs üzerindeki bir yol (ör. `/tmp/x`) kök diskte
  sanılır (uuid modu). Kütüphane için gerçekçi değil; istenirse FolderService eklerken "desteklenmeyen konum" kontrolü
  yapabilir.
- Path modu: ağ paylaşımı bağlı değilken boş bağlama noktası dizininin kendisi kütüphane klasörü olarak eklenmişse
  dizin "okunabilir" göründüğünden `Online` sayılır (kural (h) bunu öngörüyor). FolderService path modunda klasörün
  bağlı bir ağ fs'i altında olduğunu da doğrulayabilir (US-021 güvenliği için).

**Elle doğrulama adımları (QA/kullanıcı)**
1. `QT_LOGGING_RULES="makara.volume.debug=true" ./build/dev/makara` başlat; logda mevcut diskler "volume: ..." satırları
   olarak UUID ve etiketiyle görünür.
2. Harici USB diski tak (GNOME otomatik bağlar): ≤5 sn içinde "mount table event" ve
   "volume mounted: /media/<kullanıcı>/<Etiket> (… uuid=…, label="…")".
3. Diski Dosyalar'dan çıkar: ≤5 sn içinde "volume gone: …".
4. Boşluklu/Türkçe etiketli bir diskte etiketin doğru göründüğünü kontrol et (`ID_FS_LABEL_ENC` çözümü).

**Komutlar ve sonuç:** `cmake --build --preset dev` uyarısız; `ctest --preset dev` 46/46 geçti (yeni 5 test dahil);
`tools/lint.sh` temiz.

## QA sonucu
**Sonuç:** PASS (bulgular aşağıda; hiçbiri T-007 kabul kriterini bozmuyor, 2'si T-009 için önkoşul niteliğinde)

**Komut:**
- `cmake --build --preset dev` → uyarısız.
- `ctest --preset dev` → 47/48. Düşen tek test `tst_lint_tools`'tu; nedeni QA'nın eklediği `tst_folder_locator_qa.cpp`'nin henüz
  clang-format'tan geçmemiş olmasıydı (uygulama kodu kaynaklı değil). Dosya biçimlendirildi ve `ctest --preset dev -R "tst_lint_tools|_qa"`
  ile yeniden koşuldu → 6/6. Sonuç: **48/48** (developer'ın 46'sı + QA'nın 2 yeni testi).
- `tools/lint.sh` → temiz (biçimlendirmeden sonra).

| Kriter | Sonuç | Test |
|---|---|---|
| MountInfoParser: alanlar, `\040` kaçışları, 5 fixture | PASS | `tst_mountinfo_parser` (incelendi; satır sonundaki kaçış ve UTF-8 ham bayt durumları kapsanıyor) |
| Sistem/sanal fs'lerin elenmesi (25 tür) | PASS | `tst_mountinfo_parser::systemFsTypes`, `tst_linux_volume_source::watchesTheRealMountTable` |
| libudev UUID/etiket, by-uuid yedeği, ağ fs'inde UUID yok, kök UUID = `findmnt` | PASS | `tst_linux_volume_source`, `tst_linux_volume_source_refresh::networkFileSystemsGetNoUuid`, **QA:** `tst_linux_volume_source_qa::matchesLsblk` (libudev + /dev/disk yedeği; bu makinedeki tüm blok bağlamaları `lsblk -J` ile birebir) |
| Değişiklik bildirimi (POLLPRI + 300 ms + 3 sn, yalnızca gerçek değişimde `changed()`) | PASS | `tst_linux_volume_source_refresh`, `tst_linux_volume_source::mountTableEventWithinFiveSeconds` (`unshare -rm` ile gerçek bind-mount) |
| resolve (a) Online + absPath | PASS | `tst_folder_locator`, **QA:** `realWorldUuidShapesRoundTrip`, `unicodeAndSpacesRoundTrip` |
| resolve (b) UUID yok → Offline | PASS | `tst_folder_locator`, **QA:** `offlineFolderIsNeverMissingOnDisk` (6 senaryo, "her dizin var" diyen sahte probe ile) |
| resolve (c) eski yolda farklı UUID → Offline | PASS | `tst_folder_locator`, **QA:** `offlineFolderIsNeverMissingOnDisk` (aynı etiketli başka disk, ağ paylaşımı, UUID'siz cihaz) |
| resolve (d) farklı bağlama noktası → Online, remounted, previousPath | PASS | `tst_folder_locator`, **QA:** `remountedWhileAnotherDiskTookTheOldPath` (US-033 senaryo 1+5 birlikte), `trailingSlashInLastPathIsNotARemount` |
| resolve (e) göreli klasör yok → MissingOnDisk | PASS | `tst_folder_locator::missingOnDiskWhenFolderGone` |
| resolve (f) aynı UUID iki cihazda → DuplicateUuid | PASS | `tst_folder_locator`, **QA:** `duplicateUuidEvenIfFolderMissingEverywhere` |
| resolve (g) aynı cihazın iki bağlaması çakışma değil | PASS | `tst_folder_locator::sameDeviceMountedTwiceIsNotAConflict`, `bindMounts...` |
| resolve (h) path modu | PASS | `tst_folder_locator::pathMode` (bkz. bulgu 1) |
| identifyPath: en uzun önek, btrfs `@home` rel_path, UUID yoksa path modu | PASS | `tst_folder_locator::identifyPath*`, **QA:** `siblingMountPointWithCommonPrefix`, `tst_linux_volume_source_qa::everyMountPointResolvesBack` |
| Disk adı kuralı + `system_disk` TR/EN | PASS | `tst_folder_locator::diskName`, `systemDiskNameIsTranslated` |
| FakeVolumeSource + kendi birim testi | PASS | `tst_fake_volume_source` |

**Gerçek harici disk ("Elements") karşılaştırması (yalnızca okuma):** `lsblk -f` / `findmnt` / `udevadm info`:
`/dev/sda1`, `ntfs3`, UUID `0123456789ABCDEF`, etiket `Elements`, bağlama noktası `/run/media/enes/Elements`.
`LinuxVolumeSource` hem libudev hem `/dev/disk/by-uuid`+`by-label` yedeğiyle aynı UUID/etiketi buldu; `/` (ext4, küçük harf UUID)
ve `/boot/efi` (vfat, `0162-6D38`, büyük harf) da `lsblk` ile birebir. Klasör kimliği `identifyPath → resolve` gidiş-dönüşünde Online.

**Varsayımların değerlendirmesi:**
- *Bağlı ama alt birim/bind'e ulaşılamayan klasör → Offline:* ürün kurallarıyla uyumlu. Online olmayan her durumda kayıt silinmez/"Bulunamadı"
  işaretlenmez (US-021/US-030); "Klasör diskte bulunamadı" demek yanıltıcı olurdu. Kabul.
- *En özel fsRoot kazanır:* doğru; aynı yolu veren bağlamalar arasında son bilinen yol tercih ediliyor, gereksiz "remounted" yok. Kabul.
- *UUID büyük/küçük harf duyarlı:* bu makinede NTFS (`0123456789ABCDEF`) ve vfat (`0162-6D38`) büyük harf, ext4 küçük harf; udev
  `ID_FS_UUID`, `/dev/disk/by-uuid` adı (`ID_FS_UUID_ENC`) ve `lsblk` üçü de aynı biçimi veriyor. UUID her zaman aynı kaynaktan
  (LinuxVolumeSource) gelip kaydedildiği için pratikte sorun yok. Yalnızca UUID ileride başka bir kaynaktan (elle giriş, başka araç) gelirse
  risk doğar; ucuz bir sağlamlaştırma olarak `Qt::CaseInsensitive` karşılaştırma önerilir (engelleyici değil).

**Bulunan hatalar / riskler (önem sırasıyla):**
1. **Orta (T-009 önkoşulu, US-021/US-030/NFR-06): path modunda klasörün kendisi bir ağ paylaşımının bağlama noktasıysa**, paylaşım bağlı
   değilken boş bağlama dizini "okunabilir dizin" olduğundan `resolve()` **Online** döner. T-009 bu durumda tarama yaparsa tüm öğeler
   "Bulunamadı" işaretlenir. Yeniden üretme: `pathFolder("/mnt/nas")`, volumes = `[]`, probe `/mnt/nas`'ı dizin olarak görür → `Online`.
   Beklenen: Offline (erişilemeyen klasör). Kural (h) metni bunu Online sayıyor, bu yüzden T-007 için FAIL değil; ama FolderService
   path modunda "klasör ekleme anındaki bağlama noktası hâlâ bağlı mı" kontrolünü yapmalı (developer da takip işi olarak not etmiş).
2. **Düşük-orta (T-009 önkoşulu): `identifyPath` yolu kanonikleştirmiyor (sembolik bağ çözülmüyor).** Kullanıcı klasörü `/home/u/Arsiv`
   gibi harici diske işaret eden bir sembolik bağ üzerinden seçerse kimlik kök diskin UUID'si + `/home/u/Arsiv` olur; disk çıkarıldığında ya da
   farklı yola bağlandığında klasör Offline/Online yerine **MissingOnDisk** görünür (US-033 kuralı fiilen işlemez; kayıt silinmez).
   Öneri: FolderService `identifyPath`'e `QFileInfo::canonicalFilePath()` vermeli ya da `identifyPath` kendisi kanonikleştirmeli.
3. **Düşük: klasör yolunun üzerine/üst dizinine (disk bağlama noktasının altında) başka bir disk bağlanırsa algılanmıyor.** Disk A
   `/media/u/Arsiv`'te, disk B `/media/u/Arsiv/Filmler`'e bağlı → A'nın `/Filmler` klasörü **Online** çözülür ve B'nin dosyalarını gösterir
   (US-033 sn.5'in ruhu: "o diskteki dosyalar bu klasöre eklenmez"). `isHidden()` yalnızca aynı bağlama noktasını kontrol ediyor.
   GNOME otomatik bağlamasında gerçekleşmez; elle mount gerekir. Test: `tst_folder_locator_qa::foreignMountInsideFolderPathIsNotOnline`
   (`QEXPECT_FAIL` ile belgelendi; düzeltilince XPASS verip uyaracak).
4. **Bilgi:** `/tmp` gibi tmpfs üzerindeki yollar kök diskte sanılıyor (developer notu); kütüphane için gerçekçi değil.

**QA'nın eklediği testler:**
- `tests/unit/tst_folder_locator_qa.cpp` (unit, 19 durum; 1 XFAIL = bulgu 3)
- `tests/integration/tst_linux_volume_source_qa.cpp` (integration, salt okunur `lsblk` karşılaştırması + tüm bağlama noktalarının gidiş-dönüşü)
- `tests/CMakeLists.txt`: iki test kaydı eklendi.

**Elle doğrulama (kullanıcı):**
- [ ] Uygulama açıkken "Elements" diskini Dosyalar'dan çıkar: `QT_LOGGING_RULES="makara.volume.debug=true" ./build/dev/makara` logunda
  ≤5 sn içinde "volume gone: /run/media/enes/Elements (ntfs3, /dev/sda1, uuid=0123456789ABCDEF, label="Elements")".
- [ ] Diski yeniden tak: ≤5 sn içinde "mount table event" ve "volume mounted: …" aynı UUID/etiketle.
- [ ] (İsteğe bağlı) Diski farklı yola bağla (`udisksctl` yerine elle `sudo mount /dev/sda1 /mnt/x`): logda yeni bağlama noktası, aynı UUID.
- [ ] (İsteğe bağlı) Boşluklu/Türkçe etiketli bir diskte etiketin doğru çözüldüğünü gör (`ID_FS_LABEL_ENC`).

## Review sonucu
**Sonuç:** APPROVE

Doğrulama (reviewer, 2026-12-08): `cmake --build --preset dev` uyarısız; `ctest --preset dev` 48/48; `tools/lint.sh` temiz;
`tst_linux_volume_source` bu makinede `unshare -rm` dalı dahil 8/8 PASS (atlama yok); `build/dev/tests/` altında artık
`volume-ns-*` dizini kalmıyor.

Genel değerlendirme: kapsam görevle birebir; tüm kabul kriterleri karşılanmış ve anlamlı testlerle doğrulanıyor.
`MountInfoParser` `src/core/`'da ve yalnızca Qt Core kullanıyor. Dış dünya arayüz arkasında: `VolumeSource`,
`FileSystemProbe`, `Options::identify`. Süreler (`debounce`, `pollInterval`) enjekte ediliyor. Arşive yazma yok, gizli bilgi
yok, ağ isteği yok. `FolderLocator` hiçbir durumda Offline/DuplicateUuid'i MissingOnDisk'e düşürmüyor (US-021/US-030
güvencesi QA testleriyle kilitli).

**Bulgular:**
- [minor] `src/platform/FolderLocator.cpp:84-88` (QA bulgusu 1): path modunda bağlı olmayan ağ paylaşımının boş bağlama
  dizini `Online` sayılıyor. Kural (h) metne göre doğru uygulanmış, bu yüzden T-007 kriteri bozulmuyor. Ancak tarama
  (T-009/T-012) bağlandığında tüm öğeleri "Bulunamadı" yapabilir (US-021). Henüz tüketen kod olmadığı için şimdi zarar yok.
  → Çözüm durum mantığına aittir; FolderService'e değil, **`FolderLocator::resolve`'a** yazılmalı. Şema değişikliği gerektirmeyen
  saf öneri: path modunda `Online` yalnızca yol okunabilir **ve** `volumes` içinde yolu kapsayan en uzun önekli bağlama
  UUID'siz ise (yani `identifyPath(relPath, volumes).mode == Path` hâlâ geçerliyse). Paylaşım bağlı değilken yol kök diske
  düşer, kök diskin UUID'si vardır, sonuç `Offline` olur. T-009'da kabul kriteri ve birim testiyle yapılmalı (aşağıdaki nota bakın).
- [minor] `src/platform/FolderLocator.cpp:157-160` (QA bulgusu 2): `identifyPath` sembolik bağları çözmüyor. Bilinçli
  bir tercih: `identifyPath` saftır ve G/Ç yapmaz; bu yüzden **T-009'a bırakıldı**. Kanonikleştirme G/Ç gerektirir ve
  çağıranın işidir: `FolderService::addFolder`, `identifyPath`'e `QFileInfo::canonicalFilePath()` vermeli (boş dönerse
  "klasör okunamıyor" hatası). → T-009'a kabul kriteri olarak eklenmeli. Ayrıca `FolderLocator.h:62-64` yorumuna "absPath
  kanonik olmalı (sembolik bağsız)" ön koşulu yazılabilir (nit).
- [minor] `src/platform/FolderLocator.cpp:25-34` (QA bulgusu 3, `tst_folder_locator_qa::foreignMountInsideFolderPathIsNotOnline`
  XFAIL): `isHidden` yalnızca aynı bağlama noktasını kontrol ediyor. Klasör yolunun içine, yani diskin bağlama noktasının
  altına yapılan yabancı bir bağlama algılanmıyor. GNOME otomatik bağlamasında oluşmaz, elle mount gerekir. → Düzeltme ucuz
  ve saf: seçilen `best`'ten sonra gelen, farklı `deviceKey`'li ve bağlama noktası `bestPath`'i kapsayan (`isPathWithin(bestPath, mp)`)
  ama `volume.mountPoint`'ten daha derin olan bir bağlama varsa sonuç `Offline` olmalı. FolderLocator'a dokunulan ilk görevde
  (T-009) yapılabilir. XFAIL düzeltmede XPASS verip uyaracağı için unutulma riski düşük.
- [minor] `tests/integration/tst_linux_volume_source.cpp:154-166`: SKIP koşulu yalnızca "çocuk süreç başladı mı" işaretine
  bakıyor ve işaret `mount --bind`'dan **önce** basılıyor. Kullanıcı ad alanının oluşturulabildiği ama bağlamanın reddedildiği
  ortamlarda (AppArmor `apparmor_restrict_unprivileged_userns=1` ile yetkisiz profile düşen süreçler, bazı CI çekirdekleri)
  test SKIP yerine FAIL olur. Bu makinede sysctl=1 olmasına rağmen geçiyor. → Çocukta `mount` başarısızsa ayrı bir işaret basıp
  çıkılmalı, ebeveyn bunu görünce `QSKIP` etmeli; ya da "başladı" işareti başarılı bağlamadan sonra basılmalı. Güvenlik
  açısından sorun yok: `unshare -m` varsayılan olarak `--propagation private`; `-r` gerçek yetki vermez; bağlama ad alanıyla
  birlikte ölür. Docker gibi `unshare`'in kendisinin engellendiği ortamlarda işaret basılmaz ve doğru biçimde SKIP olur.
- [nit] `src/platform/FolderLocator.cpp:94`: UUID karşılaştırması harfe duyarlı. Değerler hep aynı kaynaktan (udev /
  by-uuid) geldiği için bugün doğru. Ucuz sağlamlaştırma olarak `QString::compare(..., Qt::CaseInsensitive)` kullanılabilir
  (vfat/NTFS büyük harf, ext4 küçük harf). Geri göndermeyi gerektirmez.
- [nit] `src/platform/LinuxVolumeSource.cpp:175-177`: ham tablo aynıysa udev yeniden sorulmuyor.
  Bağlıyken etiket değişirse (`e2label`/`fatlabel`) bu yeni bir bağlamaya kadar görünmez. Kabul edilebilir; bilgi için.
- [nit] `src/platform/LinuxVolumeSource.cpp` `refresh()`: uyarıdaki `qt_error_string(errno)`, `QFile` yolunda başka bir çağrıyla
  ezilmiş olabilir. Yalnızca log doğruluğunu etkiler.
- [nit] `src/platform/LinuxVolumeSource.cpp` `decodeUdevString`: `QByteArray::toInt(…,16)` işaret ve boşluk kabul eder
  (`\x-1` → 0xFF). udev bunu üretmez; etkisi yok.

**Kullanıcının dikkatine:**
- Yeni bağlantı bağımlılığı: `libudev` (pkg-config, `IMPORTED_TARGET GLOBAL`). Paket CLAUDE.md'de ve THIRD_PARTY.md'de zaten
  vardı; yeni apt paketi gerekmiyor.
- Tasarımdan küçük sapmalar (makul, kabul): mimari dokümandaki `resolveFolder(...)` yerine `FolderLocator::resolve(...)` statik
  metodu; isteğe bağlı `lastSeen` parametresi; `FolderResolution`'a `mountPoint`/`label` alanları. `docs/04-architecture.md`
  bir sonraki güncellemede bu adla hizalanabilir.
- `src/app/main.cpp:59-61` kapsamda: elle doğrulama "uygulama açıkken" log istiyor ve henüz AppContext yok (`src/app/`'de
  bulunmuyor). Geçici bir kurulum; T-009'da AppContext'e taşınmalı (aşağıdaki nota bakın).
- Teknik borç: `CorePlaceholder.cpp` hâlâ duruyor (`tst_lint_tools.sh` bağımlılığı). Developer'ın takip önerisi geçerli.
- Elle doğrulama (USB diski tak/çıkar, ≤5 sn log) kullanıcıda bekliyor.

### Sonraki görevlere aktarılacak notlar
- **T-009 (FolderService):**
  1. `LinuxVolumeSource` tek örnek olarak AppContext'te (composition root) oluşturulmalı; `main.cpp:59-61`'deki geçici örnek
     kaldırılmalı. İki örnek olursa mountinfo iki kez izlenir ve iki ayrı liste oluşur.
  2. Kabul kriteri: path modunda, klasörü kapsayan ağ paylaşımı bağlı değilken (boş bağlama dizini) durum `Offline`
     olmalı ve tarama tetiklenmemeli. Mantık `FolderLocator::resolve` içinde olmalı (yukarıdaki minor bulgu 1), birim testi
     `tst_folder_locator`'a eklenmeli.
  3. Kabul kriteri: `addFolder`, `identifyPath`'e kanonik yol (`QFileInfo::canonicalFilePath()`) verir. Sembolik bağ üzerinden
     seçilen harici disk klasörü, kök diskin değil harici diskin UUID'siyle kaydedilir. Yinelenen klasör (`err_folder_dup`)
     kontrolü de kanonik yol üzerinden yapılır.
  4. İsteğe bağlı: iç içe yabancı bağlama → `Offline` (minor bulgu 3; XFAIL testi XPASS olunca `QEXPECT_FAIL` kaldırılır).
  5. `/tmp` gibi tmpfs yollar kök diskte sanılıyor (sistem fs'leri elendiği için). "Desteklenmeyen konum" kontrolü düşünülebilir.
- **T-012 (ScanService):** "Bulunamadı" işaretlemesi yalnızca `FolderStatus::Online` için yapılmalı ve tarama başlamadan
  hemen önce durum yeniden çözülmeli (disk tarama sırasında çıkarılabilir).
- **Test altyapısı:** `tst_linux_volume_source` SKIP koşulu sağlamlaştırılmalı (minor bulgu 4). Bu makinede şu an gerekli değil.

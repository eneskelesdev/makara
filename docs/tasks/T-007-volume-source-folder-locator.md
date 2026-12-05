# T-007: VolumeSource (mountinfo + libudev + POLLPRI) ve FolderLocator

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-033, US-023, US-021 (algılama ve durum mantığı; ADR-006)
- **Bağımlılık:** T-002

## Hedef
Bağlı dosya sistemlerini UUID, etiket ve bağlama noktasıyla listeleyen, değişikliği ≤5 sn içinde bildiren
`LinuxVolumeSource`'u ve kayıtlı bir kütüphane klasörünün durumunu (Online / Offline / MissingOnDisk / DuplicateUuid)
hesaplayan saf `FolderLocator` mantığını yaz. US-033'ün tüm durum kuralları burada birim testlidir.

## Kabul kriterleri
- [ ] `MountInfoParser::parse(QString)` `/proc/self/mountinfo` satırlarını ayrıştırır (bağlama kimliği, `major:minor`, `root`, bağlama noktası, fs türü, kaynak; `\040` gibi kaçışlı boşluklar çözülür). `tests/fixtures/mountinfo/` altındaki en az 4 örnekle (ext4 harici disk `/media/u/Arsiv`, boşluklu etiket, btrfs alt birimleri `@`/`@home`, nfs/cifs paylaşımı, snap squashfs) test edilir.
- [ ] Sistem/sanal dosya sistemleri (`proc, sysfs, tmpfs, devtmpfs, devpts, overlay, squashfs, cgroup, cgroup2, autofs, securityfs, pstore, bpf, tracefs, debugfs, mqueue, hugetlbfs, configfs, fusectl, fuse.portal, fuse.gvfsd-fuse, efivarfs, binfmt_misc, ramfs, nsfs`) listeden elenir.
- [ ] `LinuxVolumeSource` kaynak cihazı `/dev/...` olan her bağlama için libudev ile `ID_FS_UUID` ve `ID_FS_LABEL` okur; libudev değer vermezse `/dev/disk/by-uuid` sembolik bağlarından çözer; ağ fs'leri (`nfs, nfs4, cifs, smb3, fuse.sshfs`) için UUID boş kalır. Entegrasyon testi gerçek makinede kök dosya sisteminin UUID'sini `findmnt -no UUID /` (ya da `/dev/disk/by-uuid`) ile aynı bulur.
- [ ] Değişiklik bildirimi: `/proc/self/mountinfo` üzerinde `QSocketNotifier(Exception)` + 300 ms debounce + 3 sn periyodik yoklama; liste gerçekten değiştiğinde (ve yalnızca o zaman) `changed()` yayılır (birim test: aynı içerikle iki okumada sinyal yok).
- [ ] `FolderLocator::resolve(folder, volumes, probe)` kuralları birim testlidir (FakeVolumeSource + sahte `FileSystemProbe`): (a) UUID bağlı ve klasör var → `Online`, `absPath = mountPoint + relPath`; (b) UUID bağlı değil → `Offline`; (c) eski bağlama noktasına farklı UUID'li disk bağlı → `Offline`; (d) UUID farklı bağlama noktasında → `Online`, `remounted=true`, `previousPath` dolu; (e) UUID bağlı ama göreli klasör yok → `MissingOnDisk`; (f) aynı UUID iki farklı cihazda → `DuplicateUuid`; (g) aynı cihazın iki bağlaması (btrfs/bind) → çakışma DEĞİL; (h) `path` modunda yol erişilebilir → `Online`, değil → `Offline`.
- [ ] Klasör eklerken kimlik çıkarma: `identifyPath(absPath, volumes)` en uzun önekli bağlama noktasını bulur, `rel_path = fsRoot + (absPath - mountPoint)` hesaplar; UUID yoksa `path` modu döner. Btrfs alt birimi örneğinde (`/home` = `@home`) doğru `rel_path` üretilir (birim test).
- [ ] Disk adı kuralı birim testlidir: etiket varsa etiket; yoksa bağlama noktasının son bileşeni; bağlama noktası `/` ise `qtTrId("system_disk")` ("Sistem diski"/"System disk"); `path` modunda klasör yolu.
- [ ] `tests/support/FakeVolumeSource` volume listesini programatik değiştirip `changed()` yayar; kendi birim testi vardır.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

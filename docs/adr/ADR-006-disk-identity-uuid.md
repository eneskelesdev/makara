# ADR-006: Harici disk kimliği: /proc/self/mountinfo + libudev UUID, değişiklik bildirimi, yolla tanıma yedeği

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
US-033: Kütüphane klasörü dosya sisteminin kimliği (UUID) + dosya sistemi içindeki göreli yol ile tanınmalı. Disk
başka bir yola bağlansa da kayıtlar korunmalı; eski yola başka disk bağlanırsa klasör çevrimdışı kalmalı; aynı UUID'li
iki dosya sistemi aynı anda bağlıysa çakışma uyarısı verilmeli; UUID'i olmayan konumlar (ağ paylaşımı) yolla tanınmalı.
US-023: Takma/çıkarma ≤5 sn içinde algılanmalı. Uygulama diski kendisi bağlamaz (PRD varsayım 3).
Makinede `udisks2` kurulu ve çalışıyor; `/dev/disk/by-uuid` mevcut.

Seçenekler:
- **UDisks2 D-Bus (QtDBus):** Blok cihaz başına `IdUUID`, `IdLabel`, `MountPoints` ve değişiklik sinyalleri verir.
  Ancak ObjectManager `a{oa{sa{sv}}}` ayrıştırması, byte-array mount point'ler ve async D-Bus kodu karmaşık; udisksd
  olmayan ortamda (test, container) çalışmaz.
- **`/dev/disk/by-uuid` sembolik bağları:** Basit ama aynı UUID'li iki cihaz olduğunda udev yalnızca birine bağ
  oluşturur → çakışma (US-033 kriteri) algılanamaz.
- **`QStorageInfo::mountedVolumes()`:** Bağlama noktası, cihaz, etiket verir; UUID ve btrfs alt birim kökünü vermez.
- **`/proc/self/mountinfo` + libudev:** mountinfo her bağlama için kaynak cihaz, dosya sistemi içi kök (`root` alanı;
  btrfs alt birimi / bind mount), bağlama noktası, fs türü verir. libudev (`udev_device_new_from_devnum`) her blok
  cihazın `ID_FS_UUID` ve `ID_FS_LABEL` özelliklerini kararlı bir API ile verir; aynı UUID'li iki cihaz ayrı ayrı görünür.

## Karar
**`/proc/self/mountinfo` + libudev** kullanılır, arkasında test edilebilir bir soyutlama vardır:

1. **`VolumeSource` arayüzü** (`src/platform/VolumeSource.h`):
   `QList<MountedVolume> volumes()` + `changed()` sinyali.
   `MountedVolume { QString uuid /*boş = yok*/; QString label; QString mountPoint; QString fsRoot /*mountinfo root*/;
   QString device; dev_t devNum; QString fsType; }`
   - Gerçek: `LinuxVolumeSource` → mountinfo ayrıştırır (`MountInfoParser`, saf fonksiyon, fixture metinle test edilir);
     kaynak `/dev/...` ise `stat()` → `st_rdev` → libudev → `ID_FS_UUID`, `ID_FS_LABEL`. Sanal/sistem fs'leri
     (`proc, sysfs, tmpfs, devtmpfs, overlay, squashfs, cgroup*, autofs, fuse.portal, fuse.gvfsd-fuse, ...`) elenir.
     libudev başarısız olursa `/dev/disk/by-uuid` taramasıyla yedeklenir.
   - Test: `FakeVolumeSource` (tests/support) volume listesini programatik değiştirir ve `changed()` yayar.
2. **Değişiklik bildirimi:** `/proc/self/mountinfo` dosyası açık tutulur, `QSocketNotifier(fd, QSocketNotifier::Exception)`
   ile `POLLPRI` olayı dinlenir (çekirdek bağlama tablosu değişince tetikler); 300 ms debounce sonrası yeniden okunur.
   Güvenlik ağı: 3 sn'lik periyodik yeniden okuma (yalnızca liste değiştiyse sinyal). Sonuç: ≤5 sn şartı rahat karşılanır.
3. **Klasör çözümleme (`FolderLocator`, saf mantık):** Kayıtlı klasör `{identity_mode, volume_uuid, rel_path, last_abs_path}`.
   - `uuid` modunda: UUID'si eşleşen bağlı dosya sistemleri bulunur (aynı `device`'ın birden fazla bağlaması tek dosya
     sistemi sayılır; farklı cihaz numaraları = çakışma).
     - 0 eşleşme → `Offline` (eski yola başka disk bağlı olsa bile).
     - ≥2 farklı cihaz → `DuplicateUuid` (çevrimdışı gibi davranır, uyarı).
     - 1 eşleşme → mutlak yol = `mountPoint + (rel_path - fsRoot)`; dizin yoksa `MissingOnDisk`, varsa `Online`.
       Bulunan yol kayıtlı yoldan farklıysa `last_abs_path` güncellenir ve `remountedFrom` bilgisi verilir.
   - `path` modunda (UUID yok: nfs/cifs/sshfs/fuse veya libudev UUID vermedi): yol erişilebilirse `Online`, değilse `Offline`.
   - Klasör eklerken `rel_path` = `fsRoot + (seçilen_yol - mountPoint)` (btrfs alt birimleri ve bind mount'larda doğru).
   - "Zaten ekli / alt-üst klasör" kontrolü `(uuid, rel_path)` önek karşılaştırmasıyla yapılır.
4. **Disk adı:** son görülen `ID_FS_LABEL`; yoksa bağlama noktası adı; kök fs ("/") için "Sistem diski" (G3 varsayım 8); path modunda klasör yolu.
5. **Dosya kayıtları** klasöre göreli yol ile tutulur; mutlak yol her seferinde `FolderLocator` sonucu ile birleştirilir.
   Klasör `Online` değilse tarayıcı o klasörde hiçbir kaydı silmez / "Bulunamadı" işaretlemez (US-021, US-030, US-033).

## Değerlendirilen alternatifler
- UDisks2: daha "masaüstü" bir API ama test edilebilirliği ve kodu daha zor; libudev aynı veriyi senkron ve basit verir.
  İleride bağlama/çıkarma işlemi (uygulamadan diski bağlama) istenirse UDisks2 eklenir.
- KDE Solid (`libkf6solid-dev`): KDE Frameworks bağımlılığı; tek özellik için ağır.
- Sadece periyodik `QStorageInfo` yoklaması: UUID ve çakışma kriterlerini karşılamıyor.

## Sonuçlar (artı/eksi)
- Artı: Tüm US-033 senaryoları `FakeVolumeSource` + geçici dizinlerle birim/entegrasyon testi yapılabilir.
- Artı: Bağımlılık yalnızca `libudev-dev` (systemd'nin kararlı API'si).
- Eksi: Linux'a özgü (MVP hedefi zaten Linux). Diğer platformlar için ayrı `VolumeSource` gerekir.
- Eksi: mountinfo POLLPRI davranışı çekirdeğe bağlı; periyodik yoklama güvenlik ağı olarak kalır.
- Gerçek disk tak/çıkar senaryoları elle doğrulanır (ADR-005).

## Güncelleme (2026-12-09, Batch 2 uyumu; T-007/T-009)
Karar değişmedi; uygulamada netleşen kurallar (sözleşme: `src/platform/FolderLocator.h`; özet: `docs/04-architecture.md`
"Disk ve klasör çözümleme"):
- Çözümleme serbest fonksiyon değil `FolderLocator::resolve(folder, volumes, probe, lastSeen = nullopt)` (statik, saf).
  `lastSeen` (`volumes` satırı) yalnız çevrimdışı diskin adını verir. `FolderResolution`'a `mountPoint` ve `label`
  eklendi; madde 3'teki `remountedFrom` adı `remounted` + `previousPath` oldu. Yol güncellemesini `FolderLocator` değil
  `FolderService` yapar (`last_abs_path`, `previous_abs_path`, `volumes`).
- **UUID karşılaştırması harfe duyarsızdır** (NTFS/vfat UUID'leri büyük, ext4 küçük harf gelir).
- **İç içe mount:** diskten sonra klasör yoluna ya da bağlama noktası ile klasör arasına bağlanan başka bir mount
  klasörü gizler → `Offline`. Dosya sistemi bağlı ama klasörü içeren alt birim/bind bağlı değilse → `Offline`
  (`MissingOnDisk` değil).
- **Path modu (madde 3'teki "yol erişilebilirse Online" kuralının daraltılması):** klasör yalnızca okunabilir **ve**
  onu tutan en uzun önekli mount'un UUID'i yoksa (ya da hiçbir mount tutmuyorsa) `Online`. Bağlı olmayan paylaşımın
  sistem diskinde bıraktığı boş bağlama noktası dizini böylece `Offline` sayılır (US-021).
- **Ekleme ön koşulu:** `identifyPath` kanonik yol ister; `FolderService::addFolder` sembolik bağları çözer
  (`canonicalFilePath`) ve yinelenme kontrolünü de kanonik yolla yapar.
- **Bilinen sınırlar:** tmpfs listelenmediği için `/tmp` altı ve gvfs (`/run/user/*/gvfs`) paylaşımları sistem diskinin
  UUID'iyle kaydolur; paylaşım gidince `MissingOnDisk` olur (kayıtlar korunur). Eklemeden önce kullanıcıya sorulur
  (T-050: `VolumeSource::isTemporaryLocation`).

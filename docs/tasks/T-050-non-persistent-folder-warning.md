# T-050: Kalıcı olmayan konumdan klasör eklenirken uyarı

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-002, US-033
- **Bağımlılık:** T-009
- **Kaynak:** Architect açık sorusu (2026-12-09); kullanıcı kararı 2026-12-10: uyarı göster, eklemeye izin ver

## Hedef
`/tmp` (tmpfs) ya da GNOME gvfs ağ paylaşımı (`/run/user/<uid>/gvfs/...`) altındaki klasörler bugün kök diskin kimliğiyle
sessizce kaydediliyor (T-009 notu). Kullanıcı böyle bir klasör eklerken konumun kalıcı olmadığı konusunda uyarılsın,
ama ekleme engellenmesin.

## Kabul kriterleri
- [x] Konum sınıflandırması saf ve birim testli (`src/core/`, ör. mount bilgisinden: `tmpfs`, `fuse.gvfsd-fuse` → kalıcı değil).
- [x] Bu konumlardan klasör eklenirken bir uyarı diyaloğu çıkar ("Bu konum kalıcı değil; yeniden başlatmada ya da bağlantı
      kesilince kütüphanede bulunamayabilir. Yine de ekle?"): "Yine de ekle" klasörü ekler, "Vazgeç" eklemez.
- [x] Normal disklerde uyarı çıkmaz (test).
- [x] Metinler `qsTrId` + iki `.ts`; diyalog klavyeyle kullanılabilir. Çevrimdışı klasör kuralları (US-021/030/033) değişmez.

## Muhtemel dosyalar
src/core/ (yeni sınıflandırıcı), src/library/FolderService.*, qml/pages/SettingsPage.qml (veya Library bölümü),
qml/pages/HomePage.qml (kurulum ekranı), i18n/*.ts, tests/unit/, tests/qml/

---
## Developer notları
- Sınıflandırma `MountInfoParser::isTemporaryLocation` (`tmpfs`, `ramfs`, `fuse.gvfsd-fuse`; yolu tutan en uzun mount
  belirler), `VolumeSource::isTemporaryLocation` ile açılır. `Folders.isTemporaryUrl(url)` yalnızca eklenebilecek klasör
  için true döner: yinelenen ya da okunamayan klasörde soru sorulmaz, doğrudan hata görünür.
- `TemporaryLocationDialog.qml` hem Ayarlar > Kütüphane'de hem kurulum ekranında kullanılır; odak İptal'de başlar.
- Sapma: vazgeçme düğmesi "Vazgeç" değil, uygulamanın bütün diyaloglarındaki gibi "İptal".
- Kimlik kuralları değişmedi: klasör yine kök diskin kimliğiyle kaydolur, konum gidince `MissingOnDisk` olur.
- fstab ile bağlanan ağ paylaşımları (nfs, cifs, sshfs) kalıcı sayılır, uyarı çıkmaz.
- Elle doğrulama: gerçek klasör seçiciyle `/tmp` altından ve Dosyalar'da açılan bir ağ paylaşımından klasör ekle (seçici
  paylaşımı `smb://` adresiyle döndürürse klasör "okunamıyor" hatası verir; bu durum denenmedi).

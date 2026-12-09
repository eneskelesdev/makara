# T-009: FolderService + Ayarlar > Kütüphane (ekle, kaldır, durum, ayrıntı)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-002, US-033, US-021 (Ayarlar görünümü), US-023 (durum güncelleme)
- **Bağımlılık:** T-006, T-007, T-008

## Hedef
Kullanıcı Ayarlar > Kütüphane'den klasör ekleyip kaldırabilsin; her klasör disk adı, güncel tam yol ve durumla
listelensin, disk takılıp çıkarıldığında veya farklı yola bağlandığında durum ≤5 sn'de güncellensin. Klasörler
disk kimliği + göreli yolla kaydedilir (US-033). Tarama bu görevde yok (T-012); "tarama başladı" kancası sinyal olarak bırakılır.

## Kabul kriterleri
- [ ] "Kütüphane klasörü ekle" sistem klasör seçicisini açar; okunabilir klasör seçilince `FolderService::addFolder` klasörü `(identity_mode, volume_uuid, rel_path)` ile kaydeder, listeye ekler ve `scanRequested(folderId)` sinyalini ≤1 sn içinde yayar.
- [ ] Zaten ekli klasör, ekli bir klasörün alt ya da üst klasörü seçilince "Bu klasör zaten kütüphanede" (`err_folder_dup`) hatası gösterilir ve liste değişmez; kontrol `(uuid, rel_path)` önekine göre yapılır — aynı disk farklı yola bağlıyken aynı klasör seçilse de hata verilir (FakeVolumeSource ile entegrasyon testi).
- [ ] İzinsiz (okunamayan) klasör seçilince "Klasör okunamıyor" (`err_folder_read`) hatası gösterilir, eklenmez.
- [ ] En az 5 klasör eklenip listelenebilir.
- [ ] Her satırda disk adı (T-007 kuralı), güncel tam yol (mono yazı) ve durum: "Bağlı" / "Bağlı değil" / "Klasör diskte bulunamadı" / "Disk kimliği çakışıyor"; yolla tanınan klasörde "Yolla tanınıyor" rozeti; disk yeni yola bağlandıysa "Disk yeni yola bağlandı (önceki: …)" notu (S-08 prototip durumları).
- [ ] Klasör ayrıntısı (i butonu) disk etiketi, disk kimliği (UUID), disk içindeki yol, bağlama noktası ve son tarama zamanını gösterir; UUID yalnızca burada görünür (US-021).
- [ ] "Kaldır" yıkıcı onay diyaloğu (varsayılan odak İptal) açar; onaylanınca klasör ve tüm öğeleri/ilerleme kayıtları/altyazı kopyaları silinir, diskteki dosyalara dokunulmaz (test: arşiv dizininin dosya listesi öncesi/sonrası aynı); İptal'de hiçbir şey değişmez. Çevrimdışı klasör de kaldırılabilir.
- [ ] `VolumeSource.changed` sonrası durumlar yeniden hesaplanır ve liste güncellenir; FakeVolumeSource ile: disk kaldır → "Bağlı değil", farklı yola tak → "Bağlı" + güncel yol yeni bağlama noktası + önceki yol notu, eski yola farklı UUID'li disk → "Bağlı değil" (QML + entegrasyon testleri).
- [ ] Durum değişimi `Folders.statusChanged(folderId, status)` sinyaliyle diğer servislere duyurulur (T-012/T-032/T-034 kullanacak).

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-007 review) `main.cpp`'deki geçici, yalnızca loglayan `LinuxVolumeSource` kaldırılmalı; tek örnek AppContext'te oluşturulmalı.
- (T-007 QA 1 / review) Path modunda bağlı olmayan ağ paylaşımının boş bağlama dizini Online sayılıyor; tarama her şeyi "Bulunamadı" yapabilir (US-021). Kural `FolderLocator::resolve` içinde: path modunda klasör yalnızca yol okunabilir **ve** onu kapsayan en uzun mount'un UUID'si yoksa Online; aksi halde Offline. Kabul kriteri + birim testi ekle.
- (T-007 QA 2 / review) `FolderService::addFolder`, `identifyPath`'e ve yinelenen klasör kontrolüne (`err_folder_dup`) `QFileInfo::canonicalFilePath()` vermeli (sembolik bağ üzerinden eklenen klasör kök diskin UUID'sini almasın). `FolderLocator.h:62-64` yorumuna bu ön koşulu yaz.
- (T-007 QA 3, opsiyonel) Klasör yolunun içine/üstüne başka bir disk bağlanırsa Offline (`FolderLocator.cpp:25-34`, `isHidden`). `tst_folder_locator_qa`'daki XFAIL düzeltilince XPASS verir, işareti kaldır.
- (T-007, opsiyonel) tmpfs gibi geçici konumlar için "desteklenmeyen konum" kontrolünü değerlendir; UUID karşılaştırmasını harfe duyarsız yapmak ucuz bir sağlamlaştırma.
- (T-008 review) `RouterRegistration` ve `WindowGeometryRegistration` içindeki `create()` fonksiyonlarını AppContext oluşturulunca `AppContext::current()`'e taşı.

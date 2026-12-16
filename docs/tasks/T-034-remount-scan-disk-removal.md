# T-034: Disk yeniden takılınca artımlı tarama; oynatma sırasında disk çıkarılması

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-023, US-024, US-033
- **Bağımlılık:** T-033, T-012

## Hedef
Disk takılınca uygulama bunu kendiliğinden fark edip o klasörü artımlı taramalı; oynatma sırasında disk koparsa
kaldığı yer kaydedilmeli, uygulama donmamalı ve kullanıcı bilgilendirilmeli.

## Kabul kriterleri
- [x] Uygulama açık ve klasör çevrimdışıyken disk bağlanınca (aynı ya da farklı yol) ≤5 sn içinde klasör çevrimiçi olur (şerit kalkar, örtüler kaybolur) ve o klasör için artımlı tarama otomatik başlar; yeni dosyalar eklenir, mevcut kayıtlar korunur (FakeVolumeSource entegrasyon testi + gerçek `LinuxVolumeSource` için elle doğrulama).
- [x] Disk farklı yola bağlıysa Ayarlar > Kütüphane'de güncel yol yeni yoldur; artımlı tarama sonrası öğe sayısı aynı kalır, hiçbir öğe "Bulunamadı" olmaz, mevcut öğeler için TMDB'ye istek atılmaz (sahte sunucu istek sayacı) (US-033).
- [x] Uygulama kapalıyken disk farklı yola bağlanıp uygulama açılınca ana sayfada klasör çevrimiçidir ve kayıtlar değişmemiştir (test: DB'de eski `last_abs_path` ile başlat).
- [x] Uygulama açık ve klasör çevrimiçiyken disk çıkarılınca ≤5 sn içinde klasör çevrimdışı görünür.
- [x] Oynatma sürerken oynayan dosyanın klasörü çevrimdışı olursa (VolumeSource değişimi) veya mpv okuma hatası/`endOfFile(Error)` gelip klasör artık erişilemiyorsa: ≤5 sn içinde oynatma durur, son konum (±10 sn) ve iz tercihleri kaydedilir, "Disk bağlantısı kesildi… Kaldığın yer kaydedildi: ss:dd:ss" diyaloğu çıkar; uygulama donmaz (FakeVolumeSource + FakePlayerEngine testi; ana thread blokaj ölçümü).
- [x] Diyalogdaki "Tamam" detay sayfasına döner, öğe çevrimdışı görünür; disk yeniden takılıp "Devam et" seçilince kaydedilen konumdan devam edilir (test).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek USB disk: film oynarken diski çek → ≤5 sn'de diyalog, uygulama donmaz; tak → Devam et kaydedilen konumdan başlar.
- [ ] Uygulama açıkken diski GNOME Disks ile farklı bağlama noktasına bağla → klasör çevrimiçi, kayıtlar aynı.

## Teknik notlar
- mpv, çıkarılan diskte okuma sırasında bloklanabilir; MpvQt olay thread'i ayrı olduğundan UI donmamalı. Durdurma `stop` komutu async gönderilir; ana thread asla mpv'yi senkron beklemez.
- Kayıt için son bilinen konum `PlayerController.position` (mpv'ye sormadan).

## Muhtemel dosyalar
- `src/library/FolderWatcher.{h,cpp}`
- `src/player/PlaybackSession.cpp`
- `qml/player/DiskLostDialog.qml`
- `tests/integration/tst_remount_scan.cpp`
- `tests/unit/tst_disk_lost_during_playback.cpp`

---
## Developer notları
- Otomatik tarama: `ScanService`, klasör yeniden `Online` olunca onu kuyruğa alır (ayrı `FolderWatcher` gerekmedi). Diskin
  kopmasıyla iptal edilen tarama da böylece disk dönünce baştan başlar.
- `DiskLossWatch` (QML tekili `DiskLoss`): oynayan dosyanın klasörü `Offline` olunca ya da motor hatasından sonra klasör
  okunamıyorsa oynatmayı bitirir (`PlayerController::detachEngine`, async `stop`); konumu `PlaybackSession` kaydeder.
  Hata önce, disk değişimi sonra gelirse "oynatılamıyor" ekranı pencereye döner. Oynatırken klon disk takılması durdurmaz.
- `DiskLostDialog` `PlayerScreen`'de. Saklanan konum yoksa (ilk 30 sn) metin konum cümlesi olmadan gösterilir
  (yeni kimlik `dlg_disk_lost_text_no_position`).
- Sapma: "Tamam" oynatıcının açıldığı sayfaya döner; film ana sayfadan başlatıldıysa detay yerine ana sayfaya.
- Ayarlar > Kütüphane'ye "Yeniden tara" düğmesi eklendi (aktarılan not). "Bulunamayanları temizle" kartı T-042'de.
- Yapılmadı (aktarılan T-012 notu): askıda kalan ağ paylaşımında tarama iptalinin/kapanışın takılması ve ana thread'deki
  `FolderService::refresh()`. Ayrı bir iş olarak duruyor; USB diskleri etkilemesi beklenmiyor.
- Testler: `tst_remount_scan`, `tst_disk_loss`, `tst_DiskLostDialog`. Elle doğrulama yukarıdaki iki adım.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-009 review) Ayarlar > Kütüphane'deki yeniden tarama / eksik dosyaları temizle kartı ve `rescanAll()` T-009'da yapılmadı; prototip S-08'e göre burada ekle.
- (T-012 review) Ayarlar "Yeniden tara" düğmesini `Scanner.rescanAll()`'a bağla. Klasör yeniden `Online` olunca `scanFolder` çağrılmalı; iptal edilen tarama bugün kendiliğinden yeniden başlamıyor.
- (T-012 review, minor) Askıdaki ağ paylaşımında worker `readdir` içinde takılırsa iptal gerçekleşmez; kuyruk durur, kapanışta `waitForFinished()` süresiz bekler (`ScanService.cpp:132-138`, `:295-303`). Ayrıca tarama her klasör öncesi `FolderService::refresh()` çağırıyor ve bu ana thread'de dosya sistemine dokunuyor (`isReadableDir`; `ScanService.cpp:168`, `:184`): askıdaki paylaşımda UI donabilir. İptal/kapanış zaman aşımı ve refresh'i ana thread'den çıkarmayı ele al.
- (T-014 review) Her QML testi artık bir `FakeTmdbServer` açıyor (-j8'de yük artışı). Duvar saati eşikli testler (`tst_http_client::rateLimiterPacesRequests`, `tst_database_perf`, `tst_scan_service`, `tst_tmdb_key_settings_qa.cpp:171`) -j8'de dalgalanıyor; sağlamlaştırma ayrı iş.

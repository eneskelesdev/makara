# T-042: Kaybolan dosyaların "Bulunamadı" işaretlenmesi ve temizlenmesi

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 10
- **Story:** US-030 (Should), US-021, US-033
- **Bağımlılık:** T-034

## Hedef
Disk bağlıyken diskten silinen ya da taşınan dosyalar kütüphanede "Bulunamadı" olarak işaretlensin, raflardan gizlensin,
Ayarlar'dan temizlenebilsin; çevrimdışı durumlarda asla işaretlenmesin.

## Kabul kriterleri
- [x] Klasör `Online` iken taramada kayıtlı bir dosya göreli yolunda yoksa `presence='missing'` yapılır; öğe raflarda/ızgaralarda gösterilmez; ilerleme kaydı silinmez (test).
- [x] Klasör `Offline`, `MissingOnDisk` veya `DuplicateUuid` iken ya da eski yola farklı UUID'li disk bağlıyken taramada hiçbir öğe `missing` yapılmaz (FakeVolumeSource ile tüm durumlar için test).
- [x] Ayarlar > Kütüphane'de bulunamayan öğe sayısı ve "Bulunamayanları temizle" butonu görünür; yıkıcı onay sonrası bu kayıtlar (ve ilerleme/altyazı kayıtları) silinir; İptal'de değişiklik yok.
- [x] "Bulunamadı" öğenin dosyası aynı göreli yola geri gelince taramada öğe eski ilerleme ve eşleşmesiyle (`present`) geri gelir (test).
- [x] Dizinin tüm bölümleri bulunamaz olursa dizi raflardan ve ızgaradan kalkar; bölümlerin bir kısmı bulunamadıysa yalnız o bölümler listeden çıkar.

## Teknik notlar
- ScanService'e (T-012) eklenir; karar yalnızca `FolderStatus::Online` için verilir (CLAUDE.md ürün kuralı).
- Tasarım: `s08-settings.html` (bulunamayanlar), `s09-dialogs.html` (temizleme onayı).

## Muhtemel dosyalar
- `src/library/ScanService.cpp`
- `src/library/FolderService.cpp`
- `qml/pages/settings/LibrarySection.qml`
- `tests/integration/tst_missing_files.cpp`
- `tests/qml/tst_MissingCleanup.qml`

---
## Developer notları
- `src/library/MissingFiles`: listede olmayan kayıt tek tek denetlenir; yalnız sistem "böyle bir dosya yok" derse (ya da yalnız
  harf büyüklüğü değiştiyse, exFAT/NTFS) kayıp sayılır. Okunamayan klasör, okuma hatası ve hedefi bulunmayan bağlantı sayılmaz.
  Bu yüzden `walkVideoFiles`'a "eksiksiz mi" bilgisi eklenmedi: tek okunamayan klasör (`lost+found`) işaretlemeyi tümden kapatmaz.
- İşaretleme tarama sonunda, klasör yeniden çözüldükten sonra ve hâlâ aynı yolda `Online` ise yapılır; ayrıca taranan kök dizinin
  aygıt/inode'u baştakiyle aynı olmalı (disk tarama sırasında çıkarsa hiçbir şey işaretlenmez).
- `Folders.missingCount` ve `cleanMissing()` yalnız `Online` klasörleri kapsar (çevrimdışı klasörün kaydı silinmez). Temizlik
  anında yerine dönmüş dosyanın kaydı silinmez, klasörü yeniden taranır.
- T-017 notu: bekleyen dosya artık yalnız diskte duran eşleşmiş dosyaya katılır; taşınan dosya eşleşene kadar ayrı ve oynatılabilir öğedir.
- Taşınan/yeniden adlandırılan dosya yeni kayıttır; eski ilerleme yeni dosyaya geçmez (kayıt anahtarı göreli yol).
- Bilinen sınır: klasörün içine bağlanan ikinci bir disk ayrılınca boş bağlama noktasındaki dosyalar kayıp işaretlenir (disk
  dönünce geri gelir).
- `missing_items_text` ve `dlg_clean_text` çoğul biçimli yapıldı.
- **Elle doğrulama:** gerçek diskte bir deneme dosyasını taşı, yeniden tara, kartı gör; geri koy, yeniden tara; tarama sırasında
  diski çıkar ve hiçbir öğenin kaybolmadığını gör.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-012 review) `missing` işaretleme yalnız **hatasız tamamlanmış** taramaya dayanmalı: bugün okunamayan klasör, `readdir` hatası ve `fstatat` EACCES yalnız loglanıyor/atlanıyor ve tarama "tamamlandı" sayılıyor (`FileWalker.cpp:110-124`, `:149-155`; `ScanService.cpp:280-293`). `walkVideoFiles` listenin eksiksiz olup olmadığını bildirmeli. İşaretlemeden hemen önce klasör durumunu yeniden çöz, yalnız `Online` klasörde işaretle.
- (T-012 QA/developer) Dizin listelemede Qt API'lerini (`QDirIterator`, `QDirListing`, `QDir::entryList`, `QDir::removeRecursively`) kullanma: Qt 6.10.2 UTF-8 olmayan bir adda listeyi sessizce yarıda kesiyor. `FileWalker`'ı kullan. UTF-8 olmayan ya da U+FEFF ile başlayan adlı dosyalar kütüphaneye hiç girmez (uyarıyla atlanır); bunlar "silindi" sayılmamalı.
- (T-012 QA) Yeniden adlandırılan/taşınan dosya yeni `pending` satır olur, eski satır `present` kalır (geçici çift görünüm); bu görev eski satırı `missing` yapmalı.
- (T-017 review) `LibraryQueries.cpp` bekleyen dosyanın eşleşmiş öğeye katılma sorgusu, bağlanılan eşleşmiş dosya için `presence`/`is_extra` filtrelemiyor. Dosyalar `missing` işaretlenmeye başlayınca öğe ızgarada yalnız bekleyen dosyasıyla görünebilir, `firstPlayable`/detay dosya bulamaz. Burada karar ver.

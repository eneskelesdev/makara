# T-042: Kaybolan dosyaların "Bulunamadı" işaretlenmesi ve temizlenmesi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 10
- **Story:** US-030 (Should), US-021, US-033
- **Bağımlılık:** T-034

## Hedef
Disk bağlıyken diskten silinen ya da taşınan dosyalar kütüphanede "Bulunamadı" olarak işaretlensin, raflardan gizlensin,
Ayarlar'dan temizlenebilsin; çevrimdışı durumlarda asla işaretlenmesin.

## Kabul kriterleri
- [ ] Klasör `Online` iken taramada kayıtlı bir dosya göreli yolunda yoksa `presence='missing'` yapılır; öğe raflarda/ızgaralarda gösterilmez; ilerleme kaydı silinmez (test).
- [ ] Klasör `Offline`, `MissingOnDisk` veya `DuplicateUuid` iken ya da eski yola farklı UUID'li disk bağlıyken taramada hiçbir öğe `missing` yapılmaz (FakeVolumeSource ile tüm durumlar için test).
- [ ] Ayarlar > Kütüphane'de bulunamayan öğe sayısı ve "Bulunamayanları temizle" butonu görünür; yıkıcı onay sonrası bu kayıtlar (ve ilerleme/altyazı kayıtları) silinir; İptal'de değişiklik yok.
- [ ] "Bulunamadı" öğenin dosyası aynı göreli yola geri gelince taramada öğe eski ilerleme ve eşleşmesiyle (`present`) geri gelir (test).
- [ ] Dizinin tüm bölümleri bulunamaz olursa dizi raflardan ve ızgaradan kalkar; bölümlerin bir kısmı bulunamadıysa yalnız o bölümler listeden çıkar.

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

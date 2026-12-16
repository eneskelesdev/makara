# T-033: Çevrimdışı oynatma denemesi: "Diski takın" diyaloğu, otomatik başlama, dosya bulunamadı

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-022, US-033
- **Bağımlılık:** T-032, T-026

## Hedef
Diski takılı olmayan bir içerik oynatılmak istendiğinde oynatıcı açılmasın, ne yapılacağını söyleyen diyalog gösterilsin;
disk takılınca (aynı ya da farklı yola) oynatma kendiliğinden başlasın.

## Kabul kriterleri
- [x] Çevrimdışı öğede "Oynat"/"Devam et" (detay, raf, öne çıkan, eşleşmeyenler) oynatıcıyı açmaz; "Bu içerik '<disk>' üzerinde. Oynatmak için diski takın." diyaloğu, bekleme göstergesi ve "Tekrar dene" / "İptal" ile görünür (`dlg_insert_*`).
- [x] Diyalog açıkken aynı UUID'li disk (önceki ya da farklı yola) bağlanınca ≤5 sn içinde yeşil "Disk bulundu, oynatma başlıyor…" görünür, diyalog kapanır ve oynatma istenen konumdan (devam ise kayıtlı konumdan) başlar (FakeVolumeSource + FakePlayerEngine `load` testi).
- [x] Diyalog açıkken kimliği farklı başka bir disk takılırsa diyalog açık kalır, oynatma başlamaz.
- [x] "Tekrar dene" disk hâlâ yokken diyalog içinde "Disk hâlâ bulunamadı." notunu gösterir, diyalog açık kalır.
- [x] "İptal" diyaloğu kapatır, kullanıcı bulunduğu sayfada kalır.
- [x] Disk bağlı ama dosya göreli yolunda yok (ya da klasör diskte yok) → disk diyaloğu değil, "Dosya bulunamadı" diyaloğu: beklenen tam yol (mono), "Kapat" / "Yeniden tara" (`ScanService.scanFolder`) (test).
- [x] Disk kimliği çakışması durumunda oynatma denemesi "Diski takın" yerine çakışma açıklamasıyla aynı diyalog yapısını kullanır ve oynatma başlamaz.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek diski çıkar, bir filmi oynatmayı dene → diyalog; diski tak → ≤5 sn'de oynatma başlar.

## Teknik notlar
- Tasarım: `s04-movie.html` (Diski takın, Disk hâlâ bulunamadı, disk bulundu, dosya bulunamadı), `s05-series.html`, `s09-dialogs.html`.
- Karar noktası `PlaybackSession`/`Router.play` içinde: `FolderLocator` sonucu + dosya varlık kontrolü (`FileSystemProbe`).

## Muhtemel dosyalar
- `src/ui/PlayGate.{h,cpp}`
- `qml/components/InsertDiskDialog.qml`
- `qml/components/FileNotFoundDialog.qml`
- `tests/unit/tst_play_gate.cpp`
- `tests/qml/tst_InsertDiskDialog.qml`

---
## Developer notları
- `PlayGate` (QML tekili): kütüphanedeki her "Oynat" buradan geçer (ana sayfa, detay, Eşleşmeyenler). Klasör bağlı ve dosya
  yerindeyse oynatıcı hemen açılır; değilse istek saklanır ve `FolderService::foldersChanged` izlenir. "Dosya aç" ve komut
  satırı (`Router::playFile`) kapsam dışı. `InsertDiskDialog` / `FileNotFoundDialog` `AppShell`'de durur, kendileri açılıp kapanır.
- "Disk bulundu…" notu 0,8 sn görünür, sonra oynatma başlar. Bu sürede disk yine çıkarsa beklemeye dönülür.
- Kimlik çakışmasında başlık "Disk kimliği çakışıyor", "Tekrar dene" yok; çakışma çözülürse oynatma başlar.
- Eşleşmeyenler'de çevrimdışı satırın "Oynat" düğmesi artık etkin (diski sorar).
- T-032 notu düzeltildi: klasör bağlı diskte yoksa detay rozeti "Klasör diskte bulunamadı" der.
- Sapma: kapı testi `tests/integration/tst_play_gate.cpp` (AppContext kullanır, birim testi değil). Testler dosyasız kütüphane
  satırlarıyla çalıştığı için `tests/support/AssumeFilesProbe.h` eklendi; `tst_play_gate` gerçek dosya sistemini kullanır.
- Elle doğrulama: yukarıdaki gerçek disk adımı; penceredeki simgeler.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

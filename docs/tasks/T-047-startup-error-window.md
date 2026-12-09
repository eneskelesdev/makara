# T-047: Başlangıç hata penceresi (profil / veritabanı açılamazsa)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** NFR-11 (erişilebilirlik), US-034 (TR/EN metin); kaynak: T-009 review "kullanıcının dikkatine"
- **Bağımlılık:** T-009, T-010
- **Kaynak:** Batch 2 raporu, karar 1 (kullanıcı 2026-12-09'da "hata penceresi eklenmeli" dedi; orkestratör tarafından eklendi)

## Hedef
Bugün profil dizini oluşturulamaz ya da veritabanı açılamazsa (bozuk dosya, şema daha yeni, izin yok, disk dolu)
`main.cpp` yalnızca stderr'e yazıp kod 1 ile çıkıyor; masaüstünden açan kullanıcı hiçbir şey görmüyor. Bunun yerine
anlaşılır bir hata penceresi gösterilsin.

## Kabul kriterleri
- [ ] `AppContext::createDefault()` başarısız olursa uygulama çıkmadan önce bir hata penceresi gösterir: kısa başlık,
      sebebin kullanıcı dilinde açıklaması (hata türüne göre: profil dizini oluşturulamadı / veritabanı bozuk ya da
      okunamıyor / veritabanı bu sürümden daha yeni), etkilenen dosya yolu (mono yazı, seçilebilir) ve "Kapat" düğmesi.
- [ ] Hata türünden kullanıcı metnine eşleme C++'ta (ADR-010'daki `errorMessageId(ErrorCode)`; T-006'da eksik kalmıştı),
      birim testli. QML yalnızca gösterir.
- [ ] Pencere kütüphane veritabanına ve `AppContext`'e bağımlı değildir (DB yokken de açılır); dil `LanguageManager`
      tercihinden ya da sistem dilinden gelir. Tüm metinler `qsTrId`/`qtTrId`, iki `.ts`'te bitmiş çeviri.
- [ ] `makara <video>` ile açıldığında DB açılamasa bile video oynatılabilir (oynatıcı DB'siz çalışır; ilerleme
      kaydı yapılmaz) ya da — bu mümkün değilse — hata penceresi gösterilir ve sebebi görev notlarına yazılır.
      Seçilen davranış testli.
- [ ] stderr'e yazılan teknik log satırı korunur (`makara.db` kategorisi); gizli bilgi yok.
- [ ] Erişilebilirlik: pencere açıldığında odak "Kapat"tadır, Esc/Enter kapatır, `Accessible.name` dolu; 1024×640
      asgari boyut kuralına uymasına gerek yok ama uzun yol elide + tooltip ya da sarılır.
- [ ] Testler: bozuk DB dosyası, oluşturulamayan veri dizini ve `DatabaseSchemaTooNew` için entegrasyon/QML testleri
      (pencere gösterilir, doğru metin, Kapat çıkış kodu 1 ile kapatır). Arşive hiçbir şey yazılmaz (NFR-08).

## Teknik notlar
- Tasarım: prototipte özel ekran yok; `AppDialog` görünümü (S-10) ve Theme token'ları kullanılır, yeni renk eklenmez.
- `main.cpp`'deki mevcut "stderr + exit 1" yolu (T-009) bu pencereye bağlanır.
- QA notu (T-009): bozuk DB ve oluşturulamayan veri dizini durumları zaten elle denenmişti; testler bunları otomatikleştirsin.

## Muhtemel dosyalar
src/app/main.cpp, src/app/AppContext.*, src/core/Error.h (veya yeni ErrorMessages), qml/StartupErrorWindow.qml (yeni),
qml/CMakeLists.txt, i18n/makara_tr.ts, i18n/makara_en.ts, tests/integration/tst_startup_error*.cpp, tests/qml/

---
## Developer notları

## QA sonucu

## Review sonucu

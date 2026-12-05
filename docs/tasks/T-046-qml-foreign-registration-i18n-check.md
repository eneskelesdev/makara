# T-046: QML kayıt deseni (QML_FOREIGN) ve i18n_check kapsamı

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-034 (altyapı), NFR-13
- **Bağımlılık:** T-003
- **Kaynak:** T-003 review (orkestratör tarafından eklendi; G5'te kullanıcı onayına sunulur)

## Hedef
Batch 2'deki ilk servis/singleton görevlerinden (T-006 vd.) önce iki altyapı düzeltmesi:
1. Katmanlamayı korumak için QML'e açılan C++ sınıfları `makara_services`'te kalsın; `makara_qml`'de yalnızca ince kayıt struct'ları (`QML_FOREIGN` + `QML_SINGLETON`/`QML_NAMED_ELEMENT` + `create()`) olsun. LanguageManager ve Fmt bu desene taşınır.
2. `i18n_check` kaçırdığı çevrilmemiş metin kalıplarını yakalasın.

## Kabul kriterleri
- [ ] `LanguageManager` ve `Fmt` sınıf tanımları `makara_services` hedefinde; `makara_qml`'de yalnızca kayıt struct'ları var. QML'den `LanguageManager` / `Fmt` singleton'ları eskisi gibi erişilebilir; mevcut tüm testler geçer.
- [ ] `makara_services` içindeki bir sınıf (test amaçlı) LanguageManager'a hedef döngüsü olmadan bağlanabilir (CMake configure + build başarılı; bunu doğrulayan test veya CMake kontrolü).
- [ ] ADR-010'a güncelleme notu: QML_FOREIGN deseni, Fmt'nin `platform` altında olduğu, `makara_app` hedefi.
- [ ] ADR-008'e güncelleme notu: `{ Fmt.revision; return ... }` binding deseni ve `-idbased` deprecation bildirimi. CLAUDE.md'ye tek satırlık binding örneği.
- [ ] `i18n_check` şunları hata olarak raporlar: ternary içinde string literal (`text: c ? "A" : "B"`), template literal, `qsTr(`/`tr(` çağrıları, `QT_TRID_NOOP` ile yazılıp `.ts`'te olmayan/bitmemiş ID'ler, `Accessible.name` ve `label` özelliklerine literal atama. Her kalıp için `tst_i18n_tools` içinde kırmızı/yeşil test.
- [ ] `i18n_check`, koddaki `//%` kaynak metni EN `.ts` kaynağıyla çelişirse hata verir.
- [ ] LanguageManager başlığı tek bir include yoluyla dahil edilir.

## Teknik notlar
Ayrıntı: docs/tasks/T-003-i18n-infrastructure.md → Review sonucu (madde 1, 3, 4 ve nit'ler).

## Muhtemel dosyalar
qml/CMakeLists.txt, src/CMakeLists.txt, src/platform/LanguageManager.*, src/platform/Fmt.*, qml/registration/*.h (yeni), tools/i18n_check.py, tests/unit/tst_i18n_tools.py, docs/adr/ADR-008*, docs/adr/ADR-010*, CLAUDE.md

---
## Developer notları

## QA sonucu

## Review sonucu

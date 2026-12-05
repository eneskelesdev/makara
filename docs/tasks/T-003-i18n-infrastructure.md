# T-003: i18n altyapısı: i18n.js → .ts aktarımı, LanguageManager, Fmt, i18n_check

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** US-034, NFR-13 (altyapı; ADR-008)
- **Bağımlılık:** T-001, T-002

## Hedef
Qt'nin çeviri sistemini ID tabanlı (`qsTrId`) kur: prototipteki 287 TR/EN metni `.ts` dosyalarına aktar, dili çalışma
anında yeniden başlatmadan değiştiren `LanguageManager`'ı, dile duyarlı sayı/süre biçimlendiren `Fmt`'yi ve eksik çeviriyi
yakalayan kontrol aracını ekle. Sonraki tüm UI görevleri bu altyapıyı kullanır.

## Kabul kriterleri
- [ ] `tools/i18n_import.py docs/design/prototype/assets/i18n.js` `i18n/makara_tr.ts` ve `i18n/makara_en.ts` üretir: her `a('key', tr, en)` çağrısı bir `<message id="key">` olur; `{x}` yer tutucuları `%1, %2…` olur (anahtar içinde soldan sağa ilk görülme sırası); `key_one/key_other` çiftleri tek bir `numerus="yes"` mesajında birleşir (`{n}` → `%n`; TR tek biçim, EN iki biçim). Script idempotenttir: ikinci çalıştırma mevcut `.ts` içeriğini değiştirmez (QA dosya hash'ini karşılaştırır).
- [ ] Üretilen her iki `.ts` dosyasında i18n.js'teki tüm anahtarlar (çoğul gövdeler birleştirildikten sonra) bitmiş (`type="unfinished"` olmayan) çeviriye sahiptir; ek olarak `app_name` (`Makara`) kimliği bulunur.
- [ ] CMake `qt_add_translations` `-idbased` ile `.qm` üretir ve kaynak olarak gömer; `cmake --build --preset dev --target update_translations` kaynak koddaki yeni `qsTrId` kimliklerini `.ts`'e ekler, mevcut çevirileri bozmaz.
- [ ] `LanguageManager` (C++ QML singleton): `language` ∈ {`system`,`tr`,`en`} (QSettings `ui/language`, varsayılan `system`), `effectiveLanguage` ∈ {`tr`,`en`}, `locale`, `revision` (her değişimde artar). Sistem dili kuralı birim testlidir: `tr_TR` → tr, `en_US`/`en_GB` → en, `de_DE` → en, `C`/boş → en.
- [ ] `setLanguage()` çağrısı EN çevirmenini taban, TR seçiliyse TR'yi üstüne yükler ve `QQmlEngine::retranslate()` çağırır; Qt Quick testi: `qsTrId("nav_home")` bağlı bir `Text`'in değeri `Ana sayfa` → `Home` → `Ana sayfa` olarak, sayfa yeniden yüklenmeden ≤1 sn içinde değişir.
- [ ] TR çevirisi olmayan bir kimlik (test için yalnızca EN'de tanımlı test kimliği) TR modunda İngilizce metni gösterir; hiçbir durumda kimlik adı görünmez (birim test).
- [ ] `Fmt` (C++ QML singleton, `LanguageManager.locale`'e bağlı) birim testleri: `speed(1.3)` → TR `1,3x` / EN `1.3x`; `signedSeconds(0.3)` → `+0,3 sn` / `+0.3 s`, `signedSeconds(-1.2)` → `-1,2 sn` / `-1.2 s`; `clock(1720)` → `00:28:40`; `durationMinutes(124)` → `2 sa 4 dk` / `2 h 4 min`, `durationMinutes(52)` → `52 dk` / `52 min`; `count(1380)` → `1.380` / `1,380`.
- [ ] Pencere başlığı `qsTrId("app_name")` ile gelir; `--lang=tr|en` komut satırı seçeneği bu çalıştırma için dili geçersiz kılar (kalıcı ayarı değiştirmez).
- [ ] `tools/i18n_check.py` CTest testi olarak (`unit` etiketi) çalışır ve şu durumlarda başarısız olur: kaynakta (`src/`, `qml/`) kullanılan bir `qsTrId/qtTrId` kimliği iki `.ts`'den birinde yok ya da bitmemiş; QML'de `text:`, `title:`, `placeholderText:`, `ToolTip.text:` özelliklerine düz string literal atanmış (izin listesi: `""`, `"…"`, `"·"`, ve `i18n-allow` yorumlu satırlar). QA bu iki durumu kasıtlı bir dosyayla tetikleyip testin kırmızıya döndüğünü doğrular.

## Teknik notlar

> **T-001 review notu (orkestratör):** `organizationName` bilinçli olarak boş. QSettings varsayılan kurucusu `~/.config/makara.local/` altına yazar; QSettings her yerde AppPaths'ten gelen açık yol + `QSettings::IniFormat` ile kurulmalı (ADR-003: `~/.config/makara/makara.conf`). QML'e açılan C++ sınıfları (QML_ELEMENT/QML_SINGLETON) `makara_qml` hedefine eklenmeli; `makara_services`'e konursa tip kaydı oluşmaz.

- ADR-008. lupdate/lrelease seçenekleri: `LUPDATE_OPTIONS -locations none`, `LRELEASE_OPTIONS -idbased`. `.qm` dosyaları `:/i18n/makara_<lang>.qm`.
- QML'de biçimlendirme bağlaması dil değişince yeniden değerlenmeli: `text: (LanguageManager.revision, Fmt.speed(Player.speed))` kalıbı ya da Fmt'nin `revision`'a bağlı NOTIFY'lı özellikleri. Hangisi seçilirse QML testiyle kanıtlanmalı.
- `i18n.js` JS sözdizimi basit: `a('key', 'tr', 'en')` çağrıları; tek tırnak içi kaçışlar (`\'`, tipografik `’`) dikkate alınmalı. Python 3 stdlib yeterli (regex), harici paket yok.
- TR numerus: Qt Türkçe için tek çoğul biçim kullanır; EN için iki (`%n episode`, `%n episodes`).
- TMDB atıf cümlesi çevrilmez (ADR-008 istisna) — bu görevde yalnızca izin listesi mekanizması gerekir.

## Muhtemel dosyalar
- `tools/i18n_import.py`
- `tools/i18n_check.py`
- `i18n/makara_tr.ts`
- `i18n/makara_en.ts`
- `src/platform/LanguageManager.{h,cpp}`
- `src/platform/Fmt.{h,cpp}`
- `src/app/CommandLine.{h,cpp}`
- `tests/unit/tst_language_manager.cpp`
- `tests/unit/tst_fmt.cpp`
- `tests/qml/tst_Retranslate.qml`
- `CMakeLists.txt`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

# ADR-008: Arayüz dili: Qt çeviri sistemi, ID tabanlı metinler (qsTrId), çalışma anında dil değişimi

- **Durum:** Önerildi
- **Tarih:** 2026-12-05

## Bağlam
US-034 / NFR-13: TR + EN arayüz, sistem diline göre varsayılan, yeniden başlatmasız değişim (≤1 sn), çoğul biçimler,
dile göre sayı/süre/tarih biçimi, eksik çeviride İngilizce (anahtar adı asla görünmez), yeni dil = yeni çeviri dosyası.
Tasarım aşaması tüm metinleri `docs/design/prototype/assets/i18n.js` içinde **anahtar → (TR, EN)** çiftleri olarak
verdi (287 anahtar, çoğullar `_one/_other`).

## Karar
- **Qt yerleşik çeviri sistemi**, **ID tabanlı** kullanım: QML'de `qsTrId("nav_home")`, C++'ta `qtTrId("nav_home")`.
  Kimlikler i18n.js anahtarlarıyla aynıdır (prototip ↔ uygulama birebir izlenebilir). Her kullanımın üstüne
  mühendislik metni yorumu yazılır: `//% "Home"` (lupdate bunu kaynak metin olarak alır).
- **Dosyalar:** `i18n/makara_en.ts`, `i18n/makara_tr.ts`. İkisi de tam çeviri içerir (İngilizce de bir "çeviri"dir).
  CMake: `qt_add_translations(makara TS_FILES ... LRELEASE_OPTIONS -idbased LUPDATE_OPTIONS -locations none)`;
  `.qm` dosyaları kaynak olarak gömülür (`:/i18n/`). Hedefler: `update_translations`, `release_translations`.
- **İlk aktarım:** `tools/i18n_import.py` (T-003) i18n.js'i ayrıştırıp iki `.ts` dosyasını üretir:
  `{x}` → `%1, %2…` (sıra her anahtar için deterministik), `{n}` + `_one/_other` → Qt numerus (`%Ln`: binlik ayırıcılı; T-036, `numerus="yes"`,
  TR tek biçim, EN iki biçim). Script tek seferlik değil, idempotenttir (yeniden çalıştırılınca mevcut çevirileri ezmez,
  yeni anahtarları ekler).
- **Yeni metin kuralı:** Kullanıcıya görünen her yeni metin önce `.ts` dosyalarına TR+EN olarak eklenir; kodda düz
  metin yasak. `tools/i18n_check.py` (CTest `unit` etiketi): (1) kaynakta kullanılan her `qsTrId/qtTrId` kimliği her iki
  `.ts`'de bitmiş çeviriye sahip, (2) QML'de `text: "..."` gibi çevrilmemiş düz metin yok (izin listesi: boş string, ikon adları,
  `"…"`), (3) numerus kimlikleri doğru biçimde.
- **Çalışma anında değişim:** `LanguageManager` (C++, QML singleton): `QTranslator` yükler (önce EN taban, TR seçiliyse
  üstüne TR → eksik TR anahtarı EN'e düşer), sonra `QQmlEngine::retranslate()` çağırır. `language` (`system|tr|en`),
  `effectiveLanguage` (`tr|en`), `locale` (QLocale) özellikleri ve `languageChanged` sinyali sunar.
  Varsayılan: `QLocale::system().language()` Türkçe → `tr`, İngilizce → `en`, diğer → `en`. Seçim QSettings'te kalıcı.
- **Biçimlendirme:** `Fmt` QML singleton'ı (C++): `speed(1.3) → "1,3x" / "1.3x"`, `seconds(+0.3) → "+0,3 sn" / "+0.3 s"`,
  `clock(1720) → "00:28:40"`, `durationMinutes(124) → "2 sa 4 dk" / "2 h 4 min"`, `count(1380) → "1.380" / "1,380"`.
  Tümü `LanguageManager.locale`'e bağlıdır; QML bağlamalarında `LanguageManager.revision` özelliği bağımlılık olarak
  kullanılır ki dil değişince yeniden değerlendirilsin.
- **TMDB metadata dili** `LanguageManager.effectiveLanguage`'den türetilir (`tr-TR`/`en-US`, ADR-004).
- **İstisna:** TMDB atıf cümlesi çevrilmez (US-025, US-034); kodda sabit İngilizce metin olarak, açık yorumla tutulur ve
  `i18n_check` izin listesindedir.

## Değerlendirilen alternatifler
- **Metin tabanlı `qsTr("Home")`:** Qt'nin en yaygın kullanımı; ama aynı metin her QML dosyası bağlamında ayrı çevrilir
  ("İptal" 15 kez), ajanların `.ts` XML'ini elle düzenlemesi zorlaşır ve prototip anahtarlarıyla bağ kopar.
- **i18n.js'i JS ile QML'de doğrudan kullanmak:** Qt araçları (lupdate/Linguist, numerus, retranslate) kaybolur; NFR-13(k) zorlaşır.
- **Dil değişince QML motorunu yeniden yüklemek:** Açık sayfa ve oynatma kesilir (US-034 kriterine aykırı).

## Sonuçlar (artı/eksi)
- Artı: Prototip anahtarları = kod kimlikleri; ajanlar mevcut çeviriyi doğrudan kullanır.
- Artı: Eksik çeviri otomatik testte yakalanır; çalışma anında EN'e düşer.
- Eksi: ID tabanlı sistemde lupdate/lrelease'in `-idbased` seçenekleri unutulmamalı (CMake'te sabit).
- Eksi: Biçimlendirme fonksiyonlarının dil değişince yeniden değerlenmesi için `revision` bağımlılığı disiplini gerekir (QML testleri doğrular).

## Güncelleme (2026-12-08, T-046)
- **`revision` bağlama deseni:** QML, C++ fonksiyonunun içinde okuduğu değerleri izlemez; `Fmt` çağıran bağlamalar
  `revision`'ı açıkça okur. Virgül ifadesi (`text: (Fmt.revision, Fmt.speed(x))`) qmllint'in `[comma]` uyarısına takıldığı
  için blok biçimi kullanılır:
  ```qml
  text: { Fmt.revision; return Fmt.speed(Player.speed); }
  ```
  (qmlformat bloğu çok satıra açar; `tst_Retranslate.qml` revision'sız bağlamanın güncellenmediğini karşı örnekle gösterir.)
- **`-idbased` deprecation:** Qt 6.10'da `LRELEASE_OPTIONS -idbased` için "deprecated" bildirimi basılır (lrelease
  kimlik tabanlı kataloğu artık otomatik tanıyor). Seçenek bilinçli olarak tutulur (T-003 kabul kriteri, eski Qt'lerle
  uyum); Qt seçeneği kaldırınca CMake'ten silinir.
- **`i18n_check` kapsamı genişledi:** ternary/`+`/`||`/`??` içindeki literaller, template literal, `qsTr`/`qsTranslate`/
  `qtTr`/`tr`/`QT_TR_NOOP`/`QT_TRANSLATE_NOOP`/`QCoreApplication::translate` (metin tabanlı çeviri yasak), `QT_TRID_NOOP`
  kimlikleri (ertelenmiş kimlikler de `.ts`'te bitmiş olmalı), ek özellikler (`Accessible.name`, `Accessible.description`,
  `label`, `subtitle`, `description`, `caption`, satırın her konumunda) ve koddaki `//% "..."` kaynak metninin
  `makara_en.ts` `<source>`'u ile çelişmesi (lupdate bunu yalnızca uyarı olarak geçer) hata olarak raporlanır.

## Güncelleme (2026-12-16, T-036)
- **QML yalnızca bytecode olarak derlenir** (`QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode"`, `qml/CMakeLists.txt`). qmlcachegen'in
  C++ üretimi, sonucu kullanılmayan `Fmt.revision;` okumasını siliyordu; yalnızca `Fmt`'ten gelen metinler (hız, süre)
  dil değişince eski dilde kalıyordu. Bayrağı kaldırma; `tst_LayoutAudit` bunu yakalar.

# T-036: i18n ve yerleşim denetimi: tamlık, çoğul/biçim, 1024×640 taşma testleri

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 8
- **Story:** US-034, NFR-13, NFR-11 (kontrast regresyonu)
- **Bağımlılık:** T-032, T-035

## Hedef
Must'ların sonunda iki dilin eksiksiz olduğunu, sayı/süre/çoğul biçimlerinin doğru olduğunu ve tüm ana ekranların
1024×640'ta taşmadığını otomatik testlerle güvenceye al.

## Kabul kriterleri
- [x] `i18n_check` tüm kaynakta yeşil: kullanılan her kimlik iki `.ts`'de bitmiş; QML'de çevrilmemiş düz metin yok; kullanılmayan (obsolete) kimlikler raporlanır (hata değil, uyarı).
- [x] QML denetim testi `tst_LayoutAudit.qml`: sahte servislerle her ana ekran ve durum (ana sayfa normal/boş/çevrimdışı/anahtar yok, ızgara, film/dizi detayı, oynatıcı overlay+paneller, eşleşmeyenler+düzeltme diyaloğu, ayarlar tüm bölümler, diskle ilgili tüm diyaloglar) TR ve EN'de 1024×640 pencerede yüklenir; `elide` tanımlı olmayan her görünür `Text`'te `truncated == false` ve `implicitWidth <= width`; elide edilenlerin tooltip'i tam metni içerir.
- [x] Dil değişiminde (TR→EN→TR) açık sayfada TR arayüzde İngilizce, EN arayüzde Türkçe metin kalmadığı her ana ekran için doğrulanır (istisnalar: TMDB cümlesi, dosya adları/yolları, metadata, iz başlıkları).
- [x] Çoğul biçim testleri: "1 bölüm"/"1 episode", "3 bölüm"/"3 episodes", "1 film"/"1 movie" vb. tüm numerus kimlikleri için.
- [x] Biçim testleri (regresyon): OSD hız/gecikme, süreler, tarama sayaçları, tarihler (son tarama) iki dilde `Fmt` ile.
- [x] Rozetlerde büyük harf dönüşümü kullanılmadığı (`font.capitalization` yok) statik kontrolle doğrulanır.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] İki dilde tüm ekranları 1024×640 ve 1920×1080'de gözle gez; kesilen metin yok.

## Teknik notlar
- Tasarım: `docs/03-design.md` "Yapılan doğrulamalar" (prototipte aynı denetim yapıldı). Taşma bulunan yerlerde tasarım kuralı: tek satır elide + tooltip.
- Bu görev bulunan taşmaları da düzeltir (dokunulan dosyalar değişebilir).

## Muhtemel dosyalar
- `tests/qml/tst_LayoutAudit.qml`
- `tests/qml/tst_LanguageSwitchAllPages.qml`
- `tests/unit/tst_plurals.cpp`
- `tools/i18n_check.py`
- `i18n/*.ts`

---
## Developer notları
- `tst_LayoutAudit`: her ana ekran, durum ve diyalog 1024×640'ta TR → EN → TR açık tutularak denetlenir (kesilme, taşma,
  eski dilde kalan metin). Dil değişimi de burada olduğu için ayrı `tst_LanguageSwitchAllPages` yazılmadı. Denetimin kendisi
  `test_auditFindsMistakes` ile sınanır. Kapsam dışı: `StartupErrorWindow`, `StandalonePlayerWindow` (ayrı pencereler).
- Taşma bulunmadı. Bulunan ve düzeltilen dil hataları:
  - Yalnızca `Fmt`'ten gelen metinler (hız, bölüm süresi) eski dilde kalıyordu: qmlcachegen `Fmt.revision;` okumasını
    siliyordu. QML artık yalnızca bytecode olarak derlenir (ADR-008 notu).
  - Açık bağlam menüsü eski dilde kalıyordu (`ContextMenu.retranslate`).
  - Çoğul metinlerde binlik ayırıcı yoktu ("1234 film"): `%n` → `%Ln`.
- `i18n_check`: `font.capitalization` hata, koddan kullanılmayan kimlikler uyarı (56 kimlik, çoğu sonraki görevlerin).
- Çoğul ve biçim testleri zaten vardı (`tst_i18n_acceptance`, `tst_fmt`); ayrı `tst_plurals` yerine binlik ayırıcı eklendi.
- Aktarılan notlar yapıldı: `dlg_remove_text` çoğul, Ayrıntılar/Kaldır adında klasör adı, `RadioGroup` (ok tuşları, tek Tab
  durağı), radyo açıklaması sarılır, `MotionPreference` log kategorisi, T-048 kalıpları elle tarandı (bulgu yok).

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-009 review) `dlg_remove_text` çoğul biçimde değil (EN: "The 1 items"); numerus'a taşı. Ayrıca satırlardaki Ayrıntılar/Kaldır butonlarının `Accessible.name`'i her satırda aynı; klasör adını ekle.
- (T-010 QA/review) Radyo grubunda ok tuşu yok (Genel > Dil). WAI-ARIA radiogroup deseni: grup tek Tab durağı, Yukarı/Aşağı seçimi taşır. Ortak bir `RadioGroup` bileşeni öner.
- (T-010 review, nit) `qml/components/RadioRow.qml:83-90`: açıklama tek satır ve kırpılıyor; uzun metinde `wrapMode` gerekir.
- (T-048 review, kabul kriteri olarak ekle) i18n_check'in taramadığı kalıplar elle denetlenir: handler içinde atama (`text = "x"`, `t.text = "X"`), `Binding { value: "..." }`, metin adı taşımayan özellikler (`property string heading: "..."`), değişkende/arama tablosunda tutulup döndürülen literal'ler. Bulunanlar `qsTrId`'ye taşınır. Ayrıca her `i18n-allow` gerekçeli mi bakılır.
- (T-018 review, nit) `src/platform/MotionPreference.cpp` `ui/UiLog.h`'yi içeriyor (katman yönü ters); log kategorisini platform tarafına taşı. `main.cpp`'de `MotionPreference::setCurrent(&motion)` çıkışta sıfırlanmıyor (zararsız).

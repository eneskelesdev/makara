# T-010: Ayarlar sayfası iskeleti + Genel > Dil

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 2
- **Story:** US-034
- **Bağımlılık:** T-008

## Hedef
Ayarlar sayfasını (sol gezinme: Genel · Kütüphane · TMDB · Altyazılar · Hakkında) kur ve Genel > Dil seçimini bağla:
"Sistem dili" / "Türkçe" / "English", yeniden başlatmadan anında geçiş, kalıcı.

## Kabul kriterleri
- [ ] Ayarlar sayfası sol gezinmeli tek sayfadır (S-08): Genel, Kütüphane, TMDB, Altyazılar, Hakkında bölümleri; henüz yapılmamış bölümler yer tutucu; `Router.openSettings(section)` ilgili bölümü açar.
- [ ] Genel > Dil: üç seçenek (radio satırı); dil adları her zaman kendi dillerinde ("Türkçe", "English"; "Sistem dili" metni arayüz dilinde); varsayılan seçim "Sistem dili".
- [ ] Seçim yapılınca ≤1 sn içinde görünür tüm metinler (üst çubuk, ayarlar, açık diyalog) yeni dile geçer; açık sayfa yeniden yüklenmez ve kaydırma konumu korunur (QML testi: dil değişiminden önce/sonra aynı sayfa nesnesi, `contentY` aynı).
- [ ] Seçim QSettings'te kalıcıdır; uygulama yeniden başlatıldığında (sistem dili farklı olsa bile) korunur (test: `LANG=de_DE.UTF-8` ile `tr` seçili profil Türkçe açılır).
- [ ] "Sistem dili" seçiliyken etkin dil T-003 kuralına göre belirlenir; seçenek satırında etkin dil bilgisi gösterilir (ör. "Sistem dili (Türkçe)").
- [ ] `LanguageManager.languageChanged` sinyali yayılır (T-031 metadata yenilemesi buna bağlanacak); bu görevde sinyal yayıldığı testle doğrulanır.

## Teknik notlar
- Tasarım: `docs/design/prototype/s08-settings.html` (Genel bölümü).
- `LanguageManager` T-003'te hazır; bu görev yalnızca UI ve kalıcılık entegrasyonu.
- Altyazı dil tercih sırası (US-026) Altyazılar bölümünde, T-038'de; arayüz dilinden bağımsızdır.

## Muhtemel dosyalar
- `qml/pages/SettingsPage.qml`
- `qml/pages/settings/GeneralSection.qml`
- `qml/components/RadioRow.qml`
- `tests/qml/tst_SettingsLanguage.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-008 review, minor) `qml/components/Toast.qml:27,56`: işaretçi zaten toast üzerindeyken `show()` çağrılırsa sayaç yine başlıyor; yalnızca `!hover.hovered` iken başlat ve test ekle.
- (T-008 review, minor) `qml/Theme.qml:278,282`: `topbarFade` gradient'i `colorTopbarFade` değerini literal hex olarak tekrarlıyor; özelliğe bağla.
- (T-009 review) Kütüphane bölümünü (`qml/pages/settings/LibrarySection.qml`; T-009'da SettingsPage geçici olarak yalnız onu gösteriyor) ayarlar iskeletine bağla; `tst_Router.qml` ve `tst_ShellQa.qml` beklentilerini güncelle.

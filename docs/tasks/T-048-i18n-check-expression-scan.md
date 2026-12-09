# T-048: i18n_check ifade bazlı tarama (çok satırlı ifadeler)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-034 (altyapı), NFR-13
- **Bağımlılık:** T-046
- **Kaynak:** T-046 QA bulgu 1–2 ve review (minor); Batch 2 raporu karar 4 (kullanıcı 2026-12-09'da onayladı; orkestratör ekledi)

## Hedef
`tools/i18n_check.py` QML/C++ kaynağını satır satır tarıyor; qmlformat'ın birden çok satıra böldüğü ifadelerdeki
çevrilmemiş metni kaçırıyor. Batch 3–4'ün metin yoğun ekranlarından önce tarama ifade bazlı yapılsın.

## Kabul kriterleri
- [ ] Bir özelliğin değeri birden çok satıra yayıldığında (ternary, `+` birleştirme, `||`/`??`/`&&`, parantezli dal,
      `{ ... return "x" }` blok bağlaması) içindeki çevrilmemiş string literal hata olarak raporlanır; hata satırı
      literal'in gerçek satırıdır.
- [ ] `tests/unit/tst_i18n_tools.py` içindeki `test_known_gap_multiline_ternary` (`expectedFailure`) artık geçer;
      `expectedFailure` işareti kaldırılır. Parantezli dal (`c ? qsTrId("x") : ("Done")`) için kırmızı/yeşil test.
- [ ] Metin tabanlı çağrı tespitinde yanlış pozitifler giderilir: C++ blok yorumu (`/* tr("x") */`) ve string içeriği
      (`"... qsTr( ..."`) hata vermez; `obj->tr("x")` yakalanır. Her biri için test.
- [ ] Mevcut T-046 kalıplarının hepsi (tek satır) aynı sonucu vermeye devam eder; mevcut `qml/` ve `src/` ağacı
      temiz geçer (yanlış pozitif yok). Yeni bir yanlış pozitif çıkarsa düzeltilir, `i18n-allow` kaçışıyla
      susturulmaz.
- [ ] `label`/`description`/`caption`/`subtitle` anahtarlarının JS nesne anahtarı olarak eşleşmesi (T-046 review nit)
      gözden geçirilir; kapsam değişirse gerekçe görev notlarına.
- [ ] `tools/lint.sh` süresi kayda değer artmaz (önce/sonra ölçümü notlara).

## Teknik notlar
- Python stdlib ile (yeni bağımlılık yok). QML/JS için tam ayrıştırıcı gerekmez: yorumları ve string'leri doğru
  atlayan küçük bir tokenizer + parantez/köşeli/süslü derinliğiyle ifade sınırı (özellik `ad:` başlangıcından
  derinlik 0'da satır sonu/`;`/`}`'ye kadar) yeterli olabilir.
- Ayrıntı: docs/tasks/T-046-qml-foreign-registration-i18n-check.md → QA sonucu ve Review sonucu.

## Muhtemel dosyalar
tools/i18n_check.py, tools/i18n_lib.py, tests/unit/tst_i18n_tools.py

---
## Developer notları

## QA sonucu

## Review sonucu

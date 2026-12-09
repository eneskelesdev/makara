# T-048: i18n_check ifade bazlı tarama (çok satırlı ifadeler)

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-034 (altyapı), NFR-13
- **Bağımlılık:** T-046
- **Kaynak:** T-046 QA bulgu 1–2 ve review (minor); Batch 2 raporu karar 4 (kullanıcı 2026-12-09'da onayladı; orkestratör ekledi)

## Hedef
`tools/i18n_check.py` QML/C++ kaynağını satır satır tarıyor; qmlformat'ın birden çok satıra böldüğü ifadelerdeki
çevrilmemiş metni kaçırıyor. Batch 3–4'ün metin yoğun ekranlarından önce tarama ifade bazlı yapılsın.

## Kabul kriterleri
- [x] Bir özelliğin değeri birden çok satıra yayıldığında (ternary, `+` birleştirme, `||`/`??`/`&&`, parantezli dal,
      `{ ... return "x" }` blok bağlaması) içindeki çevrilmemiş string literal hata olarak raporlanır; hata satırı
      literal'in gerçek satırıdır.
- [x] `tests/unit/tst_i18n_tools.py` içindeki `test_known_gap_multiline_ternary` (`expectedFailure`) artık geçer;
      `expectedFailure` işareti kaldırılır. Parantezli dal (`c ? qsTrId("x") : ("Done")`) için kırmızı/yeşil test.
- [x] Metin tabanlı çağrı tespitinde yanlış pozitifler giderilir: C++ blok yorumu (`/* tr("x") */`) ve string içeriği
      (`"... qsTr( ..."`) hata vermez; `obj->tr("x")` yakalanır. Her biri için test.
- [x] Mevcut T-046 kalıplarının hepsi (tek satır) aynı sonucu vermeye devam eder; mevcut `qml/` ve `src/` ağacı
      temiz geçer (yanlış pozitif yok). Yeni bir yanlış pozitif çıkarsa düzeltilir, `i18n-allow` kaçışıyla
      susturulmaz.
- [x] `label`/`description`/`caption`/`subtitle` anahtarlarının JS nesne anahtarı olarak eşleşmesi (T-046 review nit)
      gözden geçirilir; kapsam değişirse gerekçe görev notlarına.
- [x] `tools/lint.sh` süresi kayda değer artmaz (önce/sonra ölçümü notlara).

## Teknik notlar
- Python stdlib ile (yeni bağımlılık yok). QML/JS için tam ayrıştırıcı gerekmez: yorumları ve string'leri doğru
  atlayan küçük bir tokenizer + parantez/köşeli/süslü derinliğiyle ifade sınırı (özellik `ad:` başlangıcından
  derinlik 0'da satır sonu/`;`/`}`'ye kadar) yeterli olabilir.
- Ayrıntı: docs/tasks/T-046-qml-foreign-registration-i18n-check.md → QA sonucu ve Review sonucu.

## Muhtemel dosyalar
tools/i18n_check.py, tools/i18n_lib.py, tests/unit/tst_i18n_tools.py

---
## Developer notları
**Ne yapıldı**
- `tools/i18n_lib.py`: `ID_CALL` regex'i yerine küçük bir tokenizer (`tokenize_source(text, cpp)` → `Token`/`Comment`
  listeleri) ve `ID_CALL_NAME`. Yorumlar (`//`, `/* */`, çok satırlı), `'`/`"` string'leri, JS template literal'leri
  (iç içe `${}` dahil), JS regex literal'leri (önceki token'a göre bölme/regex ayrımı), C++ raw string (`R"x(...)x"`)
  ve rakam ayırıcıları (`1'000`) bütün olarak atlanır; her token satır numarası ve "önünde satır sonu var" bilgisi taşır.
- `tools/i18n_check.py`: satır döngüsü yerine dosya başına token akışı (`scan_file`).
  - ID çağrısı / `//%` / metin tabanlı çağrı tespiti token üzerinde: yorum ve string içeriği artık kod sayılmaz;
    `obj->tr(` ve `X::tr(` yakalanır (C++'ta `obj.tr(` de; QML/JS'de `.tr(`, `?.tr(`, `function tr(` benzer adlı JS
    metodu olarak atlanır, T-046 davranışı). `qtTrId(` ile argüman farklı satırda olsa da ID bulunur.
  - Metin özelliği kontrolü ifade bazlı: özellik başı (`text:`, `readonly property string label:`, `Accessible.name:`,
    JS nesne anahtarı) `{ } ; ,` sonrası ya da satır başında aranır; değer, derinlik 0'da `;`/`,`/kapanan parantez ya da
    devam etmeyen satır sonuyla biter (önceki token ya da sonraki satırın ilk token'ı ikili operatör/`?`/`:`/`.` ise
    devam eder; parantez/köşeli/süslü içinde satır sonu değeri bitirmez → `{ ... return "x" }` bloğu tümüyle taranır).
    Değer konumu: özellik `:`'sı, `?`, ternary `:` (`?` sayacıyla nesne anahtarı `:`'sından ayrılır), `+`, `||`, `??`,
    `&&`, `return`, ve değer konumundaki gruplama `(` (çağrı parantezi değil). Karşılaştırılan literal (`==`/`===`/
    `!=`/`!==` öncesi ya da sonrası) metin değil. Template literal değerin herhangi bir yerinde hata. Hata satırı
    literal'in kendi satırı; aynı literal iki başlıktan (iç içe anahtar) gelirse bir kez raporlanır.
  - `i18n-allow` artık yalnızca yorumda aranır; literal'in satırında ya da özellik başının satırında olabilir.
- `tests/unit/tst_i18n_tools.py`: `test_known_gap_multiline_ternary` üzerindeki `expectedFailure` kaldırıldı (geçiyor).
  Yeni `ExpressionScan` sınıfı (12 test): çok satırlı ternary/`+`/`||`/`??`/`&&` (satır numaraları), parantezli dal
  kırmızı/yeşil, blok bağlaması `return` kırmızı/yeşil, değerin satır sonunda bitmesi (sonraki özelliğin literal'i
  karışmaz), çok satırlı template + `i18n-allow`, regex/template içeriği kod sayılmaz, C++ blok yorumu / string / raw
  string içindeki çağrılar geçer, `obj->tr`/`QObject::tr(` (bölünmüş)/blok yorum sonrası `tr` doğru satırda yakalanır,
  bölünmüş `qtTrId(` + `//%`, JS nesne anahtarı `label`/`description` kontrolü. Yeni testlerin 9'u eski uygulamayla
  kırmızı (kontrol edildi; 3'ü yeşil/regresyon testi).

**Sapmalar / kararlar**
- `" / "` `ALLOWED_LITERALS`'a eklendi. İfade bazlı tarama mevcut ağaçta tek yeni bulgu verdi:
  `qml/player/PlayerPage.qml:170` `text: { Fmt.revision; return Fmt.clock(pos) + " / " + Fmt.clock(dur); }` (eski
  tarama blok içini görmüyordu). Bu iki süre arasındaki dile bağlı olmayan ayırıcı ("·" ile aynı sınıf); AC gereği
  `i18n-allow` ile susturulmadı, QML'e de dokunulmadı. `" - "` gibi diğer ayırıcılar T-046 QA testinin istediği gibi
  hata vermeye devam eder (çeviriye `+` ile eklenen ayırıcı söz dizimi sorunu). İstenirse alternatif: oynatıcıya
  `%1 / %2` biçimli bir i18n ID'si (takip işi).
- JS nesne anahtarı eşleşmesi (T-046 review nit) gözden geçirildi, **kapsam değişmedi**: mevcut ağaçta bu anahtarlarla
  görünmeyen veri taşıyan nesne yok, `label`/`description` satırları ekranda metin olarak gösteriliyor
  (`test_literals_in_any_position_fail` bunu bekliyor). Yeni tarama ternary `:`'yı nesne anahtarı `:`'sından ayırdığı
  için metin değerinin içindeki başka adlı nesne anahtarları (`{ kind: "movie" }`) artık yanlış pozitif vermez.
  Görünmeyen veri anahtarı gerekirse başka ad kullanılmalı (ör. `key`, `role`).
- Problem sırası: dosya içinde önce çağrı/ID bulguları, sonra literal bulguları (eskiden satır sırasıyla karışıktı).
- Bilinen sınırlar: `${}` içindeki literal'ler ve yorum dışı `i18n-allow` (string içinde) dikkate alınmaz; değer içinde
  `return` geçen iç fonksiyonların dönüşleri de metin sayılır (gerçek kodda örnek yok).
- Eklenen bağımlılık yok (Python stdlib).

**Süre:** `python3 tools/i18n_check.py` önce 0,12 sn → sonra 0,13 sn (85 ID, ~370 KB kaynak). aynı makinede eski/yeni
yan yana 3 ölçüm: eski 0,11 sn, yeni 0,12–0,13 sn. `tools/lint.sh` toplam: ilk ölçüm 18,3 sn (soğuk; qmllint hedefi
yeniden derlendi), sıcak önbellekle 2,3–2,5 sn; i18n_check payı ~+0,01 sn, kayda değer artış yok.

**Değişen dosyalar:** tools/i18n_check.py, tools/i18n_lib.py, tests/unit/tst_i18n_tools.py.
CLAUDE.md ve tools/lint.sh değişmedi (komut ve kapsam aynı).

**Test:** `cmake --build --preset dev` uyarısız · `ctest --preset dev` 63/63 geçti · `tools/lint.sh` temiz
(i18n_check: ok, 85 ID) · `python3 tests/unit/tst_i18n_tools.py .` 50/50 (beklenen hata yok; önce 38, 1 expectedFailure).

## QA sonucu
**Sonuç:** PASS
**Komut:** `ctest --preset dev` → 63/63 · `python3 tests/unit/tst_i18n_tools.py .` → 60/60 (2 beklenen hata: belgelenmiş sınırlar) ·
`tools/lint.sh` → temiz (i18n_check: ok, 85 ID) · `cmake --build --preset dev` → iş yok/uyarısız

| Kriter | Sonuç | Test |
|---|---|---|
| Çok satırlı değerde (ternary, `+`, `\|\|`/`??`/`&&`, parantezli dal, `{ return }` blok) literal hata, satır = literal'in satırı | PASS | `ExpressionScan.test_multiline_values_fail_on_the_literal_line`, `test_block_binding_return_fails`; QA: `QaT048Patterns.test_operator_at_line_start_or_end` (operatör satır başında/sonunda), `test_nested_ternary_multiline`, `test_translation_plus_literal_chain_multiline`, `test_block_binding_returns_in_if_else_and_switch`, `test_property_declarations_multiline`, `test_qmlformat_shapes_wrapped_call_argument` |
| `test_known_gap_multiline_ternary` `expectedFailure`'sız geçer; parantezli dal kırmızı/yeşil | PASS | `QaT046Patterns.test_known_gap_multiline_ternary`, `ExpressionScan.test_parenthesised_branch_fails` / `_translated_passes` |
| Blok yorum / string içi çağrı yanlış pozitif değil; `obj->tr("x")` yakalanır | PASS | `ExpressionScan.test_calls_in_block_comments_and_strings_pass`, `test_member_tr_fails`; QA: `test_cpp_multiline_id_call_and_source_comment` (`'"'` char literal, özel ayraçlı raw string, bölünmüş `QCoreApplication::translate(`) |
| T-046 kalıpları aynı; mevcut `qml/` + `src/` temiz | PASS | `Check.*`, `CheckPatterns.*`, `QaT046Patterns.*` (değişmeden yeşil), `Check.test_real_repository_passes`, `QaT046Patterns.test_real_qml_tree_is_clean_and_scanned` |
| `label`/`description`/... nesne anahtarı gözden geçirildi | PASS | `ExpressionScan.test_object_key_text_properties_still_checked`; gerekçe Developer notlarında |
| `tools/lint.sh` süresi kayda değer artmaz | PASS | Elle: `i18n_check.py` 3 ölçüm 0,12–0,13 sn (dev notuyla aynı) |
| (QA) lint.sh uçtan uca i18n_check'i çağırıyor | PASS | Elle: repo'nun geçici kopyasında (scratchpad, gerçek ağaç değil) lint önce `lint passed`; qmlformat-temiz çok satırlı blok bağlamalı `qml/components/QaProbe.qml` (`return busy ? qsTrId("nav_movies") : "Not translated";`) eklenince `QaProbe.qml:10: untranslated literal` + `lint FAILED: i18n_check`, rc=1. Aynı dosya eski (HEAD) checker'la `ok` → yeni tarama gerçek bir açığı kapatıyor. Gerçek ağaçta iz yok (`git status` yalnızca beklenen dosyalar). |

Yeni QA testleri (`tests/unit/tst_i18n_tools.py` → `QaT048Patterns`, 10 test): 8'i eski (HEAD) checker'a karşı kırmızı,
yenisiyle yeşil (kontrol edildi); 2'si `expectedFailure` ile belgelenmiş sınır (aşağıda 2 ve 3).

**Gözlem (bilgi):** Repo'nun `.qmlformat.ini` ayarıyla qmlformat, elle bölünmüş ternary/`+`/`||` zincirlerini **tek satıra
birleştiriyor** (denendi). Biçimlenmiş kodda çok satırlı değerler pratikte `{ ... }` blok bağlamaları (`PlayerPage.qml:153/168`,
`BrowsePage.qml:15` switch, `LibrarySection.qml:499`) ve sarılmış çağrı argümanlarından (`GeneralSection.qml:95`) gelir;
tarama ikisini de kapsıyor. Elle bölünmüş biçim de (lint'ten önce) yakalanıyor.

**Bulunan hatalar:** Kabul kriterini bozan hata yok. Bulgular (önem sırasıyla):
1. **Minor (karar onayı gerekli): `" / "` global istisnası.** Ayırıcı TR/EN'de aynı ve prototip de (`s06-player.html:80`) düz
   `' / '` kullanıyor; dile bağlı değil, "·" ile aynı sınıf → bugünkü iki dil için kabul edilebilir. Ancak istisna global:
   herhangi bir metin özelliğinde `qsTrId("x") + " / " + y` artık sessizce geçer (ör. "3 / 10 bölüm" gibi çeviride sırası
   değişmesi gereken kalıplar). Ayrıca `DiagnosticsPanel.qml:63` de aynı ayırıcıyı kullanıyor (orada `value:` metin özelliği
   değil). Öneri (takip, bloklamaz): oynatıcı süresi için `%1 / %2` biçimli bir ID ya da `Fmt.clockPair(pos, dur)`; sonra istisna
   kaldırılır.
2. **Minor: ternary çağrı argümanı/indeks/nesne içindeyken yanlış pozitif.** `text: Fmt.duration(x, compact ? "short" : "long")`,
   `text: model[c ? "title" : "name"]`, `text: f({ mode: c ? "a" : "b" })` → "untranslated literal". Tek satırlı ilk iki biçim
   T-046'da da vardı (regresyon değil); çok satırlı ve nesne içi biçim yeni tarama ile eklendi. Mevcut ağaçta örnek yok.
   Neden: `value_literals` içinde `?` / ternary `:` değer-konumu olmayan bir `(`/`[`/`{` grubunun içinde de değer konumu
   başlatıyor. Test: `QaT048Patterns.test_known_false_positive_ternary_in_call_argument` (`expectedFailure`).
   Yeniden üretme: `Item { Text { text: Fmt.duration(x, compact ? "short" : "long") } }` → beklenen ok, gerçekleşen 2 hata.
   (Not: `qsTrId("a").arg(c ? "x" : "y")` aynı mekanizmayla yakalanıyor; orada metin olduğu için doğru sonuç.)
3. **Bilgi (kapsam dışı): atamalar ve `Binding.value`.** `Component.onCompleted: text = "Hello"`, `onClicked: { t.text = "X" }`,
   `Binding { property: "text"; value: "Hello" }` ve metin adı taşımayan `property string heading: "..."` taranmıyor (AC
   özellik değerleriyle sınırlı; T-046'da da böyleydi). Değişkene atanıp döndürülen literal (`const s = "Hi"; return s;`) ve
   eşleme tablosu (`({ movie: "Film" })[kind]`) de yakalanmaz. Test: `test_known_gap_assignments_and_binding_value`
   (`expectedFailure`); ileride kapatılırsa işaret kaldırılır. Metin yoğun ekranlarda (Batch 3–4) review'da göz önünde tutulmalı.
4. **Bilgi:** `i18n-allow` özellik başının satırındaysa çok satırlı değerin (blok bağlaması dahil) tüm literal'lerini susturur
   (geliştirici notundaki tasarım). Kaçış dar tutulmalı; review'da `i18n-allow` kullanımları gözden geçirilmeli.

## Review sonucu
**Sonuç:** APPROVE
**Bulgular:**
- [minor] tools/i18n_check.py:38 (`ALLOWED_LITERALS` içindeki `" / "`): istisna global, yani herhangi bir metin özelliğinde
  `qsTrId("x") + " / " + y` sessizce geçiyor. Kontrol edildi: `text: qsTrId("nav_movies") + " / " + "Films"` ifadesinde
  yalnızca "Films" raporlanıyor. Bugünkü kullanımlar dile bağlı değil (iki süre ya da iki sayı arasında; prototip
  `s06-player.html:80` de düz `' / '` kullanıyor). Bu yüzden bu görevde **kabul**: `i18n-allow` ile susturmaktan iyi,
  tarayıcıyı bağlama duyarlı yapıp ("yalnız iki Fmt çağrısı arasında") daraltmak ise bu görev için orantısız karmaşıklık.
  Kaldırılması takip işi olarak T-023'e aktarılmalı (aşağıda).
- [minor] tools/i18n_check.py:136-153 (`value_literals`, `?` / ternary `:` işlemesi): değer konumunda olmayan bir `(`/`[`/`{`
  grubunun içindeki ternary de değer konumu başlatıyor. `Fmt.duration(x, c ? "short" : "long")`, `model[c ? "a" : "b"]` ve
  `f({ mode: c ? "a" : "b" })` yanlış pozitif veriyor (QA bulgu 2, `expectedFailure` ile belgelenmiş). Mevcut ağaçta örnek
  yok, tek satırlı biçim T-046'da da vardı. Bu görevde düzeltilmesi **gerekmez**: doğru düzeltme çağrı adına bakmayı
  gerektirir, çünkü `qsTrId("a").arg(c ? "x" : "y")` doğru olarak yakalanıyor. İlk gerçek örnekte araç düzeltilmeli,
  `i18n-allow` ile susturulmamalı (bu görevin AC 4 ilkesi).
- [minor] tools/i18n_check.py:174 (`head_allowed`): özellik başının satırındaki `i18n-allow`, çok satırlı değerin tamamını
  (blok bağlamasının bütün `return`'leri dahil) susturuyor. Bugün ağaçta hiç `i18n-allow` yok. Tek planlı kullanım TMDB
  atıf cümlesi (T-035) ve orada geniş kapsam doğru davranış. **Kabul**. Yalnız ileride her `i18n-allow` review'da
  satır satır gerekçelendirilmeli (aşağıda).
- [nit] tools/i18n_check.py:57 (`SOURCE_COMMENT`): `//%` artık satır başında olmasa da (kod sonundaki yorum olarak da)
  tanınıyor ve bir sonraki ID çağrısına bağlanıyor. Kontrol edildi: `qtTrId("a"); //% "X"` sonraki satırdaki çağrıya
  bağlanıyor. lupdate'in meta yorum bağlama davranışıyla tutarlı, eski davranıştan farklı. Developer notlarında
  "Sapmalar" altına bir satır eklenebilir.
- [nit] tests/unit/tst_i18n_tools.py: `" / "` istisnası için açık bir test yok, yalnız gerçek ağaç testiyle dolaylı olarak
  kapsanıyor. `Fmt.clock(a) + " / " + Fmt.clock(b)` geçer, `" - "` hata verir şeklinde bir çift, istisna kaldırılınca
  güncellenecek yeri belirgin kılar.
- [nit] tools/i18n_check.py modül docstring'i: kapsanmayan durumlar (atamalar, `Binding.value`, metin adı taşımayan
  özellikler, `${}` içi) yalnız görev dosyasında yazıyor. Aracın docstring'inde bir "Not checked" maddesi olsaydı,
  ileride okuyan kişi aracın garantisini abartmazdı.

**Değerlendirme notları:** Tokenizer (~180 satır) makul: sorumluluğu dar (yalnız literal/yorum sınırları), docstring'i
sınırını açıkça söylüyor, her düzenli ifadenin amacı adından ya da yorumundan anlaşılıyor. `value_literals` durum makinesi
en yoğun kısım ama değişken adları (`groups`, `ternaries`, `value_position`) ve üstteki küme sabitlerinin yorumları yeterli.
Testler anlamlı: yeni testlerin çoğu eski uygulamaya karşı kırmızı olarak doğrulanmış, satır numarasını da kontrol ediyorlar,
bilinen sınırlar `expectedFailure` ile kayıtlı. Kapsam görevle sınırlı, yeni bağımlılık yok. Elle doğrulama:
`python3 tests/unit/tst_i18n_tools.py .` 60/60 (2 expectedFailure), `tools/i18n_check.py` ok. Scratch ağaçta satır başında
`?`/`:` ile bölünmüş ternary, nesne anahtarı `label:` ve değeri sonraki satıra taşan `width: 3 \n - 1` (yanlış pozitif yok)
denendi.

**Kullanıcının dikkatine:**
- `" / "` artık i18n_check'te dile bağlı olmayan ayırıcı olarak global izinli. Bilinçli olarak kabul edilmiş bir teknik borç;
  T-023'te kaldırılması öneriliyor.
- i18n_check'in kapsamadığı durumlar var (atamalar, `Binding.value`, metin adı taşımayan özellikler). Batch 3–4 ekranlarında
  bunlar araçla değil review ile yakalanmalı.

### Sonraki görevlere aktarılacak notlar
1. **T-023 (oynatıcı ekranı, Batch 5):** Geçen/toplam süre için `%1 / %2` biçimli bir i18n ID'si (ör. `player_time_pair`) ya da
   `Fmt.clockPair(pos, dur)` eklensin. `PlayerPage.qml:170` buna geçirilsin, ardından `" / "` `tools/i18n_check.py`
   `ALLOWED_LITERALS`'tan çıkarılsın (`DiagnosticsPanel.qml:63` `value:` metin özelliği olmadığı için etkilenmez). AC olarak
   T-023'e eklenmesi önerilir.
2. **Batch 3–4 ekran görevlerinin (T-016…T-021, T-029, T-030) review ve QA'sı için:** i18n_check yalnız metin adlı özellik
   değerlerini tarıyor. `x.text = "..."` atamaları, `Binding { value: "..." }`, metin adı taşımayan `property string heading:`,
   değişkene atanıp döndürülen literal ve eşleme tablosu (`({ movie: "Film" })[kind]`) elle kontrol edilmeli. Önerilen yer:
   CLAUDE.md i18n bölümüne tek satır ("i18n_check atamaları ve Binding.value'yu taramaz; review'da kontrol et") ve T-036
   (i18n/yerleşim denetimi) için kabul kriteri olarak bu kalıpların denetimi. CLAUDE.md değişikliği orkestratör ya da kullanıcı
   kararıdır.
3. **Her review:** Eklenen her `i18n-allow` gerekçelendirilmeli. Özellik başı satırındaki `i18n-allow` bütün çok satırlı değeri
   susturur, bu yüzden mümkünse literal'in kendi satırına konmalı. Ternary-argüman yanlış pozitifi (bulgu 2) ilk ortaya
   çıktığında araçta düzeltilmeli, `i18n-allow` ile susturulmamalı.

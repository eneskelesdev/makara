# T-026: PlaybackSession: konum kaydı, 30 sn / %90 kuralları, iz ve gecikme geri yükleme

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 6
- **Story:** US-016, US-017 (otomatik), US-013 (iz kalıcılığı), US-014 (gecikme kalıcılığı), US-015 (seçili harici altyazı)
- **Bağımlılık:** T-022, T-025, T-006

## Hedef
Oynatılan dosyanın ilerlemesini ve tercihlerini kalıcı tutan `PlaybackSession`'ı yaz: en geç 10 sn'de bir ve çıkışta
konum kaydı, 30 sn altı/%90 üstü kuralları, kayıtlı ses/altyazı izi ve gecikmenin geri yüklenmesi, devam/baştan başlama.

## Kabul kriterleri
- [ ] Oynatma sürerken konum en geç 10 sn'de bir `playback_state`'e yazılır (sahte `Clock` + FakePlayerEngine ile test; gerçek süreçte zorla sonlandırma sonrası kayıp ≤10 sn — `integration`: alt süreç `SIGKILL`).
- [ ] Oynatıcıdan çıkış, pencere kapatma ve uygulama kapanışında konum ±1 sn doğrulukla kaydedilir (`aboutToQuit` ve sayfa kapanışı testleri).
- [ ] `ProgressPolicy` (saf): konum <30 sn → konum yazılmaz (periyodik kayıtta da); kaydı olmayan öğe "başlanmamış" kalır, kaydı olan öğede (ör. "Baştan başla" sonrası 20. sn'de çıkış) önceki kayıtlı konum değiştirilmez; 30 sn ≤ konum < %90 → kaydedilir; ≥%90 → `watched=1`, `watched_at`, konum NULL. Eşik sabit %90 (ayar yok). Birim testleri sınır değerlerinde (29,9 / 30,0 / %89,9 / %90,0).
- [ ] "Devam et" kayıtlı konumdan başlar; kayıtlı ses izi (`aid:n`), altyazı izi (`sid:n` / `ext:<id>` / `off`) ve gecikme uygulanır; "Baştan başla" 0'dan başlar ama iz tercihleri ve gecikme yine uygulanır (FakePlayerEngine çağrı sırası testi + gerçek libmpv `integration`).
- [ ] Kullanıcı oynatma sırasında iz veya gecikme değiştirince değer dosyaya kaydedilir; başka bir dosya 0 gecikme ve kendi varsayılan izleriyle başlar (test).
- [ ] İzlenmiş öğe tekrar oynatılınca baştan başlar ve izlendi işareti korunur.
- [ ] Eşleşmemiş dosyalar için de ilerleme tutulur (US-019).
- [ ] Kayıt anahtarı `file_id` olduğundan disk farklı yola bağlandığında (FakeVolumeSource) "Devam et" kayıtlı konumdan (±1 sn) ve kayıtlı izlerle başlar (US-033 testi).
- [ ] Hata ile biten oynatmada (`EndReason::Error`) ilerleme kaydı değişmez (US-010).
- [ ] `last_played_at` her kayıtta güncellenir (İzlemeye devam et sıralaması için).

## Teknik notlar

> **T-004 review notu (orkestratör):** Kesik dosya tespiti bir sezgi (`MpvEngine::isPrematureEof`, `m_furthestPosition`). Ortadan kesilmiş bir filmde kullanıcı %90 ve sonrasına sararsa ya da sona yakından devam ederse motor `Eof` raporlar (hata yerine normal bitiş). Bu durumda film yanlışlıkla "izlendi" sayılabilir; ayrıca kesik filmde hata ancak kesik noktaya gelince gelir. İlerleme/izlendi kuralı bu iki durumu hesaba katmalı (ör. `Eof` anındaki gerçek oynatılan konum %90'ın altındaysa izlendi işaretleme).

- ADR-010: süreler enjekte (`saveIntervalMs`). Kayıt DB yazımı ana thread'de, hafif (tek satır UPSERT).
- `PlayRequest { fileId, mode: Resume | Start | Ask }` → `Ask` modunda UI seçim diyaloğu (T-021/T-028).
- `hidden_from_continue` yeni bir izlemede 0'a çekilir (T-028 kuralı).
- Varsayım (PRD'de açık değil): "Baştan başla" ile açılıp 30 sn dolmadan çıkılırsa önceki kayıtlı konum korunur (veri kaybını önlemek için). Developer notlarında belirt.

## Muhtemel dosyalar
- `src/core/ProgressPolicy.{h,cpp}`
- `src/player/PlaybackSession.{h,cpp}`
- `tests/unit/tst_progress_policy.cpp`
- `tests/unit/tst_playback_session.cpp`
- `tests/integration/tst_playback_session_mpv.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

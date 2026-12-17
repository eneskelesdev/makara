# T-044: Kütüphane dışı dosyayı açma: Ctrl+O, sürükle-bırak, komut satırı (Could)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 11
- **Story:** US-032 (Could; zaman yoksa "Sonra"ya kayar)
- **Bağımlılık:** T-026

## Hedef
Uygulama genel amaçlı oynatıcı olarak da kullanılabilsin: kütüphanede olmayan tek bir video dosyası açılıp tüm izleme
araçlarıyla oynatılsın; kalınan yer dosya yoluna göre hatırlansın ama dosya kütüphaneye eklenmesin.

## Kabul kriterleri
- [ ] Ana pencerede `Ctrl+O` dosya seçiciyi açar (video uzantı filtresi); seçilen video oynatıcıda açılır.
- [ ] Ana pencereye video dosyası sürüklenip bırakılınca oynatılır (altyazı dosyası değilse).
- [ ] `makara <yol>` ile başlatılınca dosya doğrudan oynatılır (T-005 davranışı, bu görevde kalıcılıkla birlikte).
- [ ] Kütüphane dışı dosyada izleme araçlarının hepsi (US-011–US-015) çalışır; kalınan yer, iz ve gecikme dosyanın mutlak yoluna göre ayrı bir tabloda (`external_playback_state`, göç `0004`) hatırlanır; dosya kütüphaneye eklenmez, raflarda görünmez (test).
- [ ] Kütüphanedeki bir dosya bu yollarla açılırsa kütüphane kaydı kullanılır (ilerleme kütüphane öğesine yazılır).
- [ ] Yüklenen harici altyazılar bu dosya için de veri dizininde saklanır; arşive yazılmaz.

## Teknik notlar

> **T-004 QA/review notu (orkestratör):** mpv bir klasör yolu verilince içindeki dosyaları playlist olarak oynatıyor (`directory-mode=ignore` mpv 0.41'de işe yaramıyor). Kütüphane dışı dosya açma girişlerinde (Ctrl+O, sürükle-bırak, komut satırı) yolun normal dosya olduğu, GUI thread'ini bloklamadan (harici HDD uyuyor olabilir) kontrol edilmeli; ya da motor REDIRECT olayında `Error` + `stop` yapmalı. QA testi `directoryPathIsNotPlayedAsAPlaylist` şu an "expected failure"; bu görevde geçer hâle getirilmeli.

- Kütüphanede mi kontrolü: yol → `identifyPath` (T-007) → `(uuid, rel_path)` → `media_files` araması.
- Tasarım: `docs/03-design.md` varsayım 13.

## Muhtemel dosyalar
- `src/library/ExternalFileResolver.{h,cpp}`
- `src/data/migrations/0004_external_playback.sql`
- `qml/Main.qml`
- `tests/integration/tst_external_file.cpp`
- `tests/qml/tst_OpenFile.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-039) İnternetten altyazı arama yalnız kütüphane dosyalarında açık (`PlayerPage.onlineSearchAvailable`, `fileId > 0`); dış dosyalar için
  altyazı saklama gelince burada da açılmalı.

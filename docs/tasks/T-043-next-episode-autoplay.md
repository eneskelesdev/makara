# T-043: Sonraki bölümü otomatik oynatma (Could)

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 11
- **Story:** US-031 (Could; zaman yoksa "Sonra"ya kayar)
- **Bağımlılık:** T-028

## Hedef
Bir bölüm bitince sıradaki bölüm kısa bir geri sayımla başlasın; kullanıcı iptal edebilsin ya da hemen başlatabilsin.

## Kabul kriterleri
- [ ] Dizi bölümü dosya sonuna gelince ve diskte sıradaki bölüm (T-028 kuralı) varsa "Sıradaki: S01 B04 – <ad>" kartı 10 sn geri sayımla gösterilir; süre dolunca sıradaki bölüm baştan oynatılır (sahte `Clock` + FakePlayerEngine testi).
- [ ] "İptal" oynatıcıyı kapatır ve detay sayfasına döner; "Şimdi oynat" sıradaki bölümü hemen başlatır.
- [ ] Ayarlar > Genel'de "Sonraki bölümü otomatik oynat" toggle'ı (varsayılan açık); kapalıyken US-009 bitiş davranışı (oynatıcı kapanır) uygulanır.
- [ ] Sıradaki bölüm çevrimdışı diskteyse kart gösterilmez, US-009 davranışı uygulanır.
- [ ] Biten bölüm %90 kuralıyla izlendi işaretlenmiş olur (T-026 regresyonu).

## Teknik notlar
- Tasarım: `s06-player.html` (sıradaki bölüm kartı), `docs/03-design.md` varsayım 12 (toggle satırı).

## Muhtemel dosyalar
- `qml/player/NextEpisodeCard.qml`
- `src/player/NextEpisodeController.{h,cpp}`
- `qml/pages/settings/GeneralSection.qml`
- `tests/unit/tst_next_episode_controller.cpp`
- `tests/qml/tst_NextEpisodeCard.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

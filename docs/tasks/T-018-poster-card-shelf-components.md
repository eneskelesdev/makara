# T-018: Poster, ContinueCard ve Shelf bileşenleri + klavye gezinmesi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 4
- **Story:** US-005, US-006, US-017 (rozet), US-021 (örtü), NFR-11
- **Bağımlılık:** T-016

## Hedef
Göz atma ekranlarının yapı taşlarını tasarımdaki tüm durumlarıyla tamamla: poster (hover, odak, izlendi, ilerleme,
bağlı değil, yer tutucu, eşleşme bekliyor, yükleniyor), 16:9 "İzlemeye devam et" kartı ve ok butonlu, klavyeyle
gezilebilen yatay raf.

## Kabul kriterleri
- [ ] Poster: hover'da `scale 1.05` (200 ms OutCubic) + `shadow-1` + başlık; odakta 2 px aksan halka; izlendi → yeşil onay rozeti; kısmen izlendi → alt ilerleme çizgisi; `available=false` → `colorOfflineVeil` örtü + sol altta "Bağlı değil" rozeti (ikon + metin); görsel yok → yer tutucu; `matchPending` → "Eşleşme bekliyor" rozeti; görsel yüklenirken skeleton. `Accessible.name` = başlık + durum (ör. "Yörünge 7, Bağlı değil").
- [ ] ContinueCard (16:9, kompakt 264×149, geniş 300×169): arka plan/still görseli, başlık, alt satır ("S2 B5 · 18 dk kaldı" / "Sıradaki: S3 B1" / "52 dk kaldı" — çeviri ID'leri `cw_ep`, `cw_next`, `min_left`), ilerleme çizgisi, hover'da oynat ipucu, sağ tık/menü tuşu bağlam menüsü sinyali.
- [ ] Shelf: başlık (h2), yatay `ListView`; kenar okları yalnızca hover/odakta ve kaydırılabilir yönde görünür (başta sol, sonda sağ gizli); Shift+tekerlek ve yatay touchpad rafı kaydırır, düz dikey tekerlek sayfayı kaydırır (G3 kararı); `Tümünü gör` opsiyonel bağlantı.
- [ ] Klavye: Tab/Shift+Tab bölgeler arasında (üst çubuk → hero butonları → her raf), raf içinde ←/→ poster değiştirir, odaklanan poster görünür alana kaydırılır, Enter detay açar (QML testi `keyClick` dizisiyle).
- [ ] Pencere genişliği <1440 → kompakt ölçüler (poster 148×222, kenar boşluğu 32), ≥1440 → 184×276, 56 (QML testi iki genişlikte).
- [ ] Sistem animasyonları kapalıysa (`Qt.styleHints` / ayar okunabiliyorsa) ölçek animasyonu kapanır, yalnızca opaklık kalır.
- [ ] Bileşen testleri her durum için görsel özellikleri doğrular (ör. `available:false` iken örtü `visible` ve rozet metni `qsTrId("not_connected")`).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] 2.000 öğelik demo kütüphanede rafları ve sayfayı kaydır: gözle takılma yok (hedef ≥50 FPS; `QSG_RENDER_TIMING=1` ile kare süreleri ≤20 ms).

## Teknik notlar
- Tasarım: `s10-components.html` (Poster, Yatay kart, Raf), `s02-home.html#hover`, `docs/03-design.md` QML aktarım kuralları 3-5.
- T-016'daki `Poster.qml`/`Shelf.qml` genişletilir; API'yi kıran değişiklikte HomePage güncellenir.
- Bağlam menüsü içeriği (Detaylar, İzlendi olarak işaretle, Listeden kaldır) T-027/T-028'de bağlanır; bu görev menü bileşenini (`ContextMenu.qml`) ve sinyali sağlar.

## Muhtemel dosyalar
- `qml/components/Poster.qml`
- `qml/components/ContinueCard.qml`
- `qml/components/Shelf.qml`
- `qml/components/ContextMenu.qml`
- `qml/components/OfflineBadge.qml`
- `tests/qml/tst_Poster.qml`
- `tests/qml/tst_Shelf.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-016 review, karar 3) Bekleyen poster: "Eşleşme bekliyor" rozeti (`awaiting_match`), el imlecini kaldır (tıklama bir şey yapmaz; rozet geri bildirim), `Accessible.name`'e durum ekle. Poster köşe yuvarlatması burada.
- (T-017 review) `GridModel::updateTo`'daki yerinde güncellemeyi ortak bir yardımcıya çıkar ve `RecentShelfModel`'de kullan (bugün sıra değişince reset ediyor). `KindRole` için `RecentShelfModel::kindName` `LibraryPresentation`'a taşınabilir.

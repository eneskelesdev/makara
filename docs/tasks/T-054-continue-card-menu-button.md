# T-054: "İzlemeye devam et" kartında "…" menüsü ve kaldırma onayı

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 12
- **Story:** US-018
- **Bağımlılık:** T-028
- **Kaynak:** Kullanıcı 2026-12-22: "Listeden kaldır" yalnız sağ tıkta olduğu için bulunamıyordu.

## Kabul kriterleri
- [x] Kartın sağ üstünde her zaman görünen "…" butonu menüyü açar (Detaylar, İzlendi olarak işaretle, Listeden kaldır); sağ tık menü açmaz.
- [x] "Listeden kaldır" onay sorar; "İptal" hiçbir şeyi değiştirmez, "Kaldır" kartı raftan çıkarır. Metin film ve dizide farklıdır.
- [x] Klavyede menü tuşu / Shift+F10 aynı menüyü açar.

### Elle doğrulama
- [ ] Gerçek afişli kartta "…" ikonu okunur (otomatik testin yazılım çiziminde ikonlar görünmez).

## Developer notları
- `ContinueCard.moreButton`; "Bağlı değil" rozeti butonun soluna kaydı. `ContinueShelfModel::SeriesRole` onay metnini seçer.
- Kaldırma mantığı değişmedi (T-028).

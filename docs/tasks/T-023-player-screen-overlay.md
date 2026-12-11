# T-023: Oynatıcı ekranı: overlay, ilerleme çubuğu, otomatik gizleme, kısayollar, OSD, hata ekranı, uyku engelleme

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 5
- **Story:** US-009, US-010, US-011 (çip), US-012 (işaretler)
- **Bağımlılık:** T-022, T-008

## Hedef
T-005'teki spike sayfasını tasarımdaki tam oynatıcıya dönüştür: kaybolan overlay, ilerleme çubuğu, kısayol tablosunun
tamamı, OSD, kalıcı çipler, tam ekran, oynatılamayan dosya ekranı, dosya sonunda dönüş ve ekran kararmasını engelleme.

## Kabul kriterleri
- [ ] Overlay (S-06): üstte geri butonu + başlık (dizide "Dizi – S01E02 – Bölüm adı", filmde başlık); altta oynat/duraklat, geçen/toplam süre, ilerleme çubuğu, ses, hız, altyazı/ses izi, tam ekran butonları; scrim gradient'leri; ikon butonların ipucunda kısayol ("Duraklat (Space)").
- [ ] Otomatik gizleme: oynatma sürerken fare 3 sn hareket etmezse ve imleç kontrol alanlarında değilse overlay 320 ms'de söner ve imleç gizlenir; fare hareketiyle ≤200 ms'de geri gelir; duraklatılmışken veya menü/panel açıkken gizlenmez (QML testi kısaltılmış süreyle ve `mouseMove`).
- [ ] İlerleme çubuğu: tıklama/sürükleme o konuma atlar; hover'da 6 px kalınlaşır ve imleç konumunun zamanı ipucu olarak görünür; A ve A-B aralığı işaretleri `Theme.colorInfo` ile.
- [ ] US-009 kısayol tablosunun tamamı çalışır (Space, ←/→ 5 sn, Shift+←/→ 30 sn, ↑/↓ ses ±5, M, F/çift tık, Esc, [ ], Backspace, L, A, S, Z/X, Shift+Z); her biri için QML testi FakePlayerEngine çağrısını ya da PlayerController durumunu doğrular. Metin alanına odaklıyken harf kısayolları çalışmaz.
- [ ] Esc önceliği (G3 kararı): açık menü/panel varsa önce onu kapatır; yoksa tam ekrandaysa tam ekrandan çıkar; değilse oynatıcıdan çıkar ve geldiği sayfaya döner.
- [ ] OSD ekranın ortasında 1,5 sn görünür (bilgi / uyarı-kehribar); kalıcı çipler sağ üstte (hız ≠ 1,0, A veya A–B), overlay gizliyken de görünür.
- [ ] Oynatılamayan dosya (US-010): `endOfFile(Error)` veya açılışta hata → ≤5 sn içinde "Bu dosya oynatılamıyor" mesajı, dosya yolu (mono) ve "Geri"; Geri geldiği sayfaya döner; hata ilerleme kaydını değiştirmez (T-026 ile birlikte doğrulanır; bu görevde `PlaybackSession`'a kayıt çağrısı yapılmadığı test edilir). 0 bayt ve video olmayan dosya için aynı davranış (gerçek libmpv fixture'larıyla `integration` testi).
- [ ] Dosya sonunda (`endOfFile(Eof)`) oynatıcı kapanır ve geldiği sayfaya dönülür.
- [ ] Uyku engelleme: oynatma sürerken (duraklatılmamış) `SleepInhibitor.inhibit()` (xdg-desktop-portal `Inhibit`, flags idle|suspend; yedek `org.freedesktop.ScreenSaver.Inhibit`), duraklatınca/çıkınca `release()`; FakeSleepInhibitor ile durum geçişleri testli.
- [ ] Tam ekran: F, çift tık, buton; pencere tam ekrandan çıkınca önceki boyut korunur.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] GNOME'da ekran kapatma süresini 1 dk yap; 2 dk oynat → ekran kararmaz; duraklat → 1 dk sonra kararır.
- [ ] Gerçek dosyada overlay 3 sn sonra kaybolur, imleç gizlenir, fare hareketinde anında geri gelir.

## Teknik notlar

> **T-005 review notları (orkestratör):**
> 1. **Render hazır olmadan `load()` koruması motora taşınmalı (kabul kriteri):** Şu an koruma yalnızca `PlayerPage` düzeyinde. `MpvVideoItem`'ın `ready` sinyali `MpvEngine::setRenderReady()`'ye bağlansın; `ready` öncesi gelen `load()` saklanıp `ready` gelince uygulanmalı (headless motor varsayılan "hazır"). Aksi hâlde PlayerController doğrudan `load()` çağırınca yalnızca ses çalar, hata da görünmez.
> 2. **VideoSurface senkron silinmez:** Pencere render ederken VideoSurface C++'tan senkron `delete` edilirse render thread'inde çökme olur (QA gözlemi). Kaldırma Loader/StackView ya da `deleteLater` ile; kapanışta önce pencere. Oynatıcıyı yok eden her yeni yol `backAndReopenWhileTheWindowRenders` benzeri bir gpu testiyle gelmeli.
> 3. `load()` sonrası önceki dosyanın geç gelen `videoReconfig`'i `firstFrameMs`'i küçük ölçebilir.

- Tasarım: `s06-player.html` (23 durum; kısayollar prototipte canlı), `docs/03-design.md` "Oynatıcı overlay ve OSD".
- `SleepInhibitor` arayüzü `src/platform/`; portal çağrısı QtDBus ile (`org.freedesktop.portal.Desktop`, `/org/freedesktop/portal/desktop`, `org.freedesktop.portal.Inhibit.Inhibit(window, flags, options)` → request handle; kaldırmak için `org.freedesktop.portal.Request.Close`).
- Teşhis paneli `Ctrl+Shift+D` ile kalır (varsayılan kapalı).
- Hız menüsü ve iz paneli içerikleri T-024'te; bu görevde butonlar paneli açma sinyali verir.

## Muhtemel dosyalar
- `qml/player/PlayerPage.qml`
- `qml/player/Overlay.qml`
- `qml/player/SeekBar.qml`
- `qml/player/Osd.qml`
- `qml/player/StatusChips.qml`
- `qml/player/PlaybackErrorView.qml`
- `qml/player/Shortcuts.qml`
- `src/platform/SleepInhibitor.{h,cpp}`
- `tests/support/FakeSleepInhibitor.{h,cpp}`
- `tests/qml/tst_PlayerOverlay.qml`
- `tests/qml/tst_PlayerShortcuts.qml`
- `tests/integration/tst_playback_errors.cpp`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-008 review) `qml/player/PlayerPage.qml:106-107`: arama çubuğu klavye odağındayken Alt+Sol kabuğun geri eylemine ulaşmıyor, −5 sn sarıyor. Düzelt.
- (T-008 review) `PlayerButton`'ı `IconButton`/`AppButton` bileşenlerine taşı.
- (T-048 review, kabul kriteri olarak ekle) Oynatıcı süre metni `PlayerPage.qml:170` (`Fmt.clock(pos) + " / " + Fmt.clock(dur)`) `%1 / %2` biçimli bir i18n ID'sine ya da `Fmt.clockPair(pos, dur)`'a geçirilsin; ardından `" / "` `tools/i18n_check.py` içindeki `ALLOWED_LITERALS`'tan çıkarılsın ve lint temiz kalsın.
- (T-047 review) Profil/DB açılamazsa `makara <video>` bugün oynatmak yerine başlangıç hata penceresini gösterir (kabuk ve oynatıcı AppContext'e bağlı). DB'siz oynatma modu istenirse T-022/T-023 sonrası ayrı görev açılmalı (kullanıcıya sor).

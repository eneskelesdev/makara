# T-024: Hız menüsü, altyazı/ses paneli ve gecikme paneli

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 5
- **Story:** US-011, US-013, US-014
- **Bağımlılık:** T-023

## Hedef
Oynatıcının hız menüsünü ve sağdan açılan altyazı/ses panelini (iz listeleri, gecikme ayarı) tasarımdaki
durumlarıyla yap.

## Kabul kriterleri
- [x] Hız menüsü: 0,5 / 0,75 / 1,0 / 1,25 / 1,5 / 2,0 hazır değerleri, seçili olan onay + aksanla; özel değerdeyken (ör. 1,3x) başlıkta güncel değer yazar ve hiçbir hazır değer işaretli değildir; seçim anında uygulanır (QML testi).
- [x] Altyazı/ses paneli sağdan 400 px açılır; video küçülmez, altyazı panelin solundaki alanda ortalanır. Sekmeler: Altyazı, Ses.
- [x] Ses sekmesi: her iz dil + başlık + kodek/kanal bilgisiyle ("Türkçe – AC3 5.1"; dil adı arayüz dilinde); seçim ≤1 sn içinde uygulanır (gerçek libmpv `integration` testi: `aid` değişimi).
- [x] Altyazı sekmesi: "Kapalı" + tüm gömülü ve harici altyazılar dil/başlıkla; "Dosyadan yükle" ve "İnternette ara" butonları (işlevleri T-025, T-039; bu görevde sinyal).
- [x] Gecikme bölümü: güncel değer (`Fmt.signedSeconds`), −/+ butonları (100 ms), sayı girişi (saniye, 0,1 hassasiyet, −60…+60 dışı değerler sınıra kırpılır), "Sıfırla"; altyazı kapalıyken giriş devre dışı (QML testi).
- [x] Panel/menü açıkken overlay gizlenmez; Esc önce paneli/menüyü kapatır; sayı girişine odaklıyken harf kısayolları çalışmaz.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Hızı 0,5 ve 2,0 yap: ses perdesi korunur (incelip kalınlaşmaz), ses/görüntü senkronu bozulmaz.

## Teknik notlar
- Tasarım: `s06-player.html` (hız menüsü, altyazı paneli, ses paneli, gecikme durumları).
- `TrackListModel` (C++) `PlayerController.audioTracks/subtitleTracks`'ten beslenir; dil kodu → görünen ad eşlemesi `TrackNames` (T-022).

## Muhtemel dosyalar
- `qml/player/SpeedMenu.qml`
- `qml/player/TrackPanel.qml`
- `qml/player/SubDelayControl.qml`
- `src/ui/TrackListModel.{h,cpp}`
- `tests/qml/tst_SpeedMenu.qml`
- `tests/qml/tst_TrackPanel.qml`
- `tests/integration/tst_track_selection_mpv.cpp`

---
## Developer notları
- `SpeedMenu`, `TrackPanel`, `SubDelayControl`, `TrackListModel` (`InPlaceListModel` tabanlı).
- "İnternette ara" düğmesi T-039'a kadar gizli (`onlineSearchAvailable`); "Dosyadan yükle" T-025'te bağlanır.
- Testler: `tst_PlayerPanels.qml`; gerçek mpv iz değişimi `tst_playback_errors::selectingATrackChangesIt`.


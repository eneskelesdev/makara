# T-025: Harici altyazı: dosyadan yükleme, sürükle-bırak, UTF-8 kopya, yan altyazı, varsayılan iz seçimi

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 5
- **Story:** US-015, US-013
- **Bağımlılık:** T-024, T-006

## Hedef
Kullanıcı oynatma sırasında bilgisayarındaki altyazı dosyasını (dosya seçiciyle ya da sürükle-bırakla) yükleyebilsin;
kopya uygulama veri dizininde saklansın ve sonraki açılışlarda hazır gelsin. Video yanındaki aynı adlı altyazılar otomatik
listelensin; ilk açılışta altyazı dil tercih sırasına göre seçilsin.

## Kabul kriterleri
- [ ] "Dosyadan yükle" dosya seçiciyi video dosyasının klasöründe, `.srt .ass .ssa .vtt` filtresiyle açar; geçerli dosya seçilince altyazı listeye eklenir, etkinleşir ve ≤1 sn içinde ekranda görünür (`integration`: `sid` değişti, `sub-text` dolu).
- [ ] Sürükle-bırak: altyazı dosyası pencereye sürüklenince kesikli kehribar çerçeveli "Altyazıyı yüklemek için bırakın" katmanı; bırakınca aynı yükleme davranışı (QML testi `DropArea` sinyaliyle).
- [ ] Yüklenen altyazı `subtitles/<file_id>/` altına kopyalanır ve `external_subtitles` tablosuna `(file_id, stored_path, display_name, language, source='file')` yazılır; kopyalama sırasında UTF-8 değilse Windows-1254'ten UTF-8'e çevrilir (UTF-8 BOM'u korunur/atılır, ASS başlıkları bozulmaz). `sub_cp1254.srt` fixture'ı yüklenince mpv `sub-text` içinde `çğıİöşü` doğru görünür (`integration`).
- [ ] Kaynak dosya sonradan silinse/taşınsa da aynı video tekrar açılınca altyazı listede bulunur ve (seçili idiyse) seçili gelir (seçim kalıcılığı T-026 ile; bu görevde listeye ekleme testi).
- [ ] Arşive yazmama: yükleme öncesi ve sonrası video klasörünün dosya listesi aynıdır (test).
- [ ] Okunamayan/geçersiz dosya → "Altyazı yüklenemedi" toast'ı, oynatma kesilmez (gerçek libmpv: `sub-add` hatası).
- [ ] Yan altyazı: `Film.mkv` + `Film.tr.srt` fixture'ında oynatma başlayınca harici altyazı listede bulunur (mpv `sub-auto=exact`); arşivdeki yan altyazı Windows-1254 ise `sub-codepage=cp1254` ile Türkçe karakterler doğru görünür (`integration`).
- [ ] Varsayılan altyazı seçimi (dosya ilk kez açılıyorsa): ayarlardaki dil tercih sırası (varsayılan `tr, en`; QSettings `subtitles/languages`) → mpv `slang`; tercih edilen dilde altyazı yoksa altyazı kapalı (`subs-fallback=no`); ses izi dosyanın varsayılanı (gerçek libmpv testi: yalnız `eng` altyazılı dosyada sıra `tr` ise kapalı; `tr,en` ise `eng` seçili).
- [ ] Disk farklı yola bağlıyken (FakeVolumeSource) video açılınca yüklenmiş altyazı yine listede (ilişki `file_id` üzerinden).

## Teknik notlar
- NFR-08: arşive asla yazma. Kopyalar `AppPaths::subtitles()/<file_id>/<orijinal-ad>`; ad çakışırsa `-1`, `-2` eki.
- Kodlama tespiti: `QStringDecoder(Utf8)` ile geçerlilik kontrolü (`hasError()`); geçersizse `QStringDecoder("windows-1254")` (Qt 6.10 ICU destekli; yoksa elle tablo).
- Altyazı dil tercihi düzenleme UI'ı T-038'de; bu görev QSettings anahtarını okur ve varsayılanı uygular.

## Muhtemel dosyalar
- `src/player/ExternalSubtitleService.{h,cpp}`
- `src/core/SubtitleEncoding.{h,cpp}`
- `qml/player/SubtitleDropOverlay.qml`
- `qml/player/TrackPanel.qml`
- `tests/unit/tst_subtitle_encoding.cpp`
- `tests/integration/tst_external_subtitles.cpp`
- `tests/qml/tst_SubtitleDrop.qml`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-016 review) Toast artık çevrilmiş metin değil kimlik + argüman alıyor (`Toast.show(id, args)`); açık toast dil değişince çevrilir. Argümanlar tek geçişte `%N` ile yerleşir.

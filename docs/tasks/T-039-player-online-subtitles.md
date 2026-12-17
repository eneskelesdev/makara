# T-039: Oynatıcıda internetten altyazı arama ve indirme paneli

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 9
- **Story:** US-027
- **Bağımlılık:** T-038, T-025

## Hedef
Oynatma sürerken altyazı panelinden "İnternette ara" ile OpenSubtitles'ta arama yapılsın, sonuç indirilip anında
etkinleşsin, uygulama veri dizininde saklansın.

## Kabul kriterleri
- [x] "İnternette ara" paneli açar ve aramayı otomatik başlatır (oynatma duraklatılmaz); ≤10 sn içinde sonuçlar listelenir (sahte sunucu).
- [x] Arama dosya hash'i + eşleşmiş TMDB bilgisi (film: `tmdb_id`; bölüm: dizi `parent_tmdb_id` + sezon + bölüm) ile yapılır; eşleşmemiş dosyada dosya adından türetilen ad (`query`) kullanılır (sahte sunucunun aldığı sorgu parametreleri testte doğrulanır).
- [x] Sonuç satırı: dil rozeti, sürüm/dosya adı (mono), indirme sayısı, "Bu dosyayla uyumlu" rozeti; hash eşleşenler en üstte, sonra dil tercih sırası, sonra indirme sayısı (sıralama birim testi).
- [x] Dil filtresi değişince liste ≤10 sn içinde yenilenir.
- [x] "İndir" → ≤10 sn içinde indirilir, `subtitles/<file_id>/` altına UTF-8 kopya olarak yazılır, `external_subtitles` (source=`opensubtitles`, `provider_file_id`) kaydı oluşur, listeye eklenip etkinleşir, OSD "Altyazı yüklendi – bugün kalan: N".
- [x] Aynı video tekrar açıldığında (disk farklı yola bağlı olsa bile) altyazı tekrar indirilmeden listededir (sahte sunucu indirme sayacı değişmez).
- [x] Arşive yazmama: indirme öncesi/sonrası video klasörünün dosya listesi aynı.
- [x] Hesap yokken "OpenSubtitles hesabı tanımlı değil" + "Ayarlara git" (oynatıcıyı konumu kaydederek kapatır, Ayarlar > Altyazılar'ı açar); kota doldu → "Günlük indirme hakkı doldu" + sıfırlanma zamanı; ağ hatası/zaman aşımı → hata + "Tekrar dene"; sonuç yok → "Altyazı bulunamadı" + "Dosyadan yükle" kısayolu. Hiçbirinde oynatma etkilenmez (her mod için QML testi).
- [x] UTF-8 dışı Türkçe altyazı indirildiğinde Türkçe karakterler doğru görünür (fixture: cp1254 içerik).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek OpenSubtitles hesabıyla altyazısız bir dosyada Türkçe altyazı ara/indir; kalan kota azalır, altyazı ekranda doğru görünür.

## Teknik notlar
- Tasarım: `s06-player.html` (OpenSubtitles paneli durumları: aranıyor, sonuçlar, sonuç yok, ağ hatası, kimlik hatası, kota doldu, hesap yok). Hakkında ekranındaki OpenSubtitles atfı bu görevde etkinleştirilir (T-035 koşullu blok).

## Muhtemel dosyalar
- `qml/player/OnlineSubtitlePanel.qml`
- `src/ui/SubtitleSearchModel.{h,cpp}`
- `src/player/OnlineSubtitleService.{h,cpp}`
- `tests/unit/tst_subtitle_result_sort.cpp`
- `tests/qml/tst_OnlineSubtitlePanel.qml`
- `tests/integration/tst_online_subtitle_service.cpp`

---
## Developer notları
- `OnlineSubtitleService` (sorgu, hash, gerekirse kayıtlı hesapla giriş, sıralama, indirme), `SubtitleSearchModel` (QML singleton
  `SubtitleSearch`), `OnlineSubtitlePanel.qml`. Hesap servisine `signIn()` ve günlük hak, `ExternalSubtitleService`'e
  `importDownload()` eklendi. Panel kapanınca arama bırakılır, başlamış indirme tamamlanıp o dosyanın listesine girer.
- Daha önce indirilmiş sonuç "Kullan" olarak görünür ve hak harcamadan seçilir. İndirme bitince panel kapanır.
- Dil filtresi: tercih edilen diller (varsayılan), bunların her biri, tüm diller. `pt`/`zh` bölge kodlarına genişletilir.
- İndirme hatası sonuç listesini silmez; listenin üstünde "Tekrar dene" ile görünür (tasarımda tanımlı değildi).
- Sapma: "İnternette ara" yalnız kütüphane dosyalarında var. `makara <video>` ile açılan dosyada kopyanın bağlanacağı kayıt
  yok; T-044'te ele alınmalı.
- Yalnız ilk sonuç sayfası gösterilir. API yalnız sahte sunucuyla denendi (şema resmi belgeden doğrulanamadı, bkz. T-037).

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-038) Kayıtlı hesap `AppContext::openSubtitlesAccount()`'ta; uygulama yeniden açılınca oturum yoktur, aramadan önce kayıtlı bilgilerle
  giriş yapan bir metot eklenmeli. Dil sırası: `SubtitleLanguages::load()` (ISO 639-1).
- (T-038) OpenSubtitles Portekizce ve Çinceyi bölge koduyla adlandırıyor olabilir (`pt-PT`, `pt-BR`, `zh-CN`, `zh-TW`): `pt` / `zh`
  aramada bunlara genişletilmeli, gerçek serviste denenmeli.
- (T-038) Hakkında ekranındaki atıf zaten açık.

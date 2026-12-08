# T-005: Spike oynatıcı ekranı, teşhis paneli, --diag-run, run-nvidia.sh ve spike raporu

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 1
- **Story:** US-009 (ilk kare, hwdec, 4K HEVC), NFR-01, NFR-02, B5
- **Bağımlılık:** T-003, T-004

## Hedef
Batch 1'in denenebilir çıktısı: kullanıcı bir video dosyasını açıp oynatabilsin ve donanım hızlandırma durumunu
görebilsin. Wayland + hibrit GPU'da (Intel render / NVIDIA PRIME offload) hangi hwdec yolunun çalıştığını ölçüp
`docs/spikes/S-001-hwdec.md` raporuna yaz; ADR-002'deki varsayılan GPU/hwdec kararı bu rapora dayanır.

## Kabul kriterleri
- [ ] `./build/dev/makara <video>` dosyayı doğrudan basit oynatıcı sayfasında açar ve oynatır; argümansız açılışta pencerede "Dosya aç" butonu (`qsTrId`, TR/EN) sistem dosya seçicisini (QtQuick.Dialogs `FileDialog`, xdg portal) açar, seçilen video oynar.
- [ ] Basit kontroller: oynat/duraklat butonu ve Space; ilerleme çubuğu (tıklayınca o konuma atlar); geçen/toplam süre `Fmt.clock`; tam ekran (F / çift tık), Esc tam ekrandan çıkar. (Tam overlay ve tüm kısayollar T-023'te.)
- [ ] Teşhis paneli (`Ctrl+Shift+D` ile açılır/kapanır; spike'ta varsayılan açık) şunları canlı gösterir: hwdec isteği, `hwdec-current` (ör. `nvdec`, `vaapi`, `no`), interop, GL renderer ve vendor (Intel/NVIDIA hangisi), video kodeği, çözünürlük, fps, düşen kare (vo + decoder), QPA platformu (`wayland`/`xcb`). Etiketler çeviri ID'leriyle gelir.
- [ ] Oynatılamayan dosyada (ör. `broken.mkv`) ≤5 sn içinde "Bu dosya oynatılamıyor" mesajı, dosya yolu ve "Geri" butonu görünür; uygulama çökmez (QML testi FakePlayerEngine ile + elle gerçek dosyayla).
- [ ] `--diag-run=<sn> <video>`: penceresiz değil, normal pencereyle oynatır; N sn sonra stdout'a tek satır JSON yazar (`hwdecRequested, hwdecCurrent, interop, glRenderer, glVendor, codec, width, height, fps, droppedFrames, decoderDroppedFrames, firstFrameMs, platform`) ve 0 koduyla çıkar. `firstFrameMs` = `load` çağrısından ilk `videoReconfig`/ilk kare render edilene kadar geçen süre.
- [ ] `tools/run-nvidia.sh` verilen komutu `__NV_PRIME_RENDER_OFFLOAD=1 __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_nvidia.json __GLX_VENDOR_LIBRARY_NAME=nvidia` ile çalıştırır; `tools/run-nvidia.sh ./build/dev/makara --diag-run=5 <video>` çıktısında `glVendor` NVIDIA içerir.
- [ ] `gpu` etiketli CTest `tst_diag_run_gpu`: `short_5s.mp4` üzerinde `--diag-run=3` çalıştırır, JSON'u ayrıştırır, `firstFrameMs ≤ 1500` ve çıkış kodu 0 doğrular (varsayılan çalıştırmada koşmaz).
- [ ] `docs/spikes/S-001-hwdec.md` raporu doldurulmuştur: makine/sürücü/paket sürümleri; şu matris için `--diag-run=60` sonuçları (`hevc10_4k_60s.mkv` ve bir 1080p H.264 dosya): (1) varsayılan render + `auto-safe`, (2) varsayılan render + `vaapi` (intel-media-va-driver kuruluysa), (3) varsayılan render + `nvdec-copy`, (4) `run-nvidia.sh` + `auto-safe`, (5) `run-nvidia.sh` + `nvdec`, (6) `no` (yazılım); her satırda hwdecCurrent, glVendor, droppedFrames/toplam kare oranı, firstFrameMs; sonuçta önerilen varsayılan mod ve ADR-002 güncellemesi.
- [ ] Donanım çözme başarısız olduğunda (ör. `--hwdec=vaapi` ve iHD sürücüsü yokken) oynatma yazılımla yine başlar ve teşhiste `hwdec-current: no` görünür; kullanıcıya hata gösterilmez (NFR-02).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Wayland oturumunda `./build/dev/makara <4K HEVC 10-bit dosya>`: video akıcı oynar, teşhiste hwdec etkin (`vaapi` veya `nvdec*`), düşen kare oranı <%1 (60 sn).
- [ ] `tools/run-nvidia.sh ./build/dev/makara <aynı dosya>`: teşhiste GL vendor NVIDIA, hwdec `nvdec`.
- [ ] Pencere boyutu değiştirilince ve tam ekranda video bozulmadan ölçeklenir; HiDPI ölçekte (%125/%200) görüntü net.

## Teknik notlar
- Wayland altında oturum dışından çalıştırılamayan ölçümler için developer, `WAYLAND_DISPLAY` ortamı varsa ölçümleri kendisi koşabilir; yoksa raporu kullanıcının dolduracağı komutlarla hazırlar ve "Developer notları"na bunu yazar (G5'te kullanıcı çalıştırır).
- `firstFrameMs` için MpvQt render callback'inde ilk `render()` çağrısı zaman damgası kullanılabilir.
- Bu sayfa T-023'te tam oynatıcıya dönüşecek; şimdiden `qml/player/PlayerPage.qml` ve `DiagnosticsPanel.qml` olarak ayrı dosyalarda yaz.
- Yeni arayüz metinleri (teşhis etiketleri, "Dosya aç") `.ts` dosyalarına TR+EN eklenir; i18n.js'te olanlar (`play`, `pause`, `back`, oynatılamıyor hatası) yeniden kullanılır.
- Ekran kararmasını engelleme (uyku engelleme) T-023'te.

## Muhtemel dosyalar
- `qml/player/PlayerPage.qml`
- `qml/player/DiagnosticsPanel.qml`
- `qml/Main.qml`
- `src/app/main.cpp`
- `src/app/CommandLine.{h,cpp}`
- `src/app/DiagRun.{h,cpp}`
- `tools/run-nvidia.sh`
- `tests/qml/tst_PlayerPageBasic.qml`
- `tests/integration/tst_diag_run_gpu.cpp`
- `docs/spikes/S-001-hwdec.md`
- `docs/adr/ADR-002-video-libmpv-mpvqt.md (sonuç bölümü)`

---
## Developer notları
**Ne yapıldı**
- **Oynatıcı sayfası** `qml/player/PlayerPage.qml` (s06'nın spike kadarı): `VideoSurface`, oynat/duraklat butonu + Space,
  ilerleme çubuğu (tıklama → o konuma atlar; odaktayken ←/→ ±5 sn), `Fmt.clock` geçen/toplam süre, tam ekran (F, çift tık,
  buton; Esc yalnızca tam ekrandan çıkar), `Ctrl+Shift+D` teşhis paneli (spike'ta açık), oynatılamıyor görünümü
  (`err_unplayable` + `err_unplayable_text` + mono dosya yolu + "Geri"; Geri odağı alır). `qml/player/PlayerButton.qml`:
  basit metin butonu (odak halkası, Enter/Return, `Accessible`); T-008/T-023 ikonlu butonlarla değiştirir.
- **Teşhis paneli** `qml/player/DiagnosticsPanel.qml`: hwdec isteği, `hwdec-current`, interop, GL renderer, GL vendor,
  kodek, çözünürlük, fps (`Fmt.decimal`), düşen kare (çıkış / çözücü, `Fmt.count`), ilk kare (ms), QPA platformu. Etiketler
  `diag_*` çeviri ID'leri.
- **Main.qml**: komut satırı dosyası varsa doğrudan oynatıcı, yoksa ortada "Dosya aç" butonu → `QtQuick.Dialogs.FileDialog`
  (seçilen URL `Launch.localFile()` ile yola çevrilir). Geri → "Dosya aç" ekranı (tam ekrandan da çıkar).
- **C++ (makara_services, src/ui/)**: `PlayerPageModel` (QML'de oluşturulabilir view-model: engine + filePath ikisi de
  varken `load()`'u **kuyruğa alarak** çağırır; `fileLoaded`'dan önceki konum sinyallerini yok sayar, süreyi saklar;
  `Stopped`/`Eof` hata değildir, `Error` → `failed` + `errorText`; `togglePause`, `seekToFraction`, `seekBy`,
  `diagnostics`, `platform`). `LaunchContext` (QML singleton `Launch`: `initialFile`, `attachPlayer(engine)` →
  `playerAttached`, `localFile(url)`). Kayıtlar `qml/registration/UiRegistration.h` (QML_FOREIGN), `PlaybackDiagnostics`
  değer tipi `PlayerRegistration.h`'a eklendi (`QML_VALUE_TYPE(playbackDiagnostics)`).
- **--diag-run** `src/app/DiagRun.{h,cpp}` + `CommandLine` (`--diag-run=<sn>`, pozitif tamsayı ve dosya zorunlu; hatada
  çıkış 2). Süre `fileLoaded`'dan sayılır; Eof → erken bitiş (0), Error → 1, 30 sn içinde dosya yüklenmezse → 1. JSON
  istenen 13 alana ek `position`, `end` (`timer|eof|error|timeout`), `error`. mpv dosya sonunda akış özelliklerini
  boşalttığı için rapor "oynarken görülen son değerleri" tutar (`DiagRun::merge`). `main.cpp` JSON'u stdout'a tek satır
  yazar ve o kodla çıkar.
- **firstFrameMs**: `PlaybackDiagnostics.firstFrameMs` (yeni alan, -1 = yok); `MpvEngine` `load()`'da `QElapsedTimer`
  başlatır, `MpvController::videoReconfig` (queued) geldiğinde ilk değeri yazar.
- **PlayerEngine arayüzü**: `virtual PlaybackDiagnostics diagnostics() const = 0` eklendi (MpvEngine ve Fake'te zaten
  vardı); geç bağlanan gözlemciler (`hwdecRequested` yapıcıda yayılıyor) başlangıç değerini alabilsin diye.
- `tools/run-nvidia.sh` (kabul kriterindeki üç değişken, `10_nvidia.json` yoksa çıkış 1, argümansız kullanım + çıkış 2).
- `tools/make_fixtures.sh --with-4k` artık `h264_1080p_60s.mkv`'yi de üretir (spike matrisindeki 1080p H.264 dosya).
- `Fmt.decimal(value, decimals)` (grup ayırıcısız ondalık; fps için). Theme.qml'e "QML-only" bölümü: `seekBarHeight`,
  `seekTrackHeight`, `seekKnobSize`, `colorSeekTrack`, `playerBarScrimHeight`, `diagnosticsPanelWidth`,
  `diagnosticsLabelWidth` (prototip `.seek` değerleri; tokens.css'te karşılığı yok).
- i18n: yeni ID'ler (TR+EN bitmiş): `open_file`, `open_file_title`, `video_files_filter`, `all_files_filter`,
  `diag_title`, `diag_unknown`, `diag_hwdec_requested`, `diag_hwdec_current`, `diag_interop`, `diag_gl_renderer`,
  `diag_gl_vendor`, `diag_codec`, `diag_resolution`, `diag_resolution_value`, `diag_fps`, `diag_dropped`,
  `diag_first_frame`, `diag_ms_value`, `diag_platform`, `diag_hint`. Yeniden kullanılan: `play`, `pause`, `back`, `seek`,
  `fullscreen`, `player_label`, `err_unplayable`, `err_unplayable_text`.
- **Spike raporu** `docs/spikes/S-001-hwdec.md` (gerçek ölçüm, iki tur) ve ADR-002 "Spike sonucu" bölümü + durum
  "Kabul edildi".

**Spike özeti (S-001):** Ölçümler bu makinede, açık GNOME Wayland oturumunda koşuldu. Tekrar turunda Intel render +
`auto-safe` → `vaapi`: 4K HEVC 10-bit ve 1080p H.264, 60 sn, düşen kare %0, ilk kare 61/44 ms. `nvdec-copy` ilk kare
~240 ms. NVIDIA (`run-nvidia.sh`) `nvdec` + GL vendor "NVIDIA Corporation" doğrulandı ama 6 çalıştırmanın 2'sinde VO
tarafında %70–82 düşen kare. Yazılım (`no`) 4K'yı da %0 düşen kareyle oynadı (CPU yükü yüksek). Çözücü düşen kare 24
çalıştırmanın hepsinde 0. **Öneri: varsayılan = GPU seçilmez (Intel) + `auto-safe`.** İlk turda tüm modlarda rastgele
yüksek VO düşen kare görüldü; kısa tekrarlar %0 verdi; kök neden **ölçülemedi** (olasılık: pencere örtülü/görünmezken
kompozitörün frame callback göndermemesi), raporda ayrıca yazıldı. Ölçüm dosyalarında ses, hoparlörden ton çalmasın diye
sessiz AAC ile değiştirildi (video akışı `-c:v copy`, birebir aynı).

**Sapmalar / kararlar (review için)**
1. **`ready` öncesi load sorunu (bulgu):** MpvQt render bağlamı (`MpvAbstractItem::ready`) kurulmadan `loadfile` yapılırsa
   `vo=libmpv` video izini kapatıyor (yalnızca ses; `codec`/`width` boş). `PlayerPage` motoru yalnızca `VideoSurface`
   `ready` olduktan sonra modele/`Launch`'a veriyor. ADR-002 sonuç bölümüne not düşüldü; T-023 korumalı.
2. `firstFrameMs` render callback'i yerine ilk `video-reconfig` (kabul kriterinin izin verdiği seçenek); MpvQt'nin
   renderer'ı özel sınıf, `render()` sarmalanamıyor. Değer GUI thread'ine queued sıçramayı da içerir.
3. `--diag-run` normal pencereyle oynatır; süre `fileLoaded`'dan başlar (60 sn'lik dosyada `end` `timer`/`eof` yarışır,
   anlamı aynı). Error/zaman aşımı çıkış kodu 1 (kriter yalnızca başarı yolunu tanımlıyor).
4. `FakePlayerEngine` artık `final` değil ve `emit*`/`clearCalls`/`callNames` `Q_INVOKABLE`; QML testleri için
   `lastCallArgs()` ve `setDiagnosticsValues(map)` eklendi; `qml_test_main.cpp` onu `MakaraTest 1.0` olarak kaydediyor
   (`makara_qml_test_support` → `makara_test_fakes`).
5. `tst_main_window::isVisibleAndRendersBackground` pikseli pencere ortası yerine (1/8, 1/8)'den okuyor: ortada artık
   "Dosya aç" butonu var.
6. FileDialog'u zorla portal'a yönlendirmedim; Qt bu makinede GNOME'da platform temasıyla (qt6-gtk-platformtheme) yerel
   GTK seçiciyi açar. Gerçek diyalog açılışı elle doğrulanmalı (aşağıda).
7. `makara_app` artık `makara_services`'e bağlı (DiagRun `PlayerEngine`'i kullanıyor).

**Eklenen bağımlılık:** yok (QtQuick.Dialogs zaten kurulu `qml6-module-qtquick-dialogs`).

**Değişen/eklenen dosyalar**
- Yeni: `qml/player/{PlayerPage,DiagnosticsPanel,PlayerButton}.qml`, `qml/registration/UiRegistration.h`,
  `src/ui/{LaunchContext,PlayerPageModel}.{h,cpp}`, `src/app/DiagRun.{h,cpp}`, `tools/run-nvidia.sh`,
  `tests/unit/{tst_player_page_model,tst_diag_run}.cpp`, `tests/qml/tst_PlayerPageBasic.qml`,
  `tests/integration/tst_diag_run_gpu.cpp`, `docs/spikes/S-001-hwdec.md`
- Değişen: `qml/Main.qml`, `qml/Theme.qml`, `qml/CMakeLists.txt`, `qml/registration/PlayerRegistration.h`,
  `src/CMakeLists.txt`, `src/app/{CommandLine.h,CommandLine.cpp,main.cpp}`, `src/platform/Fmt.{h,cpp}`,
  `src/player/{PlayerEngine.h,MpvEngine.h,MpvEngine.cpp}`, `i18n/makara_{en,tr}.ts`, `tools/make_fixtures.sh`,
  `tests/CMakeLists.txt`, `tests/qml/qml_test_main.cpp`, `tests/support/FakePlayerEngine.{h,cpp}`,
  `tests/unit/{tst_command_line,tst_fmt}.cpp`, `tests/integration/{tst_main_window,tst_mpv_engine_headless}.cpp`,
  `docs/adr/ADR-002-video-libmpv-mpvqt.md`, bu görev dosyası.

**Testler (kriter → test)**
- Doğrudan açma / "Dosya aç": `tst_main_window::offersOpenFileWithoutAFile` (TR/EN), elle: `makara short_5s.mp4`.
- Basit kontroller: `tst_PlayerPageBasic` (`test_playPauseButtonAndSpace`, `test_seekBarClickJumpsToThatPosition`,
  `test_loadsTheFileAndShowsTheTime`, `test_fullScreenByKeyButtonAndDoubleClick`), `tst_player_page_model`.
- Teşhis paneli: `tst_PlayerPageBasic::test_diagnosticsPanelShowsLiveValuesAndToggles` (TR/EN biçim, Ctrl+Shift+D).
- Oynatılamıyor: `tst_PlayerPageBasic::test_unplayableFileShowsTheErrorView`, `tst_player_page_model::errorEnd*`; gerçek
  dosya: `makara --diag-run=5 broken.mkv` → `end: error` ("truncated"), `not_video.mkv` → 0,6 sn'de "unrecognized file
  format", çökme yok.
- `--diag-run`: `tst_command_line::{diagRunOption,rejectsBadDiagRun}`, `tst_diag_run` (JSON alanları, süre, eof, error,
  zaman aşımı, birleştirme), `tst_mpv_engine_headless::firstFrameIsMeasuredPerLoad`.
- `run-nvidia.sh` + `tst_diag_run_gpu` (`gpu` etiketi): `ctest --test-dir build/dev -L gpu` → 3/3 geçti;
  `tools/run-nvidia.sh ./build/dev/makara --diag-run=5 short_5s.mp4` → `glVendor: "NVIDIA Corporation"`, `hwdecCurrent: nvdec`.
- hwdec başarısızlığı: `LIBVA_DRIVER_NAME=doesnotexist makara --hwdec=vaapi --diag-run=4 <4K>` → `hwdecCurrent: no`,
  oynadı, çıkış 0 (S-001 §3.4); motor düzeyi T-004 `unusableHwdecStillPlays`.

**Sonuç:** `cmake --build --preset dev` uyarısız · `ctest --preset dev` **32/32** · `ctest --test-dir build/dev -L gpu`
3/3 · `tools/lint.sh` temiz.

**Elle doğrulama için not (kullanıcı/QA):** FileDialog'un gerçekten sistem seçicisini açması, pencere önde ve gözle
izlenirken 4K'nın 60 sn akıcılığı (S-001'deki kararsızlık nedeniyle önemli), boyut değişimi/tam ekran/HiDPI.

**Önerilen takip işi**
- `--diag-run` JSON'una ölçüm boyunca pencerenin görünür/aktif olup olmadığını ekleyip (QWindow `isExposed`, `active`)
  S-001 4K + NVIDIA satırlarını pencere önde tutularak tekrar ölçmek.
- `docs/04-architecture.md` "C++ arayüzleri": `PlayerEngine::diagnostics()`, `PlaybackDiagnostics.firstFrameMs`,
  `LaunchContext`/`Launch`, `PlayerPageModel` (T-022 `Player` gelince kaldırılabilir) (architect).
- CLAUDE.md'deki "MpvQt `~/.config/mpvqt/mpvqt.conf` okur" notu: `libMpvQt.so` 1.1.1'de böyle bir dize bulamadım
  (`strings`); doğrulanmalı.

## QA sonucu
**Sonuç:** PASS (otomatik kriterler; "Elle doğrulama gerekli" maddeleri açık)
**Komut:** `ctest --preset dev` → 32/32 · `ctest --test-dir build/dev -L gpu --output-on-failure` → 4/4 (QA'nın eklediği
`tst_player_page_gpu` dahil) · `tools/lint.sh` → temiz · `cmake --build --preset dev` → 0 uyarı.
Ek elle komutlar (Wayland oturumu, izole profil): `--diag-run` hata yolları, `run-nvidia.sh`, hwdec düşmesi (aşağıda).

| Kriter | Sonuç | Test |
|---|---|---|
| Doğrudan açma; argümansız "Dosya aç" (TR/EN) → FileDialog | PASS (diyalog açılışı elle) | `tst_main_window::offersOpenFileWithoutAFile`, `tst_player_page_gpu::playerPageLoadsOnlyAfterReady`; gerçek seçici: elle |
| Basit kontroller (Space, seek tıklama, `Fmt.clock`, F/çift tık, Esc) | PASS | `tst_PlayerPageBasic` (4 fonksiyon), `tst_player_page_model` |
| Teşhis paneli alanları, Ctrl+Shift+D, çeviri ID'li etiketler | PASS | `tst_PlayerPageBasic::test_diagnosticsPanelShowsLiveValuesAndToggles`, **QA:** `test_labelsSwitchLanguageInPlace` (11 etiket + "bilinmiyor/unknown" + tam ekran butonu TR↔EN yerinde, sayfa yeniden yaratılmadan) |
| Oynatılamayan dosya ≤5 sn mesaj + yol + Geri, çökme yok | PASS | `tst_PlayerPageBasic::test_unplayableFileShowsTheErrorView`; elle: `broken.mkv` 2,9 sn `end:error` çıkış 1; `not_video.mkv`/`empty.mkv` 0,55 sn; olmayan yol 0,5 sn `loading failed` çıkış 1; çökme yok |
| `--diag-run` JSON 13 alan, çıkış kodları | PASS | `tst_diag_run`, `tst_command_line`, `tst_diag_run_gpu`; elle: normal bitiş 0, hata 1, `--diag-run=0`/`=abc`/dosyasız → 2 |
| `run-nvidia.sh` ortam değişkenleri, `glVendor` NVIDIA | PASS | elle: `run-nvidia.sh env` üç değişkeni birebir verir; argümansız → 2; çıkış kodu iletilir; `run-nvidia.sh makara --diag-run=10 h264_1080p_60s.mkv` → `glVendor:"NVIDIA Corporation"`, `hwdecCurrent:"nvdec"`, 0 düşen kare, firstFrameMs 89 |
| `tst_diag_run_gpu` (`gpu`, firstFrameMs ≤1500, çıkış 0) | PASS | `ctest -L gpu` (firstFrameMs 35, vaapi, Intel) |
| S-001 raporu (sürümler, 6×2 matris, öneri, ADR-002) | PASS (not: ham veri yok, aşağıda) | doküman incelemesi; yüzdeler tablodaki sayılarla tutarlı (1001/1438 = %69,61, 1173/1437 = %81,63); 10 sn'lik NVIDIA kontrolüm rapordaki nvdec/NVIDIA/interop değerleriyle tutarlı |
| hwdec başarısız → yazılımla oynar, `hwdec-current: no`, hata yok (NFR-02) | PASS | elle: `LIBVA_DRIVER_NAME=doesnotexist makara --hwdec=vaapi --diag-run=3 short_5s.mp4` → `hwdecCurrent:"no"`, 320×240, `end:timer`, çıkış 0; T-004 `unusableHwdecStillPlays` |
| `ready` öncesi load → yalnızca ses (bulgu) gerçekten düzeldi | PASS | **QA:** `tst_player_page_gpu` (`gpu`): `loadBeforeReadyPlaysWithoutVideo` hatayı karakterize eder (ready öncesi load → codec "", 0×0, firstFrameMs -1); `playerPageLoadsOnlyAfterReady` PlayerPage motoru ready'den önce vermez (`engine == null`, `playerAttached` 0) ve dosya **görüntüyle** oynar (codec dolu, 320×240, firstFrameMs ≥0); `backAndReopenWhileTheWindowRenders` Main.qml'in Geri → yeniden aç yolunu 3 tur, pencere render ederken (8/8 tekrar çökmesiz) |

**QA'nın eklediği/değiştirdiği testler**
- Yeni: `tests/integration/tst_player_page_gpu.cpp` (+ `tests/CMakeLists.txt` kaydı, `gpu` etiketi; varsayılan çalıştırmada koşmaz).
- `tests/qml/tst_PlayerPageBasic.qml`: `test_labelsSwitchLanguageInPlace`.
- Kendi testimde düzelttiğim hata (not): ilk sürümde sahneyi "önce öğe, sonra pencere" sırasıyla siliyordum; pencere
  render ederken VideoSurface'in C++'tan **senkron** `delete` edilmesi render thread'inde `mpv_render_context_render`
  içinde SIGSEGV/`ta canary` abort'u verdi (~%50). Sıra uygulamanın kapanış sırasına (önce pencere) çevrilince 0/8.
  Uygulamanın gerçek yolları (Loader ile Geri, pencere kapanışı) bu sorunu göstermedi; ama T-023/T-022'de oynatıcıyı
  C++'tan senkron silen bir yol eklenirse bu risk geçerlidir (aşağıda gözlem 2).

**Bulunan hatalar:** Engelleyici hata yok.

**Gözlemler (engelleyici değil)**
1. S-001 raporu ham `--diag-run` JSON çıktılarını içermiyor; 3.1 tablosu özet, 3.2 (ilk tur, 12 çalıştırma) yalnızca
   yüzde aralıkları veriyor. Tekrar üretme bölümünde 12 satırlık matrisin tüm komutları ve `*.silent.mkv` üretimindeki
   ffmpeg komutu yok. Sayılar kendi içinde tutarlı ve öneri tekrar turuna dayanıyor; ancak ilk turda Intel `vaapi`de de
   %60/%93 düşen kare görüldüğü için "Intel + auto-safe kararlı" sonucu tek tura dayanıyor; rapor bunu açıkça yazmış,
   karar elle doğrulamaya bağlı.
2. VideoSurface pencere render ederken C++'tan senkron silinirse render thread'inde çökme (yukarıdaki not). Şu anki
   uygulama yollarında yeniden üretilemedi; T-023 için risk notu.

**Elle doğrulama gerekli (otomatik test edilemez)**
- Argümansız açılışta "Dosya aç" → gerçek sistem dosya seçicisinin (GTK/portal) açılması ve seçilen videonun oynaması.
- Wayland'de 4K HEVC 10-bit 60 sn, pencere önde ve gözle izlenerek: akıcılık, hwdec etkin, düşen kare <%1
  (S-001'deki kararsızlık nedeniyle önemli).
- `tools/run-nvidia.sh ./build/dev/makara <4K dosya>`: teşhiste GL vendor NVIDIA, hwdec `nvdec`, gözle akıcılık.
- Pencere yeniden boyutlandırma, tam ekran (F / çift tık / Esc) ve HiDPI (%125/%200) ölçekte görüntü netliği.
- Gerçek `broken.mkv` ile pencerede "Bu dosya oynatılamıyor" görünümünün gözle kontrolü ve Geri → "Dosya aç".

## Review sonucu
**Sonuç:** APPROVE (blocker 0, major 0)

Doğrulama: `cmake --build --preset dev` → iş yok (temiz); `ctest --preset dev -R "player_page|diag_run|command_line|fmt|PlayerPage|main_window"` → 6/6.
Kabul kriterlerinin hepsi kodda ve testlerde karşılanıyor. Spike tam oynatıcıya taşmamış: overlay, OSD, otomatik gizleme,
kısayol tablosu ve uyku engelleme yok; `PlayerPageModel` açıkça geçici (T-022 `Player` ile kalkacak).

**Bulgular:**
- [minor] `qml/player/PlayerPage.qml:234`, `src/player/MpvVideoItem.h:21`: "`ready`'den önce load → yalnızca ses" koruması
  yalnızca sayfada var. `VideoSurface.engine` `CONSTANT` ve render bağlamı kurulmadan erişilebiliyor. T-022'nin
  `PlayerController`'ı ya da T-043 (sonraki bölüm) `engine->load()`'u doğrudan çağırırsa hata **sessizce** geri gelir:
  hata yok, sadece görüntü yok. FakePlayerEngine testleri bunu yakalayamaz. → Koruma motor düzeyine taşınmalı:
  `MpvVideoItem`, `ready` sinyalini `MpvEngine::setRenderReady()`'ye bağlasın; `MpvEngine::load()` bundan önce çağrılırsa
  yol ve başlangıç konumunu saklasın, `ready` gelince `loadfile` yapsın (headless/`vo=null` motor varsayılan olarak
  "hazır" kabul edilir). Sonra PlayerPage'deki bekleme kaldırılabilir. `tst_player_page_gpu::loadBeforeReadyPlaysWithoutVideo`
  karakterizasyonu korunur, motor için yeni bir gpu testi eklenir. T-022/T-023 kabul kriterine yazılmalı.
- [minor] `src/player/MpvEngine.cpp:327` (`onVideoReconfig`): önceki dosyadan kalmış, kuyrukta bekleyen bir `videoReconfig`,
  yeni `load()`'dan sonra gelirse `firstFrameMs` olduğundan küçük ölçülür. Spike'ta sayfa başına tek load olduğu için
  etkisi yok, ama T-043 aynı motorda art arda load yapacak. → Değeri yeni dosyanın `fileLoaded`'ından sonraki ilk
  reconfig'de al (ya da load başına artan bir sayaçla eskiyi ayıkla).
- [minor] `docs/spikes/S-001-hwdec.md` §3.2/§6: ham `--diag-run` JSON'ları yok. Tekrar üretme bölümünde `*.silent.mkv`
  üreten ffmpeg komutu ve 12 satırlık matrisin komutları eksik. Ölçüm silent dosyalarla yapılmış, ama yazılan komutlar
  silent olmayan dosyayı kullanıyor. İlk turda Intel `vaapi`de de %60/%93 düşen kare var. Yani veri modları birbirinden
  ayırt etmiyor. "Intel + auto-safe" önerisi doğru ve düşük riskli (zaten ADR'nin ilk önerisi), ama kararlılığı tek
  tura dayanıyor. → Ham JSON satırlarını (ya da `docs/spikes/S-001-raw/`) ve silent dosya komutunu ekle. ADR-002
  durumunu "Kabul edildi (G5 elle doğrulamasına bağlı)" yap. Geri göndermeyi gerektirmiyor: elle doğrulama zaten
  kapı, kök neden için takip işi önerilmiş (pencere `isExposed`/`active` kaydı).
- [minor] `qml/Theme.qml:220-230`: "QML-only" bölümü, "Theme = tokens.css birebir" kuralından sapıyor. `colorSeekTrack`
  (`#40FFFFFF`) ve seek ölçüleri tokens.css'te yok. Belgelenmiş ve prototipten alınmış, sihirli sayı QML'e sızmamış.
  → Designer `--seek-*`/`--diag-*` tokenlarını `docs/design/tokens.css`'e eklesin (T-023 öncesi).
- [minor] `docs/04-architecture.md:208-217, 251, 318`: `PlayerEngine::diagnostics()`, `PlaybackDiagnostics.firstFrameMs`,
  `Launch` singleton'ı, `PlayerPageModel` belgede yok. ADR tablosu hâlâ "Önerildi" diyor. → Architect güncellesin
  (developer takip olarak not etmiş).
- [nit] `qml/Main.qml:73-76`: uzantı listesi çeviri metninin içinde (`video_files_filter`). Çevirmen filtreyi bozabilir;
  desenler büyük/küçük harfe duyarlı (`*.MKV` eşleşmez). → Etiket çeviriden, desenler C++'tan gelsin (T-044'te
  kütüphanenin video uzantı listesi).
- [nit] `src/ui/LaunchContext.cpp:171`: kendi `s_current`'ını tutuyor. CLAUDE.md'deki desen `AppContext::current()`,
  ancak AppContext henüz yok. → T-008'de AppContext'e taşınsın.
- [nit] `src/app/CommandLine.cpp:46`: `--diag-run` için üst sınır yok. Çok büyük değerler (~24 günden uzun)
  QTimer'ın ms aralığını taşırabilir. → Makul bir üst sınır koy (ör. ≤ 3600).
- [nit] `tools/run-nvidia.sh:9`: kullanım metni `sed -n '3,6p'` ile satır numarasına bağlı. Başlık değişirse bozulur.

**Özel olarak istenen değerlendirmeler**
- `PlayerEngine::diagnostics()` saf sanal: doğru. Geç bağlanan gözlemciler (panel, DiagRun) için gerekiyor, iki
  uygulamada da zaten vardı. `firstFrameMs` değer tipinde, `-1 = yok` tutarlı, `load()`'da sıfırlanıyor, headless testte
  doğrulanmış. FakePlayerEngine'in `final`'dan çıkarılması zorunlu (`qmlRegisterType`, `QQmlElement<T>` alt sınıfı
  üretiyor), yalnızca test hedefinde, sorun yok.
- Thread güvenliği: `videoReconfig` ve GL bilgisi GUI thread'ine queued geliyor. `m_sinceLoad` yalnızca GUI thread'inde.
  DiagRun ve PlayerPageModel yalnızca sinyal tüketiyor, `QPointer` ile motor ömrü korunuyor. Sorun görmedim.
- VideoSurface'in senkron silinmesi: mevcut kodda böyle bir yol yok. Main.qml'deki Loader eski öğeyi ertelenmiş siliyor
  (`deleteLater`). Kapanışta `QQmlApplicationEngine` önce kök Window'u yok ediyor; bu QA'nın güvenli bulduğu sıra.
  Dil değişimi sayfayı yeniden yaratmıyor (QA testi). **T-022/T-023 için kural:** VideoSurface (ya da onu içeren ağaç),
  penceresi render ederken C++'tan senkron `delete` edilmez. Kaldırma Loader/StackView ya da `deleteLater` ile yapılır;
  kapanışta önce pencere yok edilir. Oynatıcıyı yok eden her yeni yol, `backAndReopenWhileTheWindowRenders` benzeri bir
  `gpu` testiyle gelir. Bu kural T-023 teknik notlarına ve CLAUDE.md "mpv notları"na eklenmeli.
- `--diag-run`: yol `QFileInfo::absoluteFilePath` ile mutlak yapılıyor, dolayısıyla mpv protokol önekleri (`http://`,
  `lavf://`) yorumlanmıyor. `ytdl=no` T-004'ten geliyor. Çıktı tek satır JSON ve gizli bilgi içermiyor. Zaman aşımı
  (30 sn), Error→1 ve Eof→0 yolları var, `finish` tek sefer çalışıyor. Sağlam.
- `run-nvidia.sh`: `set -euo pipefail`, `exec "$@"` (kabuk yorumlaması yok), EGL dosyası kontrolü, çıkış kodu iletimi.
  Güvenli.

**Kullanıcının dikkatine:**
- ADR-002 "Kabul edildi"ye çekildi, ama S-001'in ilk turunda varsayılan yolda (Intel vaapi) da %60–93 düşen kare görüldü
  ve kök neden bulunamadı. Karar, G5'te senin yapacağın elle doğrulamaya dayanıyor: 4K HEVC 60 sn, pencere önde,
  gözle izleyerek. Burada takılma görürsen ADR-002 yeniden açılmalı.
- Teknik borç: render bağlamı hazır olmadan `load()` koruması motor değil sayfa düzeyinde. T-022/T-023'te motora
  taşınmalı, yoksa sessiz "görüntüsüz oynatma" hatası geri gelebilir.
- Yeni mimari kural önerisi: VideoSurface render sırasında senkron silinmez (QA'nın gözlemi, mevcut kodda tetiklenmiyor).
- Tasarım sapması: Theme.qml'de tokens.css karşılığı olmayan "QML-only" değerler var. Designer'ın tokenlaştırması gerekiyor.
- Yeni bağımlılık yok. `makara_app` artık `makara_services`'e bağlı (DiagRun için).
- CLAUDE.md'deki "MpvQt `mpvqt.conf` okur" notu developer tarafından doğrulanamadı. Belgelerin doğruluğu açısından kontrol edilmeli.

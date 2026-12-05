# T-005: Spike oynatıcı ekranı, teşhis paneli, --diag-run, run-nvidia.sh ve spike raporu

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

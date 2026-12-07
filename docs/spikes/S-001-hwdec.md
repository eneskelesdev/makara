# S-001: Wayland + hibrit GPU'da donanım çözme (hwdec) spike'ı

- **Görev:** T-005 · **Karar etkilediği belge:** ADR-002 ("GPU seçimi", "hwdec politikası")
- **Tarih:** 2026-12-07 · **Ölçen:** developer ajanı, kullanıcının makinesinde, açık GNOME Wayland oturumunda
- **Araç:** `./build/dev/makara --hwdec=<mod> --diag-run=60 <dosya>` (tek satır JSON, `src/app/DiagRun`)

## 1. Makine, sürücü, paket sürümleri

| Bileşen | Değer |
|---|---|
| Dağıtım / çekirdek | Ubuntu 26.04.1 LTS, Linux 7.0.0-44-generic |
| Masaüstü | GNOME Shell 50.1, Wayland (`QT_QPA_PLATFORM` → `wayland`) |
| CPU | Intel Core i7-10750H (Comet Lake-H, 6C/12T) |
| iGPU (varsayılan render) | Intel UHD Graphics (CML GT2), Mesa 26.2.4 (`GL_RENDERER` = "Mesa Intel(R) UHD Graphics (CML GT2)") |
| dGPU | NVIDIA GeForce RTX 2070 Super Mobile (TU104M), sürücü 595.112.07 (`libnvidia-gl-595`, `libnvidia-decode-595`) |
| PRIME | `prime-select on-demand` |
| VA-API | libva 2.23.0, `intel-media-va-driver` 26.1.2 (iHD), `vainfo` HEVC Main10 VLD listeliyor |
| mpv / libmpv | 0.41.0-2ubuntu4 (`libmpv2`, `libmpv-dev`) |
| MpvQt | `libmpvqt2` 1.1.1-2 |
| Qt | 6.10.2 (`libqt6core6t64` 6.10.2+dfsg-7), Qt Quick OpenGL RHI |
| ffmpeg (fixture) | 8.0.1-3ubuntu2 |

## 2. Yöntem

- Dosyalar `tools/make_fixtures.sh --with-4k build/dev/fixtures` ile üretildi:
  - `hevc10_4k_60s.mkv`: 3840×2160, HEVC Main10 (`yuv420p10le`), 24 fps, 60 sn (x265 ultrafast, crf 28).
  - `h264_1080p_60s.mkv`: 1920×1080, H.264 High, 24 fps, 60 sn (bu görevde `--with-4k` kümesine eklendi).
- Ölçüm sırasında hoparlörden 60 sn'lik sinüs tonu çalmasın diye video akışı **olduğu gibi kopyalanıp** (`-c:v copy`) ses
  sessiz AAC ile değiştirildi (`*.silent.mkv`); çözülen video bit bit aynıdır, ses hattı (ao + `video-sync=audio`) çalışır.
- Her satır ayrı süreç: `makara --hwdec=<mod> --diag-run=60 <dosya>`; NVIDIA satırları `tools/run-nvidia.sh` ile.
  İzole profil (`MAKARA_DATA_DIR`, `MAKARA_CONFIG_DIR`, `XDG_CONFIG_HOME` geçici dizinde), pencere varsayılan 1024×640.
- `droppedFrames` = mpv `frame-drop-count` (video çıkışı), `decoderDroppedFrames` = `decoder-frame-drop-count`.
  **Toplam kare** ≈ oynatılan süre (`position`) × `fps`; mpv dosyanın toplam kare sayısını vermediği için yaklaşık.
- `firstFrameMs` = `PlayerEngine::load()` çağrısından ilk `video-reconfig` olayına (ilk çözülen karenin VO'ya
  ulaşması) kadar geçen süre. Uygulama açılışı ve render bağlamının kurulması bu süreye dahil değildir
  (`load()`, `VideoSurface` hazır olunca çağrılır).
- `end`: `timer` = 60 sn doldu, `eof` = dosya bitti (60 sn'lik dosyada ikisi birkaç ms farkla yarışır, anlamı aynı).
- `interop` sütunu mpv `hwdec-interop` özelliğidir: **yüklenmiş** GL interop'larını listeler, kullanılan yolu değil;
  kullanılan yol `hwdec-current`'tır.

## 3. Sonuçlar

### 3.1 Tekrar ölçümü (ikinci tur, geçerli tablo)

| # | Dosya | Mod | hwdec-current | interop | GL vendor | Düşen kare / toplam | Çözücü düşen | firstFrameMs | Son |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 4K HEVC 10-bit | Varsayılan render + auto-safe | `vaapi` | `vaapi,drmprime` | Intel | 0 / 1422 (%0,00) | 0 | 61 | timer |
| 2 | 4K HEVC 10-bit | Varsayılan render + vaapi | `vaapi` | `vaapi,drmprime` | Intel | 0 / 1438 (%0,00) | 0 | 75 | eof |
| 3 | 4K HEVC 10-bit | Varsayılan render + nvdec-copy | `nvdec-copy` | `vaapi,drmprime` | Intel | 0 / 1438 (%0,00) | 0 | 239 | timer |
| 4 | 4K HEVC 10-bit | run-nvidia.sh + auto-safe | `nvdec` | `vaapi,cuda,drmprime` | NVIDIA Corporation | 0 / 1438 (%0,00) | 0 | 71 | eof |
| 5 | 4K HEVC 10-bit | run-nvidia.sh + nvdec | `nvdec` | `vaapi,cuda,drmprime` | NVIDIA Corporation | **1001 / 1438 (%69,61)** | 0 | 74 | eof |
| 6 | 4K HEVC 10-bit | no (yazılım), varsayılan render | `no` | `vaapi,drmprime` | Intel | 0 / 1438 (%0,00) | 0 | 183 | eof |
| 1 | 1080p H.264 | Varsayılan render + auto-safe | `vaapi` | `vaapi,drmprime` | Intel | 0 / 1438 (%0,00) | 0 | 44 | eof |
| 2 | 1080p H.264 | Varsayılan render + vaapi | `vaapi` | `vaapi,drmprime` | Intel | 0 / 1432 (%0,00) | 0 | 47 | timer |
| 3 | 1080p H.264 | Varsayılan render + nvdec-copy | `nvdec-copy` | `vaapi,drmprime` | Intel | 0 / 1435 (%0,00) | 0 | 243 | timer |
| 4 | 1080p H.264 | run-nvidia.sh + auto-safe | `nvdec` | `vaapi,cuda,drmprime` | NVIDIA Corporation | **1173 / 1437 (%81,63)** | 0 | 96 | timer |
| 5 | 1080p H.264 | run-nvidia.sh + nvdec | `nvdec` | `vaapi,cuda,drmprime` | NVIDIA Corporation | 0 / 1438 (%0,00) | 0 | 97 | eof |
| 6 | 1080p H.264 | no (yazılım), varsayılan render | `no` | `vaapi,drmprime` | Intel | 0 / 1438 (%0,00) | 0 | 53 | eof |

GL renderer: Intel satırlarında "Mesa Intel(R) UHD Graphics (CML GT2)", NVIDIA satırlarında
"NVIDIA GeForce RTX 2070 Super/PCIe/SSE2". Tüm çalıştırmalar çıkış kodu 0, platform `wayland`.

### 3.2 İlk ölçüm (birinci tur, kararsız; kayıt için)

Aynı komutlarla ilk turda düşen kare oranları rastgele yüksekti: 4K'da 6 modun hepsi %46–97 (Intel vaapi %60 ve %93,
yazılım %97, NVIDIA nvdec %46), 1080p'de yalnızca #1 (%87); 1080p #2–#6 %0. `decoderDroppedFrames` her satırda 0
(çözücü hiçbir zaman geri kalmadı). Hemen ardından aynı 4K vaapi komutu 20 sn × 4 kez (`QSG_RENDER_LOOP` varsayılan ve
`basic`) koşuldu: dört çalıştırmada da **0** düşen kare. Ekran koruyucu kapalıydı (`idle-delay 0`,
`org.gnome.ScreenSaver.GetActive` = false). Tekrar ölçümünde (3.1) Intel satırlarının hepsi %0.

### 3.3 Karşılaştırma: mpv CLI (aynı makine, `--no-config --geometry=1024x640 --length=30`)

| Komut | hwdec-current | Düşen kare |
|---|---|---|
| `mpv --hwdec=vaapi` (vo=gpu-next) 4K HEVC 10-bit | `no` (vaapi bu yolda tutmadı, yazılıma düştü) | 4 |
| `run-nvidia.sh mpv --hwdec=nvdec` 4K HEVC 10-bit | `nvdec` | 0 |

Not: Makara'da (libmpv render API, OpenGL/EGL interop) aynı dosyada `vaapi` çalışıyor; mpv CLI'nin `gpu-next`
yolunda çalışmaması Makara'yı etkilemiyor.

### 3.4 Donanım çözme başarısız olursa (NFR-02)

`LIBVA_DRIVER_NAME=doesnotexist makara --hwdec=vaapi --diag-run=4 hevc10_4k_60s` → çıkış 0, `hwdecCurrent: "no"`,
`hwdecRequested: "vaapi"`, 3840×2160 oynadı, 0 düşen kare, `firstFrameMs` 181. Kullanıcıya hata gösterilmedi.

## 4. Değerlendirme

1. **Çözme hiçbir modda darboğaz değil.** `decoderDroppedFrames` 24 çalıştırmanın hepsinde 0. i7-10750H 4K HEVC 10-bit
   24 fps'yi yazılımla bile kare düşürmeden çözüyor (tekrar ölçümü #6), ama CPU yükü yüksek; donanım yolu tercih edilir.
2. **Intel render + `auto-safe` → `vaapi` (sıfır kopya)** iki dosyada da %0 düşen kare, en kısa ilk kare
   (4K: 61 ms, 1080p: 44 ms). `auto-safe` bu makinede kendiliğinden `vaapi` seçiyor; ek ayar gerekmiyor.
3. **`nvdec-copy` (Intel render)** çalışıyor ama ilk kare ~240 ms (CUDA bağlamı kurulumu + dGPU'yu uyandırma); kazancı yok.
4. **NVIDIA render (`run-nvidia.sh`)** `nvdec` ile çalışıyor, GL vendor "NVIDIA Corporation" doğrulandı. Ancak tekrar
   ölçümünde 6 NVIDIA çalıştırmasının 2'sinde düşen kare oranı %70–82'ye çıktı; Intel tekrar ölçümünde böyle satır yok.
   Üstelik dGPU'yu uyandırır (pil/ısı) ve görüntü PRIME ile Intel kompozitöre kopyalanır.
5. **Kararsızlık (3.2 ve #4/#5 satırları) açık bir bulgu, kök nedeni ölçülemedi.** Düşen kareler hep VO tarafında,
   çözücüde değil; aynı komut kısa süre sonra %0 veriyor. En olası açıklama: pencere görünmezken/örtülüyken
   (başka pencere üstte, başka çalışma alanı) Wayland kompozitörü frame callback göndermez, Qt render döngüsü bekler ve
   mpv bu karelerin zamanını kaçırdığı için onları "düşen" sayar. Ölçümler kullanıcının açık masaüstünde,
   pencerenin önde kalacağı garanti edilmeden koşuldu; pencerenin o anda görünür olup olmadığı kaydedilmedi. Bu
   doğrulanmadı; T-005 "Elle doğrulama" maddesi (4K'yı önde, gözle izleyerek 60 sn) bu yüzden önemli.

## 5. Öneri ve ADR-002 güncellemesi

- **Varsayılan:** GPU seçilmez (uygulama Intel iGPU'da render eder) + `hwdec=auto-safe`. Bu makinede `vaapi`
  sıfır kopya yoluna çözülüyor; 4K HEVC 10-bit ve 1080p H.264'te tekrar ölçümünde düşen kare %0, ilk kare ≤75 ms
  (NFR-01'in 1,5 sn sınırının çok altında).
- `tools/run-nvidia.sh` yalnızca teşhis/karşılaştırma için kalır; varsayılan yapılmaz (kazanç yok, dGPU'yu uyandırır,
  ölçümde kararsız).
- `nvdec-copy` varsayılan seçeneklere eklenmez (`auto-safe` Intel render'da zaten vaapi'yi seçiyor).
- **Takip:** düşen kare sayımı pencere görünürlüğüyle birlikte kaydedilmeli (ör. `--diag-run` JSON'una pencerenin
  ölçüm boyunca `isExposed`/aktif olup olmadığı) ve 4K vaapi + NVIDIA satırları pencere önde tutularak tekrar edilmeli.

## 6. Tekrar üretme

```bash
tools/make_fixtures.sh --with-4k build/dev/fixtures
./build/dev/makara --hwdec=auto-safe --diag-run=60 build/dev/fixtures/hevc10_4k_60s.mkv
tools/run-nvidia.sh ./build/dev/makara --hwdec=nvdec --diag-run=60 build/dev/fixtures/hevc10_4k_60s.mkv
LIBVA_DRIVER_NAME=doesnotexist ./build/dev/makara --hwdec=vaapi --diag-run=5 build/dev/fixtures/short_5s.mp4
```

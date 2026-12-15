# T-022: PlayerController: hız, A-B, iz döngüsü, gecikme, ses ve OSD olayları

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 5
- **Story:** US-011, US-012, US-013, US-014, US-009 (ses kalıcılığı)
- **Bağımlılık:** T-004, T-003

## Hedef
Oynatıcının tüm iş kurallarını `PlayerEngine`'den bağımsız, sahte motorla birim test edilebilir bir `PlayerController`'da topla.
QML bu sınıfı yalnızca çağırır ve gösterir.

## Kabul kriterleri
- [x] Hız: `setSpeed(v)` hazır değerleri (0,5 / 0,75 / 1,0 / 1,25 / 1,5 / 2,0) uygular; `speedStep(+1/-1)` 0,1 adımla değiştirir, sınırlar 0,25–4,0 (kayan nokta hatası olmadan, 0,1 hassasiyete yuvarlanır); sınırda basılırsa değer değişmez ve OSD sınır değeri gösterir; `resetSpeed()` 1,0. OSD metni `Hız: 1,3x` / `Speed: 1.3x`. Yeni dosya yüklenince hız 1,0'dan başlar (FakePlayerEngine testleri).
- [x] A-B (`AbLoopState`, saf): durum yokken `abPress()` mevcut konumu A yapar, OSD "A: ss:dd:ss"; A varken konum ≥ A+0,5 sn ise B atanır ve motorun `setAbLoop(A,B)` çağrılır; konum < A+0,5 ise B atanmaz, OSD uyarı "B, A'dan sonra olmalı"; döngü aktifken `abPress()` temizler. Döngü aktifken B'den sonraya sarılırsa döngü kendiliğinden temizlenir ve OSD "Döngü kapandı"; A-B aralığı dışına (A'dan önceye) sarılırsa temizlenmez. Hız değişimi döngüyü bozmaz. Yeni dosyada A-B yok.
- [x] İz döngüsü: `cycleAudio()` sıradaki ses izine geçer (sonda başa döner); `cycleSubtitle()` altyazı izleri + "Kapalı" arasında döner; OSD seçilen izin görünen adını gösterir (dil adı arayüz diline çevrilir — ör. `tur` → "Türkçe"/"Turkish"; iz başlığı çevrilmez; biçim "Türkçe – AC3 5.1").
- [x] Altyazı gecikmesi: `subDelayStep(±1)` ±100 ms, `setSubDelay(s)` 0,1 hassasiyet, sınır −60,0…+60,0 sn, `resetSubDelay()` 0; OSD "Altyazı gecikmesi: +0,3 sn"; etkin altyazı yokken Z/X değişiklik yapmaz ve OSD "Altyazı yok" (uyarı tipi).
- [x] Ses: `volumeStep(±5)` 0–100 arasında; `toggleMute()`; ses düzeyi QSettings'te uygulama geneli saklanır ve yeni oynatmada uygulanır (test: controller yeniden kurulunca son değer).
- [x] OSD olayları `osdRequested(text, kind /*info|warning*/)` sinyaliyle yayılır; tüm metinler çeviri ID'leri + `Fmt` ile (TR ve EN için birim test beklenen dizeleri doğrular).
- [x] Kalıcı çip durumu: `speedChipVisible` (hız ≠ 1,0), `abChipText` ("A" ya da "A–B") özellikleri.
- [x] Tüm yukarıdaki kurallar `tests/unit/tst_player_controller.cpp` ve `tst_ab_loop_state.cpp` içinde FakePlayerEngine ile test edilir; gerçek libmpv ile A-B döngüsünün B'de A'ya döndüğü (sapma ≤0,5 sn) `integration` testinde doğrulanır.

## Teknik notlar

> **T-005 review notları (orkestratör):**
> 1. **Render hazır olmadan `load()` koruması motora taşınmalı (kabul kriteri):** Şu an koruma yalnızca `PlayerPage` düzeyinde. `MpvVideoItem`'ın `ready` sinyali `MpvEngine::setRenderReady()`'ye bağlansın; `ready` öncesi gelen `load()` saklanıp `ready` gelince uygulanmalı (headless motor varsayılan "hazır"). Aksi hâlde PlayerController doğrudan `load()` çağırınca yalnızca ses çalar, hata da görünmez.
> 2. **VideoSurface senkron silinmez:** Pencere render ederken VideoSurface C++'tan senkron `delete` edilirse render thread'inde çökme olur (QA gözlemi). Kaldırma Loader/StackView ya da `deleteLater` ile; kapanışta önce pencere. Oynatıcıyı yok eden her yeni yol `backAndReopenWhileTheWindowRenders` benzeri bir gpu testiyle gelmeli.
> 3. `load()` sonrası önceki dosyanın geç gelen `videoReconfig`'i `firstFrameMs`'i küçük ölçebilir.

- ADR-002, ADR-010. `PlayerController` QML'e `Player` singleton'ı olarak açılır; hangi motoru kullanacağı `attachEngine(PlayerEngine*)` ile verilir (QML'deki `VideoSurface` sayfa açılınca bağlar).
- Ses perdesi korunması mpv `audio-pitch-correction=yes` ile (T-004 seçenekleri); elle doğrulama T-024'te.
- Konum kaydı ve iz/gecikme kalıcılığı bu görevde değil (T-026).

## Muhtemel dosyalar
- `src/core/AbLoopState.{h,cpp}`
- `src/player/PlayerController.{h,cpp}`
- `src/player/TrackNames.{h,cpp}`
- `tests/unit/tst_ab_loop_state.cpp`
- `tests/unit/tst_player_controller.cpp`
- `tests/integration/tst_ab_loop_mpv.cpp`

---
## Developer notları
- `PlayerController` (AppContext'siz kurulur: ayar dosyası + `LanguageManager`), `AbLoopState`, `TrackNames` (33 dil adı), QML `Player`
  singleton'ı. `TrackInfo.selected` eklendi (seçili iz motordan gelir).
- Hız adımı bir sonraki tam 0,1'e gider (1,25 → 1,3 / 1,2). B konunca oynatma hemen A'ya sarar: mpv döngüyü yalnız B'den
  önceyken başlatıyor.
- `load()` render bağlamı hazır değilken bekletilir (`MpvEngine::setRenderReady`); `firstFrameMs` yeni dosyanın `fileLoaded`'ından
  önceki reconfig'i saymaz.
- `Router.openPlayer` kalktı: `play(PlayRequest)` ve kütüphane dışı dosya için `playFile(path)`. Oynatıcının üstüne detay sayfası
  itilmez, oynatıcının yerine geçer. `firstPlayable` bağlı klasördeki kopyayı öne alır (dizide yine ilk bölüm).
  Oynatıcı başlığı: `LibraryQueries::playTitle`.

## Önceki görevlerden aktarılan notlar

- (T-008 review) `Router.openPlayer(filePath)` geçici; `play(request)` ile değiştir.
- (T-008 review) `pushDetail` oynatıcının üstüne detay sayfası itebiliyor; StackView alttaki sayfaları canlı tuttuğu için oynatıcı altta çalmaya devam eder. Engelle ya da oynatıcıyı kapat.
- (T-012) Aynı filme birden fazla dosya düştüğünde oynatılacak dosya: öneri en büyük dosya (T-017 ile birlikte karar ver).
- (T-052, 2026-12-13) `PlayerController` AppContext'e bağlı olmayan bir kurucuyla (yalnız `PlayerEngine` + gerekli arayüzler) yazılsın; T-052'de profil/DB açılamadığında da `Player` singleton'ı oluşturulabilmeli. DB'ye bağlı işler (kalınan yer vb.) isteğe bağlı bağımlılık olsun.
- (T-017 review) `firstPlayable`: Online klasördeki dosyaları öne al (bkz. T-020 notu).

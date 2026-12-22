# UI/UX Tasarımı: Masaüstü Video Player (çalışma adı "Makara")

> Sürüm: v1 (2026-12-05, design aşaması). Girdi: `docs/02-product.md` (PRD v2, 34 story), `docs/01-research.md`, `docs/STATE.md` (G1/G2 kararları).
> Çıktılar: bu doküman, `docs/design/tokens.css`, `docs/design/prototype/` (index.html + 10 ekran).
> Hedef: Qt6/QML. Prototip HTML'dir ama her görsel karar QML'de doğrudan üretilebilecek şekilde seçildi (bkz. "QML'e aktarım kuralları").

## Tasarım yönü

**"Gece seansı":** Işıkları kısılmış bir sinema salonu. Zemin saf siyah değil, hafif mavimsi bir mürekkep siyahı (#0B0D12). Renk ve ışık içerikten gelir: posterler ve geniş backdrop'lar ekranın en parlak öğeleridir, arayüz geri çekilir. Tek aksan rengi **"Lamba kehribarı" #F4B860**, salonun loş koridor ışığını çağrıştırır ve yalnızca birincil eylemde, odak halkasında, ilerleme çubuğunda ve seçili durumda kullanılır.

Yayın platformu hissini veren yapı: üstte büyük öne çıkan alan (backdrop + başlık + Devam et), altında yatay kaydırılan raflar ("İzlemeye devam et" 16:9 kartlar, diğerleri 2:3 posterler), detay sayfasında pencerenin üçte ikisini kaplayan backdrop. Oynatıcıda arayüz içerik oynarken tamamen kaybolur; yalnızca hız ≠ 1,0 ve A-B döngüsü gibi "dikkat edilmesi gereken" durumlar küçük çipler olarak ekranda kalır.

**Marka ayrışması (NFR-12):** Kırmızı yok, siyah-kırmızı imza yok, harf logosu yok. Wordmark tipografiktir: içi dolu kehribar halka (makara/lens) + "Makara" yazısı. Açılış animasyonu veya ses imzası yok. Poster hover davranışı (ölçek 1,05 + gölge) türün genel dilidir, belirli bir ürüne ait değildir.

**Neden bu yön; elenen alternatifler:**
| Alternatif | Neden elendi |
|---|---|
| GNOME/libadwaita yerel görünüm | G1'de kullanıcı "özel, sinematik" görünümü seçti. |
| Saf siyah + doygun kırmızı/turuncu-kırmızı aksan | Netflix imzasına fazla yakın (NFR-12). |
| Mor-mavi neon gradient aksanlar | Bazı medya sunucularının kimliğine yakın; ayrıca büyük gradient yüzeyler QML'de ek iş ve dikkat dağıtıcı. |
| Camgöbeği/teal aksan | Geçerli bir alternatif. Ancak backdrop'ların çoğu soğuk tonlu olduğunda vurgu kayboluyor; kehribar hem soğuk hem sıcak görsellerin üstünde ayrışıyor. (Açık soru 2) |
| Açık tema | Video uygulamasında karanlık odada göz yorar; MVP'de yok (Varsayım 1). |

## Design tokens

Detay ve QML karşılıkları: `docs/design/tokens.css`. Tek tema (koyu).

- **Renkler (koyu):**
  | Token | Değer | Kullanım | Kontrast (bg-base üzerinde) |
  |---|---|---|---|
  | `--color-bg-base` | #0B0D12 | Uygulama zemini | |
  | `--color-bg-surface` / `-2` / `-3` | #151922 / #1D222D / #272D3A | Kart-panel / menü-diyalog-input / hover-seçili-skeleton | |
  | `--color-border` / `-strong` | #2E3442 / #454D5E | Ayırıcı, input kenarı | |
  | `--color-text-primary` | #F1F2F4 | Başlık, gövde | 17,3:1 |
  | `--color-text-secondary` | #AEB5C2 | Özet, meta | 9,4:1 |
  | `--color-text-tertiary` | #969EAE | Yardımcı metin, sayaçlar | 7,2:1 (surface-3 üzerinde 5,1:1) |
  | `--color-accent` | #F4B860 (hover #FFCB85, basılı #DDA04A) | Birincil buton, odak, ilerleme, seçili | 11,0:1 |
  | `--color-text-on-accent` | #1A1206 | Aksan zemin üstündeki metin | 10,5:1 (aksan üzerinde) |
  | `--color-success` | #5FD08F | Bağlı, Doğrulandı, izlendi işareti | 10,1:1 |
  | `--color-danger` | #FF7A6E | Hata, yıkıcı eylem | 7,7:1 |
  | `--color-info` | #8FB1E8 | Bilgi şeridi simgesi, A-B işaretleri, "Bu dosyayla uyumlu" | 8,9:1 |
  | `--color-offline` / `-bg` | #A3ACBD / #2A303C | "Bağlı değil" rozeti | 8,5:1 |
  | `--color-offline-veil` | #0B0D12 %62 | Çevrimdışı poster/backdrop örtüsü | |
  | `--color-scrim-modal` | #050609 %72 | Diyalog arkası | |
  | `--color-osd-bg` / `--color-player-chrome` | #101218 %86 / siyah %55 | OSD, oynatıcı menüleri | |
  - Açık tema: MVP'de yok. Tokens adlandırması (`bg-*`, `text-*`) ileride `[data-theme=light]` bloğu eklenecek şekilde nötr tutuldu.
- **Tipografi:** Ubuntu Sans (geliştirici makinesinde yüklü, değişken ağırlık, Türkçe karakterler tam), yedek Noto Sans. Dosya adı/yol: Ubuntu Sans Mono.
  | Rol | Boyut/satır | Ağırlık |
  |---|---|---|
  | hero (≥1440 genişlik) | 56/60 (dar pencerede 40/44) | 800, harf aralığı −0,5 |
  | h1 sayfa/detay başlığı | 32/40 | 700 |
  | h2 raf/diyalog başlığı | 22/28 | 700 |
  | h3 bölüm adı, kart başlığı | 17/24 | 600 |
  | body | 15/22 | 400 |
  | label (buton, menü, input) | 14/20 | 600 (buton), 500 (menü) |
  | caption (meta, yardımcı) | 13/18 | 400 |
  | badge | 11/16 | 700, **büyük harf dönüşümü yok** (Türkçe İ/ı hatasını önlemek için) |
  | OSD | 22/28 | 600 |
  | Altyazı | 1080 piksel video yüksekliğinde 40 px; video yüksekliğiyle orantılı (%3,7) | 600, siyah dış çizgi |
- **Boşluk ölçeği:** 4 px tabanlı: 0, 4, 8, 12, 16, 20, 24, 32, 40, 48, 64. Sayfa kenar boşluğu: pencere < 1440 → 32, ≥ 1440 → 56. Poster aralığı 16.
- **Köşe/gölge:** Köşe 4 (rozet, çubuk) / 6 (poster, input) / 10 (kart, menü, panel) / 14 (diyalog) / hap (buton). Gölge iki seviye: `shadow-1` (hover poster), `shadow-2` (menü, diyalog, panel). QML'de `MultiEffect` ile tek katman.
- **Hareket:** fast 120 ms (renk), base 200 ms (poster ölçek, menü, overlay geri gelişi; US-009'daki ≤200 ms şartı), slow 320 ms (overlay gizlenme, panel). Easing: OutCubic / InOutCubic. Skeleton: 1200 ms opaklık nabzı (1 ↔ 0,5). `prefers-reduced-motion` karşılığı: ölçek ve kayma kapanır, yalnızca opaklık kalır (QML'de ayar yok; sistem animasyon ayarı okunabiliyorsa uygulanır).

### QML'e aktarım kuralları
1. `Theme.qml` singleton: `--color-bg-base` → `Theme.colorBgBase`, `--space-4` → `Theme.space4` vb. Yarı saydam renkler tokens.css yorumlarında `#AARRGGBB` olarak verildi.
2. **Blur, backdrop-filter, CSS filter yok.** Görsel üstündeki metin okunabilirliği iki doğrusal gradient "scrim" ile sağlanır (`--scrim-left` yatay, `--scrim-bottom` dikey; QML `Rectangle { gradient: Gradient { orientation: Gradient.Horizontal } }`).
3. Çevrimdışı öğe = görsel + üstünde `--color-offline-veil` renkli düz `Rectangle` + rozet. Gri tonlama yok.
4. Skeleton = `--color-bg-surface-3` dikdörtgen + `OpacityAnimator` (kayan parıltı yok).
5. Poster hover = `scale: 1.05` (`Behavior on scale`, 200 ms OutCubic) + `shadow-1`. Odak = 2 px aksan çerçeve + 2 px `bg-base` boşluk (iç içe iki `Rectangle` ya da `border`).
6. İkonlar: 24×24 çizgi ikon, 1,8 px çizgi kalınlığı. Prototipteki ikonlar elle çizildi; uygulamada lisansı uygun bir çizgi ikon seti (ör. Lucide, ISC lisansı) aynı adlarla kullanılabilir.
7. Prototipteki sahte posterler (gradient + başlık) yalnızca prototip içindir. Uygulamada TMDB görseli gelir; görsel yoksa **yer tutucu poster** kullanılır (S-10'da tanımlı: surface-2 zemin, film/dizi ikonu, başlık).
8. Backdrop'u olmayan öğede (öne çıkan alan veya detay) backdrop yerine `bg-surface-2`'den `bg-base`'e dikey düz gradient kullanılır; posteri büyütüp bulanıklaştırmak gibi bir efekt yoktur.

### Pencere boyutu ve uyarlama
| | Asgari 1024×640 | Ara 1440×900 | Tipik 1920×1080 |
|---|---|---|---|
| Kenar boşluğu | 32 | 56 | 56 |
| Poster genişliği | 148 (×222) | 184 (×276) | 184 (×276) |
| "İzlemeye devam et" kartı | 264×149 | 300×169 | 300×169 |
| Hero başlığı | 40/44 | 56/60 | 56/60 |
| Öne çıkan alan yüksekliği | pencerenin %74'ü | %72 | %72 |
| Detay backdrop yüksekliği | pencerenin %68'i | %68 | %68 |
| Arama alanı | 200 (Ctrl F ipucu gizli) | 240 | 240 |

Eşik tek: genişlik < 1440 → "kompakt". Izgaralar `auto-fill` ile sütun sayısını genişliğe göre ayarlar, poster 2:3 oranı korunur (US-006). Uzun metinler tek satırda "…" ile kısalır ve fareyle üzerine gelince tam metin ipucu olarak görünür (US-034).

## Bilgi mimarisi / navigasyon

```
Üst çubuk (her göz atma ekranında, yapışkan)
├─ Makara (wordmark → Ana sayfa)
├─ Ana sayfa ─────────────── S-02  (kütüphane boşsa S-01 içeriği)
├─ Filmler ───────────────── S-03 (film ızgarası)
├─ Diziler ───────────────── S-03 (dizi ızgarası)
├─ Eşleşmeyenler [sayı] ──── S-07  (sayı 0 ise rozet gizli)
├─ [durum hapı: tarama / bilgi yenileme]  (yalnızca iş sürerken)
├─ Arama (Ctrl+F) ────────── S-03 arama sonuçları
└─ Ayarlar (ikon) ────────── S-08: Genel · Kütüphane · TMDB · Altyazılar · Hakkında

Poster/kart → S-04 Film detayı | S-05 Dizi detayı  →  Oynat/Devam et → S-06 Oynatıcı (tam pencere)
Tür rafı başlığı veya "Tümünü gör" → S-03 tür ızgarası
Detay "…" → Eşleşmeyi düzelt diyaloğu (S-07 ile aynı diyalog)
```

- Üst çubuk öne çıkan alanın üzerinde saydam başlar, sayfa kaydırılınca opak olur (`--color-topbar-solid`). Bir şerit (disk/TMDB uyarısı) varsa en baştan opaktır ve şerit çubuğun hemen altına yerleşir.
- **Geri:** Detay ekranlarında sol üstte geri butonu + Esc. Önceki sayfaya kaydırma konumu korunarak dönülür (US-007).
- **Oynatıcı** göz atma kabuğunu tamamen örter (üst çubuk yok). Çıkışta geldiği sayfaya döner (US-009).
- **Eşleşmeyenler** PRD'de "Kütüphane > Eşleşmeyenler" olarak geçiyor. Ayrı bir "Kütüphane" menüsü olmadığı için üst gezinmede birinci düzey öğe yapıldı (Varsayım 5).
- **Ayarlar** sol alt gezinmeli tek sayfadır. PRD'deki "Ayarlar > Altyazılar" bölümü OpenSubtitles hesabını ve altyazı dil sırasını içerir; "Hakkında" da Ayarlar içindedir (US-025).

## Ekranlar

| Ekran | Amaç | İlgili story'ler | Prototip (durumlar araç çubuğundaki "Durum" listesinde) |
|---|---|---|---|
| S-01 İlk açılış ve kurulum | Boş kütüphane = kurulum. İki adım: TMDB anahtarı (Ayarlar > TMDB'ye götürür) ve "Kütüphane klasörü ekle" (sistem klasör seçicisi). Tarama başlayınca ilerleme kartı ve dolmaya başlayan raf. | US-001, US-002, US-003, US-005, US-034 | `docs/design/prototype/s01-setup.html`: ilk açılış · anahtar tamam · klasör zaten ekli · okunamıyor · tarama sürüyor |
| S-02 Ana sayfa | Öne çıkan alan (kural: İzlemeye devam et'in ilk öğesi, yoksa Son eklenenler'in ilki), İzlemeye devam et (16:9 kart), Son eklenenler, tür rafları. | US-005, US-018, US-021, US-023, US-028, US-001, US-033, US-034 | `s02-home.html`: normal · disk bağlı değil · yükleniyor · tarama · TMDB anahtarı yok · disk kimliği çakışması · hover/odak · kart bağlam menüsü |
| S-03 Izgara | Filmler / Diziler poster ızgarası, sıralama (Başlık, Son eklenen, Yıl), tür ızgarası, arama sonuçları. | US-006, US-017, US-021, US-028, US-029 | `s03-browse.html`: filmler · diziler · sıralama menüsü · çevrimdışı · yükleniyor · boş (film/dizi) · tür · arama "isik" → "Kuzey Işığı" · sonuç yok |
| S-04 Film detayı | Backdrop, poster, meta, özet, Devam et (ss:dd:ss) / Baştan başla / Oynat, izlendi işareti, "…" → Eşleşmeyi düzelt, dosya bilgisi. | US-007, US-016, US-017, US-020, US-021, US-022 | `s04-movie.html`: devam edilebilir · başlanmamış · izlendi · menü · çevrimdışı · Diski takın · "Disk hâlâ bulunamadı" · disk bulundu · dosya bulunamadı |
| S-05 Dizi detayı | Sezon seçici, bölüm listesi (numara, küçük resim, ad, süre, özet, izlendi, ilerleme), sıradaki bölüm vurgusu, bölüm ve sezon menüleri, özel bölümler en sonda. | US-008, US-016, US-017, US-018, US-021, US-022 | `s05-series.html`: normal · sezon seçici · sezon menüsü · bölüm menüsü · Devam/Baştan seçimi · özel bölümler · çevrimdışı · Diski takın |
| S-06 Oynatıcı | Kaybolan overlay, ilerleme çubuğu (hover zamanı, A-B işaretleri), ses, hız menüsü, A-B, altyazı/ses paneli + gecikme, OpenSubtitles paneli, OSD, sürükle-bırak, hatalar, disk çıkarılması, sıradaki bölüm (Could). **Klavye kısayolları prototipte canlı.** | US-009 – US-016, US-024, US-027, US-031 | `s06-player.html`: 23 durum (bkz. index) |
| S-07 Eşleşmeyenler + düzeltme | Dosya adı, klasör, neden rozeti, Oynat / Eşleştir. Düzeltme diyaloğu: tür, ad, yıl, Ara, sonuç listesi, Uygula. | US-019, US-020 | `s07-unmatched.html`: liste · boş · film sonuçları · dizi (grup notu) · aranıyor · sonuç yok · ağ yok · anahtar geçersiz · uygulanıyor |
| S-08 Ayarlar ve Hakkında | Genel (dil), Kütüphane (klasörler, disk adı, tam yol, durum, UUID ayrıntısı, kaldır, yeniden tara, bulunamayanlar), TMDB, Altyazılar (dil sırası, OpenSubtitles), Hakkında (TMDB ve OpenSubtitles atfı, sürüm, lisanslar). | US-001, US-002, US-003, US-021, US-025, US-026, US-030, US-033, US-034 | `s08-settings.html`: 20 durum |
| S-09 Diyaloglar, şeritler, bildirimler | Tüm uyarı/hata yüzeyleri tek sayfada (developer referansı). | US-002, US-010, US-015, US-021, US-022, US-024, US-030, US-033 | `s09-dialogs.html` |
| S-10 Bileşenler | Renk, tipografi, bileşenler ve tüm durumları. | (tokens) | `s10-components.html` |

### Harici disk durumlarının görsel dili (US-021 – US-024, US-033)
| Durum | Görünüm |
|---|---|
| Disk bağlı değil (göz atma) | Ana sayfada üst çubuğun altında bilgi şeridi: disk-çarpı ikonu + "**ARSIV** bağlı değil. Bu diskteki öğeler soluk gösteriliyor; oynatmak için diski takın." + kapat (×). O diskteki poster/kartlar: %62 zemin rengi örtü + sol altta "Bağlı değil" rozeti (ikon + metin; yalnız renge dayanmaz). Detay sayfasında backdrop ve poster aynı örtüyle, başlığın üstünde "ARSIV bağlı değil" rozeti; dosya bilgisinde Disk: "ARSIV · ● Bağlı değil". |
| Oynatma denemesi | "Diski takın" diyaloğu: kehribar disk ikonu, "Bu içerik **ARSIV** üzerinde. Oynatmak için diski takın.", dönen gösterge + "Disk bekleniyor. Takıldığında oynatma kendiliğinden başlar.", İptal / Tekrar dene. Tekrar dene başarısızsa diyalog içinde "Disk hâlâ bulunamadı." notu. Disk takılınca yeşil "Disk bulundu, oynatma başlıyor…" (≤5 sn) ve diyalog kapanır. |
| Disk bağlı, dosya yok | "Dosya bulunamadı" diyaloğu (mercan ikon), beklenen tam yol mono yazıyla, Kapat / Yeniden tara. |
| Oynatma sırasında disk çıkarıldı | Video donar, kontroller gizlenir, uyarı diyaloğu: "Disk bağlantısı kesildi. **ARSIV** çıkarıldı ya da bağlantısı koptu. Kaldığın yer kaydedildi: 00:28:40." Tek buton Tamam → detay sayfası (çevrimdışı görünüm). |
| Disk farklı yola bağlandı | Ayarlar > Kütüphane'de yeşil "Bağlı" + mavi "Disk yeni yola bağlandı (önceki: /media/…/ARSIV)". Göz atmada hiçbir fark yok. |
| Klasör diskte bulunamadı | Ayarlar > Kütüphane'de kehribar "Klasör diskte bulunamadı"; göz atmada öğeler çevrimdışı görünümünde. |
| Disk kimliği birden fazla diskte | Ana sayfada mercan uyarı şeridi + "Detaylar" (Ayarlar > Kütüphane); orada kırmızı "Disk kimliği çakışıyor" durumu ve açıklama kutusu. |
| Yolla tanınan klasör (ağ paylaşımı) | Ayarlar > Kütüphane'de küre ikonu + "Yolla tanınıyor" rozeti. |
| UUID | Yalnızca Ayarlar > Kütüphane > klasör ayrıntısında (i butonu): disk etiketi, disk kimliği (UUID), disk içindeki yol, bağlama noktası, son tarama. |

## Bileşen listesi

Tüm durumlar `s10-components.html` ve `s09-dialogs.html` içinde çizildi.

| Bileşen | Durumlar | Not |
|---|---|---|
| Buton (primary, secondary, outline, ghost, danger; sm 32 / md 40 / lg 48) | default, hover, active (ölçek 0,97), focus (halka), disabled (%40 opaklık), loading (spinner + metin, tıklanamaz) | Hap biçimi. Birincil eylem bir yüzeyde en fazla bir tane. |
| İkon buton (40; oynatıcıda 44) | default, hover, pressed/açık (aksan-subtle zemin, aksan ikon), focus | Her ikon butonun ipucu (tooltip) ve erişilebilir adı vardır; kısayolu varsa ipucunda yazar: "Duraklat (Space)". |
| Üst çubuk + gezinme | saydam / opak, aktif sekme (aksan alt çizgi), sayı rozeti, durum hapı | |
| Arama alanı | boş (ipucu), odak (aksan kenar), değer var | Ctrl+F odaklar, Esc temizler ve önceki sayfaya döner (US-029). |
| Şerit (banner) | bilgi, uyarı, hata; kapatılabilir / eylemli | Tam genişlik, 44 px asgari yükseklik. |
| Poster | default, hover, focus, izlendi (yeşil onay), kısmen izlendi (alt ilerleme), bağlı değil, görsel yok (yer tutucu), eşleşme bekliyor, yükleniyor | Rafta başlık hover/odakta görünür; ızgarada posterin altında. |
| Yatay kart (İzlemeye devam et) | default, hover (oynat ipucu), focus, bağlı değil, ilerleme | Alt satır: "S2 B5 · 18 dk kaldı" / "Sıradaki: S3 B1" / "52 dk kaldı". Sağ üstte "…" butonu → menü (Detaylar, İzlendi olarak işaretle, Listeden kaldır; sonuncusu onay sorar). Sağ tık yok (T-054). |
| Raf | default, ok butonları (hover/odakta görünür, uçta gizli), skeleton | |
| Öne çıkan alan / detay başlığı | normal, çevrimdışı, yükleniyor | Scrim gradientleri; metin her zaman sol alt bölgede. |
| Bölüm satırı | default, hover, sıradaki (sol aksan çizgi + "Sıradaki" rozeti), izlendi, ilerleme, çevrimdışı, menü açık | |
| Menü / açılır liste | öğe default, hover, seçili (onay + aksan), yıkıcı, ayırıcı, kısayol ipucu | |
| Segmented, radio satırı, toggle, input | default, hover, focus, error, disabled | Input hata metni ikon + mercan metin; yalnız renge dayanmaz. |
| Diyalog | bilgi, uyarı, hata, yıkıcı onay; bekleme göstergesi; not kutusu | 480 px (düzeltme 720 px). Esc = İptal. |
| Toast | hata, başarı | Alt ortada, 5 sn. |
| Oynatıcı: overlay | görünür, gizli, duraklatılmış (gizlenmez) | |
| Oynatıcı: ilerleme çubuğu | default (4 px), hover (6 px + zaman ipucu), A işareti, A-B aralığı | |
| Oynatıcı: hız menüsü | hazır değerler (0,5 – 2,0), seçili, özel değer (ör. 1,3x başlıkta) | |
| Oynatıcı: altyazı/ses paneli | Altyazı sekmesi (iz listesi + Dosyadan yükle + İnternette ara + gecikme), Ses sekmesi | Sağdan 400 px panel; video küçülmez, altyazı ve kontroller panelin solunda kalır. |
| Oynatıcı: OpenSubtitles paneli | aranıyor, sonuçlar, sonuç yok, ağ hatası, kimlik hatası, kota doldu, hesap yok | Sonuç satırı: dosya adı (mono), dil rozeti, indirme sayısı, "Bu dosyayla uyumlu" rozeti, İndir. Altta "Bugün kalan: 17 / 20". |
| Oynatıcı: kalıcı çipler | hız ≠ 1,0, A-B (A veya A–B) | Sağ üstte; kontroller gizliyken de görünür (US-011). |
| OSD | bilgi, uyarı (kehribar) | Ortada, 1,5 sn. |

## Etkileşimler ve durumlar

### Oynatıcı kısayolları (US-009)
**Tablo değiştirilmedi.** QA, US-009'daki tabloyu olduğu gibi kullanır. Tabloya ek olarak iki netleştirme yapıldı:
1. **Esc önceliği (eklenen kural):** Açık bir menü veya panel (hız menüsü, altyazı/ses paneli, OpenSubtitles paneli) varsa Esc önce onu kapatır. Hiçbiri açık değilse tablodaki davranış geçerlidir: tam ekrandaysa tam ekrandan, değilse oynatıcıdan çıkar. (Açık soru 4)
2. Bir metin alanına (gecikme sayı girişi, OpenSubtitles dil filtresi) odaklıyken harf kısayolları çalışmaz; Esc alandan çıkar.

Göz atma ekranları (US-005, NFR-11): Tab / Shift+Tab bölgeler arasında (üst çubuk → öne çıkan alan butonları → her raf), raf içinde ← / →, Enter detay açar, Esc geri, Ctrl+F arama. Odaklanan poster görünür alana kaydırılır.

### Oynatıcı overlay ve OSD
- Oynatma sürerken fare 3 sn hareket etmezse ve imleç kontrol alanlarının (üst/alt bant, panel, menü) üzerinde değilse overlay 320 ms'de söner, imleç gizlenir. Fare hareketiyle 200 ms'de geri gelir. Duraklatılmışken, menü veya panel açıkken gizlenmez.
- Altyazı, overlay görünürken kontrollerin üstüne kayar (kesişmez). Panel açıkken altyazı panelin solundaki alanda ortalanır.
- OSD ekranın ortasında 1,5 sn görünür. Metinler story'lerdekiyle aynıdır: "Hız: 1,3x", "A: 00:27:55", "B, A'dan sonra olmalı" (kehribar), "Döngü kapandı", "Altyazı gecikmesi: +0,3 sn", "Altyazı yok" (kehribar), "Altyazı yüklendi – bugün kalan: 16". Tam liste: S-09.
- Gecikme panelinde −/+ (100 ms), sayı girişi (0,1 hassasiyet, −60 ile +60 arası) ve Sıfırla. Altyazı kapalıyken giriş devre dışıdır.
- Hız menüsü sabit değerleri listeler; `[`/`]` ile özel bir değerdeyken (ör. 1,3x) liste başlığında güncel değer yazar ve hiçbir hazır değer işaretli değildir.
- Sürükle-bırak: altyazı dosyası pencerenin üstüne gelince kesikli kehribar çerçeveli "Altyazıyı yüklemek için bırakın" katmanı (US-015).

### Göz atma
- Raflar: kenar okları hover veya odakta görünür, raf başında/sonunda ilgili ok gizlenir. Yatay touchpad kaydırması ve Shift + tekerlek rafı kaydırır; düz dikey tekerlek sayfayı kaydırır (Açık soru 3).
- "…" butonu / menü tuşu: İzlemeye devam et kartı (Detaylar, İzlendi olarak işaretle, Listeden kaldır), bölüm satırı (burada sağ tık da aynı menüyü açar).
- Öne çıkan alan belirlenimci (US-005); döngüsel slayt yok.
- Kalınan yeri olan bölüme tıklanınca küçük seçim diyaloğu: "Devam et (00:28:40)" birincil, "Baştan başla" ikincil (US-008/US-016). Raftan veya öne çıkan alandan açılınca sormadan devam eder.

### Boş / yükleniyor / hata durumları
| Ekran | Boş | Yükleniyor | Hata |
|---|---|---|---|
| Ana sayfa | S-01 kurulum ekranı | Skeleton hero + raflar | TMDB anahtarı yok şeridi, disk şeridi, UUID şeridi |
| Izgara | "Henüz film yok" / "Henüz dizi yok" + Klasörleri yönet; arama: "'zeplin' için sonuç yok" | Skeleton ızgara | |
| Detay | | | Diski takın, Dosya bulunamadı |
| Oynatıcı | | | Bu dosya oynatılamıyor (yol + Geri), Disk bağlantısı kesildi, Altyazı yüklenemedi toast'ı |
| OpenSubtitles | Altyazı bulunamadı + Dosyadan yükle | Dönen gösterge + skeleton satırlar | Ağ hatası (Tekrar dene), kimlik hatası (Ayarlara git), kota doldu (sıfırlanma saati), hesap yok |
| Eşleşmeyenler | "Tüm dosyalar eşleşti" | Düzeltme: skeleton sonuçlar | Ağ yok, anahtar geçersiz (diyalog açık kalır) |
| Ayarlar > TMDB | Boş alan + yardım | "Test ediliyor…" | Anahtar geçersiz (kaydedilmedi), ağ yok (kaydedildi) |
| Ayarlar > Altyazılar | Boş alanlar | | Giriş hatası |
| Kurulum | | Tarama ilerleme kartı "412 / 1.380 dosya" | Klasör zaten kütüphanede, Klasör okunamıyor (toast) |

### Metin kararları (story metninden farklı olanlar)
1. **"S1 B3'e devam et" → "Devam et · S1 B3"**, "S1 B3'ü oynat" → "Oynat · S1 B3" (EN: "Resume · S1 E3"). Sebep: Türkçe ek, sayının okunuşuna göre değişir (B2'ye, B5'e, B6'ya, B9'a). Kod içinde bu kuralı uygulamak çeviri dosyasına mantık sokar. QA, US-008 kriterini bu metinle doğrular.
2. Sezon/bölüm kısaltması arayüzde sıfırsız: "S2 B5" (EN "S2 E5"). Oynatıcı başlığı US-009'daki biçimi korur: "Kayıp Frekans – S02E05 – Kayıp Sinyal".
3. Sayı ve süre biçimleri dile göre: "1,3x" / "1.3x", "+0,3 sn" / "+0.3 s", "2 sa 4 dk" / "2 h 4 min", "1.380 dosya" / "1,380 files".
4. Dil adları altyazı/ses listelerinde arayüz diline çevrilir ("Türkçe – SRT" / "Turkish – SRT"); iz başlığı (ör. "SDH", "Commentary") ve dosya adları çevrilmez (US-034).
5. Rozetlerde büyük harf dönüşümü kullanılmaz ("Bağlı değil", "BAĞLI DEĞİL" değil).

Tüm arayüz metinleri `docs/design/prototype/assets/i18n.js` içinde TR/EN çift olarak duruyor (çoğul biçimler `_one` / `_other`). Developer bu dosyayı Qt çeviri kaynağına (`.ts`) aktarabilir.

## Erişilebilirlik

- **Kontrast (WCAG AA):** Tüm metin renkleri kullanıldıkları en açık yüzeyde ≥4,5:1 (tablo yukarıda; en düşük: tertiary metin surface-3 üzerinde 5,1:1). Aksan üstündeki metin 10,5:1. Görsel üstündeki metin her zaman iki scrim gradientinin koyu bölgesinde durur (NFR-11).
- **Odak:** Her etkileşimli öğede 2 px kehribar halka + 2 px zemin boşluğu; hover'dan ayrıdır (hover = ölçek/renk, odak = halka). Diyalog açılınca odak diyaloğa taşınır ve içinde döner; kapanınca açan öğeye döner. Diyalogda ilk odak en güvenli eylemdedir (İptal/Kapat).
- **Klavye:** Tüm göz atma ekranları yalnız klavyeyle kullanılabilir (bkz. Etkileşimler). Oynatıcı kısayolları US-009 tablosundadır; prototipte `index.html` içinde de listelenir.
- **Renge dayanmama:** Çevrimdışı = ikon + metin rozeti + örtü; izlendi = onay işareti; hata = ikon + metin; seçili = onay işareti + renk.
- **Ekran okuyucu (QML `Accessible.*`):** İkon butonların adı ve kısayolu, posterlerin adı + durum ("Yörünge 7, Bağlı değil"), ilerleme çubuğunun değeri ("00:28:40"), OSD ve şeritler canlı bölge (`status`), hata diyalogları `alertdialog`.
- **Hedef boyutu:** Asgari 32×32 (küçük ikon butonlar), standart 40, oynatıcıda 44.
- **Hareket:** Sistem animasyonları kapalıysa ölçek/kayma animasyonları kapanır (tokens.css'teki `prefers-reduced-motion` karşılığı).
- **Metin uzunluğu:** Asgari pencerede (1024×640) her iki dilde tüm ekran durumları otomatik denetlendi (aşağıda); uzun metinler "…" ile kısalır, tam metin ipucunda görünür.

## Prototipi nasıl görürüm

1. `docs/design/prototype/index.html` dosyasını tarayıcıda aç (ör. `xdg-open docs/design/prototype/index.html`). İnternet ve sunucu gerekmez; harici bağımlılık yok.
2. Her ekranın üstündeki gri **prototip araç çubuğu** uygulamanın parçası değildir:
   - **Dil:** TR / EN (tüm metinler, sayı biçimleri ve kurgusal metadata dile göre değişir).
   - **Pencere:** 1024×640 (asgari), 1440×900, 1920×1080 (tipik). **Sığdır** açıkken tarayıcı penceresine ölçeklenir; kapalıyken 1:1 gösterir.
   - **Durum:** O ekranın boş / yükleniyor / hata / çevrimdışı vb. durumları. Durumlar adresin `#` kısmına yazılır, doğrudan bağlantı verilebilir (ör. `s04-movie.html#disk-dialog`).
   - **Taşma denetimi:** Kesilen metni pembe (hata), izinli "…" kısaltmasını mavi kesik çizgiyle işaretler; sayaç çubukta görünür.
3. Oynatıcıda (`s06-player.html`) fareyi 3 sn bırak: kontroller kaybolur. Kısayolları dene: Space, ← →, [ ], Backspace, L (A-B), A, S, Z / X, Shift+Z, M, F.
4. Yazı tipi Ubuntu Sans'tır (Ubuntu'da yüklü). Başka sistemde Noto Sans'a düşer; ölçüler çok az değişebilir.

**Yapılan doğrulamalar (2026-12-05, Firefox headless + WebDriver):**
- 11 HTML dosyası ve her ekranın her durumunun ürettiği işaretleme (TR ve EN) etiket dengesi ve yinelenen kimlik açısından denetlendi: hata yok.
- 191 bağlantı (dosya + `#durum`) denetlendi: kırık bağlantı yok.
- Tüm ekranlar × tüm durumlar × TR/EN × 1024×640 ve 1920×1080 taşma denetimi: 0 taşma, eksik çeviri anahtarı 0. Ayrıca buton/rozet/başlıkların kapsayıcılarından taşmadığı 1024×640 ve 1440×900'de ayrıca denetlendi: 0 sorun.

## Varsayımlar

1. **Açık tema MVP'de yok.** Koyu tema tek temadır; ayarlarda tema seçeneği bulunmaz.
2. **Çalışma adı "Makara"** ve tipografik wordmark yalnızca yer tutucudur (Açık soru 1). Uygulama adı çeviri kaynağında tek yerde tutulmalı.
3. **Klasör ve dosya seçimi sistem diyaloglarıyla** (xdg-desktop-portal) yapılır; ayrıca tasarlanmadı.
4. **Oynatıcıdan "Ayarlara git"** (OpenSubtitles hatalarında) oynatıcıyı Esc ile çıkışla aynı şekilde kapatır (konum kaydedilir) ve Ayarlar > Altyazılar'ı açar.
5. **Eşleşmeyenler birinci düzey gezinme öğesidir** (PRD'deki "Kütüphane > Eşleşmeyenler" yolu yerine); sayı rozeti 0'da gizlenir, öğe görünür kalır.
6. **Tür rafının başlığı ve "Tümünü gör" bağlantısı** aynı tür ızgarasını açar (US-028).
7. **Arama sonuçları** ayrı bir sayfa değil, ızgara görünümünün arama modudur; üst gezinmede hiçbir sekme seçili görünmez.
8. **Kök dosya sistemindeki klasörler** için disk adı olarak "Sistem diski" gösterilir (etiketsiz ve bağlama noktası "/" olduğundan US-002'deki "bağlama noktası adı" kuralı anlamlı bir ad üretmiyor).
9. **TMDB logosu** Hakkında ekranında TMDB'nin resmi logo dosyasıyla, TMDB'nin kullanım kurallarına uygun gösterilir; prototipteki logo yer tutucudur.
10. **Toast süresi 5 sn**, OSD 1,5 sn (US-009). Toast'lar fareyle üzerine gelinince durur.
11. **Kaldırma ve temizleme onayları** yıkıcı (danger) stilde, varsayılan odak İptal'dedir.
12. **US-031 (Could)** için yalnızca "Sıradaki bölüm" kartı çizildi. Story'deki "Sonraki bölümü otomatik oynat" ayarı uygulanırsa Ayarlar > Genel'e toggle satırı olarak eklenir (bileşen S-10'da var).
13. **US-032 (Could)** için ayrı ekran yok: dosya doğrudan S-06 oynatıcıda açılır; Ctrl+O ve sürükle-bırak davranışı oynatıcının mevcut tasarımını kullanır.
14. Prototipteki tüm film/dizi adları, özetler, kişiler ve "posterler" kurgusaldır; dosya yollarında kullanıcı adı yerine `kullanici` kullanıldı.

## Açık sorular

1. **Uygulama adı:** Çalışma adı "Makara" ve kehribar halka wordmark'ı uygun mu, yoksa başka bir ad mı istersin? (Ad, pencere başlığı, Hakkında ve .desktop dosyasında görünür.)
2. **Aksan rengi:** "Lamba kehribarı" #F4B860 onaylanıyor mu? Alternatif olarak camgöbeği (#5CC8D6) aynı kontrastla kullanılabilir; tokens'ta tek satır değişir.
3. **Raflarda fare tekerleği:** US-005 "fare tekerleğiyle yatay kaydırma" diyor. Düz dikey tekerlek rafın üstündeyken rafı kaydırırsa sayfa aşağı kaydırılamaz hâle gelir. Öneri: düz tekerlek sayfayı, Shift + tekerlek ve yatay touchpad hareketi rafı kaydırsın (oklar da var). Onaylıyor musun?
4. **Esc önceliği:** Oynatıcıda açık menü/panel varken Esc'in önce onu kapatması (kısayol tablosuna eklenen kural) uygun mu?
5. **"Devam et · S2 B5" metni:** Türkçe ek uyumu yüzünden US-008'deki "S1 B3'e devam et" biçimi yerine bu biçim önerildi. Kabul ediyor musun?
6. **Kısayol yardımı:** Oynatıcıda kısayolları gösteren bir yardım katmanı (ör. `?` tuşu) story'lerde yok, tasarlanmadı. İster misin? İstersen yeni bir Could story olarak eklenmeli.

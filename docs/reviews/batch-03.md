# Batch 03 Raporu

- **Dal:** batch-03
- **Tarih:** 2026-12-09 – 2026-12-13
- **Sonuç:** 9/9 görev tamam (T-048, T-011–T-016, T-047, T-049), 0 blocked

## Bu batch'te ne geldi (kullanıcı gözünden)
- **Tarama:** kütüphane klasörü eklenince ya da disk takılınca klasör arka planda taranır; arayüz donmaz. Ana sayfada
  "N / M dosya" ilerleme kartı (boş kütüphanenin ilk taramasında), üst çubukta tarama hapı görünür. Yalnız bağlı
  klasörler taranır; arşive hiçbir şey yazılmaz.
- **Dosya adı ayrıştırma:** sahne adları (`Film.Adi.2019.1080p.BluRay...`), `S01E05`/`1x05`, "Sezon 1/Bölüm 04" gibi
  Türkçe düzenler, kalite etiketleri ve 150 MiB altı örnek dosyalar tanınır.
- **TMDB eşleştirme:** film ve diziler TMDB ile eşleşir; başlık, özet, yıl, poster, arka plan ve bölüm küçük resimleri
  `~/.local/share/makara/images/` altına bir kez indirilir. Türkçe arayüzde alan alan Türkçe → İngilizce → orijinal
  başlık sırası izlenir. Ağ yoksa ya da anahtar yoksa dosyalar "bekliyor" kalır, ağ/anahtar gelince yeniden denenir.
- **Ana sayfa v1:** kütüphane boşken kurulum ekranı (TMDB adımı + klasör ekle); doluyken öne çıkan alan (en yeni öğe,
  Oynat/Detaylar) ve en yeni 20 öğelik "Son eklenenler" rafı. Detay sayfaları henüz yer tutucu (Batch 4).
- **Ayarlar > TMDB:** anahtar girilir, "Kaydet ve test et" ile doğrulanır, GNOME Anahtarlığı'nda saklanır (anahtarlık
  yoksa 0600 izinli dosyaya düşer ve bunu söyler). `MAKARA_TMDB_API_KEY` ortam değişkeni de okunur. Anahtar yokken ana
  sayfada uyarı şeridi ve "Ayarlara git". **Yeni (T-049):** kayıtlı anahtar onayla kaldırılabilir; kaldırılınca ortam
  değişkeni varsa ona dönülür.
- **Başlangıç hata penceresi (T-047):** profil ya da veritabanı açılamazsa uygulama sessizce kapanmak yerine sebebi ve
  profil yolunu gösteren bir pencere açar.
- `~/.config/makara` artık yoksa yalnız kullanıcıya açık (0700) oluşturuluyor.
- Geliştirici tarafı: `i18n_check` artık çok satırlı ifadelerdeki çevrilmemiş metni de yakalıyor (T-048).

## Elle nasıl denerim
```bash
cmake --build --preset dev
```
```bash
./build/dev/makara
```
Kendi profilini kirletmeden (gerçek anahtarı yine Ayarlar'dan girebilirsin):
```bash
MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara
```
Eşleştirme loglarını görmek için:
```bash
QT_LOGGING_RULES="makara.scan.debug=true;makara.net.debug=true" ./build/dev/makara
```

**2026-12-11'de yaptıkların (geçti):** gerçek anahtar doğrulandı, seahorse'ta `makara` girdisi var, film ve dizi
arşivi tarandı, poster ve metadata geldi. Kalanlar:

1. **İnternetsiz açılış:** ağı kapat, uygulamayı aç → posterler ve öne çıkan alan önbellekten gelmeli; yeni eklenen
   dosyalar "bekliyor" kalmalı, ağ açılınca eşleşmeli.
2. **Anahtarı kaldır (T-049, kayıtlı anahtarını siler):** Ayarlar > TMDB → "Anahtarı kaldır" → onay penceresinde ilk
   odak İptal'de olmalı → Kaldır. Seahorse'ta `makara` girdisi kaybolmalı, ana sayfada uyarı şeridi çıkmalı. Sonra
   anahtarı yeniden gir ve "Doğrulandı" gör.
3. **Hata penceresi (isteğe bağlı, izole profille):**
   ```bash
   mkdir -p /tmp/mk-bad/data && echo bozuk > /tmp/mk-bad/data/library.sqlite
   ```
   ```bash
   MAKARA_DATA_DIR=/tmp/mk-bad/data MAKARA_CONFIG_DIR=/tmp/mk-bad/conf ./build/dev/makara
   ```
   Sebep ve profil yolu yazan pencere açılmalı; dosya değişmeden kalmalı.
4. **Büyük arşivde akıcılık:** ilk taramada arayüz takılıyor mu? (1.000 dosyada en uzun boşluk ölçümde 17 ms.)

## Görevler
| Görev | Durum | Test | Review | Commit |
|---|---|---|---|---|
| T-048 i18n_check ifade bazlı tarama | done | QA PASS (63/63) | APPROVE | 2272988 |
| T-011 Dosya adı ayrıştırıcı + normalizasyon | done (3 düzeltme turu; 2 tur sınırı bir tur aşıldı) | QA FAIL → PASS (67/67) | APPROVE | 9c7095d |
| T-012 Tarama servisi | done (2 düzeltme turu, ikincisi orkestratörce) | QA FAIL → PASS (71/71) | APPROVE | 2ddb0d5 |
| T-013 HTTP istemcisi, TMDB istemcisi, sahte sunucu | done (1 düzeltme turu) | QA PASS (79/79) | APPROVE | 422dc79 |
| T-014 SecretStore, TMDB anahtar ayarı, uyarı şeridi | done (1 düzeltme turu) | QA PASS (86/86) | APPROVE | 2a81e10 |
| T-015 Eşleştirme servisi, TmdbMatcher, görsel önbelleği | done | QA PASS (89/89) | APPROVE | d93c4b1 |
| T-016 Ana sayfa v1 | done (1 düzeltme turu) | QA PASS (94/94) | APPROVE | a70391b |
| T-047 Başlangıç hata penceresi | done (1 düzeltme turu) | QA PASS (97/97) | APPROVE | 89c04e7 |
| T-049 "Anahtarı kaldır" + config dizini 0700 | done (Codex ile pipeline dışı; QA + review orkestratörce) | PASS (97/97) | APPROVE | cc7b13a |

## Senden karar istediğim noktalar
1. **Klasör var ama gösterilecek öğe yokken** (ör. her şey eşleşmedi ya da klasör boş) ana sayfada kurulum ekranı
   geliyor. Öneri: T-029'da kurulum ekranına "Klasörler tamam · Klasörleri yönet" durumu ve Eşleşmeyenler bağlantısı
   eklensin. Kabul mü?
2. **Ayrıştırıcı takip görevi:** kalite etiketinde kesilen yılsız başlıklar ("Ultra 4K (2019)" → "Ultra") yılı kaybediyor
   ve TMDB'de aynı adlı tek kayıt varsa yanlış eşleşebilir. Öneri: klasör adındaki yıl korunsun; küçük bir görev
   (T-051) olarak Batch 4'e eklensin mi? (Elle düzeltme T-030'da zaten geliyor.)
3. **Başlangıç hatasında doğrudan oynatma:** DB açılamazsa `makara <video>` de oynatmıyor, yalnız hata penceresi
   açılıyor. DB'siz oynatma istenirse T-023 sonrasına küçük bir görev olarak eklenebilir. Gerek var mı?
4. **İsteğe bağlı takip:** veritabanı göçlerini tek transaction'da uygulamak (yarıda kalan göçe karşı ek güvence).
   Ekleyelim mi, v1.0 sonrasına mı?

## Dikkatini istediğim noktalar
1. **Kütüphaneye alınmayan dosyalar:** adı geçerli UTF-8 olmayan ya da görünmez U+FEFF karakteriyle başlayan dosyalar
   taranmıyor (yalnız log uyarısı). Kök neden Qt 6.10.2 dizin listeleme hatası ve SQLite'ın BOM silmesi. Böyle bir
   dosyan varsa adını değiştirmek yeterli.
2. **Görselsiz kalan öğeler:** TMDB'nin sunamadığı (404) ya da güvensiz yollu görseller yer tutucuyla kalır; T-031'deki
   "metadata'yı yenile" ile yeniden denenir.
3. **Tasarımdan küçük sapmalar (T-016):** ilerleme kartı yalnız boş kütüphanenin ilk taramasında (dolu kütüphanede
   yalnız üst çubuk hapı); 1024 px genişlikte hapın mini ilerleme çubuğu gizleniyor; bekleyen posterlere tıklamak henüz
   bir şey yapmıyor (T-018'de rozet ve davranış).
4. **T-049 notları:**
   - Senin `~/.config/makara` dizinin 0775; kriter gereği var olan dizine dokunulmadı. İstersen:
     ```bash
     chmod 700 ~/.config/makara
     ```
   - Kaldırma hem anahtarlıkta hem dosya yedeğinde başarılı olmalı; anahtarlık servisi hiç olmayan bir sistemde arayüzden
     kaldırılamaz (bu makinede sorun yok).
   - T-049 Codex ile ayrı dalda yapıldı; ayrı qa/reviewer ajanı yerine orkestratör kriterleri testlerle eşleştirdi.
5. **QA'nın yakaladığı ve düzeltilen hatalar:**
   - T-011: aynı dizinin farklı sezon klasörleri farklı dizi sayılıyordu (12 düzenden 3'ü) → düzeltildi.
   - T-012: tekrarlanan tarama istekleri birleşmiyordu; UTF-8 olmayan bir ad kardeş dosyaları gizliyordu → düzeltildi.
   - T-016: ilk tarama sonunda "hazırlanıyor → kurulum → ana sayfa" titremesi → düzeltildi.
   - T-047: daha yeni şemalı bir veritabanı başarısız açılışta WAL'a çevrilip değiştiriliyordu (T-009'dan kalan veri
     güvenliği açığı) → sürüm kontrolü WAL'dan önceye alındı, dosya artık değişmeden kalıyor.
6. **Davranış değişiklikleri:** `src/net/HttpClient`'ta 2xx yanıttan sonra kopan gövde artık ağ hatası (dosya "bekliyor"
   kalır); yönlendirmeler hiç izlenmiyor (anahtar başka sunucuya gitmesin); Toast API'si artık çeviri kimliği alıyor,
   açık bildirim dil değişince çevriliyor (Batch 2'deki not kapandı).
7. **Yeni bağımlılıklar:** `qt6-websockets-dev` (Ubuntu'nun `qt6-httpserver-dev` paketi bunu bildirmiyor; kurdun,
   CLAUDE.md'ye eklendi). `Qt6::Concurrent` (qtbase, yeni paket yok). Şema v2 (`parsed_season_assumed`, `is_extra`).
8. **Kararsız testler (izleniyor):** duvar saati eşikli testler (`tst_database_perf`, `tst_scan_service`,
   `tst_http_client::rateLimiterPacesRequests`) paralel `ctest -j8` altında ara sıra eşiği aşıyor; seri koşuda yeşil.
   Ürün hatası değil; sağlamlaştırma ayrı iş olarak önerilir.
9. **Mimari dokümanı:** Batch başında 1–2 senkronu yapıldı (4a6ad15). Batch 3 değişiklikleri (`src/net/` artık mevcut,
   callback'li `SecretStore`, `TmdbSettings`/`Matcher` singleton'ları, başlangıç sırasındaki hata penceresi adımı,
   `src/core/ErrorMessages`, `AppPage.header`, `MAKARA_TMDB_API_KEY`) `docs/04-architecture.md`'ye henüz işlenmedi;
   main'e merge'den önce yapılması önerilir.

## Sonraki görevlere aktarılan notlar
İlgili görev dosyalarının sonundaki "Önceki görevlerden aktarılan notlar" bölümlerinde: T-017 (bekleyen dosyanın eşleşmiş
gruba geçici katılması, `Matcher.matchState`), T-018 (bekleyen poster rozeti; `AppIcon`/`MultiEffect` maliyeti),
T-019 (aynı ölçüm, Router bölüm konumu), T-022/T-023 (oynatıcı açma yolu), T-025 (Toast kimlik + `QT_TRID_NOOP`),
T-029 (kurulum ekranı durumu, karar 1), T-030/T-031 (elle düzeltme ve metadata yenileme; "Ultra" vakası), T-037 (T-014
review'ından 2 nit).

## Test özeti
- `ctest --preset dev` → 97/97 geçti (2026-12-13, T-049 sonrası).
- `tools/lint.sh` temiz; dev build `-Werror` ile uyarısız.
- Performans: 10.000 yol ayrıştırma 54 ms; 1.000 dosya tarama ≤30 sn kriterine karşı ms düzeyinde; 2.000 öğeli ana sayfa
  sıcak önbellekle 0,7 sn.
- GPU testleri ve tam `ctest --preset asan` bu batch'te koşulmadı (oynatıcıya dokunulmadı).

## Diff'e bakmak için
```bash
git diff main...batch-03 --stat
```
(234 dosya, ~32.000 satır eklendi; büyük kısmı testler, sahte TMDB sunucusu, QML ve görev/QA/review notları.)

## Sonraki batch önizleme
**Batch 4: Göz atma** (T-017–T-021). Sonunda: Filmler ve Diziler ızgaraları sıralamayla gezilir; film detay ve dizi
detay sayfaları (sezon seçici, bölüm listesi) açılır; poster/raf bileşenleri klavyeyle dolaşılır; detaydan "Oynat"
videoyu açar.

## Süreç notu
Batch 3, 9 görev ve 9 düzeltme turuyla en uzun batch oldu (T-011'de 2 tur sınırı bir tur aşıldı). T-049 ilk kez
pipeline dışında (Codex, ayrı dal) geliştirildi ve batch-03'e fast-forward alındı. Bu yol işe yarıyor; ancak QA ve
review bölümleri boş geldiği için orkestratör doldurdu. Bundan sonra dışarıda yapılan görevler için de aynı akış
(qa + reviewer ajanları) önerilir.

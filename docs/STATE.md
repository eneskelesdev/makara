# Proje Durumu: Masaüstü Video Player

```yaml
phase: done              # idea | research | product | design | architecture | build | done
status: approved         # in_progress | awaiting_approval | needs_revision | approved
has_ui: yes              # yes | no | unknown (G2'de netleşir)
current_batch: 12        # build aşamasında: 1, 2, ...
```

## Kapılar

| Kapı | Doküman | Durum | Tarih | Not |
|---|---|---|---|---|
| G1 Research | docs/01-research.md | onaylandı | 2026-12-05 | Qt6/QML + C++; poster ağırlıklı görünüm; altyazı indirme dahil; arşiv harici disk |
| G2 Product | docs/02-product.md | onaylandı | 2026-12-05 | UUID disk tanıma, TR+EN arayüz eklendi; 34 story (27/5/2) |
| G3 Design | docs/03-design.md | onaylandı | 2026-12-05 | Açık sorularda designer önerileri varsayılan kabul edildi |
| G4 Architecture | docs/04-architecture.md | onaylandı | 2026-12-05 | Açık sorularda architect önerileri varsayılan kabul edildi |

## Batch'ler

| Batch | Görevler | Durum | Dal | Rapor |
|---|---|---|---|---|
| 1 | T-001–T-005 | approved (5/5 done), main'e merge edildi | batch-01 | docs/reviews/batch-01.md |
| 2 | T-046, T-006–T-010 | approved (6/6 done), main'e merge edildi | batch-02 | docs/reviews/batch-02.md |
| 3 | T-048, T-011–T-016, T-047, T-049 | approved (9/9 done), main'e merge edildi | batch-03 | docs/reviews/batch-03.md |
| 4 | T-051, T-017–T-021 | approved (6/6 done), main'e merge edildi | batch-04 | — |
| 5 | T-022, T-023, T-024, T-025, T-052 | approved (5/5 done), main'e merge edildi | batch-05 | — |
| 6 | T-026, T-027, T-028 | approved (3/3 done), main'e merge edildi | batch-06 | — |
| 7 | T-029, T-053, T-030, T-031 | approved (4/4 done), main'e merge edildi | batch-07 | — |
| 8 | T-032, T-033, T-034, T-035, T-036, T-050 | approved (6/6 done), main'e merge edildi | batch-08 | — |
| 9 | T-037, T-038, T-039 | approved (3/3 done), main'e merge edildi | batch-09 | — |
| 10 | T-040, T-041, T-042 | approved (3/3 done), main'e merge edildi | batch-10 | — |
| 11 | T-043, T-044, T-045 | approved (3/3 done), main'e merge edildi | batch-11 | — |
| 12 | T-054 | approved (1/1 done), main'e merge edildi | batch-12 | — |

## Açık sorular (kullanıcı için)

- (Yok; 2026-12-10'da hepsi cevaplandı, bkz. karar günlüğü.)

## Devam notu (oturum kesilirse buradan devam et)

Son güncelleme: 2026-12-17. `batch-09` dalı (main'den, batch-08 merge'ünden sonra).

- **Durum:** G5 Batch 3 onaylandı, main'e merge edildi (9f3fba3). Batch 4 başladı: sıra T-051 → T-017 → T-018 → T-019 → T-020 → T-021.
- **T-051 done** (QA PASS 98/98, review APPROVE, 2 minor + 1 nit; şema v3 `parser_version`, ilk açılışta Online klasörler bir kez yeniden ayrıştırılır; not T-030'a aktarıldı; `04-architecture.md` şema v3 senkronu batch sonunda).
- **T-017 done** (QA PASS 101/101, review APPROVE 5 minor + 3 nit; şema v4 indeksler; notlar T-018/T-020/T-021/T-022/T-031/T-042'ye aktarıldı; `04-architecture.md`: şema v4, yeni `LibraryQueries` metotları, `src/ui` modelleri, bekleyen dosya katılma kuralı batch sonunda).
- **T-018 done** (QA tur 1 FAIL: Shelf kırpılma + geçersiz currentIndex → düzeltme turu 1 → QA tur 2 PASS 108/108; review APPROVE 2 minor + 6 nit; notlar T-019/T-036'ya; yeni `Motion` singleton (`src/platform/MotionPreference`, XDG portal), `src/ui/InPlaceListModel.h`, `RecentShelfModel` rolü `matchPending`; `04-architecture.md`'ye batch sonunda).
- **T-019 done** (2026-12-15; `tst_Shelf`in bir kez görülen dalgalanması tekrar etmedi, kök neden bilinmiyor).
- **T-020, T-021 done** (2026-12-15; 115/115 test, lint temiz). **Batch 4 onaylandı, main'e merge edildi**; Batch 5
  (`batch-05`) sırası: T-022 → T-023 → T-024 → T-025 → T-052. `04-architecture.md` senkronu yapılmadı (T-017–T-021: şema v4,
  `LibraryQueries` metotları, `Browse`, `Details`, `Router.play`, `Motion`).
- **T-022, T-023, T-024, T-025, T-052 done** (2026-12-15). **Batch 5 onaylandı, main'e merge edildi**; kullanıcı
  isteğiyle çalışma burada durduruldu. Sıradaki: `batch-06` dalı (main'den), T-026 → T-027 → T-028 (başlanmadı).
  Merge öncesi düzeltildi: hover'da çift çizilen poster, pencere kenarında kesilen menü. Kullanıcının elle bakacakları: gerçek filmde kontrollerin gizlenmesi, ekranın kararmaması, dosya
  seçici ve sürükle-bırakla altyazı, 0,5x/2,0x hızda ses. `04-architecture.md` senkronu hâlâ yapılmadı (T-017–T-025, T-052).
- **T-026 done** (2026-12-15; `batch-06`, 126/126 test, lint temiz; `PlaybackSession` + `ProgressPolicy`).
- **T-027 done** (2026-12-15; 128/128 test, lint temiz; `WatchStateService`, menüler bağlı, raf/ızgara oynatma ve işaret
  sonrası yenilenir).
- **T-028 done** (2026-12-15; 130/130 test, lint temiz; "İzlemeye devam et" rafı, sıradaki bölüm kuralı, öne çıkan alan).
  **Batch 6 onaylandı, main'e merge edildi**; sıradaki: `batch-07` dalı (main'den), T-029. Kullanıcının elle
  bakacağı: gerçek filmi 5 dk izle, çık; rafta ilerlemeyle görünmeli ve kaldığı yerden açılmalı.
- **T-029 done** (2026-12-15; `batch-07`, 132/132 test, lint temiz; Eşleşmeyenler sayfası, rozet, kurulum ekranının "klasör var,
  öğe yok" durumu). Sıradaki: T-030 (`UnmatchedPage.matchRequested(fileId)` sinyalini düzeltme diyaloğuna bağla), T-031.
- **T-053 done** (2026-12-15; `batch-07`, kullanıcı isteği; 132 test, lint temiz; hoşgörülü TMDB eşleştirme, şema v5: otomatik
  eşleşmeyenler ilk açılışta bir kez yeniden denenir). Kullanıcının bakacağı: gerçek kütüphanedeki 13 eşleşmeyen dosya. Sıradaki: T-030.
- **T-030 done** (2026-12-15; `batch-07`, tüm testler geçti, lint temiz; eşleşme düzeltme penceresi, elle kilit). Kullanıcının
  bakacağı: gerçek TMDB ile bir film ve bir dizi düzelt. Sıradaki: T-031 (batch 7'nin sonuncusu).
- **T-031 done** (2026-12-15; `batch-07`, tüm testler geçti, lint temiz; dil değişince bilgilerin yenilenmesi). Batch 7
  onaylandı, main'e merge edildi. Sıradaki: batch 8 (`batch-08` dalı main'den açılacak), T-032. Kullanıcının bakacağı: gerçek TMDB ile dil değişimi.
- **T-032 done** (2026-12-16; `batch-08`, tüm testler geçti, lint temiz; ana sayfa disk şeritleri, çevrimdışı görünüm).
  Kullanıcının bakacağı: gerçek diski çıkarıp takmak. Sıradaki: T-033.
- **T-033 done** (2026-12-16; `batch-08`, tüm testler geçti, lint temiz; "Diski takın" ve "Dosya bulunamadı" pencereleri, `PlayGate`).
  Kullanıcının bakacağı: disk çıkıkken film oynatmayı dene, diski tak (≤5 sn'de başlamalı). Sıradaki: T-034.
- **T-034 done** (2026-12-16; `batch-08`, tüm testler geçti, lint temiz; disk takılınca otomatik tarama, oynarken disk kopması,
  Ayarlar'da "Yeniden tara"). Kullanıcının bakacağı: film oynarken gerçek diski çek, sonra tak. Sıradaki: T-035.
- **T-035 done** (2026-12-16; `batch-08`, tüm testler geçti, lint temiz; Ayarlar > Hakkında). Sıradaki: T-036.
- **T-036 done** (2026-12-16; `batch-08`, 143 test geçti, lint temiz; iki dilde yerleşim ve dil denetimi, QML yalnızca
  bytecode). Elle: ekranları iki dilde 1024×640 ve 1920×1080'de gez. Sıradaki: T-050.
- **T-050 done** (2026-12-16; `batch-08`, 143 test geçti, lint temiz; kalıcı olmayan konumdan klasör eklenirken uyarı).
  **Batch 8 onaylandı, main'e merge edildi**; sıradaki: `batch-09` dalı (main'den).
- **T-037 done** (2026-12-16; `batch-09`, 145 test geçti, lint temiz; OpenSubtitles istemcisi, dosya hash'i, sahte sunucu).
  API şeması resmi belgeden doğrulanamadı (site kapalıydı), gerçek hesapla denenecek.
- **T-038 done** (2026-12-16; 147 test, lint temiz; Ayarlar > Altyazılar: OpenSubtitles hesabı ve altyazı dil sırası). Kullanıcının elle
  bakacağı: gerçek hesapla giriş, yanlış şifre, yanlış API anahtarı, yeniden açılışta hesabın durması. Sıradaki: T-039.
- **T-054 done** (2026-12-22; `batch-12`; "İzlemeye devam et" kartında "…" menüsü, kaldırma onayı). Açık görev yok.
- **T-045 done** (2026-12-17; 161 test geçti, lint temiz; `.desktop`, ikon, `cmake --install`). **Batch 11 onaylandı,
  main'e merge edildi**; planlanan son batch'ti, açık görev yok. Kullanıcının elle bakacakları: menüden açılış ve "Birlikte aç",
  gerçek dizide sonraki bölüme geçiş, pencereye video/altyazı sürüklemek.
- **T-044 done** (2026-12-17; 160 test, lint temiz; kütüphane dışı dosya açma, şema v6).
- **T-043 done** (2026-12-17; 158 test geçti, lint temiz; sonraki bölümü otomatik oynatma).
- **T-042 done** (2026-12-17; 156 test geçti, lint temiz; kaybolan dosyalar işaretlenir, Ayarlar > Kütüphane'den temizlenir).
  **Batch 10 onaylandı, main'e merge edildi**; kullanıcı Batch 11'i de istedi (`batch-11`).
- **T-041 done** (2026-12-17; 154 test geçti, lint temiz; üst çubukta kütüphane araması).
- **T-040 done** (2026-12-17; 152 test geçti, lint temiz; ana sayfada tür rafları ve tür ızgarası).
- **T-039 done** (2026-12-17; 150 test geçti, lint temiz; oynatıcıda internetten altyazı arama ve indirme). **Batch 9
  onaylandı, main'e merge edildi**; sıradaki: `batch-10` dalı (main'den), T-040. Kullanıcının elle bakacağı: gerçek hesapla altyazısız
  bir filmde Türkçe altyazı ara ve indir; kalan hak azalmalı, altyazı doğru görünmeli.
- **Öneri:** duvar saati eşikli testlerin sağlamlaştırılması ayrı bir iş olarak duruyor.
- **Kullanıcı kararları (2026-12-10) görev olarak açıldı:** T-049 ("Anahtarı kaldır" + `~/.config/makara` 0700, Batch 3
  sonu; done), T-050 (kalıcı olmayan konum uyarısı, Batch 8).
- **Diğer TODO:** ayrıştırıcı takip işi (T-015 review): kalite etiketiyle kesilen yılsız başlıklarda ("Ultra 4K (2019)" → "Ultra") klasör adındaki yıl korunmalı; Batch 3 raporunda kullanıcıya görev olarak öner. `docs/04-architecture.md` senkronu (batch sonunda; T-047: "Başlangıç sırası" adım 4 = hata penceresi, `--diag-run` istisnası, sürüm kontrolü WAL'dan önce; ADR-010 "`errorMessageId` henüz yok" notu artık `src/core/ErrorMessages`; T-015: `TmdbMatcher`, `ImageCache`, `MatchService` mevcut, `Matcher` singleton + `matchState`) (`src/net/`
  "planlanan" değil; callback'li `SecretStore` imzası, `TmdbSettings` singleton, `AppPage.header`, `MAKARA_TMDB_API_KEY`).
  Duvar saati eşikli testler (`tst_database_perf`, `tst_scan_service`, `tst_http_client::rateLimiterPacesRequests`) `-j8`
  altında dalgalanıyor; sağlamlaştırma için ayrı iş.
- **Elle doğrulama (kullanıcı, T-014): 2026-12-11'de yapıldı, geçti (keychain girdisi).** Eski not: seahorse'ta `makara` girdisi, `~/.config/makara/` altında düz metin anahtar yok;
  adımlar T-014 görev dosyasında "Developer notları > Elle doğrulama (kullanıcı)".
- **Batch 3 raporuna yazılacaklar (kullanıcıya):** T-049: elle doğrulama (gerçek anahtarlıkta "Anahtarı kaldır";
  kayıtlı anahtarı siler, sonra yeniden girilmeli); var olan `~/.config/makara` 0775 kaldı (kriter gereği), istenirse
  `chmod 700`; Secret Service olmayan sistemde kaldırma başarısız olur (iki depo da silinmeli). T-047: DB açılamazsa `makara <video>` oynatmaz, pencere gösterir (DB'siz oynatma istenirse T-023 sonrası görev); `--diag-run` pencere açmaz, çıkış 1; T-009'dan kalan veri güvenliği açığı kapatıldı (daha yeni şemalı DB başarısız açılışta WAL'a çevrilip değiştiriliyordu); isteğe bağlı takip: migration'ları tek transaction'da uygulamak. T-016: **karar sor**: klasör var ama gösterilecek öğe yokken kurulum ekranı geliyor (öneri: T-029'da "klasör tamam / Klasörleri yönet" + Eşleşmeyenler bağlantısı); tasarım sapmaları: ilerleme kartı yalnız boş kütüphanenin ilk taramasında, 1024 px'te durum hapının mini çubuğu düşüyor; bekleyen posterde tıklama sessiz (T-018 rozet); Toast API kimlik + argüman; elle doğrulama gerçek TMDB anahtarıyla (posterler, internetsiz açılış). T-015: TMDB'nin sunamadığı (404) ya da güvensiz yollu görseller kalıcı görselsiz kalır (yer tutucu; T-031 yenilemede tekrar denenir); "Ultra" yanlış eşleşme riski; eşleştirme logları `makara.scan` kategorisinde ("match:" öneki); `src/net/HttpClient.cpp`'de 2xx sonrası kopan gövde artık ağ hatası. T-011'de 2-tur sınırı bir tur aşıldı; T-012'de UTF-8 olmayan ya da
  U+FEFF ile başlayan adlı dosyalar kütüphaneye alınmıyor (yalnız log uyarısı; kök neden Qt 6.10.2 dizin listeleme hatası
  ve SQLite'ın UTF-16 bağlamada BOM silmesi); şema v2 (`parsed_season_assumed`, `is_extra`); `Qt6::Concurrent` bağımlılığı
  (qtbase, yeni paket yok); T-011'e not: "Extended" sürüm etiketi başlıkta kalıyor; T-013: yeni geliştirme bağımlılığı
  `qt6-websockets-dev` (Ubuntu `qt6-httpserver-dev` bunu bildirmiyor; kullanıcı kurdu, CLAUDE.md'ye eklendi), tasarımdan
  küçük sapmalar (ayrı `images()` yok, `ServerError`/`ParseError` adları), `04-architecture.md` `src/net/`'i hâlâ
  "planlanan" diyor (batch sonunda senkronize et).
- **Batch 3:** T-011–T-016 + T-047 (başlangıç hata penceresi) + T-048 (i18n_check ifade bazlı). Başında architect ile `docs/04-architecture.md`
  güncellemesi önerildi (Batch 2 raporu madde 6). Kullanıcının TMDB API anahtarı gerekecek (Ayarlar'dan girilir).
- **Akış (her görev):** `CLAUDE.md` "Çalışma düzeni": ajan yok, QA/review yok; uygula → test + lint → `done` → commit
  `T-NNN: <başlık>` → bu notu güncelle.
- **Görev dosyalarına aktarılmış notlar:** T-012, T-015, T-016, T-019, T-022, T-023, T-030, T-034, T-036 (dosya
  sonlarındaki "Önceki görevlerden aktarılan notlar").
- **Yeni ikon eklenirse:** yereldeki Lucide 1.8.0 paketinden üret
  (`~/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/lucide/dist/esm/icons/<ad>.js`);
  ezberden yazdırma.

## v1.0 sonrası hedefler

- **MpvQt 1.1.1 bellek sızıntısı (optimizasyon):** her async komut/özellik çağrısında birkaç on bayt (QVariant → `mpv_node` dönüşümü, `MpvController::commandAsync/setProperty/setPropertyAsync/init`). Pratik etkisi önemsiz; ASan'da `tools/lsan.supp` ile susturuluyor. v1.0 sonrası: upstream'e (invent.kde.org/libraries/mpvqt) bildirmek, düzeltilmiş sürüme geçmek ya da sızıntıyı kendi tarafımızda (örn. çağrı sayısını azaltarak) sınırlamak. Kaynak: T-004 QA bulgusu 2.

- **Göç dosyalarını tek transaction'da uygulama (güvence):** yarıda kalan göçe karşı. Kaynak: T-047 QA, Batch 3 G5 kararı (2026-12-13).

## Karar günlüğü

- 2026-12-05: Proje başlatıldı. Motivasyon: modern arayüz + kütüphane yönetimi + altyazı/izleme araçları. Platform: Linux öncelikli.
- 2026-12-05: Geliştirme ortamı tespit edildi: Ubuntu GNOME, Wayland; hibrit GPU (Intel UHD + NVIDIA RTX 2070 Super Mobile). Donanım hızlandırma testi bu kombinasyonda yapılmalı.
- 2026-12-05: Araştırma tamamlandı, öneri DEVAM (Qt6/QML + libmpv). G1 onayı bekleniyor.
- 2026-12-05: G1 Research onaylandı. Kullanıcı kararları:
  - Stack: Qt6/QML + C++ (libmpv).
  - Görsel yön: poster ağırlıklı, Netflix benzeri yayın platformu hissi (marka/logo/renk kopyalanmadan).
  - Altyazı: kullanıcının OpenSubtitles hesabı var → altyazı indirme kapsama alınabilir. Kimlik bilgileri uygulama ayarlarından girilir, repoya yazılmaz.
  - TMDB: kişisel kullanım, tek API anahtarı (kullanıcının kendi anahtarı; repoya yazılmaz, ayar/ortam değişkeniyle verilir).
  - Arşiv: harici hard disk (bağlı olmadığı zamanlar olacak).
  - Ortam: GNOME (Wayland), NVIDIA GPU.
  - Dağıtım: cevaplanmadı, sadece kendi makinesi varsayıldı.
- 2026-12-05: PRD tamamlandı: 32 story (25 Must, 5 Should, 2 Could), 8 flow. G2 onayı bekleniyor.
- 2026-12-05: G2 kararları (kullanıcı):
  - Harici disk UUID ile tanınsın → MVP'ye girer.
  - İndirilen altyazılar uygulama veri dizininde.
  - OpenSubtitles Should kalır. İzlendi eşiği %90 sabit. Otomatik sonraki bölüm (US-031) Could kalır.
  - Arayüz Türkçe + İngilizce; kullanıcı ayarlardan dil değiştirebilir.
  - Kapsam daraltma önerisi (US-013, US-030 erteleme; US-019/020 birleştirme) kabul edilmedi; kapsam olduğu gibi kalıyor.
- 2026-12-05: PRD v2 (kararlar işlendi: US-033 disk UUID, US-034 arayüz dili). G2 onaylandı (kullanıcı kararları onay kabul edildi). Design aşamasına geçildi.
- 2026-12-05: Tasarım tamamlandı ("Gece seansı" yönü, aksan #F4B860, 10 prototip ekranı, TR/EN). G3 onayı bekleniyor.
- 2026-12-05: G3 Design onaylandı (kullanıcı açık sorulara tek tek cevap vermedi; designer önerileri varsayılan kabul edildi, sonradan değiştirilebilir):
  - "Makara" çalışma adı ve kehribar halka wordmark; aksan #F4B860.
  - Raflar: düz tekerlek sayfayı, Shift+tekerlek / yatay touchpad rafı kaydırır; kenarda oklar.
  - Oynatıcıda Esc önce açık menü/paneli kapatır.
  - Dizi devam metni "Devam et · S2 B5" biçiminde.
  - Kısayol yardım katmanı eklenmedi (kapsam dışı).
- 2026-12-05: Mimari tamamlandı: Qt 6.10 QML + C++23, libmpv + MpvQt, SQLite, QtKeychain, CMake; 10 ADR, 11 batch, 45 görev. G4 onayı bekleniyor.
- 2026-12-05: G4 Architecture onaylandı. Kullanıcı geliştirme paketlerini kurdu (doğrulandı: CMake 4.2.3, Qt 6.10.2, mpv 2.5.0, MpvQt 1.1.1). Açık sorulara tek tek cevap verilmedi; architect önerileri varsayılan kabul edildi:
  - Varsayılan GPU yolu spike ölçümüne göre seçilecek (iki yol da desteklenir).
  - intel-media-va-driver kuruldu.
  - Batch 11 opsiyonel kalır; Batch 10 sonrasında ayrıca karar verilecek.
  - Lisans GPL-3.0-or-later.
- 2026-12-05: Build başladı, Batch 1 (batch-01 dalı).
- 2026-12-05: Batch 1 kullanıcı tarafından duraklatıldı. T-001, T-002, T-003 done ve commit edildi. T-004 developer tarafından uygulandı (27/27 test, developer çalıştırması) ancak QA yarıda durduruldu: kod batch-01 dalında commit edilmemiş olarak çalışma ağacında duruyor; QA'nın yarım test dosyası tests/integration/tst_mpv_engine_qa.cpp. T-005 başlamadı. Devam edildiğinde T-004 QA'dan başlanacak.
- 2026-12-05: Orkestratör, T-003 review'ına dayanarak Batch 2'ye T-046 (QML_FOREIGN kayıt deseni + i18n_check kapsamı) ekledi; T-006 buna bağlandı. Kullanıcı onayı bekliyor.
- 2026-12-07: Batch 1'e devam edildi. T-004 (1 düzeltme turu: seek-to-end yarışı, LSan suppression) ve T-005 (spike: varsayılan Intel + auto-safe/vaapi önerisi) tamamlandı. Batch raporu yazıldı, G5 onayı bekleniyor.
- 2026-12-08: Proje ~/Projects/makara'ya taşındı; git geçmişi (.git) eski scratch kopyasından geri kopyalandı (batch-01, d99dde7).
- 2026-12-08: G5 Batch 1 onaylandı. Kullanıcı elle doğrulamanın 5 adımını yaptı, hepsi geçti (4K akıcılık, NVIDIA yolu, dosya seçici, tam ekran, bozuk dosya). Varsayılan GPU yolu spike önerisi gibi kalır: Intel + auto-safe (vaapi). T-046 Batch 2'ye eklenmesi onaylandı.
- 2026-12-08: MpvQt sızıntısı şimdilik bırakıldı, upstream'e bildirilmeyecek; v1.0 sonrası optimizasyon hedefi olarak "v1.0 sonrası hedefler" bölümüne yazıldı.
- 2026-12-08: batch-01 main'e --no-ff merge edildi. Batch 2 başladı (batch-02 dalı); sıra: T-046 → T-006 → T-007 → T-008 → T-009 → T-010.
- 2026-12-08: Kullanım limiti T-008 düzeltme turunda doldu; 2026-12-09'da Devam notundan kayıpsız devam edildi.
- 2026-12-09: Batch 2 tamamlandı (6/6; T-008 ve T-009 birer düzeltme turu). Batch raporu yazıldı, G5 onayı bekleniyor.
- 2026-12-09: G5 Batch 2 onaylandı. Kullanıcı elle testlerin hepsini yaptı, hepsi geçti (dil, gerçek diskte klasör ekle/çıkar/tak, pencere boyutu, tam ekrandan çıkış ve ilk tuş, Tab/odak). Kararlar:
  - Başlangıç hata penceresi eklenecek → yeni görev T-047, Batch 3'e eklendi (T-009, T-010'a bağlı).
  - Geri tuşu davranışı (her sekme bölümünden Esc/geri doğrudan Ana sayfaya) şimdilik böyle kalır.
  - T-008'in tokens.css'e eklediği 52 bileşen değeri ve `--tooltip-delay: 600ms` şimdilik kalır; designer tokenlaştırması ertelendi.
  - i18n_check takip görevi: açıklama sonrası kullanıcı onayladı → T-048, Batch 3'ün başına.
- 2026-12-09: Batch 3 başladı (batch-03). T-048 eklendi. Başta architect `docs/04-architecture.md`'yi Batch 1–2 gerçekleriyle günceller.
- 2026-12-13: Batch 3 tamamlandı (9/9). Batch raporu yazıldı, G5 onayı bekleniyor.
- 2026-12-13: T-049 Codex ile ayrı dalda (`codex/t-049-remove-tmdb-key`) geliştirildi; orkestratör inceledi (APPROVE), batch-03'e fast-forward alındı. main'e merge Batch 3 G5 onayından sonra.
- 2026-12-09: T-011 için süreçteki 2 düzeltme turu sınırı bir tur aşıldı (review'ın küçük, net major bulgusu; blocked yapmak T-012/T-015/T-016'yı durdururdu). Orkestratör kararı, Batch 3 raporunda kullanıcıya bildirilecek.
- 2026-12-10: T-012 done (QA tur 1: UTF-8 olmayan ad, queued → developer turu; QA tur 2: U+FEFF ile başlayan ad → orkestratör turu: uyarıyla atlama, QA testleri bu karara uyarlandı). Review APPROVE (5 minor, T-015/T-016/T-034/T-042/T-017/T-022'ye aktarıldı).
- 2026-12-10: Kullanıcı `qt6-websockets-dev` kurdu; CLAUDE.md ve `04-architecture.md` kurulum listelerine eklendi.
- 2026-12-10: T-013 done (QA tur 1: `+` kodlaması, çapraz origin yönlendirmede token sızıntısı, Retry-After taşması → developer turu; QA tur 2 PASS). Review APPROVE (2 minor → T-015; notlar T-014/T-015/T-037'ye aktarıldı).
- 2026-12-10: T-014 düzeltme turu 1 uygulandı, yeniden review'dan önce kullanıcı limit nedeniyle oturumu durdurdu. Kullanıcı kararları: kayıtlı TMDB anahtarını silme özelliği eklenecek; config dizini 0700 (orkestratör önerisi kabul). İkisi TODO, ayrı görev.
- 2026-12-10: Açık sorular cevaplandı (kullanıcı):
  - Dağıtım: şimdilik yalnızca kullanıcının kendi sistemi (paketleme/başka dağıtım hedefi yok).
  - gvfs ağ paylaşımı ya da /tmp altındaki klasör eklenirken "kalıcı değil" uyarısı gösterilir, eklemeye izin verilir (Batch 8'de küçük görev; orkestratör görev dosyasını açacak).
  - Sekmeler arası geçiş: kullanıcı karara bıraktı; architect önerisi uygulanır (ızgara sekme değişiminde en baştan açılır, detaydan Geri konumu korur). Batch 4'te denenir, sonra değiştirilebilir.
- 2026-12-10: Paralel çalışma önerisi: T-014 (Claude) devam ederken T-022 (PlayerController, Batch 5, bağımlılıkları T-003/T-004 bitti) ve duvar saati eşikli testlerin sağlamlaştırılması harici araçla (Antigravity) ayrı dallarda yapılabilir; sonuçlar bu süreçteki QA + review'dan geçirilir.
- 2026-12-10: T-014 done (QA PASS + 2 kriter dışı hata → review CHANGES_REQUESTED → düzeltme turu 1 → yeniden review APPROVE; 2 nit T-037'ye aktarıldı). `FileSecretStore` artık QSettings yerine kendi INI okuyucu/yazıcısını kullanıyor (önbellek yok, kilit dosyası). Kullanıcı kararları T-049 ve T-050 olarak açıldı.
- 2026-12-10: T-015 done (QA PASS 89/89, ek QA testi `tst_match_service_qa`; review APPROVE, 3 minor + 3 nit; notlar T-016/T-017/T-030/T-031'e aktarıldı). Orkestratör dev testindeki yanıltıcı "placeholder" yorumlarını düzeltti.
- 2026-12-11: T-016 done (QA PASS 94/94, ek QA testleri `tst_library_home_qa`, `tst_HomeQa`; review CHANGES_REQUESTED: ilk tarama sonunda preparing → setup → home titremesi → düzeltme turu 1 → yeniden review APPROVE, testin düzeltmesiz kırıldığı doğrulandı). Notlar T-017/T-018/T-019/T-025/T-029'a aktarıldı.
- 2026-12-11: Kullanıcı elle doğruladı (gerçek profil, gerçek TMDB anahtarı): anahtar doğrulandı, seahorse'ta `makara` girdisi var; film ve dizi arşivi tarandı, posterler ve metadata geldi (T-014, T-015, T-016 elle doğrulamaları). İnternetsiz yeniden açılış ayrıca denenmedi.
- 2026-12-13: G5 Batch 3 onaylandı. Kararlar (kullanıcı):
  - Klasör var ama öğe yokken kurulum ekranı: T-029'a "Klasörler tamam · Klasörleri yönet" durumu + Eşleşmeyenler bağlantısı eklenir.
  - Ayrıştırıcı takip görevi T-051 (klasör adındaki yılı koru) Batch 4'ün başına eklenir.
  - DB açılamazsa da `makara <video>` oynatsın → yeni görev T-052 (T-023 sonrası).
  - Göçleri tek transaction'da uygulama → v1.0 sonrası hedef.
  - Architect açık soruları (orkestratör, architect önerisi varsayılan): T-051 yılsız + kalite etiketli adları kapsam dışı bırakır (T-030 elle düzeltme); T-052 profil hatasında oynatma bitse de çıkış 1; T-022'ye AppContext'siz `PlayerController` kurucusu notu eklendi.
  - `docs/04-architecture.md` v1.2 (Batch 3 senkronu), T-051 (Batch 4 başı), T-052 (Batch 5 sonu), T-029 kriteri eklendi.
  - Elle doğrulamalar (internetsiz açılış, Anahtarı kaldır, hata penceresi) kullanıcı tarafından ayrıca istenmedi; onaydan önce yapılmadı.
- 2026-12-14: Kullanıcı kararı: kredi sınırı nedeniyle alt ajanlar (developer/qa/reviewer) kullanılmayacak; görevler ana oturumda uygulanır, QA ve review kısa öz denetim olarak görev dosyasına yazılır. Ajan tanımları `~/.claude/agents/`, süreç `~/.claude/pipeline/`; daha büyük plana geçilirse yeniden kullanılabilir.
- 2026-12-11: T-047 done (QA PASS 97/97 + T-009'dan kalan veri güvenliği bulgusu; review CHANGES_REQUESTED: sürüm kontrolü WAL'dan önce + `err_db_migration` metni → düzeltme turu 1 → yeniden review APPROVE, testlerin düzeltmesiz kırıldığı doğrulandı). Not T-023'e aktarıldı.
- 2026-12-15: Kullanıcı kararı: hızlanmak için ayrı QA ve review işleri de kaldırıldı; yalnızca görevler sırayla geliştirilir (kendi testleriyle). Kural `CLAUDE.md` "Çalışma düzeni"nde.
- 2026-12-15: Batch 4 onaylandı ("Merge et, devam"), main'e merge edildi. Batch 5 başladı.

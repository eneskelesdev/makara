# Ürün Tanımı (PRD): Masaüstü Video Player (çalışma adı)

> Sürüm: v2 (2026-12-05, G2 revizyonu). Girdi: `docs/00-idea.md`, `docs/01-research.md`, G1 ve G2 kararları (`docs/STATE.md`).
> Kullanıcının kapılarda söyledikleri araştırma önerisinden önce gelir. Bu doküman teknik çözüm içermez.
>
> **v2 değişiklikleri (G2 kararları):** Harici disk dosya sistemi kimliğiyle (UUID) tanınır, yeni story US-033 (Must).
> Arayüz Türkçe ve İngilizce olur, yeni story US-034 (Must) ve NFR-13 eklendi. Altyazıların saklandığı yer ve %90 izlendi eşiği
> varsayım olmaktan çıkıp karar oldu. OpenSubtitles Should, US-031 Could olarak kaldı. Değişen story'ler: US-002, US-004,
> US-015, US-016, US-017, US-021, US-022, US-023, US-024, US-027, US-030. Değişen akışlar: F-01, F-02, F-07, F-08. NFR-06, NFR-08, NFR-09 ve NFR-13 güncellendi.
> Toplam 34 story: 27 Must, 5 Should, 2 Could.

## Ürün özeti ve başarı ölçütleri

**Özet:** Linux masaüstü için, harici diskteki film ve dizi arşivini bir yayın platformu gibi (poster rafları,
öne çıkan içerik, detay sayfaları) gösteren, sunucu gerektirmeyen bir video oynatıcı. Kalınan yeri hatırlar ve
izleme araçları sunar: hız kontrolü, A-B tekrar, ses ve altyazı izi seçimi, altyazı gecikme ayarı, harici altyazı
yükleme ve OpenSubtitles'tan altyazı indirme. Görsel dil Netflix benzeri bir yayın platformu hissi verir:
koyu zemin, poster ağırlıklı, yatay raflar. Herhangi bir markanın logosu, adı veya ayırt edici renk kimliği kopyalanmaz.

**Başarı ölçütleri (MVP, kişisel kullanım):**
| # | Ölçüt | Hedef |
|---|---|---|
| B1 | Kullanıcı film/dizi izlemek için VLC vb. yerine bu uygulamayı kullanıyor | MVP'den sonraki 4 haftada izlemelerin ≥%90'ı bu uygulamada |
| B2 | Arşivdeki video dosyalarının otomatik ve doğru eşleşme oranı (elle düzeltme gerekmeden) | ≥%90 |
| B3 | Kalınan yerden devam doğruluğu | Kaydedilen konum ile gerçek kalınan yer arasındaki fark ≤10 sn |
| B4 | Disk bağlı değilken uygulama açılıp kütüphanede gezinilebiliyor | Her seferinde; çökme yok |
| B5 | Oynatma kalitesi | Kullanıcının makinesinde 4K HEVC 10-bit örnek dosya, 60 sn oynatmada düşen kare oranı <%1 |

## Personalar

### P1: Arşivci izleyici (birincil, tek kullanıcı)
- Ubuntu GNOME (Wayland) kullanıyor; dizüstünde hibrit GPU (Intel + NVIDIA) var.
- Film ve dizi arşivi harici bir hard diskte duruyor. Disk her zaman takılı değil.
- Görselliğe önem veriyor; VLC gibi oynatıcıları eski buluyor. Jellyfin veya Plex gibi bir sunucu işletmek istemiyor.
- Dizileri bölüm bölüm, birkaç oturuma yayarak izliyor ve kaldığı yeri unutuyor.
- Altyazıyla izliyor. Altyazının kaydığı veya hiç olmadığı durumlarla sık karşılaşıyor. OpenSubtitles hesabı var.
- Zaman zaman sahneleri tekrar izliyor ya da hızı değiştiriyor (dil pratiği, hızlı geçme).
- Klavyeyi ve fareyi birlikte kullanıyor; tam ekranda klavye kısayollarını tercih ediyor.

> Ürün tek kullanıcılıdır. İkincil persona (Flathub'dan uygulamayı bulan Linux kullanıcıları) MVP'de hedeflenmez.

## Kapsam

### MVP (bu sürüm)
1. **Kurulum ve ayarlar:** TMDB API anahtarı (ayarlardan ya da ortam değişkeninden), kütüphane klasörlerinin eklenmesi ve kaldırılması.
2. **Kütüphane:** Klasör tarama, dosya adından film/dizi ayrıştırma, TMDB eşleştirmesi, poster ve arka plan görsellerinin yerelde önbelleklenmesi.
3. **Göz atma arayüzü:** Ana sayfa (öne çıkan içerik, "İzlemeye devam et" ve "Son eklenenler" rafları), Filmler ve Diziler ızgaraları, film detay sayfası, dizi detay sayfası (sezon/bölüm).
4. **Oynatma:** Oynat/duraklat, ileri/geri sarma, ses, tam ekran, otomatik gizlenen kontroller, klavye kısayolları, oynatma hatası mesajı.
5. **İzleme araçları:** Hız kontrolü, A-B tekrar, ses ve altyazı izi seçimi, altyazı gecikme ayarı, harici altyazı dosyası yükleme.
6. **İlerleme:** Kalınan yeri hatırlama, izlendi işareti, "İzlemeye devam et" mantığı (dizilerde sıradaki bölüm).
7. **Eşleşme düzeltme:** Eşleşmeyen dosyaların listesi ve hatalı eşleşmenin elle düzeltilmesi.
8. **Harici disk davranışı:** Disk bağlı değilken kütüphanenin görünmesi, oynatma denemesine verilen yanıt, diskin yeniden takıldığının algılanması, oynatma sırasında diskin çıkarılması. Disk, dosya sistemi kimliğiyle (UUID) tanınır; farklı bir yola bağlansa da klasör çevrimiçi sayılır ve kayıtlar korunur (US-033).
9. **TMDB atfı:** Hakkında ekranında TMDB'nin istediği atıf.
10. **Arayüz dili:** Türkçe ve İngilizce. Varsayılan dil sistem diline göre seçilir, kullanıcı ayarlardan değiştirebilir. TMDB metadata dili arayüz dilini izler (US-034, NFR-13).
11. **(Should) OpenSubtitles:** Hesap ayarı, altyazı arama ve indirme. Gerekçe aşağıda.
12. **(Should)** Tür rafları, kütüphanede arama, disk bağlıyken kaybolan dosyaların işaretlenmesi.

**OpenSubtitles neden Should (Must değil):** (G2'de kullanıcı tarafından onaylandı)
- G1'de kullanıcı bu özelliği MVP'de istedi ve hesabı var. Bu yüzden MVP kapsamında kalıyor, "Sonra"ya atılmıyor.
- Must olmamasının nedeni şu: ürünün çekirdeği (oynatma, kütüphane, kalınan yer, disk davranışı) bu özellik olmadan da kullanılabiliyor. Altyazının elle yüklenmesi (US-015) ve gecikme ayarı (US-014) asgari altyazı ihtiyacını karşılıyor.
- Özellik dış bir servise (kota, API anahtarı, hesap) bağlı. Bir aksilik olursa çekirdek sürümü bekletmemesi gerekiyor.
- Sıralama önerisi: Must story'ler bittikten hemen sonraki ilk iş. Varsayılan beklenti, MVP sürümünde yer alması.

### Sonra (MVP dışı)
- Sesle otomatik altyazı senkronu (ffsubsync vb.).
- Sonraki bölümün otomatik oynatılması ve "jenerik atla" (US-031 G2'de Could olarak onaylandı; MVP'ye yetişmezse buraya kayar).
- Kimliği değişmiş bir diskteki (ör. yeniden biçimlendirilmiş ya da başka diske kopyalanmış arşiv) klasörü, kayıtları koruyarak yeni konuma elle bağlama ("Klasörü yeniden bağla").
- Türkçe ve İngilizce dışındaki arayüz dilleri.
- İlerleme çubuğu üzerinde küçük resim önizleme.
- Aynı anda iki altyazı.
- MPRIS / GNOME medya tuşları ve bildirim alanı kontrolleri.
- Koleksiyonlar (film serileri), izleme listesi, oyuncu/ekip sayfaları, fragmanlar.
- Kütüphane dışı dosya açma (US-032 Could olarak duruyor; MVP'ye yetişmezse buraya kayar). Dosya yöneticisinden "Birlikte aç" entegrasyonu.
- Gelişmiş sıralama ve filtreleme (puan, süre, izlenmemiş).
- Flathub paketi, Windows ve macOS sürümleri.
- TheTVDB ve OMDb (IMDb/RT puanları).

### Kapsam dışı (yapılmayacak)
- Uygulama içi ağ paylaşımı istemcisi (SMB/NFS); sistemin mount ettiği yollar normal klasör gibi çalışır.
- Medya sunucusu, uzaktan erişim, cihazlar arası senkron, çoklu kullanıcı/profil.
- Streaming servisleri, torrent, eklenti sistemi.
- Jellyfin, Plex, Trakt entegrasyonu.
- Müzik, fotoğraf, TV (10-foot) modu, transcoding, DVD/Blu-ray menüleri.
- Arşiv dosyalarını yeniden adlandırma, taşıma veya silme (uygulama arşive dokunmaz; bkz. NFR-08).
- Herhangi bir yayın platformunun logosu, adı, ayırt edici renk kimliği veya ses/animasyon imzası.

## UI var mı?

**has_ui: yes.** Ürün bir masaüstü uygulaması ve kullanıcının birinci motivasyonu görsel olarak modern bir arayüz.
Designer aşaması çalışmalı ve en az şu ekranları/durumları tasarlamalı:
- Ana sayfa (öne çıkan alan + yatay poster rafları), boş kütüphane durumu, disk çevrimdışı durumu
- Filmler ızgarası, Diziler ızgarası
- Film detay sayfası, dizi detay sayfası (sezon seçici + bölüm listesi)
- Oynatıcı: overlay kontroller, hız/A-B/iz/altyazı gecikme panelleri, OSD bildirimleri, altyazı arama paneli
- Ayarlar (Genel > arayüz dili, TMDB, kütüphane klasörleri ve disk durumları, OpenSubtitles, altyazı dili tercihleri), Hakkında
- Tüm ekranlar iki dilde (Türkçe ve İngilizce) tasarlanmalı: İngilizce ve Türkçe metin uzunluk farkları (buton, rozet, raf başlığı) taşma yapmamalı
- Eşleşmeyenler listesi ve eşleşme düzeltme diyaloğu
- Hata ve uyarı diyalogları (disk bağlı değil, dosya oynatılamıyor, API anahtarı eksik/geçersiz)

## User flow'lar

### F-01: İlk açılış ve kurulum
```mermaid
flowchart TD
  A[Uygulama açılır] --> A1{Kayıtlı dil tercihi var mı?}
  A1 -- Evet --> A4[Kayıtlı dil kullanılır]
  A1 -- "Hayır / Sistem dili" --> A2{Sistem dili Türkçe veya İngilizce mi?}
  A2 -- Evet --> A3[Sistem dili kullanılır]
  A2 -- "Hayır / okunamadı" --> A5[İngilizce kullanılır]
  A3 --> B{TMDB anahtarı var mı? ayar veya ortam değişkeni}
  A4 --> B
  A5 --> B
  B -- Hayır --> C["Ana sayfada uyarı şeridi: 'TMDB anahtarı yok, posterler gelmeyecek' + Ayarlara git"]
  B -- Evet --> D{Kütüphane klasörü var mı?}
  C --> D
  D -- Hayır --> E["Boş durum: 'Kütüphane klasörü ekle' butonu"]
  E --> F[Klasör seçme diyaloğu]
  F -- İptal --> E
  F -- Klasör seçildi --> G{Klasör okunabilir mi?}
  G -- Hayır --> H[Hata: klasör okunamıyor] --> E
  G -- Zaten ekli / üst-alt klasör çakışması --> H2[Hata: klasör zaten kütüphanede] --> E
  G -- Evet --> I["Klasör disk kimliği (UUID) + disk içindeki göreli yolla kaydedilir, tarama başlar → F-02"]
  D -- Evet --> J[Ana sayfa önbellekten yüklenir → F-03]
  J --> K[Arka planda bağlı klasörler için artımlı tarama → F-02]
  S[Ayarlar > TMDB anahtarı gir] --> T{Anahtarı test et}
  T -- Geçersiz --> U[Hata: anahtar geçersiz, kaydedilmedi]
  T -- Ağ yok --> V[Uyarı: doğrulanamadı, yine de kaydedildi]
  T -- Geçerli --> W[Kaydedildi, eşleşmeyi bekleyen öğeler için eşleştirme başlar]
  L1[Ayarlar > Genel > Dil seçilir] --> L2[Arayüz metinleri yeniden başlatmadan yeni dile geçer]
  L2 --> L3{TMDB anahtarı ve ağ var mı?}
  L3 -- Evet --> L4[Eşleşmiş öğelerin metadata'sı arka planda yeni dilde yenilenir]
  L3 -- Hayır --> L5[Mevcut metadata gösterilmeye devam eder, yenileme sonraki açılışta denenir]
```

### F-02: Kütüphane tarama ve eşleştirme
```mermaid
flowchart TD
  A[Tarama tetiklenir: klasör eklendi / açılış / disk takıldı / elle Yeniden tara] --> B{"Klasörün diski (UUID) bağlı ve klasör o diskte mevcut mu? (bkz. F-07)"}
  B -- Hayır --> C[Klasör çevrimdışı işaretlenir, HİÇBİR kayıt silinmez → F-07]
  B -- Evet --> D[Video dosyaları listelenir]
  D --> E{Yeni dosya var mı?}
  E -- Hayır --> Z[Tarama biter, durum çubuğu güncellenir]
  E -- "Evet (yeni = disk içindeki göreli yolu kayıtlı olmayan)" --> F[Dosya adı / klasör yapısından tür, ad, yıl, sezon, bölüm ayrıştırılır]
  F --> G{Ayrıştırma başarılı mı?}
  G -- Hayır --> H[Öğe 'Eşleşmeyenler' listesine düşer → F-06]
  G -- Evet --> I{TMDB anahtarı var ve ağ var mı?}
  I -- Hayır --> J["Öğe dosya adıyla ve yer tutucu posterle eklenir; durum: eşleşmeyi bekliyor"]
  I -- Evet --> K["TMDB'de aranır; metadata arayüz dilinde istenir (US-034)"]
  K --> L{Sonuç?}
  L -- Tek güvenilir sonuç --> M[Metadata + poster + arka plan indirilip önbelleğe alınır] --> N[Öğe Son eklenenler rafında görünür]
  L -- Sonuç yok / belirsiz --> H
  L -- Ağ/API hatası --> J
  J --> O[Bir sonraki açılışta veya anahtar girildiğinde tekrar denenir]
  D --> P{Kayıtlı olup diskte olmayan dosya var mı?}
  P -- Evet --> Q[Öğe 'Bulunamadı' işaretlenir → US-030]
```

### F-03: Göz atma: ana sayfa → detay → oynatma
```mermaid
flowchart TD
  A[Ana sayfa] --> B{Kütüphanede öğe var mı?}
  B -- Hayır --> C[Boş durum: klasör ekle → F-01]
  B -- Evet --> D[Öne çıkan alan + raflar: İzlemeye devam et, Son eklenenler, türler]
  D --> E{Kullanıcı ne yapar?}
  E -- Öne çıkanda Oynat/Devam et --> P[Oynatıcı → F-04/F-05]
  E -- Rafta postere tıklar --> F{Film mi dizi mi?}
  E -- Üst menü: Filmler / Diziler --> G[Izgara sayfası] --> F
  E -- Arama --> S[Arama sonuçları] --> F
  F -- Film --> H[Film detay sayfası]
  F -- Dizi --> I[Dizi detay sayfası: sezon seçici + bölümler]
  H --> J{Dosya erişilebilir mi?}
  I --> K[Bölüm seçilir] --> J
  J -- Evet --> P
  J -- Disk bağlı değil --> X[F-07: disk bağlı değil diyaloğu]
  J -- Disk bağlı ama dosya yok --> Y[Hata: dosya bulunamadı, Yeniden tara önerisi]
  P --> R[Oynatma biter veya kullanıcı çıkar] --> Q[Geldiği sayfaya döner, ilerleme güncel]
```

### F-04: Oynatma ve izleme araçları
```mermaid
flowchart TD
  A[Oynatıcı açılır] --> B{Dosya açılabildi mi?}
  B -- Hayır: bozuk / desteklenmeyen --> C[Hata mesajı + Geri] --> Z[Detay sayfasına dönüş]
  B -- Evet --> D[Oynatma başlar, kontroller 3 sn hareketsizlikten sonra gizlenir]
  D --> E{Kullanıcı eylemi}
  E -- Hız --> F[Hız değişir, OSD'de gösterilir]
  E -- A-B --> G{Durum}
  G -- A yok --> G1[A noktası işaretlenir]
  G -- A var, B yok --> G2{B > A mı?}
  G2 -- Evet --> G3[Döngü başlar]
  G2 -- Hayır --> G4["OSD uyarısı: B, A'dan sonra olmalı. B atanmaz"]
  G -- Döngü aktif --> G5[Döngü temizlenir]
  E -- Ses/altyazı izi --> H[İz listesi, seçim uygulanır]
  E -- Altyazı gecikmesi --> I{Etkin altyazı var mı?}
  I -- Hayır --> I1[OSD: Altyazı yok]
  I -- Evet --> I2[Gecikme ±100 ms değişir, OSD'de gösterilir]
  E -- Harici altyazı yükle --> J[Dosya seçici] --> J1{Okunabilir altyazı mı?}
  J1 -- Hayır --> J2[Hata: altyazı yüklenemedi]
  J1 -- Evet --> J3[Altyazı eklenir ve etkinleşir]
  E -- Altyazı ara --> K[F-08]
  E -- Disk çıkarıldı / okuma hatası --> L["Konum kaydedilir, 'Disk bağlantısı kesildi' mesajı → F-07"]
  E -- Esc / Geri / Dosya sonu --> M[Konum ve tercihler kaydedilir → F-05] --> Z
```

### F-05: Kalınan yerden devam ve izlendi işareti
```mermaid
flowchart TD
  A[Kullanıcı bir öğeyi oynatmak ister] --> B{Kayıtlı konum var mı ve öğe izlendi değil mi?}
  B -- Hayır --> C[Baştan başlar]
  B -- Evet --> D["Detayda iki seçenek: 'Devam et (ss:dd:ss)' ve 'Baştan başla'"]
  D -- Devam et --> E[Kayıtlı konumdan başlar, kayıtlı ses/altyazı izi ve gecikme uygulanır]
  D -- Baştan başla --> C
  C --> F[Oynatma sırasında konum en geç 10 sn'de bir kaydedilir]
  E --> F
  F --> G{Çıkışta ilerleme}
  G -- "30 sn altı" --> H[Konum kaydedilmez, öğe başlanmamış sayılır]
  G -- "30 sn ile yüzde 90 arası" --> I[Konum kaydedilir, İzlemeye devam et rafına girer/üste çıkar]
  G -- "yüzde 90 ve üstü" --> J[İzlendi işaretlenir, konum sıfırlanır]
  J --> K{Dizi bölümü mü?}
  K -- Evet, sonraki bölüm var --> L[Sonraki bölüm İzlemeye devam et'te görünür]
  K -- Evet, son bölüm --> M[Dizi raftan çıkar]
  K -- Film --> M2[Film raftan çıkar]
```

### F-06: Eşleşmeyenler ve eşleşme düzeltme
```mermaid
flowchart TD
  A1[Kütüphane > Eşleşmeyenler] --> B[Dosya listesi]
  A2[Detay sayfası > Eşleşmeyi düzelt] --> C
  B --> C["Düzeltme diyaloğu: tür Film/Dizi, ad, yıl (ön dolu)"]
  C --> D[TMDB'de ara]
  D --> E{Sonuç}
  E -- Ağ/anahtar hatası --> F[Hata mesajı, diyalog açık kalır]
  E -- Sonuç yok --> G[Boş sonuç mesajı, arama terimini değiştir]
  E -- Sonuçlar listelenir: poster, ad, yıl --> H[Kullanıcı birini seçer]
  H --> I{Dizi mi?}
  I -- Film --> J[Öğe yeni kayda bağlanır, metadata/poster güncellenir]
  I -- Dizi --> K[Aynı dizi grubundaki tüm bölümler yeni diziye bağlanır]
  J --> L[Elle eşleşme kilitlenir, yeniden taramada değişmez]
  K --> L
  C -- İptal --> M[Değişiklik yok]
```

### F-07: Harici disk bağlı değil / yeniden takılma
```mermaid
flowchart TD
  A[Uygulama açılır, disk takılır veya çıkarılır] --> B{"Klasörün kayıtlı disk kimliği (UUID) bağlı dosya sistemleri arasında var mı?"}
  B -- "Kimlik yok (ör. ağ paylaşımı) → yolla tanınır" --> B2{Kayıtlı yol erişilebilir mi?}
  B2 -- Evet --> C
  B2 -- Hayır --> D
  B -- "Hayır (başka bir disk eski yola bağlı olsa bile)" --> D[Klasör çevrimdışı, kayıtlar ve önbellekli posterler korunur]
  B -- "Aynı kimlikli birden fazla dosya sistemi" --> B3["Klasör çevrimdışı + uyarı: 'Disk kimliği birden fazla diskte bulundu'"] --> D
  B -- Evet --> B4{Disk bağlama yolu kayıtlı yoldan farklı mı?}
  B4 -- Evet --> B5[Klasörün güncel yolu yeni bağlama noktasına göre güncellenir, kayıtlar korunur] --> B6
  B4 -- Hayır --> B6{Klasör disk içindeki göreli yolda mevcut mu?}
  B6 -- Hayır --> B7["Klasör durumu: 'Klasör diskte bulunamadı'; çevrimdışı gibi davranır, hiçbir kayıt silinmez"] --> E
  B6 -- Evet --> C[Normal mod]
  D --> E["Ana sayfada bilgi şeridi: 'DİSK ADI bağlı değil'. O klasörün öğeleri soluk + çevrimdışı rozeti"]
  E --> F{Kullanıcı çevrimdışı öğeyi oynatmak ister}
  F --> G["Diyalog: 'Bu içerik DİSK ADI üzerinde. Diski takın.' + Tekrar dene + İptal"]
  G -- İptal --> E
  G -- Tekrar dene, hâlâ yok --> G
  G -- "Diyalog açıkken disk takılır (aynı veya farklı yola)" --> H[Diyalog kapanır, oynatma otomatik başlar]
  E --> I{"Disk takılır (aynı veya farklı yola)"}
  I --> J["En geç 5 sn içinde kimliğiyle algılanır, şerit kalkar, öğeler normal görünür"]
  J --> K[Artımlı tarama otomatik başlar → F-02]
  P[Oynatma sırasında disk çıkarılır] --> Q[Son bilinen konum kaydedilir] --> R[Mesaj: Disk bağlantısı kesildi] --> S[Detay sayfasına dönüş, öğe çevrimdışı]
```

### F-08: OpenSubtitles'tan altyazı arama ve indirme (Should)
```mermaid
flowchart TD
  A[Oynatıcı > Altyazı paneli > İnternette ara] --> B{OpenSubtitles bilgileri ayarlı mı?}
  B -- Hayır --> C[Mesaj: hesap bilgisi yok + Ayarlara git]
  B -- Evet --> D[Tercih edilen dillerde arama: dosya özeti + TMDB kimliği / ad, sezon, bölüm]
  D --> E{Sonuç}
  E -- Ağ hatası / zaman aşımı --> F[Hata + Tekrar dene]
  E -- Kimlik doğrulama hatası --> G[Hata: kullanıcı adı/şifre/API anahtarı geçersiz + Ayarlara git]
  E -- Sonuç yok --> H[Boş durum: sonuç yok, dil filtresini değiştir veya elle dosya yükle]
  E -- Sonuçlar --> I["Liste: dil, sürüm adı, indirme sayısı, 'dosyayla birebir' rozeti"]
  I --> J[Kullanıcı seçer → indir]
  J --> K{İndirme}
  K -- Günlük kota doldu --> L[Hata: kota doldu, sıfırlanma zamanı gösterilir]
  K -- Başarılı --> M[Altyazı yüklenir ve etkinleşir, kalan kota gösterilir]
  M --> N["Altyazı uygulama veri dizininde saklanır, dosyayla (disk kimliği + göreli yol) ilişkilendirilir, sonraki oynatmada hazır"]
```

## User story'ler

> Kabul kriterlerindeki süre ölçümleri, aksi belirtilmedikçe geliştirici makinesinde (P1'in dizüstü bilgisayarı)
> ve sıcak önbellekle yapılır. "Test kütüphanesi" ifadesi, QA'nın hazırlayacağı ve aşağıdaki ayrıştırma örneklerini
> içeren klasördür (gerçek video yerine kısa örnek videolar kullanılabilir).
>
> Kabul kriterlerinde tırnak içindeki arayüz metinleri ("Devam et", "Hız: 1,3x" vb.) **Türkçe arayüz** için geçerlidir.
> İngilizce arayüzde aynı kriter, çeviri dosyasındaki İngilizce karşılıkla ve İngilizce sayı biçimiyle ("Speed: 1.3x") sağlanır (US-034).
>
> **Disk kimliği terimleri:** "Disk kimliği", dosya sisteminin benzersiz kimliğidir (UUID). "Göreli yol", bir klasörün veya
> dosyanın, bağlı olduğu dosya sisteminin kökünden itibaren yoludur. Kütüphane klasörleri ve tüm dosya kayıtları
> (ilerleme, izlendi, iz tercihleri, elle eşleşme, altyazılar) bu ikiliyle tanınır; diskin bağlandığı yol değişse de kayıtlar geçerli kalır (US-033).

---

### US-001: TMDB API anahtarını tanımlama
- **Öncelik:** Must
- **Flow:** F-01
- **Story:** Arşivci izleyici olarak kendi TMDB API anahtarımı ayarlardan ya da bir ortam değişkeninden vermek istiyorum, böylece kütüphanem poster ve bilgilerle dolsun.
- **Kabul kriterleri:**
  - [ ] Given anahtar tanımlı değil, when uygulama açılır, then ana sayfada "TMDB anahtarı yok" uyarı şeridi ve "Ayarlara git" butonu görünür; uygulama çalışmaya devam eder.
  - [ ] Given Ayarlar > TMDB ekranı, when kullanıcı geçerli bir anahtar girip "Kaydet ve test et"e basar, then ≤10 sn içinde "Doğrulandı" mesajı görünür ve anahtar kalıcı olarak saklanır (uygulama yeniden başlatıldığında hâlâ tanımlıdır).
  - [ ] Given geçersiz anahtar, when "Kaydet ve test et"e basılır, then "Anahtar geçersiz" hatası görünür ve anahtar kaydedilmez.
  - [ ] Given ağ bağlantısı yok, when "Kaydet ve test et"e basılır, then anahtar kaydedilir ve "Doğrulanamadı, ağ yok" uyarısı gösterilir.
  - [ ] Given ayarlarda anahtar yok ama belgelenmiş ortam değişkeni (ad architect tarafından belirlenir) dolu, when uygulama açılır, then o anahtar kullanılır ve Ayarlar ekranında "Ortam değişkeninden okunuyor" ibaresi görünür.
  - [ ] Given hem ayar hem ortam değişkeni dolu, when uygulama açılır, then ayarlardaki anahtar kullanılır.
  - [ ] Given herhangi bir durum, when uygulama log yazar, then anahtarın tamamı loglarda görünmez (en fazla son 4 karakteri).
  - [ ] Given anahtar yeni girildi ve "eşleşmeyi bekliyor" durumunda öğeler var, when anahtar doğrulanır, then bu öğeler için eşleştirme otomatik başlar.

### US-002: Kütüphane klasörü ekleme ve kaldırma
- **Öncelik:** Must
- **Flow:** F-01
- **Story:** Arşivci izleyici olarak harici diskimdeki film ve dizi klasörlerini kütüphaneye eklemek ve gerekirse kaldırmak istiyorum, böylece uygulama arşivimi tanısın.
- **Kabul kriterleri:**
  - [ ] Given kütüphanede klasör yok, when ana sayfa açılır, then boş durum ekranı ve "Kütüphane klasörü ekle" butonu görünür.
  - [ ] Given klasör seçme diyaloğu, when kullanıcı okunabilir bir klasör seçer, then klasör Ayarlar > Kütüphane listesine eklenir ve ≤1 sn içinde tarama başlar (durum göstergesi görünür).
  - [ ] Given birden fazla klasör, when eklenir, then hepsi listede görünür ve hepsi taranır (en az 5 klasör desteklenir).
  - [ ] Given seçilen klasör, when eklenir, then klasör disk kimliği ve göreli yolla kaydedilir; Ayarlar > Kütüphane listesinde her klasör için disk adı (disk etiketi; etiket yoksa bağlama noktası adı), güncel tam yol ve durum ("Bağlı" / "Bağlı değil" / "Klasör diskte bulunamadı") görünür.
  - [ ] Given zaten ekli bir klasör ya da ekli bir klasörün alt/üst klasörü, when tekrar eklenmek istenir, then "Bu klasör zaten kütüphanede" hatası gösterilir ve liste değişmez. Bu kontrol disk kimliği + göreli yola göre yapılır: aynı disk farklı bir yola bağlıyken aynı klasör seçilse de hata verilir.
  - [ ] Given okunamayan (izinsiz) klasör, when seçilir, then "Klasör okunamıyor" hatası gösterilir ve eklenmez.
  - [ ] Given ekli klasör, when kullanıcı "Kaldır"ı seçip onaylar, then o klasöre ait tüm öğeler ve ilerleme kayıtları kütüphaneden kaldırılır; diskteki dosyalara dokunulmaz.
  - [ ] Given kaldırma onay diyaloğu, when "İptal" seçilir, then hiçbir şey değişmez.
  - [ ] Given ekli klasör çevrimdışı (disk takılı değil), when Ayarlar > Kütüphane açılır, then klasör "Bağlı değil" durumuyla listelenir ve yine de kaldırılabilir.

### US-003: Klasör tarama ve dosya adından film/dizi ayrıştırma
- **Öncelik:** Must
- **Flow:** F-02
- **Story:** Arşivci izleyici olarak dosyalarımın adlarından film mi dizi mi olduklarının, adlarının, yıllarının ve sezon/bölüm bilgilerinin otomatik çıkarılmasını istiyorum, böylece elle düzenleme yapmam gerekmesin.
- **Kabul kriterleri:**
  - [ ] Given taranan klasör, when tarama çalışır, then şu uzantılar video olarak alınır (büyük/küçük harf duyarsız): `mkv, mp4, m4v, avi, mov, webm, ts, m2ts, wmv`; diğer dosyalar yok sayılır.
  - [ ] Given alt klasörler, when tarama çalışır, then tüm alt klasörler özyinelemeli taranır; gizli klasörler (`.` ile başlayan) atlanır.
  - [ ] Given adında `sample` geçen ve 150 MB'tan küçük dosya, when taranır, then kütüphaneye eklenmez.
  - [ ] Given aşağıdaki ayrıştırma tablosu, when her örnek ayrıştırılır, then beklenen tür, ad, yıl, sezon ve bölüm değerleri üretilir:

    | Yol / dosya adı | Tür | Ad | Yıl | S | B |
    |---|---|---|---|---|---|
    | `Filmler/Inception (2010)/Inception (2010).mkv` | Film | Inception | 2010 | - | - |
    | `The.Matrix.1999.1080p.BluRay.x264.mkv` | Film | The Matrix | 1999 | - | - |
    | `Blade Runner 2049 (2017) [2160p].mkv` | Film | Blade Runner 2049 | 2017 | - | - |
    | `2001.A.Space.Odyssey.1968.mkv` | Film | 2001 A Space Odyssey | 1968 | - | - |
    | `Breaking.Bad.S01E02.720p.mkv` | Dizi | Breaking Bad | - | 1 | 2 |
    | `Dark/Season 2/Dark - S02E05 - Lost and Found.mkv` | Dizi | Dark | - | 2 | 5 |
    | `the.office.us.2x03.mp4` | Dizi | The Office US | - | 2 | 3 |
    | `Severance (2022)/S01/Severance.S01E01.mkv` | Dizi | Severance | 2022 | 1 | 1 |
    | `Dizi Adı/Sezon 1/Bölüm 04.mkv` | Dizi | Dizi Adı | - | 1 | 4 |
    | `rastgele_video_final2.mp4` | Belirsiz → Eşleşmeyenler | - | - | - | - |
  - [ ] Given yalnızca yeni dosyaların eklendiği ikinci tarama, when çalışır, then önceden eklenmiş öğelerin ilerleme kayıtları ve elle eşleşmeleri değişmez ve TMDB'ye bu öğeler için tekrar istek atılmaz.
  - [ ] Given 1.000 video dosyalık bir klasör (ağ istekleri hariç), when tarama ve ayrıştırma çalışır, then ≤30 sn'de biter ve tarama sırasında arayüz donmaz (kaydırma ve tıklamalar çalışır).
  - [ ] Given tarama sürüyor, when kullanıcı bakar, then ilerleme göstergesi "N / M dosya" biçiminde görünür.
  - [ ] Given Ayarlar > Kütüphane, when "Yeniden tara"ya basılır, then tüm bağlı klasörler artımlı olarak taranır.

### US-004: TMDB eşleştirme ve görsellerin önbelleklenmesi
- **Öncelik:** Must
- **Flow:** F-02
- **Story:** Arşivci izleyici olarak ayrıştırılmış öğelerin TMDB'den poster, arka plan görseli, özet, tür, yıl ve süre bilgileriyle eşleşmesini istiyorum, böylece arşivim bir yayın platformu gibi görünsün.
- **Kabul kriterleri:**
  - [ ] Given ayrıştırılmış film ve geçerli anahtar, when eşleştirme çalışır, then öğeye başlık, yıl, özet, türler, süre, puan, poster ve arka plan görseli kaydedilir.
  - [ ] Given ayrıştırılmış dizi bölümü, when eşleştirme çalışır, then dizi düzeyinde (başlık, özet, poster, arka plan, türler) ve bölüm düzeyinde (bölüm adı, özet, küçük resim varsa) bilgi kaydedilir; aynı dizinin bölümleri tek dizi altında toplanır.
  - [ ] Given ayrıştırma tablosundaki film/dizi örnekleri (US-003, belirsiz olan hariç), when eşleştirilir, then her biri doğru TMDB kaydına bağlanır.
  - [ ] Given yıl bilgisi olan film, when TMDB'de birden fazla aynı adlı sonuç varsa, then yılı eşleşen sonuç seçilir; yılı eşleşen birden fazlaysa diğerlerinden açık ara daha bilinen (oy, yeni filmde popülerlik) seçilir, açık ara bilinen yoksa öğe "Eşleşmeyenler"e düşer; yıl yoksa ve birden fazla güçlü aday varsa (dizide: kütüphanede zaten olan aynı adlı tek dizi değilse) öğe "Eşleşmeyenler"e düşer (yanlış eşleştirmek yerine sormak tercih edilir).
  - [ ] Given eşleştirme tamamlandı, when ağ bağlantısı kesilip uygulama yeniden açılır, then tüm posterler, arka planlar ve metinler önbellekten gösterilir (ağ isteği yapılmaz).
  - [ ] Given arayüz dili Türkçe, when metadata çekilir, then başlık, özet, tür adları ve bölüm adları Türkçe istenir; Türkçe karşılığı boş olan her alan için İngilizce değer, o da yoksa orijinal başlık gösterilir. Given arayüz dili İngilizce, then aynı alanlar İngilizce istenir; İngilizce yoksa orijinal başlık gösterilir. (Metadata dilinin arayüz dilini izlemesi ve dil değişince yenilenmesi: US-034.)
  - [ ] Given poster seçimi, when görsel indirilir, then önce arayüz dilindeki poster, yoksa dilsiz (metinsiz) poster, o da yoksa İngilizce poster, o da yoksa TMDB'nin varsayılan posteri kullanılır.
  - [ ] Given ağ hatası veya anahtar yok, when eşleştirme denenir, then öğe dosya adından türetilen başlık ve yer tutucu posterle kütüphanede görünür, durumu "eşleşmeyi bekliyor" olur ve bir sonraki açılışta tekrar denenir.
  - [ ] Given TMDB'nin istek sınırı aşıldı yanıtı, when alınır, then istekler beklenip yeniden denenir; hiçbir öğe bu yüzden "Eşleşmeyenler"e düşmez.

### US-005: Ana sayfa: öne çıkan içerik ve raflar
- **Öncelik:** Must
- **Flow:** F-03
- **Story:** Arşivci izleyici olarak açılışta öne çıkan bir içerik ve yatay poster rafları görmek istiyorum, böylece ne izleyeceğimi hızlıca seçeyim.
- **Kabul kriterleri:**
  - [ ] Given kütüphanede en az bir öğe var, when ana sayfa açılır, then üstte geniş bir öne çıkan alan (arka plan görseli, başlık, yıl, kısa özet, "Oynat"/"Devam et" ve "Detaylar" butonları) görünür.
  - [ ] Given öne çıkan alan, when içerik seçilir, then seçim kuralı şudur: "İzlemeye devam et"teki en son izlenen öğe; o raf boşsa "Son eklenenler"in ilk öğesi. (Belirlenimci; rastgele değil.)
  - [ ] Given ana sayfa, when yüklenir, then sırasıyla "İzlemeye devam et" (boşsa gizli) ve "Son eklenenler" rafları görünür.
  - [ ] Given "Son eklenenler" rafı, when gösterilir, then kütüphaneye eklenme tarihine göre en yeni 20 öğe (film veya dizi; dizi en son eklenen bölümüne göre) listelenir.
  - [ ] Given bir raf, when ekrana sığmayan öğe varsa, then raf yatay olarak fare tekerleği/kaydırma ve raf kenarındaki ok butonlarıyla kaydırılabilir.
  - [ ] Given poster, when fareyle üzerine gelinir, then görsel bir vurgu (ölçek/çerçeve) ve başlık görünür; tıklanınca detay sayfası açılır.
  - [ ] Given 2.000 öğelik kütüphane ve sıcak önbellek, when uygulama açılır, then ana sayfa ≤2 sn içinde etkileşime hazır olur.
  - [ ] Given 2.000 öğelik kütüphane, when raflar ve sayfa kaydırılır, then kaydırma akıcıdır (geliştirici makinesinde ≥50 FPS, gözle takılma yok).
  - [ ] Given kütüphanede hiç öğe yok, when ana sayfa açılır, then boş durum ekranı (açıklama + "Kütüphane klasörü ekle") görünür.
  - [ ] Given poster görseli henüz yok, when öğe gösterilir, then başlık yazılı bir yer tutucu poster gösterilir.
  - [ ] Given klavye kullanımı, when Tab/ok tuşlarıyla gezinilir, then odak raflar ve posterler arasında görünür bir odak göstergesiyle dolaşır ve Enter detay sayfasını açar.

### US-006: Filmler ve Diziler ızgara sayfaları
- **Öncelik:** Must
- **Flow:** F-03
- **Story:** Arşivci izleyici olarak tüm filmlerimi ve tüm dizilerimi ayrı sayfalarda poster ızgarası olarak görmek istiyorum, böylece raflarda görünmeyen içeriklere de ulaşabileyim.
- **Kabul kriterleri:**
  - [ ] Given üst gezinme, when "Filmler" seçilir, then tüm filmler poster ızgarasında listelenir; "Diziler" seçilince her dizi tek poster olarak listelenir (bölümler ayrı ayrı listelenmez).
  - [ ] Given ızgara, when açılır, then varsayılan sıralama başlığa göre alfabetiktir; kullanıcı "Son eklenen" ve "Yıl" sıralamalarına geçebilir.
  - [ ] Given izlenmiş film, when ızgarada gösterilir, then posterde "izlendi" işareti görünür; kısmen izlenmişse posterin altında ilerleme çubuğu görünür.
  - [ ] Given pencere boyutu değişir, when ızgara yeniden çizilir, then sütun sayısı pencere genişliğine göre uyarlanır ve poster en-boy oranı (2:3) bozulmaz.
  - [ ] Given 2.000 öğelik kütüphane, when ızgara açılır, then ≤1 sn içinde görüntülenir.
  - [ ] Given film veya dizi yok, when ilgili sayfa açılır, then "Henüz film yok" / "Henüz dizi yok" boş durumu görünür.

### US-007: Film detay sayfası
- **Öncelik:** Must
- **Flow:** F-03, F-05
- **Story:** Arşivci izleyici olarak bir filme tıkladığımda bilgilerini ve oynatma seçeneklerini gösteren bir detay sayfası görmek istiyorum, böylece izlemeye karar verip tek tıkla başlatabileyim.
- **Kabul kriterleri:**
  - [ ] Given film, when detay sayfası açılır, then arka plan görseli, poster, başlık, yıl, süre, türler, puan, özet ve dosya bilgisi (dosya adı, çözünürlük varsa) görünür.
  - [ ] Given başlanmamış veya izlenmiş film, when sayfa açılır, then birincil buton "Oynat" olur.
  - [ ] Given kayıtlı konumu olan film, when sayfa açılır, then "Devam et (ss:dd:ss)" birincil buton, "Baştan başla" ikincil buton olur.
  - [ ] Given sayfa, when "İzlendi olarak işaretle"/"İzlenmedi olarak işaretle" seçilir, then durum anında değişir (US-017).
  - [ ] Given sayfa, when "Eşleşmeyi düzelt" seçilir, then düzeltme diyaloğu açılır (US-020).
  - [ ] Given sayfa, when Esc veya "Geri" kullanılır, then önceki sayfaya kaydırma konumu korunarak dönülür.
  - [ ] Given film çevrimdışı diskte, when sayfa açılır, then bilgiler görünür ve "Disk bağlı değil" rozeti gösterilir (US-021).

### US-008: Dizi detay sayfası (sezon ve bölümler)
- **Öncelik:** Must
- **Flow:** F-03, F-05
- **Story:** Arşivci izleyici olarak bir dizinin sezonlarını ve bölümlerini, hangilerini izlediğimi gösterecek şekilde görmek istiyorum, böylece doğru bölümü kolayca seçebileyim.
- **Kabul kriterleri:**
  - [ ] Given dizi, when detay sayfası açılır, then arka plan görseli, başlık, yıl aralığı, türler, özet, sezon seçici ve seçili sezonun bölüm listesi görünür.
  - [ ] Given bölüm listesi, when gösterilir, then her bölüm için numara, ad, süre, küçük resim (yoksa yer tutucu), kısa özet, izlendi işareti ve kısmen izlenmişse ilerleme çubuğu bulunur.
  - [ ] Given sayfa açılır, when varsayılan sezon seçilir, then bu sezon "sıradaki bölüm"ün (US-018) sezonudur; yoksa diskteki ilk sezon.
  - [ ] Given birincil buton, when gösterilir, then "S1 B3'ü oynat" / "S1 B3'e devam et" gibi sıradaki bölümü hedefler.
  - [ ] Given yalnızca diskte bulunan bölümler, when listelenir, then diskte olmayan bölümler listede gösterilmez (MVP).
  - [ ] Given bölüme tıklanır, when dosya erişilebilir, then o bölüm oynatılır (kayıtlı konumu varsa US-016'ya göre devam/baştan seçimi sunulur).
  - [ ] Given bölüm satırı, when bağlam menüsü açılır, then "İzlendi/İzlenmedi olarak işaretle" seçenekleri bulunur; sezon düzeyinde "Sezonu izlendi işaretle" seçeneği vardır.
  - [ ] Given "Sezon 0" / özel bölümler, when varsa, then "Özel bölümler" adıyla en sonda listelenir.

### US-009: Temel oynatma ve overlay kontroller
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak videoyu şık, otomatik gizlenen kontrollerle ve klavye kısayollarıyla oynatmak istiyorum, böylece izlerken arayüz dikkatimi dağıtmasın.
- **Kabul kriterleri:**
  - [ ] Given yerel diskte bir dosya, when "Oynat"a basılır, then ilk kare ≤1,5 sn içinde görüntülenir (harici HDD uykudaysa uyanma süresi hariç).
  - [ ] Given oynatıcı, when gösterilir, then overlay'de başlık (dizide "Dizi – S01E02 – Bölüm adı"), oynat/duraklat, geçen/toplam süre, ilerleme çubuğu, ses, hız, altyazı/ses izi, tam ekran ve geri butonu bulunur.
  - [ ] Given oynatma sürüyor, when fare 3 sn hareket etmez ve overlay üzerinde değilse, then overlay ve imleç gizlenir; fare hareket edince ≤200 ms içinde geri gelir.
  - [ ] Given oynatma duraklatılmış, when 3 sn geçer, then overlay gizlenmez.
  - [ ] Given ilerleme çubuğu, when tıklanır veya sürüklenir, then o konuma atlanır; üzerine gelindiğinde imleç konumunun zamanı gösterilir.
  - [ ] Given aşağıdaki kısayollar, when basılır, then belirtilen eylem gerçekleşir ve gerekiyorsa OSD'de ≤1,5 sn görünen kısa bir bildirim çıkar:

    | Tuş | Eylem |
    |---|---|
    | Space | Oynat / duraklat |
    | ← / → | 5 sn geri / ileri |
    | Shift + ← / → | 30 sn geri / ileri |
    | ↑ / ↓ | Ses +%5 / -%5 (0–100 arası; >100 MVP'de yok) |
    | M | Sessiz aç/kapa |
    | F veya çift tık | Tam ekran aç/kapa |
    | Esc | Tam ekrandan çık; tam ekranda değilse oynatıcıdan çık |
    | [ / ] | Hız -0,1 / +0,1 (US-011) |
    | Backspace | Hızı 1,0'a sıfırla |
    | L | A-B tekrar: A koy → B koy → temizle (US-012) |
    | A | Ses izleri arasında geçiş (US-013) |
    | S | Altyazı izleri arasında geçiş (kapalı dahil) (US-013) |
    | Z / X | Altyazı gecikmesi -100 ms / +100 ms (US-014) |
    | Shift + Z | Altyazı gecikmesini sıfırla |

    (Designer kısayolları değiştirirse bu tablo G3'te güncellenir; QA güncel tabloyu kullanır.)
  - [ ] Given oynatma sürüyor, when ses düzeyi değiştirilir, then düzey sonraki oynatmalarda da korunur (uygulama geneli).
  - [ ] Given oynatma sürüyor (duraklatılmamış), when 10 dk girdi olmaz, then ekran kararmaz ve sistem uykuya geçmez; duraklatınca bu engel kalkar.
  - [ ] Given NVIDIA GPU'lu geliştirici makinesi, when 4K HEVC 10-bit örnek 60 sn oynatılır, then düşen kare oranı <%1'dir (donanım hızlandırma çalışmazsa yazılımla oynatmaya düşer ve oynatma yine başlar).
  - [ ] Given dosya sonuna gelinir, when oynatma biter, then oynatıcı kapanır ve geldiği sayfaya dönülür (otomatik sonraki bölüm US-031).

### US-010: Oynatılamayan dosya hatası
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak bozuk ya da desteklenmeyen bir dosyayı açmaya çalıştığımda anlaşılır bir mesaj görmek istiyorum, böylece uygulama donmasın ve ne olduğunu bileyim.
- **Kabul kriterleri:**
  - [ ] Given bozuk/kesik bir video dosyası, when oynatılmak istenir, then ≤5 sn içinde "Bu dosya oynatılamıyor" mesajı, dosya yolu ve "Geri" butonu gösterilir; uygulama çökmez.
  - [ ] Given hata mesajı, when "Geri"ye basılır, then detay sayfasına dönülür ve öğenin ilerleme kaydı değişmez.
  - [ ] Given video dosyası 0 bayt veya video olmayan bir içerik, when oynatılmak istenir, then aynı hata davranışı gösterilir.

### US-011: Hız kontrolü
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak oynatma hızını ince adımlarla ya da hazır değerlerle değiştirmek istiyorum, böylece yavaş sahneleri hızlı geçebileyim ya da diyalogları yavaş dinleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given oynatıcı, when hız menüsü açılır, then 0,5 / 0,75 / 1,0 / 1,25 / 1,5 / 2,0 hazır değerleri ve geçerli hız görünür; seçim anında uygulanır.
  - [ ] Given `]` / `[` tuşları, when basılır, then hız 0,1 artar/azalır; alt sınır 0,25, üst sınır 4,0'tır; sınırda basılırsa değer değişmez ve OSD sınır değeri gösterir.
  - [ ] Given hız değişti, when OSD gösterilir, then "Hız: 1,3x" biçiminde yazar.
  - [ ] Given hız ≠ 1,0, when oynatma sürer, then overlay'de hız göstergesi sürekli görünür (1,0'da gizli).
  - [ ] Given hız 0,5–2,0 aralığında, when oynatılır, then ses perdesi korunur (ses incelip kalınlaşmaz; kullanıcı doğrulamasıyla) ve ses/görüntü senkronu bozulmaz.
  - [ ] Given oynatıcı kapatılır, when başka bir dosya açılır, then hız 1,0'dan başlar (hız dosyaya veya oturuma kaydedilmez).

### US-012: A-B tekrar
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak bir sahnenin iki noktası arasını döngüye almak istiyorum, böylece bir diyaloğu ya da sahneyi tekrar tekrar izleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given döngü yok, when `L`'ye basılır veya A-B butonuna tıklanır, then mevcut konum A olarak işaretlenir, ilerleme çubuğunda A işareti görünür ve OSD'de "A: ss:dd:ss" yazar.
  - [ ] Given A işaretli, when mevcut konum A'dan en az 0,5 sn sonra iken `L`'ye basılır, then B işaretlenir, döngü başlar ve oynatma B'ye ulaştığında A'ya döner (sapma ≤0,5 sn).
  - [ ] Given A işaretli, when konum A'dan önce veya A'dan 0,5 sn'den az sonra iken `L`'ye basılır, then B atanmaz ve OSD "B, A'dan sonra olmalı" uyarısı gösterir.
  - [ ] Given döngü aktif, when `L`'ye basılır, then döngü temizlenir ve işaretler kaybolur.
  - [ ] Given döngü aktif, when kullanıcı A-B aralığı dışına sararsa, then döngü temizlenmez; oynatma B'ye ulaştığında yine A'ya döner (yalnızca B'den sonraya sarılırsa döngü kendiliğinden temizlenir ve OSD "Döngü kapandı" der).
  - [ ] Given döngü aktif, when hız değiştirilir, then döngü yeni hızda devam eder.
  - [ ] Given oynatıcı kapatılır, when dosya yeniden açılır, then A-B işaretleri yoktur (kaydedilmez).

### US-013: Ses ve altyazı izi seçimi
- **Öncelik:** Must
- **Flow:** F-04, F-05
- **Story:** Arşivci izleyici olarak dosyadaki ses ve altyazı izleri arasından seçim yapmak istiyorum, böylece istediğim dilde izleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given birden fazla ses izi olan dosya, when ses menüsü açılır, then her iz dil ve başlık bilgisiyle (ör. "Türkçe – AC3 5.1") listelenir, seçim ≤1 sn içinde uygulanır.
  - [ ] Given altyazı menüsü, when açılır, then "Kapalı" seçeneği ve tüm gömülü ve harici altyazılar dil/başlıkla listelenir.
  - [ ] Given dosyanın daha önce açılmadığı durum, when oynatma başlar, then varsayılan altyazı seçimi Ayarlar'daki dil tercih sırasına göre yapılır (varsayılan sıra: Türkçe, İngilizce); tercih edilen dilde altyazı yoksa altyazı kapalı başlar. Ses izi için dosyanın varsayılan izi kullanılır.
  - [ ] Given kullanıcı bir dosyada iz seçti, when aynı dosya daha sonra açılır, then aynı ses ve altyazı izi seçili gelir (US-016).
  - [ ] Given `A` / `S` tuşları, when basılır, then sırasıyla bir sonraki ses/altyazı izine geçilir ve OSD'de seçilen izin adı gösterilir.
  - [ ] Given video dosyasıyla aynı klasörde aynı ada sahip `.srt/.ass/.ssa/.vtt` dosyası (ör. `Film.mkv` + `Film.tr.srt`), when oynatma başlar, then bu altyazı otomatik olarak listeye eklenir.

### US-014: Altyazı gecikmesi ayarı (elle senkron)
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak altyazıyı ileri veya geri kaydırmak istiyorum, böylece görüntüyle senkron olmayan altyazıyı düzeltebileyim.
- **Kabul kriterleri:**
  - [ ] Given etkin altyazı, when `X` / `Z` basılır, then gecikme +100 / -100 ms değişir ve OSD "Altyazı gecikmesi: +0,3 sn" biçiminde gösterir.
  - [ ] Given altyazı paneli, when açılır, then gecikme değeri gösterilir ve -/+ butonlarıyla 100 ms adımlarla, sayı girişiyle de doğrudan (saniye, 0,1 hassasiyet) değiştirilebilir.
  - [ ] Given gecikme ayarı, when sınırlara ulaşılır, then değer -60,0 ile +60,0 sn arasında kalır.
  - [ ] Given `Shift+Z` veya paneldeki "Sıfırla", when kullanılır, then gecikme 0'a döner.
  - [ ] Given altyazı kapalı, when `Z`/`X` basılır, then gecikme değişmez ve OSD "Altyazı yok" gösterir.
  - [ ] Given bir dosyada gecikme ayarlandı, when aynı dosya tekrar açılır, then aynı gecikme uygulanmış gelir; başka bir dosya 0 gecikmeyle başlar.

### US-015: Harici altyazı dosyası yükleme
- **Öncelik:** Must
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak bilgisayarımdaki bir altyazı dosyasını oynatma sırasında yüklemek istiyorum, böylece dosyada olmayan bir altyazıyla izleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given altyazı menüsü, when "Dosyadan yükle" seçilir, then dosya seçici açılır ve video dosyasının klasöründen başlar; filtre `.srt, .ass, .ssa, .vtt`.
  - [ ] Given geçerli altyazı dosyası, when seçilir, then altyazı listeye eklenir, etkinleşir ve ≤1 sn içinde ekranda görünür.
  - [ ] Given UTF-8 dışı (ör. Windows-1254) kodlanmış Türkçe `.srt`, when yüklenir, then Türkçe karakterler (ç, ğ, ı, İ, ö, ş, ü) doğru görüntülenir.
  - [ ] Given sürükle-bırak, when altyazı dosyası oynatıcı penceresine bırakılır, then aynı yükleme davranışı gerçekleşir.
  - [ ] Given okunamayan/geçersiz dosya, when seçilir, then "Altyazı yüklenemedi" hatası gösterilir ve oynatma kesilmez.
  - [ ] Given harici altyazı yüklendi, when aynı video dosyası tekrar açılır, then bu altyazı yine listede ve (seçili idiyse) seçili gelir.
  - [ ] Given harici altyazı yüklendi, when yükleme tamamlanır, then altyazının bir kopyası uygulama veri dizininde saklanır ve video dosyasıyla (disk kimliği + göreli yol) ilişkilendirilir; kaynak altyazı dosyası sonradan silinse veya taşınsa da sonraki açılışta altyazı listede bulunur. Arşiv klasörüne hiçbir dosya yazılmaz (yükleme öncesi ve sonrası arşiv klasörünün dosya listesi aynıdır).
  - [ ] Given disk farklı bir yola bağlandı (US-033), when video dosyası açılır, then yüklenmiş altyazı yine listededir.

### US-016: Kalınan yeri hatırlama
- **Öncelik:** Must
- **Flow:** F-05
- **Story:** Arşivci izleyici olarak bir filmi veya bölümü yarıda bıraktığımda kaldığım yerden devam etmek istiyorum, böylece yeri aramakla uğraşmayayım.
- **Kabul kriterleri:**
  - [ ] Given oynatma sürüyor, when en fazla 10 sn geçer, then mevcut konum kalıcı olarak kaydedilir (uygulama çökse bile en fazla 10 sn kayıp olur).
  - [ ] Given oynatıcıdan çıkılır, pencere kapatılır veya uygulama kapatılır, when kayıt yapılır, then konum ±1 sn doğrulukla kaydedilir.
  - [ ] Given konum 30 sn'den az, when çıkılır, then konum kaydedilmez ve öğe "başlanmamış" kalır.
  - [ ] Given kayıtlı konum var, when öğe detayda "Devam et" ile açılır, then oynatma kayıtlı konumdan başlar; kayıtlı ses izi, altyazı izi ve altyazı gecikmesi uygulanır.
  - [ ] Given kayıtlı konum var, when "Baştan başla" seçilir, then oynatma 0'dan başlar; kayıtlı iz tercihleri yine uygulanır.
  - [ ] Given kayıtlı konum var, when öğe ana sayfadaki "İzlemeye devam et" rafından veya öne çıkan alandan açılır, then sormadan kayıtlı konumdan devam eder.
  - [ ] Given ilerleme kaydı, when dosya disk içinde aynı göreli yolda kalır, then kayıt uygulama yeniden başlatılsa, disk çıkarılıp takılsa ve disk farklı bir bağlama noktasına bağlansa da (US-033) korunur.

### US-017: İzlendi işareti
- **Öncelik:** Must
- **Flow:** F-05
- **Story:** Arşivci izleyici olarak neyi izlediğimi otomatik ve gerektiğinde elle işaretlemek istiyorum, böylece arşivde neyi izlediğimi bileyim.
- **Kabul kriterleri:**
  - [ ] Given oynatma, when konum toplam sürenin %90'ına ulaşır ya da geçer, then öğe "izlendi" olarak işaretlenir ve kayıtlı konum sıfırlanır. Eşik %90'da sabittir; ayarlarda bu eşiği değiştiren bir seçenek yoktur (G2 kararı).
  - [ ] Given izlendi işareti, when posterde/bölüm satırında gösterilir, then görünür bir işaret (ör. onay simgesi) bulunur.
  - [ ] Given detay sayfası veya bağlam menüsü, when "İzlendi olarak işaretle" seçilir, then öğe izlendi olur ve varsa kayıtlı konum silinir; "İzlenmedi olarak işaretle" seçilirse işaret kalkar.
  - [ ] Given dizi, when tüm diskteki bölümleri izlendi ise, then dizi posterinde izlendi işareti görünür; değilse "N/M bölüm izlendi" bilgisi detay sayfasında görünür.
  - [ ] Given izlendi işaretli öğe, when tekrar oynatılır, then baştan başlar ve izlendi işareti korunur.

### US-018: "İzlemeye devam et" mantığı
- **Öncelik:** Must
- **Flow:** F-05
- **Story:** Arşivci izleyici olarak yarıda bıraktığım film ve bölümlerin yanında dizilerde sıradaki bölümün de ana sayfada görünmesini istiyorum, böylece dizilere tek tıkla devam edebileyim.
- **Kabul kriterleri:**
  - [ ] Given yarıda kalmış (30 sn ile %90 arası) film, when ana sayfa açılır, then film "İzlemeye devam et" rafında ilerleme çubuğuyla görünür.
  - [ ] Given bir dizinin bölümü yarıda kalmış, when raf gösterilir, then dizi rafta tek kart olarak, o bölümü hedefleyerek ("S02 B05", ilerleme çubuğu) görünür.
  - [ ] Given bir dizinin bölümü izlendi işaretlendi ve diskte bir sonraki bölüm (aynı sezonda sonraki numara, yoksa sonraki sezonun ilk bölümü) var, when raf gösterilir, then dizi rafta sıradaki bölümü hedefleyen tek kart olarak görünür ("Sıradaki: S02 B06").
  - [ ] Given dizinin son bölümü izlendi, when raf gösterilir, then dizi raftan çıkar.
  - [ ] Given raf, when sıralanır, then son izlenme zamanına göre en yeni en solda olur; en fazla 20 kart gösterilir.
  - [ ] Given kartın "…" menüsü, when "Listeden kaldır" seçilip onay penceresinde "Kaldır" denir, then kart raftan çıkar (film için konum silinir; dizi için dizi, yeni bir bölüm izlenene kadar rafta görünmez).
  - [ ] Given raftaki öğe çevrimdışı diskte, when raf gösterilir, then kart soluk ve "bağlı değil" rozetiyle yine görünür.

### US-019: Eşleşmeyenler listesi
- **Öncelik:** Must
- **Flow:** F-06
- **Story:** Arşivci izleyici olarak otomatik eşleşemeyen dosyalarımı tek bir listede görmek istiyorum, böylece hiçbir dosyanın kütüphanede kaybolmadığından emin olayım.
- **Kabul kriterleri:**
  - [ ] Given ayrıştırılamayan ya da TMDB'de sonucu olmayan/belirsiz dosyalar, when Kütüphane > "Eşleşmeyenler" açılır, then her biri dosya adı ve klasör yoluyla listelenir.
  - [ ] Given eşleşmeyen dosya var, when ana gezinme gösterilir, then "Eşleşmeyenler" girişinde sayı rozeti (ör. "3") görünür; sıfırsa rozet gizlidir.
  - [ ] Given listede bir dosya, when "Eşleştir" seçilir, then düzeltme diyaloğu açılır (US-020).
  - [ ] Given listede bir dosya, when "Oynat" seçilir, then dosya eşleşme olmadan oynatılabilir ve ilerleme kaydı tutulur.
  - [ ] Given liste boş, when açılır, then "Tüm dosyalar eşleşti" boş durumu görünür.
  - [ ] Given eşleşmeyen dosyalar, when ana sayfa rafları ve ızgaralar gösterilir, then bu dosyalar oralarda görünmez.

### US-020: Hatalı eşleşmeyi elle düzeltme
- **Öncelik:** Must
- **Flow:** F-06
- **Story:** Arşivci izleyici olarak yanlış eşleşmiş veya eşleşmemiş bir öğeyi TMDB'de arayıp doğru kayda bağlamak istiyorum, böylece kütüphanem doğru poster ve bilgileri göstersin.
- **Kabul kriterleri:**
  - [ ] Given düzeltme diyaloğu, when açılır, then tür (Film/Dizi), ad ve yıl alanları mevcut ayrıştırma sonucuyla dolu gelir.
  - [ ] Given "Ara"ya basılır, when TMDB yanıt verir, then ≤5 sn içinde en fazla 20 sonuç poster, ad, yıl ve kısa özetle listelenir.
  - [ ] Given sonuç seçilip "Uygula"ya basılır, when film ise, then öğenin metadata ve görselleri ≤5 sn içinde güncellenir ve detay sayfası/raflar yeni bilgiyi gösterir.
  - [ ] Given sonuç seçilip "Uygula"ya basılır, when dizi bölümü ise, then aynı dizi grubundaki (aynı ayrıştırılmış dizi adına sahip, aynı klasör kökündeki) tüm bölümler yeni diziye bağlanır.
  - [ ] Given elle düzeltilmiş öğe, when yeniden tarama yapılır, then eşleşme değişmez.
  - [ ] Given düzeltme, when uygulanır, then öğenin ilerleme ve izlendi kayıtları korunur.
  - [ ] Given sonuç yok, when arama biter, then "Sonuç bulunamadı" mesajı gösterilir ve diyalog açık kalır.
  - [ ] Given ağ yok veya TMDB anahtarı yok/geçersiz, when "Ara"ya basılır, then nedeni belirten hata mesajı gösterilir ve diyalog açık kalır.
  - [ ] Given diyalog, when "İptal"e basılır, then hiçbir değişiklik yapılmaz.

### US-021: Disk bağlı değilken kütüphane görünümü
- **Öncelik:** Must
- **Flow:** F-07
- **Story:** Arşivci izleyici olarak harici diskim takılı değilken de kütüphanemde gezinmek istiyorum, böylece ne izleyeceğime karar verip diski sonra takabileyim.
- **Kabul kriterleri:**
  - [ ] Given bir kütüphane klasörünün diski bağlı değil (kayıtlı disk kimliği bağlı dosya sistemleri arasında yok), when uygulama açılır, then uygulama çökmeden ≤2 sn içinde ana sayfayı açar ve o klasörün tüm öğeleri önbellekteki poster ve bilgileriyle görünür.
  - [ ] Given çevrimdışı klasör, when ana sayfa gösterilir, then üstte "'<disk/klasör adı>' bağlı değil" bilgi şeridi görünür; şerit kapatılabilir ama durum değişmedikçe yeni açılışta tekrar görünür.
  - [ ] Given çevrimdışı klasördeki öğeler, when raflarda, ızgaralarda ve detay sayfalarında gösterilir, then soluk görünürler ve "Bağlı değil" rozeti taşırlar; detay ve gezinme normal çalışır.
  - [ ] Given klasör çevrimdışı, when tarama (açılışta veya elle) tetiklenir, then o klasörün hiçbir öğesi, ilerleme kaydı veya eşleşmesi silinmez ya da "bulunamadı" olarak işaretlenmez.
  - [ ] Given iki klasörden biri çevrimiçi biri çevrimdışı, when kütüphane gösterilir, then yalnızca çevrimdışı klasörün öğeleri soluk görünür.
  - [ ] Given disk/klasör adı, when gösterilir, then kullanıcıya diskin son bilinen etiketi gösterilir; etiket yoksa son bilinen bağlama noktası adı, kimliksiz (yolla tanınan) klasörlerde klasör yolu gösterilir. Disk kimliği (UUID) yalnızca Ayarlar > Kütüphane'deki klasör ayrıntısında görünür.
  - [ ] Given klasörün eski bağlama yoluna kimliği farklı başka bir disk bağlı, when kütüphane gösterilir, then klasör çevrimdışı görünür (US-033).

### US-022: Disk bağlı değilken oynatma denemesi
- **Öncelik:** Must
- **Flow:** F-07
- **Story:** Arşivci izleyici olarak diski takılı olmayan bir içeriği oynatmaya çalıştığımda ne yapmam gerektiğini söyleyen bir mesaj görmek, diski takınca da oynatmanın kendiliğinden başlamasını istiyorum.
- **Kabul kriterleri:**
  - [ ] Given çevrimdışı öğe, when "Oynat"/"Devam et"e basılır, then oynatıcı açılmaz; "Bu içerik '<disk/klasör adı>' üzerinde. Oynatmak için diski takın." diyaloğu "Tekrar dene" ve "İptal" butonlarıyla gösterilir.
  - [ ] Given diyalog açık, when disk takılır ve bağlanır (önceki yola ya da farklı bir yola), then en geç 5 sn içinde diyalog kapanır ve oynatma istenen konumdan (devam ise kayıtlı konumdan) başlar.
  - [ ] Given diyalog açık, when kimliği farklı başka bir disk takılır, then diyalog açık kalır ve oynatma başlamaz.
  - [ ] Given diyalog açık ve disk hâlâ takılı değil, when "Tekrar dene"ye basılır, then diyalog açık kalır ve kısa bir "Disk hâlâ bulunamadı" bilgisi gösterilir.
  - [ ] Given diyalog, when "İptal"e basılır, then diyalog kapanır ve kullanıcı bulunduğu sayfada kalır.
  - [ ] Given disk takılı ama ilgili dosya disk içindeki göreli yolda yok, when oynatılmak istenir, then "Dosya bulunamadı" mesajı ve "Yeniden tara" önerisi gösterilir (disk diyaloğu gösterilmez).

### US-023: Disk yeniden takıldığında algılama
- **Öncelik:** Must
- **Flow:** F-07, F-02
- **Story:** Arşivci izleyici olarak diski taktığımda uygulamanın bunu kendiliğinden fark etmesini ve diske yeni eklediğim dosyaları kütüphaneye almasını istiyorum, böylece uygulamayı yeniden başlatmak zorunda kalmayayım.
- **Kabul kriterleri:**
  - [ ] Given uygulama açık ve klasör çevrimdışı, when disk takılıp sistem tarafından bağlanır (önceki yola ya da farklı bir yola), then ≤5 sn içinde klasör çevrimiçi olur: bilgi şeridi kalkar, öğelerin soluk görünümü ve rozetleri kaybolur.
  - [ ] Given klasör çevrimiçi oldu, when algılanır, then o klasör için artımlı tarama otomatik başlar; yeni dosyalar eklenir, mevcut kayıtlar korunur.
  - [ ] Given uygulama açık ve klasör çevrimiçi, when disk çıkarılır, then ≤5 sn içinde klasör çevrimdışı olarak gösterilir (US-021 görünümü).
  - [ ] Given disk farklı bir bağlama noktasına bağlandı (yol değişti), when uygulama algılar, then klasör çevrimiçi sayılır ve tüm kayıtlar korunur; ayrıntılı davranış US-033'tedir.

### US-024: Oynatma sırasında diskin çıkarılması
- **Öncelik:** Must
- **Flow:** F-07, F-04
- **Story:** Arşivci izleyici olarak izlerken disk bağlantısı koparsa kaldığım yerin kaybolmamasını ve uygulamanın donmamasını istiyorum.
- **Kabul kriterleri:**
  - [ ] Given oynatma sürüyor, when disk çıkarılır veya bağlantı kopar, then ≤5 sn içinde oynatma durur ve "Disk bağlantısı kesildi" mesajı gösterilir; uygulama çökmez veya donmaz.
  - [ ] Given bağlantı koptu, when mesaj gösterilir, then son oynatılan konum (±10 sn) ve iz tercihleri kaydedilmiştir.
  - [ ] Given mesaj, when "Tamam"a basılır, then detay sayfasına dönülür ve öğe çevrimdışı görünür; disk yeniden takılıp (önceki yola ya da farklı bir yola) "Devam et" seçilince kaydedilen konumdan devam edilir.

### US-025: TMDB atfı ve Hakkında ekranı
- **Öncelik:** Must
- **Flow:** F-01
- **Story:** Arşivci izleyici olarak uygulamanın TMDB kullanım şartlarına uygun atıf göstermesini istiyorum, böylece API anahtarımı şartlara uygun kullanayım.
- **Kabul kriterleri:**
  - [ ] Given Ayarlar > Hakkında, when açılır, then TMDB logosu ve "This product uses the TMDB API but is not endorsed or certified by TMDB." ifadesi görünür.
  - [ ] Given Hakkında ekranı, when açılır, then uygulama sürümü, lisans adı ve kullanılan başlıca açık kaynak bileşenlerin listesi görünür.
  - [ ] Given OpenSubtitles özelliği varsa, when Hakkında açılır, then OpenSubtitles atfı da görünür.

### US-026: OpenSubtitles hesap ayarı
- **Öncelik:** Should
- **Flow:** F-08
- **Story:** Arşivci izleyici olarak OpenSubtitles kullanıcı adımı, şifremi ve API anahtarımı ayarlardan girmek istiyorum, böylece altyazıları kendi kotamla indirebileyim.
- **Kabul kriterleri:**
  - [ ] Given Ayarlar > Altyazılar, when açılır, then OpenSubtitles API anahtarı, kullanıcı adı ve şifre alanları ile "Kaydet ve test et" butonu bulunur; şifre alanı maskelenir.
  - [ ] Given geçerli bilgiler, when "Kaydet ve test et"e basılır, then ≤10 sn içinde "Giriş başarılı" ve günlük kalan indirme hakkı (ör. "Bugün kalan: 20") gösterilir.
  - [ ] Given hatalı kullanıcı adı/şifre veya API anahtarı, when test edilir, then hangi bilginin hatalı olduğunu (servis bunu belirtiyorsa) gösteren hata mesajı çıkar ve bilgiler kaydedilmez.
  - [ ] Given bilgiler kaydedildi, when uygulama yeniden başlatılır, then bilgiler hâlâ tanımlıdır; şifre düz metin olarak loglarda veya ekranda görünmez.
  - [ ] Given Ayarlar > Altyazılar, when açılır, then altyazı dil tercih sırası (varsayılan: Türkçe, İngilizce) düzenlenebilir; bu sıra hem arama hem otomatik iz seçimi (US-013) için kullanılır.
  - [ ] Given "Hesabı kaldır", when onaylanır, then saklanan OpenSubtitles bilgileri silinir.

### US-027: OpenSubtitles'tan altyazı arama ve indirme
- **Öncelik:** Should
- **Flow:** F-08
- **Story:** Arşivci izleyici olarak oynatma sırasında uygulamadan çıkmadan altyazı arayıp indirmek istiyorum, böylece altyazısı olmayan bir dosyayı hemen altyazılı izleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given oynatıcıda altyazı paneli, when "İnternette ara" seçilir, then arama otomatik başlar (oynatma duraklatılmaz) ve ≤10 sn içinde sonuçlar listelenir.
  - [ ] Given arama, when yapılır, then dosyanın özet değeri (hash) ve eşleşmiş TMDB bilgisi (film; dizi için sezon/bölüm) birlikte kullanılır; eşleşmemiş dosyada dosya adından türetilen ad kullanılır.
  - [ ] Given sonuçlar, when listelenir, then her satırda dil, sürüm/dosya adı, indirme sayısı gösterilir; dosya özetiyle birebir eşleşenler "Bu dosyayla uyumlu" rozetiyle en üstte, ardından dil tercih sırasına ve indirme sayısına göre sıralanır.
  - [ ] Given dil filtresi, when değiştirilir, then liste ≤10 sn içinde yeni dille yenilenir.
  - [ ] Given sonuç seçilir, when "İndir"e basılır, then altyazı ≤10 sn içinde indirilir, listeye eklenir, etkinleşir ve OSD'de "Altyazı yüklendi – bugün kalan: N" gösterilir.
  - [ ] Given indirilen altyazı, when aynı video dosyası tekrar açılır (disk farklı bir yola bağlı olsa bile), then altyazı tekrar indirilmeden listede bulunur (kota harcanmaz).
  - [ ] Given altyazı indirildi, when kaydedilir, then uygulama veri dizininde saklanır ve video dosyasıyla (disk kimliği + göreli yol) ilişkilendirilir; arşiv klasörüne hiçbir dosya yazılmaz (indirme öncesi ve sonrası arşiv klasörünün dosya listesi aynıdır).
  - [ ] Given hesap bilgisi yok, when "İnternette ara" seçilir, then "OpenSubtitles hesabı tanımlı değil" mesajı ve "Ayarlara git" butonu gösterilir.
  - [ ] Given günlük indirme kotası doldu, when "İndir"e basılır, then "Günlük indirme hakkı doldu" mesajı ve servis bildiriyorsa sıfırlanma zamanı gösterilir; oynatma etkilenmez.
  - [ ] Given ağ hatası veya zaman aşımı, when arama/indirme başarısız olur, then hata mesajı ve "Tekrar dene" butonu gösterilir; oynatma etkilenmez.
  - [ ] Given sonuç yok, when arama biter, then "Altyazı bulunamadı" boş durumu ve "Dosyadan yükle" (US-015) kısayolu gösterilir.
  - [ ] Given indirilen Türkçe altyazı UTF-8 dışı kodlanmış, when yüklenir, then Türkçe karakterler doğru görünür.

### US-028: Tür rafları
- **Öncelik:** Should
- **Flow:** F-03
- **Story:** Arşivci izleyici olarak ana sayfada türlere göre raflar görmek istiyorum, böylece ruh halime uygun bir şey seçebileyim.
- **Kabul kriterleri:**
  - [ ] Given eşleşmiş öğeler, when ana sayfa gösterilir, then "Son eklenenler"in altında TMDB türlerine göre raflar (ör. "Bilim kurgu", "Dram") görünür.
  - [ ] Given bir türde 3'ten az öğe var, when raflar oluşturulur, then o tür için raf gösterilmez.
  - [ ] Given raflar, when sıralanır, then öğe sayısı en fazla olan tür en üstte olur; en fazla 8 tür rafı gösterilir; her rafta en fazla 20 öğe bulunur.
  - [ ] Given tür rafı, when başlığa tıklanır, then o türdeki tüm öğeleri gösteren ızgara açılır.

### US-029: Kütüphanede arama
- **Öncelik:** Should
- **Flow:** F-03
- **Story:** Arşivci izleyici olarak başlığa göre arama yapmak istiyorum, böylece belirli bir filmi veya diziyi hızla bulabileyim.
- **Kabul kriterleri:**
  - [ ] Given üst gezinmedeki arama alanı (`Ctrl+F` ile odaklanır), when en az 2 karakter yazılır, then ≤300 ms içinde başlıkta geçen film ve diziler poster ızgarasında listelenir.
  - [ ] Given arama, when yapılır, then büyük/küçük harf ve Türkçe karakter duyarsızdır ("inception" → "Inception"; "isik" → "Işık"); hem yerelleştirilmiş başlıkta hem orijinal başlıkta arar.
  - [ ] Given sonuç yok, when arama biter, then "'<terim>' için sonuç yok" boş durumu görünür.
  - [ ] Given arama alanı, when Esc basılır veya temizlenir, then önceki sayfaya dönülür.

### US-030: Disk bağlıyken kaybolan dosyalar
- **Öncelik:** Should
- **Flow:** F-02
- **Story:** Arşivci izleyici olarak diskten sildiğim ya da taşıdığım dosyaların kütüphanede işaretlenmesini istiyorum, böylece kütüphanem diskteki durumu yansıtsın.
- **Kabul kriterleri:**
  - [ ] Given klasörün diski (kimliğiyle) bağlı ve klasör diskte mevcut, ama kayıtlı bir dosya göreli yolunda yok, when tarama çalışır, then öğe "Bulunamadı" olarak işaretlenir ve raflarda/ızgaralarda gösterilmez; ilerleme kaydı silinmez.
  - [ ] Given "Bulunamadı" öğeler, when Ayarlar > Kütüphane açılır, then sayıları ve "Bulunamayanları temizle" butonu görünür; onaylanınca bu kayıtlar silinir.
  - [ ] Given "Bulunamadı" öğenin dosyası aynı yola geri gelir, when tarama çalışır, then öğe eski ilerleme ve eşleşmesiyle geri gelir.
  - [ ] Given klasörün diski bağlı değil, klasör diskte bulunamadı ya da eski yola kimliği farklı bir disk bağlı, when tarama çalışır, then hiçbir öğe "Bulunamadı" işaretlenmez (US-021, US-033 ile tutarlı).

### US-031: Sonraki bölümü otomatik oynatma
- **Öncelik:** Could
- **Flow:** F-04, F-05
- **Story:** Arşivci izleyici olarak bir bölüm bittiğinde sıradaki bölümün kısa bir geri sayımla başlamasını istiyorum, böylece diziyi kesintisiz izleyebileyim.
- **Kabul kriterleri:**
  - [ ] Given dizi bölümü bitti ve diskte sıradaki bölüm var, when dosya sonuna gelinir, then "Sıradaki: S01 B04 – <ad>" kartı 10 sn geri sayımla gösterilir; süre dolunca sıradaki bölüm baştan oynatılır.
  - [ ] Given geri sayım, when "İptal"e basılır, then oynatıcı kapanır ve detay sayfasına dönülür.
  - [ ] Given geri sayım, when "Şimdi oynat"a basılır, then sıradaki bölüm hemen başlar.
  - [ ] Given ayarlar, when "Sonraki bölümü otomatik oynat" kapatılır, then US-009'daki bitiş davranışı uygulanır.

### US-032: Kütüphane dışı dosyayı açma
- **Öncelik:** Could
- **Flow:** F-04
- **Story:** Arşivci izleyici olarak kütüphanede olmayan tek bir video dosyasını açmak istiyorum, böylece uygulamayı genel amaçlı oynatıcı olarak da kullanabileyim.
- **Kabul kriterleri:**
  - [ ] Given ana pencere, when `Ctrl+O` veya menüden "Dosya aç" seçilir, then dosya seçici açılır ve seçilen video oynatılır.
  - [ ] Given video dosyası ana pencereye sürüklenip bırakılır, when bırakılır, then dosya oynatılır.
  - [ ] Given kütüphane dışı dosya, when oynatılır, then tüm izleme araçları (US-011–US-015) çalışır; kalınan yer dosya yoluna göre hatırlanır ama dosya kütüphaneye eklenmez.
  - [ ] Given uygulama komut satırından dosya yoluyla başlatılır, when açılır, then dosya doğrudan oynatılır.

### US-033: Harici diski kimliğiyle (UUID) tanıma
- **Öncelik:** Must
- **Flow:** F-07, F-02, F-01
- **Story:** Arşivci izleyici olarak harici diskimi sistem farklı bir klasöre bağlasa bile uygulamanın onu tanımasını istiyorum, böylece kütüphanem çevrimiçi görünsün ve izleme kayıtlarım kaybolmasın.
- **Kabul kriterleri:**
  - [ ] Given kütüphanede `/media/<kullanıcı>/Arsiv/Filmler` klasörü ekli ve öğelerin ilerleme, izlendi, iz tercihi, altyazı gecikmesi, elle eşleşme ve yüklenmiş altyazı kayıtları var, when aynı disk çıkarılıp `/media/<kullanıcı>/Arsiv1` yoluna bağlanır (uygulama açıkken), then ≤5 sn içinde klasör çevrimiçi olur, Ayarlar > Kütüphane'de güncel yol `/media/<kullanıcı>/Arsiv1/Filmler` olarak görünür ve tüm bu kayıtlar değişmeden durur.
  - [ ] Given aynı senaryo, when disk uygulama kapalıyken farklı yola bağlanır ve uygulama açılır, then ana sayfa açıldığında klasör çevrimiçidir ve kayıtlar değişmemiştir.
  - [ ] Given disk farklı yola bağlandı, when artımlı tarama çalışır, then kütüphanedeki öğe sayısı aynı kalır (yinelenen öğe oluşmaz), hiçbir öğe "Bulunamadı" işaretlenmez, mevcut öğeler için TMDB'ye tekrar istek atılmaz; yalnızca gerçekten yeni dosyalar eklenir.
  - [ ] Given disk farklı yola bağlı, when kayıtlı konumu olan bir öğe "Devam et" ile açılır, then oynatma kayıtlı konumdan (±1 sn) ve kayıtlı iz tercihleriyle başlar.
  - [ ] Given klasörün eski yoluna kimliği farklı başka bir disk bağlı, when uygulama algılar, then klasör çevrimdışı kalır; o diskteki dosyalar bu klasöre eklenmez ve bu klasörün hiçbir öğesi "Bulunamadı" işaretlenmez ya da silinmez.
  - [ ] Given klasörün diski bağlı ama göreli klasör diskte yok (silinmiş ya da yeniden adlandırılmış), when uygulama algılar, then klasör Ayarlar > Kütüphane'de "Klasör diskte bulunamadı" durumuyla gösterilir, öğeleri çevrimdışı gibi (soluk, oynatılamaz) davranır ve hiçbir kayıt silinmez.
  - [ ] Given aynı disk kimliğine sahip iki dosya sistemi aynı anda bağlı (ör. klonlanmış disk), when uygulama algılar, then ilgili klasörler çevrimdışı kalır, "Disk kimliği birden fazla diskte bulundu" uyarısı gösterilir ve hiçbir kayıt silinmez ya da "Bulunamadı" işaretlenmez.
  - [ ] Given dosya sistemi kimliği okunamayan bir konumdaki klasör (ör. sistemin bağladığı ağ paylaşımı), when eklenir, then klasör yine eklenir ve tam yoluyla tanınır; yol erişilemezse çevrimdışı görünür (US-021). Ayarlar > Kütüphane'de bu klasör için "Yolla tanınıyor" bilgisi görünür.
  - [ ] Given iç diskteki (çıkarılamayan) bir klasör, when eklenir, then aynı kimlik + göreli yol kuralıyla kaydedilir; kullanıcı açısından davranış değişmez.
  - [ ] Given disk yeniden biçimlendirildi veya arşiv başka bir diske kopyalandı (disk kimliği değişti), when yeni disk takılır, then eski klasör çevrimdışı kalır; kullanıcı klasörü kaldırıp yeniden ekleyebilir (bu durumda kayıtların taşınması MVP dışıdır, bkz. "Sonra").

### US-034: Arayüz dilini seçme (Türkçe / İngilizce)
- **Öncelik:** Must
- **Flow:** F-01
- **Story:** Arşivci izleyici olarak uygulamanın arayüzünü Türkçe ya da İngilizce kullanmak ve dili ayarlardan değiştirmek istiyorum, böylece uygulamayı tercih ettiğim dilde kullanabileyim.
- **Kabul kriterleri:**
  - [ ] Given kayıtlı dil tercihi yok ve sistem dili Türkçe (ör. `tr_TR.UTF-8`), when uygulama ilk kez açılır, then arayüz Türkçe açılır.
  - [ ] Given kayıtlı dil tercihi yok ve sistem dili İngilizcenin herhangi bir varyantı (ör. `en_US`, `en_GB`), when uygulama açılır, then arayüz İngilizce açılır.
  - [ ] Given kayıtlı dil tercihi yok ve sistem dili desteklenmiyor (ör. `de_DE`) ya da okunamıyor, when uygulama açılır, then arayüz İngilizce açılır.
  - [ ] Given Ayarlar > Genel > Dil, when açılır, then "Sistem dili", "Türkçe" ve "English" seçenekleri bulunur; dil adları her zaman kendi dillerinde yazılır. Varsayılan seçim "Sistem dili"dir.
  - [ ] Given kullanıcı dili değiştirir, when seçim yapılır, then yeniden başlatma gerekmeden ≤1 sn içinde tüm görünür arayüz metinleri (menüler, butonlar, raf başlıkları, boş durumlar, diyaloglar, OSD bildirimleri, hata mesajları) yeni dile geçer; açık sayfa ve oynatma (varsa) kesilmez.
  - [ ] Given dil seçildi, when uygulama yeniden başlatılır, then seçilen dil korunur (sistem dili farklı olsa bile).
  - [ ] Given arayüz İngilizce, when tüm ekranlarda ve diyaloglarda gezinilir, then Türkçe arayüz metni görünmez; Türkçe arayüzde de İngilizce arayüz metni görünmez. (İstisnalar: TMDB atıf cümlesi her iki dilde İngilizce kalır; dosya adları, dosya yolları, metadata içeriği ve ses/altyazı izi adları çevrilmez.)
  - [ ] Given arayüz dili, when sayı, süre ve tarih gösterilir, then o dilin biçimi kullanılır: Türkçede ondalık ayırıcı virgül ("Hız: 1,3x", "+0,3 sn"), İngilizcede nokta ("Speed: 1.3x", "+0.3 s").
  - [ ] Given arayüz dili değiştirildi ve TMDB anahtarı ile ağ var, when değişiklik kaydedilir, then eşleşmiş tüm öğelerin metin metadata'sı (başlık, özet, tür ve bölüm adları) ve posterleri arka planda yeni dilde yenilenir (US-004 dil ve yedek kuralları); yenileme bitene kadar eski metadata gösterilir, arayüz donmaz, ilerleme göstergesi görünür ve elle eşleşmeler, ilerleme kayıtları değişmez.
  - [ ] Given arayüz dili değiştirildi ama ağ veya TMDB anahtarı yok, when değişiklik kaydedilir, then arayüz metinleri yeni dile geçer, metadata eski dilde gösterilmeye devam eder ve yenileme bir sonraki açılışta ya da anahtar girildiğinde otomatik denenir.
  - [ ] Given altyazı dil tercih sırası (US-013, US-026), when arayüz dili değişir, then bu sıra değişmez (arayüz dilinden bağımsızdır).
  - [ ] Given 1024×640 pencere ve her iki dil, when tüm ana ekranlar açılır, then hiçbir buton, rozet veya başlık metni kesilmez ya da taşmaz (uzun metinler kısaltma işaretiyle (…) gösterilebilir ve fareyle üzerine gelince tam metin görünür).

## Fonksiyonel olmayan gereksinimler

| ID | Konu | Gereksinim |
|---|---|---|
| NFR-01 | Platform | Ubuntu, GNOME, Wayland oturumu birincil hedef. Hibrit GPU'lu (Intel + NVIDIA RTX 2070 Super Mobile) geliştirici makinesinde test edilir. X11 oturumunda da açılıp oynatabilmeli; X11'e özel test MVP'de zorunlu değil. |
| NFR-02 | Oynatma performansı | Donanım hızlandırmalı çözme denenir; olmazsa yazılımla çözmeye otomatik düşülür ve kullanıcıya hata gösterilmez. 4K HEVC 10-bit için düşen kare <%1 (US-009). 1080p H.264 dosyada ileri/geri sarma sonrası görüntü ≤500 ms'de gelir (dosya yerel SSD'deyken; HDD'de ≤1,5 sn). |
| NFR-03 | Arayüz performansı | Ana sayfa ≤2 sn'de hazır (2.000 öğe, sıcak önbellek). Kaydırma ≥50 FPS. Tarama ve ağ işlemleri arayüzü dondurmaz: hiçbir kullanıcı etkileşimi 100 ms'den uzun yanıtsız kalmaz. |
| NFR-04 | Ölçek | En az 5 kütüphane klasörü, 5.000 video dosyası ve 300 dizi desteklenir. |
| NFR-05 | Çevrimdışı çalışma | İnternet olmadan kütüphane, görseller, oynatma ve ilerleme tam çalışır. Yalnızca eşleştirme, eşleşme düzeltme ve altyazı arama ağ ister ve ağ yoksa açık bir mesaj verir. |
| NFR-06 | Harici disk dayanıklılığı | Disk takılı olmasa da, oynatma sırasında çıkarılsa da uygulama çökmez veya donmaz. Erişilemeyen bir klasör hiçbir koşulda veri silinmesine yol açmaz (US-021–US-024). Klasörler disk kimliği (UUID) + göreli yolla tanınır; diskin bağlama yolunun değişmesi klasörü çevrimdışı yapmaz ve hiçbir kaydı geçersiz kılmaz. Eski yola kimliği farklı bir disk bağlanması kayıt kaybına veya yanlış "Bulunamadı" işaretine yol açmaz (US-033). |
| NFR-07 | Gizlilik ve kimlik bilgileri | TMDB anahtarı ve OpenSubtitles bilgileri yalnızca kullanıcının yerel yapılandırmasında (veya ortam değişkeninde) bulunur. Repoya, loglara, hata mesajlarına ve çökme raporlarına yazılmaz. Yalnızca dosya sahibinin okuyabileceği şekilde saklanır. Saklama yöntemi architect'e bırakılmıştır. Uygulama TMDB ve OpenSubtitles dışında hiçbir sunucuya veri göndermez; telemetri yoktur. |
| NFR-08 | Arşive dokunmama | Uygulama kütüphane klasörlerine hiçbir dosya yazmaz, oradaki dosyaları değiştirmez, taşımaz ve silmez. Önbellek, veritabanı, indirilen altyazılar ve elle yüklenen altyazıların kopyaları uygulamanın kullanıcı veri dizininde tutulur (G2 kararı). |
| NFR-09 | Veri kalıcılığı | İlerleme, izlendi, iz tercihleri, elle eşleşmeler ve altyazı ilişkileri uygulama güncellemelerinden, çökmelerden ve diskin farklı bir yola bağlanmasından sonra korunur. Bir çökmede en fazla son 10 sn'lik ilerleme kaybolur. |
| NFR-10 | Dış servis kurallarına uyum | TMDB ve OpenSubtitles istek sınırlarına uyulur; sınır aşımı yanıtında geri çekilip yeniden denenir. TMDB atfı Hakkında ekranında gösterilir. Uygulama kendini tanıtan bir User-Agent ile istek atar; bu User-Agent kişisel bilgi içermez. |
| NFR-11 | Erişilebilirlik ve klavye | Tüm göz atma ekranları yalnızca klavyeyle kullanılabilir ve odak göstergesi görünürdür. Metin/arka plan kontrastı en az WCAG AA (4,5:1; büyük metinde 3:1) düzeyindedir. Arka plan görselleri üzerindeki metinlerde okunabilirliği sağlayan bir karartma kullanılır. |
| NFR-12 | Görsel kimlik | Koyu temalı, poster ağırlıklı ve sinematik bir görünüm hedeflenir. Herhangi bir yayın platformunun logosu, adı, kırmızı-siyah marka imzası veya açılış animasyonu/sesi taklit edilmez. Ayrıntılar designer aşamasında belirlenir. |
| NFR-13 | Yerelleştirme | (a) Desteklenen arayüz dilleri: Türkçe ve İngilizce. (b) Kullanıcıya görünen tüm arayüz metinleri (menü, buton, etiket, raf başlığı, boş durum, diyalog, hata mesajı, OSD bildirimi, ipucu) çevrilebilir kaynaklardan gelir; kodda gömülü kullanıcı metni yoktur. Her iki dilin çevirisi %100 tamdır; eksik bir çeviri anahtarı olursa İngilizce metin gösterilir, anahtar adı ya da boş metin asla görünmez. (c) Varsayılan dil sistem diline göre belirlenir: Türkçe → Türkçe, İngilizce varyantları → İngilizce, diğer tüm diller veya okunamayan sistem dili → İngilizce. Kullanıcı seçimi sistem dilinden önce gelir ve kalıcıdır. (d) Dil değişikliği yeniden başlatma gerektirmez. (e) Sayı, ondalık, süre ve tarih biçimleri arayüz dilini izler. (f) Çoğul biçimler dilin kurallarına uygundur ("1 bölüm" / "1 episode", "3 bölüm" / "3 episodes"). (g) Arayüz düzeni iki dildeki metin uzunluklarına uyum sağlar; 1024×640 pencerede metin taşması olmaz. (h) TMDB metadata'sı arayüz dilinde istenir (tr-TR / en-US); eksik alanlarda İngilizceye, o da yoksa orijinal başlığa düşülür; dil değişince eşleşmiş öğelerin metadata'sı arka planda yenilenir (US-004, US-034). (i) Kütüphane araması arayüz dilinden bağımsız olarak Türkçe karakter duyarsızdır (US-029). (j) Altyazı dil tercih sırası arayüz dilinden bağımsızdır. (k) Yeni bir dil eklemek yalnızca bir çeviri kaynağı eklemeyi gerektirir. |
| NFR-14 | Pencere | Pencere boyutu değiştirilebilir. Asgari pencere boyutu 1024×640'tır. Boyut ve konum yeniden açılışta korunur. HiDPI (%125/%150/%200 ölçek) ekranda görseller ve metinler net görünür. |
| NFR-15 | Lisans | Uygulama açık kaynak ve GPL uyumlu bir lisansla geliştirilir (G1 varsayımı; kesin lisans architect/ADR kararıdır). |

## Kararlar (G2, kullanıcı)
1. **Harici disk kimliğiyle (UUID) tanınır (Must).** Kütüphane klasörleri ve dosya kayıtları disk kimliği + göreli yolla tutulur. Disk farklı bir yola bağlansa da klasör çevrimiçi sayılır ve ilerleme kayıtları korunur (US-033; US-002, US-016, US-021–US-024, US-030 ve F-07 buna göre güncellendi).
2. **İndirilen ve elle yüklenen altyazılar uygulama veri dizininde saklanır.** Arşiv klasörüne yazılmaz; altyazılar video dosyasıyla (disk kimliği + göreli yol) ilişkilendirilir (NFR-08; US-015, US-027). Sonuç: bu altyazılar başka oynatıcılarda görünmez. Bu bilinçli olarak kabul edildi.
3. **OpenSubtitles Should olarak kalır** (US-026, US-027). Must'lar bittikten sonraki ilk iş.
4. **İzlendi eşiği %90'da sabittir.** Kullanıcı tarafından ayarlanamaz (US-017).
5. **Otomatik sonraki bölüm (US-031) Could olarak kalır.**
6. **Arayüz Türkçe ve İngilizce olur.** Varsayılan dil sistem diline göre seçilir; desteklenmeyen sistem dilinde İngilizce kullanılır. Kullanıcı ayarlardan dili değiştirebilir (US-034, NFR-13). TMDB metadata'sı arayüz dilinde istenir; eksik alanlarda İngilizceye düşülür (US-004).
7. **Kapsam daraltma önerisi kabul edilmedi.** US-013, US-019, US-020 ve US-030 oldukları gibi kalır.

## Varsayımlar
1. **Tek kullanıcı, tek makine.** Dağıtım yalnızca kullanıcının kendi makinesine yerel derleme ile yapılır (G1'de cevaplanmadı; STATE.md varsayımı). Paketleme MVP'de yoktur.
2. **Diskin kimliği sabittir.** Dosya sisteminin kimliği (UUID) disk yeniden biçimlendirilmedikçe değişmez. Uygulama diski bu kimlikle tanır, bağlama yolunu (ör. `/media/<kullanıcı>/<disk etiketi>` ya da `<etiket>1`) her bağlanışta yeniden bulur (US-033). Kimliği okunamayan konumlar (ör. ağ paylaşımları) yolla tanınır. Kimlik değişirse (yeniden biçimlendirme, başka diske kopyalama) klasör çevrimdışı kalır; kayıtları yeni diske taşımak "Sonra"dadır.
3. **Diski bağlama işini sistem yapar.** Uygulama diski kendisi bağlamaz veya çıkarmaz; yalnızca bağlı dosya sistemlerini ve kimliklerini izler.
4. **Dosya adları çoğunlukla standarda yakındır.** Film için "Ad (Yıl)" veya "Ad.Yıl.etiketler", dizi için "SxxEyy" veya "NxNN" ya da "Dizi/Sezon N/" yapısı kullanılır. Çok bölümlü dosyalar (`S01E01E02`) ilk bölüm olarak kabul edilir; MVP'de iki bölüm olarak işlenmez.
5. **OpenSubtitles API anahtarı ("consumer key") kullanıcıya aittir.** Uygulamaya gömülü bir anahtar yoktur; kullanıcı kendi anahtarını, kullanıcı adını ve şifresini girer.
6. **Kalınan yer dosyaya bağlıdır.** Dosya diskte disk kimliği + göreli yolla tanınır. Bu yüzden diskin bağlama yolunun değişmesi kayıtları etkilemez. Dosya disk içinde yeniden adlandırılır veya taşınırsa ilerleme kaydı kaybolur. Dosyanın içeriğinden kimlik çıkarıp kaydı korumak MVP dışındadır.
7. **Hız, A-B işaretleri ve ses düzeyi dosyaya kaydedilmez.** Ses düzeyi uygulama genelinde saklanır. Ses ve altyazı izi ile altyazı gecikmesi dosya başına saklanır.
8. **Altyazı dil tercih sırası arayüz dilinden bağımsızdır.** Varsayılan sıra Türkçe, İngilizcedir ve arayüz İngilizceye alınsa da bu sıra değişmez (P1 Türkçe altyazıyla izliyor).
9. **Dil değişince metadata yenilenir.** Önbellekteki metadata tek dilde tutulur ve dil değişince arka planda yeni dilde yeniden çekilir. Bu, bir defalık TMDB istek yükü demektir: 2.000 öğede birkaç dakika sürebilir ve istek sınırlarına uyulur (NFR-10). İki dilin metadata'sını aynı anda saklamak gerekli görülmedi.

## Açık sorular
G2'de tüm açık sorular cevaplandı (bkz. "Kararlar (G2)"). Yeni açık soru yok. Dağıtım hedefi hâlâ cevaplanmadı ve Varsayım 1 olarak duruyor.

# Araştırma: Masaüstü Video Player (Linux öncelikli)

## Özet (5 satırı geçmesin)
- Fikir: Linux için modern görünümlü, yerel film/dizi kütüphanesini (kapak, metadata, kalınan yer) yöneten ve gelişmiş izleme araçları (altyazı arama/senkron, A-B tekrar, hız) sunan masaüstü player; kısacası "Linux için Infuse".
- Boşluk gerçek: Infuse bu işi yapıyor ama sadece Apple'da. Linux'ta güzel player'lar (Haruna, Celluloid, Clapper) kütüphane tutmuyor, kütüphaneli olanlar ise ya sunucu istiyor (Jellyfin, Plex) ya da TV arayüzlü (Kodi).
- Teknik olarak yapılabilir. Kanıtlanmış yol Qt6/QML + libmpv (MpvQt); Haruna ve Jellyfin Desktop 2.0 bu yolu kullanıyor. Tauri/Electron'a libmpv gömmek Linux/Wayland'da olgun değil.
- Öneri: **DEVAM**, dar kapsamla. Önce izleme deneyimi + yerel kütüphane; altyazı indirme ve senkron ikinci adımda.

## Problem ve hedef kullanıcı
- **Problem:** Linux'ta "dosyalarımı klasörden seç, kapaklarla düzgün bir rafta gör, kaldığım yerden devam et, altyazıyı düzelt" akışı tek bir masaüstü uygulamasında yok. Kullanıcı ya çirkin/eski arayüzlere (VLC, SMPlayer) katlanıyor ya da yerel arşivi için bir medya sunucusu (Jellyfin/Plex) kurup işletiyor.
- **Hedef kullanıcı (birincil):** Proje sahibi. Linux masaüstünde (muhtemelen Wayland) diskteki film/dizi arşivini izleyen, görselliğe önem veren bir kişi.
- **İkincil:** Aynı ihtiyacı olan ve Flathub'dan "sunucusuz Infuse" arayan Linux kullanıcıları. Bu kitle küçük ama ilgi gösteriyor: AlternativeTo'da Infuse alternatifleri listesinde Linux + mpv + kütüphane üçünü birden karşılayan bir uygulama bulunamadı ([AlternativeTo](https://alternativeto.net/software/infuse/)).

## Mevcut çözümler / rakipler
| Ürün | Ne yapıyor | Güçlü | Zayıf (bu fikre göre) | Fiyat/Model | Kaynak |
|---|---|---|---|---|---|
| **VLC** (3.x; 4.0 hâlâ beta/nightly) | Her şeyi oynatan klasik player | Codec desteği, olgunluk | Arayüz eski. 4.0'daki yeni arayüz ve medya kütüphanesi yıllardır geliyor; Temmuz 2026 itibarıyla beta sadece Apple'da | Ücretsiz, GPL/LGPL | [Galaxus](https://www.galaxus.ch/en/page/open-source-tip-vlc-the-player-for-just-about-anything-43212), [It's FOSS](https://itsfoss.com/news/vlc-4-features/) |
| **mpv** (CLI) | Minimal, script'lenebilir player motoru | En iyi oynatma kalitesi, Lua script, gömülebilir (libmpv) | Bilerek arayüzsüz; kütüphane yok | Ücretsiz, GPLv2+ / LGPL seçeneği | [mpv Copyright](https://raw.githubusercontent.com/mpv-player/mpv/master/Copyright) |
| **Haruna** (KDE) | Qt/QML + libmpv player | Modern Qt arayüzü, klasörden playlist, A-B loop, çift altyazı, seek önizleme, Flathub | Film/dizi kütüphanesi, kapak, metadata yok; altyazı indirme yok | Ücretsiz, açık kaynak | [apps.kde.org](https://apps.kde.org/haruna/), [Haruna 1.5 blog](https://haruna.kde.org/blog/2025-09-30-haruna-1.5/) |
| **Celluloid** | GTK4/libadwaita + libmpv player | GNOME'a uyumlu, sade | Kütüphane yok, izleme araçları sınırlı | Ücretsiz, GPL | [Celluloid README](https://raw.githubusercontent.com/celluloid-player/celluloid/master/README.md), [It's FOSS](https://itsfoss.com/news/celluloid-0-24-release/) |
| **Clapper** | GTK4 + GStreamer player | Wayland/X11, VA-API/NVDEC, adaptif arayüz | Kütüphane yok; gelişmiş araçlar az | Ücretsiz, açık kaynak | [GitHub](https://www.github.com/Rafostar/clapper), [MakeTechEasier](https://maketecheasier.com/clapper-gnome-media-player-linux/) |
| **Jellyfin Desktop** (eski JMP; 2.0, Ara 2025) | Jellyfin sunucusu için masaüstü istemci (Qt6 + MpvQt + WebEngine) | Zengin kütüphane, metadata, devam etme, mpv kalitesi | **Sunucu şart**; arayüz web tabanlı; tek başına yerel player değil | Ücretsiz, açık kaynak | [AlternativeTo haberi](https://alternativeto.net/news/2025/12/jellyfin-desktop-2-0-launches-with-rebranding-qt-6-upgrade-and-fresh-features), [Flathub](https://flathub.org/apps/org.jellyfin.JellyfinDesktop) |
| **Kodi** | Tam medya merkezi, scraper'lı kütüphane | Kütüphane, metadata, eklentiler | 10-foot (TV) arayüz, masaüstünde ağır; dosya adlandırmaya hassas | Ücretsiz, GPLv2+ | [Kodi wiki](https://kodi.wiki/view/Kodi), [opensource.com](https://opensource.com/article/19/1/manage-your-media-kodi) |
| **Plex** (HTPC / Desktop) | Sunucu + istemci ekosistemi | Cilalı arayüz, metadata | Sunucu şart; 29.04.2025'ten beri uzaktan izleme ücretli; yerelde bile "remote pass" uyarısı alan kullanıcı şikâyetleri var | Freemium (Plex Pass) | [Plex destek](https://support.plex.tv/articles/requirements-for-remote-playback-of-personal-media/), [Forum](https://forums.plex.tv/t/local-play-requires-plex-pass/920363) |
| **Stremio** (v5, Linux'ta Flatpak) | Eklenti tabanlı streaming "hub" | Şık arayüz, kütüphane senkronu, GTK4+libmpv kabuk | Odak streaming/eklentiler; yerel arşiv yönetimi zayıf | Ücretsiz (hesap) | [AlternativeTo](https://alternativeto.net/news/2025/6/stremio-v5-beta-for-linux-released-on-flathub-with-flatpak-support) |
| **Infuse** | Yerel/ağ/bulut kaynaklı kütüphane + player | **Hedef deneyimin ta kendisi:** TMDB metadata, kapaklar, koleksiyonlar, OpenSubtitles tek tık | **Sadece Apple** (iOS/tvOS/macOS/visionOS) | Pro: 1,99 $/ay, 16,99 $/yıl, 99,99 $ ömür boyu | [firecore.com/infuse](https://firecore.com/infuse) |
| **IINA** (macOS) | Swift ile yazılmış mpv frontend | Modern macOS arayüzü, JS eklenti sistemi, OpenSubtitles eklentisi | Sadece macOS; kütüphane yok | Ücretsiz, GPLv3 | [iina.io](https://iina.io/), [Wikipedia](https://wikipedia.com/wiki/IINA) |
| **mpv.net / MPC-HC** (Windows) | Windows'a özel klasik player'lar | Hafif, güçlü kısayollar | Linux yok; kütüphane yok | Ücretsiz | [Wikipedia (mpv frontend listesi)](https://www.wikipedia.com/wiki/Mpv_(media_player)) |

**Boşluk değerlendirmesi** ("güzel arayüz + sunucusuz yerel kütüphane + gelişmiş izleme"):
- Infuse üçünü de karşılıyor ama Linux'ta yok.
- Haruna "güzel + gelişmiş izleme" tarafına en yakın Linux uygulaması; kütüphanesi yok.
- Jellyfin, Plex ve Kodi kütüphaneyi karşılıyor ama ya sunucu istiyor ya da masaüstü dışı bir arayüz sunuyor.
- **Sonuç:** Linux'ta "sunucusuz Infuse" boşluğu gerçekten var. Rakipler yeterince yakın olsa da (Haruna'ya kütüphane eklemek, Jellyfin kurmak) hiçbiri doğrudan bu deneyimi vermiyor.

## Farklılaşma fırsatı
1. **Sunucusuz yerel kütüphane:** Klasör ekle, tara, TMDB'den eşleştir, kapak rafı ve "İzlemeye devam et" satırı. Jellyfin/Plex kurmaya gerek kalmaz.
2. **Masaüstü öncelikli modern arayüz:** Kodi'nin TV arayüzü yerine pencere ve fare/klavye için tasarlanmış, Infuse benzeri görsel dil.
3. **İzleme araçları tek yerde:** A-B tekrar, ince hız ayarı, altyazı gecikme ayarı ve (ileride) otomatik senkron (ffsubsync) ile OpenSubtitles araması. Bunlar mpv'de script'lerle dağınık halde var, tek arayüzde birleştirilmemiş.
4. **mpv oynatma kalitesi:** Motoru yeniden yazmaya gerek yok; asıl değer arayüz ve kütüphane katmanında.

## Teknik fizibilite

### Oynatma motoru
| Seçenek | Durum | Değerlendirme |
|---|---|---|
| **libmpv (render API)** | Olgun. Haruna, Celluloid, Jellyfin Desktop, IINA, Stremio kullanıyor | **Önerilen.** Codec, hwdec, altyazı (libass), A-B loop (`ab-loop-a/b`), hız, `sub-delay` hazır geliyor. mpv belgeleri `wid` ile pencere gömme yerine render API'yi öneriyor ([render.h](https://docs.rs/crate/radiance-libmpv-sys/3.1.0/source/include/render.h)) |
| **GStreamer** | Olgun. Clapper kullanıyor; GTK4 `gtk4paintablesink` var | Uygulanabilir ama A-B, gelişmiş altyazı gibi özellikleri elle kurmak gerekir; codec için ek plugin paketleri lazım ([Clapper](https://www.github.com/Rafostar/clapper), [gtk4 sink](https://gstreamer.freedesktop.org/documentation/gtk4/index.html)) |
| **FFmpeg'i doğrudan kullanmak** | Mümkün | **Önerilmez.** A/V senkronu, hwdec, altyazı render ve seek mantığını sıfırdan yazmak gerekir; tek geliştiricinin projesi için aylar sürer |

### UI framework + libmpv gömme
| Seçenek | libmpv entegrasyonu | Wayland / hwdec | Değerlendirme |
|---|---|---|---|
| **Qt6 / QML (C++)** | **MpvQt** (KDE, BSD-3): libmpv'yi QtQuick öğesi olarak sarıyor ([duyuru](https://mail.kde.org/pipermail/kde-devel/2023-July/001915.html), [README](https://lxr.kde.org/source/libraries/mpvqt/README.md)) | Haruna ve Jellyfin Desktop 2.0 aynı yolu üretimde kullanıyor. wlroots'ta hwdec sorunu raporu var ([KDE bug 488697](https://bugs.kde.org/show_bug.cgi?id=488697)) | **Önerilen.** QML animasyon ve özel tasarım için çok uygun ("Infuse görünümü" verilebilir); yolu kanıtlanmış |
| **GTK4 / libadwaita (C, Rust, Vala)** | GtkGLArea + render API (Celluloid deseni). Rust'ta `mpv-engine` crate'i bu deseni uyguluyor ([docs.rs](https://docs.rs/crate/mpv-engine/0.1.0)) | Çalışıyor. GTK4 keyfi Wayland yüzeyi gömmeye izin vermiyor, bu yüzden render API şart ([GStreamer forumu](https://discourse.gstreamer.org/t/embedding-gstreamer-into-wayland-window/3661)) | İyi alternatif. GNOME'a uyumlu ama libadwaita görsel dili kısıtlıyor; "özel, sinematik" bir arayüz için Qt daha esnek |
| **Flutter (media_kit)** | media_kit, libmpv tabanlı ve Linux'u destekliyor ([GitHub](https://github.com/alexmercerind/media_kit/)) | Linux'ta render yolu (texture kopyası) ve hwdec performansı doğrulanamadı | İkinci aday. Arayüz yazmak hızlı ve çapraz platform; ancak Linux masaüstü entegrasyonu Qt kadar olgun değil |
| **Tauri** | `tauri-plugin-libmpv`: Linux "deneysel", README'ye göre **pencere gömme çalışmıyor** ([README](https://docs.rs/crate/tauri-plugin-libmpv/0.3.2/source/README.md)) | WebKitGTK + şeffaf pencere hilesi gerekiyor; AppImage'da Wayland çökme raporu var ([dev.to](https://dev.to/fengzeng/fixing-wayland-crashes-in-tauri-appimage-linuxdeploy-gtk-issue-1381)) | **Önerilmez** (Linux öncelikli olduğu için) |
| **Electron** | mpv.js (Pepper plugin) 2024'ten beri güncellenmiyor, `no-sandbox` istiyor ve Linux'ta Electron'un libffmpeg'i ile sembol çakışması uyarısı var ([GitHub](https://github.com/Kagami/mpv.js)) | Alternatif olarak ayrı mpv penceresi ya da IPC ile kontrol mümkün, ama gerçek gömme yok | **Önerilmez** |

**Zor kısımlar:**
- Wayland'da hwdec ile sıfır kopyalı render, GPU ve compositor'a göre değişiyor; Haruna'daki VA-API hatası buna örnek. Çözüm olarak `hwdec=auto-safe` kullanılabilir, gerekirse kopyalı hwdec'e (`*-copy`) düşülür. Erken bir teknik spike (1-2 gün) şart.
- Video üstüne şeffaf/blur'lu OSD: QML'de video bir QtQuick öğesi olduğu için kolay; GTK'da da overlay ile yapılabiliyor.
- Dosya adından film/dizi tanıma (`Show.S01E02.1080p...`): Python'daki `guessit` (LGPL) gibi kütüphaneler var; C++'ta basit bir regex katmanıyla başlanabilir. (guessit lisansı bu araştırmada ayrıca doğrulanmadı.)

### Lisans etkileri
- **mpv/libmpv:** Varsayılan derleme GPLv2+. `-Dgpl=false` ile LGPLv2.1+ olur, ama FFmpeg de GPL parçaları olmadan derlenmelidir ([mpv Copyright](https://raw.githubusercontent.com/mpv-player/mpv/master/Copyright), [FFmpeg legal](https://www.ffmpeg.org/legal.html)). Dağıtım paketlerindeki (Flathub, distro) libmpv genelde GPL'dir.
- **Pratik sonuç:** Kişisel ve açık kaynak bir proje için uygulamayı **GPLv3** (ya da GPLv2+) lisanslamak en basit yol; hiçbir sorun çıkarmaz. Kapalı kaynak/ticari düşünülürse LGPL derleme zahmeti ve patent (H.264/HEVC) konuları gündeme gelir. Şu an kapsam dışı.
- **MpvQt:** BSD-3, sorunsuz. **Qt6:** LGPLv3/GPL, açık kaynak için sorunsuz.

### Metadata kaynakları
| Kaynak | Şartlar | Uygunluk |
|---|---|---|
| **TMDB** | Ticari olmayan kullanım için ücretsiz; atıf (logo + "About/Credits" bölümünde) zorunlu; ticari kullanım ayrı yazılı anlaşma ister ([API Terms](https://themoviedb.org/api-terms-of-use), [FAQ](https://developer.themoviedb.org/docs/faq)) | **Birincil kaynak.** Film + dizi + bölüm + görseller. Infuse de bunu kullanıyor |
| **TheTVDB v4** | Ticari şirketlere lisans; açık kaynağa indirim; son kullanıcının 12 $/yıl aboneliğiyle "subscriber-supported" model ([api-information](https://thetvdb.com/api-information), [v4-api](https://github.com/thetvdb/v4-api)) | İlk sürümde gerek yok; TMDB dizi verisi yeterli |
| **OMDb** | Ücretsiz katman: ticari olmayan kullanım için 1.000 istek/gün; üstü bağışla/ücretli ([Zuplo karşılaştırması](https://zuplo.com/blog/2024/10/03/best-movie-api-imdb-vs-omdb-vs-tmdb)) | Opsiyonel (IMDb/RT puanları); ilk sürümde gerek yok |

### Altyazı kaynakları
- **OpenSubtitles.com REST API:** API erişimi ücretsiz ama API key ("consumer") gerekiyor. İndirme kotası: anonim **5/gün**, giriş yapmış ücretsiz hesap **20/gün**, VIP daha fazla; ticari uygulamalar için ayrı "professional" paketler var ([OpenSubtitles yardım](https://opensubtitles.tawk.help/article/about-the-api)). Açıklayıcı bir User-Agent bekleniyor (üçüncü taraf kaynaklar: [phlix plugin](https://packagist.org/packages/detain/phlix-plugin-opensubtitles)). Kesin güncel rate-limit değerleri resmi dokümanda doğrulanamadı.
- **Sonuç:** Kişisel kullanım için 20/gün fazlasıyla yeterli. Kullanıcının kendi OpenSubtitles hesabıyla giriş yapması doğru tasarım.
- **Otomatik senkron:** `ffsubsync` (MIT, Python) sesle hizalama yapıyor ([GitHub](https://github.com/smacke/ffsubsync)); `alass` alternatifi var, lisansı doğrulanamadı ([GitHub](https://github.com/kaegi/alass)). Manuel senkron (sub-delay kısayolları) mpv'de hazır.

## Riskler
| Risk | Olasılık | Etki | Azaltma |
|---|---|---|---|
| Wayland'da hwdec/render sorunları (GPU'ya göre değişir) | Orta | Yüksek | İlk iş 1-2 günlük spike: Qt6 + MpvQt ile 4K HEVC/AV1 dosyasını kullanıcının makinesinde hwdec ile oynat. `auto-safe` + `-copy` fallback |
| Kapsam şişmesi (Infuse'un tüm özellikleri) | Yüksek | Yüksek | Aşağıdaki "ilk sürümde olmayacaklar" listesine sadık kal |
| Dosya adı → TMDB eşleşme hataları | Yüksek | Orta | Elle "eşleşmeyi düzelt" ekranı; dizi için `S01E02` deseni; belirsizse kullanıcıya sor |
| Haruna/VLC 4 aynı boşluğu doldurursa | Düşük-Orta | Düşük | Kişisel proje; kullanıcının kendi ihtiyacı karşılandığı sürece değerli. VLC 4 yıllardır gecikiyor |
| API şartlarının değişmesi (OpenSubtitles kota, TMDB) | Orta | Orta | Kaynakları sağlayıcı arayüzü arkasına koy; metadata'yı yerelde önbellekle; altyazı indirmeyi opsiyonel tut |
| C++/QML'de AI ajan verimliliği (web stack'e göre daha az örnek) | Orta | Orta | Basit katmanlı mimari; iş mantığını (tarayıcı, eşleştirici, DB) UI'dan ayır ve test edilebilir tut |
| Paketleme (Flatpak, libmpv/FFmpeg bağımlılığı) | Orta | Orta | Flathub'da KDE runtime + mpv modülü (Haruna'nın manifestosu örnek alınabilir); ilk sürümde sadece yerel derleme |

## Önerilen kapsam (ilk sürüm için)
**Olacaklar (v0.1, kullanıcının kendisi için kullanılabilir):**
1. libmpv ile oynatma: hwdec, modern overlay kontrolleri, tam ekran, klavye kısayolları.
2. İzleme araçları: hız kontrolü (0.25x-4x, ince adım), A-B tekrar, altyazı/ses izi seçimi, altyazı gecikme ayarı (manuel senkron), harici `.srt` yükleme.
3. Yerel kütüphane: 1+ klasör ekleme, tarama, dosya adından film/dizi ayrıştırma, TMDB'den poster/backdrop/özet çekme ve yerelde önbellekleme (SQLite).
4. Kütüphane arayüzü: Filmler ve Diziler rafları (sezon/bölüm), "İzlemeye devam et" satırı, izlendi işareti.
5. Kalınan yeri hatırlama (dosya başına konum + seçili altyazı/ses izi).
6. Hatalı eşleşmeyi elle düzeltme.

**İlk sürümde OLMAYACAKLAR:**
- OpenSubtitles araması ve otomatik senkron (ffsubsync): v0.2'nin ilk hedefi.
- Ağ paylaşımları (SMB/NFS doğrudan erişim), bulut, streaming, torrent, eklenti sistemi.
- Jellyfin/Plex/Trakt entegrasyonu, çoklu kullanıcı/profil, cihazlar arası senkron.
- Windows/macOS sürümü, Flathub yayını (ilk sürüm yerel derleme ile).
- Müzik/fotoğraf, TV (10-foot) modu, transcoding, DVD/Blu-ray menüleri.
- TVDB/OMDb, trailer, oyuncu sayfaları, koleksiyon düzenleme.

## Öneri: DEVAM / PIVOT / BIRAK
**DEVAM.** Gerekçeler:
- **Boşluk gerçek ve kişisel ihtiyaçla örtüşüyor:** Infuse deneyiminin Linux'ta sunucusuz karşılığı yok (rakip tablosu).
- **Teknik risk düşük-orta ve yönetilebilir:** Oynatma motoru hazır (libmpv). Qt6/QML + MpvQt yolu iki üretim uygulamasında (Haruna, Jellyfin Desktop 2.0) çalışıyor. Asıl iş arayüz ve kütüphane katmanında, ki AI ajanlarla parçalara bölünebilir.
- **Veri kaynakları kişisel/açık kaynak kullanıma uygun:** TMDB ücretsiz (atıfla), OpenSubtitles 20/gün.
- **Koşul:** Stack seçimi (architecture aşaması) **Qt6/QML + libmpv (MpvQt)** yönünde yapılmalı. Tauri/Electron'dan kaçınılmalı. Mimarinin ilk görevi Wayland + hwdec spike'ı olmalı.

## Varsayımlar
- Kullanıcı Wayland oturumu kullanıyor (modern dağıtımlarda varsayılan); X11 de desteklenecek ama öncelik Wayland.
- Proje açık kaynak (GPL) ve ticari değil. Bu yüzden TMDB'nin ticari olmayan şartı ve mpv/FFmpeg'in GPL derlemesi sorun değil.
- Arşiv yerel diskte ya da sistemin zaten mount ettiği ağ paylaşımında duruyor (uygulama SMB istemcisi olmayacak).
- Dosyalar çoğunlukla standart adlandırmaya yakın (`Film Adı (Yıl)`, `Dizi S01E02`).
- "Modern arayüz" derken GNOME/KDE'nin yerel görünümü değil, Infuse/Plex benzeri özel ve sinematik bir görsel dil isteniyor. Bu yüzden libadwaita yerine QML öneriliyor.

## Açık sorular
1. **Stack tercihi:** Qt6/QML (C++) öneriliyor. C++ ile çalışmak kabul edilebilir mi, yoksa Rust (GTK4 + mpv-engine) ya da Flutter (media_kit) gibi bir dil tercihi var mı?
2. **Görsel yön:** Masaüstü ortamına uyumlu (GNOME/KDE yerel) bir görünüm mü, yoksa Infuse/Plex gibi koyu, poster ağırlıklı özel bir görünüm mü?
3. **Altyazı indirme v0.1'e girsin mi?** Öneri: v0.2. OpenSubtitles hesabın var mı, ya da kullanıcı kendi hesabıyla mı giriş yapsın?
4. **TMDB API anahtarı:** Uygulamaya gömülü tek anahtar mı (açık kaynakta yaygın), yoksa kullanıcı kendi anahtarını mı girsin?
5. **Arşiv nerede?** Yerel disk mi, NAS/SMB mi? (Ağ paylaşımı kapsamı doğrudan etkiler.)
6. **Dağıtım hedefi:** Sadece kendi makinen mi, yoksa ileride Flathub'a yayın da düşünülüyor mu? (Lisans ve paketleme kararlarını etkiler.)
7. **Masaüstü ortamın ve GPU'n** (KDE/GNOME/wlroots; Intel/AMD/NVIDIA)? hwdec spike'ı buna göre planlanacak.

## Kaynaklar
- Infuse: https://firecore.com/infuse
- Infuse alternatifleri: https://alternativeto.net/software/infuse/
- Haruna: https://apps.kde.org/haruna/ , https://haruna.kde.org/blog/2025-09-30-haruna-1.5/
- Haruna Wayland hwdec hatası: https://bugs.kde.org/show_bug.cgi?id=488697
- MpvQt: https://mail.kde.org/pipermail/kde-devel/2023-July/001915.html , https://lxr.kde.org/source/libraries/mpvqt/README.md
- Celluloid: https://raw.githubusercontent.com/celluloid-player/celluloid/master/README.md , https://itsfoss.com/news/celluloid-0-24-release/
- Clapper: https://www.github.com/Rafostar/clapper , https://maketecheasier.com/clapper-gnome-media-player-linux/
- Jellyfin Desktop 2.0: https://alternativeto.net/news/2025/12/jellyfin-desktop-2-0-launches-with-rebranding-qt-6-upgrade-and-fresh-features , https://flathub.org/apps/org.jellyfin.JellyfinDesktop
- Kodi: https://kodi.wiki/view/Kodi , https://opensource.com/article/19/1/manage-your-media-kodi
- Plex uzaktan oynatma şartları: https://support.plex.tv/articles/requirements-for-remote-playback-of-personal-media/ , https://forums.plex.tv/t/local-play-requires-plex-pass/920363
- Stremio v5 Linux: https://alternativeto.net/news/2025/6/stremio-v5-beta-for-linux-released-on-flathub-with-flatpak-support
- VLC 4: https://www.galaxus.ch/en/page/open-source-tip-vlc-the-player-for-just-about-anything-43212 , https://itsfoss.com/news/vlc-4-features/
- IINA: https://iina.io/ , https://wikipedia.com/wiki/IINA
- mpv frontendleri: https://www.wikipedia.com/wiki/Mpv_(media_player)
- libmpv render API: https://docs.rs/crate/radiance-libmpv-sys/3.1.0/source/include/render.h
- mpv lisansı: https://raw.githubusercontent.com/mpv-player/mpv/master/Copyright
- FFmpeg lisansı: https://www.ffmpeg.org/legal.html
- mpv-engine (Rust, GTK4): https://docs.rs/crate/mpv-engine/0.1.0
- GTK4'te Wayland yüzeyi gömme kısıtı: https://discourse.gstreamer.org/t/embedding-gstreamer-into-wayland-window/3661
- GStreamer GTK4 sink: https://gstreamer.freedesktop.org/documentation/gtk4/index.html
- tauri-plugin-libmpv: https://docs.rs/crate/tauri-plugin-libmpv/0.3.2/source/README.md
- Tauri AppImage Wayland çökmesi: https://dev.to/fengzeng/fixing-wayland-crashes-in-tauri-appimage-linuxdeploy-gtk-issue-1381
- mpv.js (Electron): https://github.com/Kagami/mpv.js
- media_kit (Flutter): https://github.com/alexmercerind/media_kit/
- TMDB: https://themoviedb.org/api-terms-of-use , https://developer.themoviedb.org/docs/faq
- TheTVDB: https://thetvdb.com/api-information , https://github.com/thetvdb/v4-api
- OMDb (karşılaştırma): https://zuplo.com/blog/2024/10/03/best-movie-api-imdb-vs-omdb-vs-tmdb
- OpenSubtitles API: https://opensubtitles.tawk.help/article/about-the-api , https://packagist.org/packages/detain/phlix-plugin-opensubtitles
- ffsubsync: https://github.com/smacke/ffsubsync ; alass: https://github.com/kaegi/alass

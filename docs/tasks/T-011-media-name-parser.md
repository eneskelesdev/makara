# T-011: MediaNameParser: dosya adından film/dizi ayrıştırma

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-003
- **Bağımlılık:** T-002

## Hedef
Göreli dosya yolundan tür (film/dizi/belirsiz), ad, yıl, sezon ve bölüm çıkaran saf fonksiyonu yaz. US-003'teki
ayrıştırma tablosunun tamamı data-driven birim testi olarak geçmelidir.

## Kabul kriterleri
- [x] `parseMediaPath(relPath)` US-003 tablosundaki 10 örneğin her biri için beklenen tür, ad, yıl, sezon, bölümü üretir (Qt Test data-driven, tablo birebir): `Filmler/Inception (2010)/Inception (2010).mkv`, `The.Matrix.1999.1080p.BluRay.x264.mkv`, `Blade Runner 2049 (2017) [2160p].mkv`, `2001.A.Space.Odyssey.1968.mkv`, `Breaking.Bad.S01E02.720p.mkv`, `Dark/Season 2/Dark - S02E05 - Lost and Found.mkv`, `the.office.us.2x03.mp4`, `Severance (2022)/S01/Severance.S01E01.mkv`, `Dizi Adı/Sezon 1/Bölüm 04.mkv`, `rastgele_video_final2.mp4` → Unknown.
- [x] Ek örnekler testte bulunur ve geçer: `S01E01E02` → ilk bölüm (S1 B1); `Show.Name.s1e5.mkv` (küçük harf, tek haneli); `Movie.Name.2019.2160p.HDR.mkv`; `Film (1999) - Director's Cut.mkv` → ad `Film`, yıl 1999; `Seri/Specials/Seri - S00E03.mkv` → sezon 0; yıl gibi görünen ad (`1917 (2019).mkv` → ad `1917`, yıl 2019).
- [x] Ad normalizasyonu: nokta/alt çizgi boşluğa çevrilir, köşeli/normal parantez içindeki kalite etiketleri (`1080p, 2160p, 720p, x264, x265, HEVC, BluRay, WEB-DL, WEBRip, HDR, DV, AAC, DTS, REMUX, PROPER, REPACK`…) atılır, kelime başları büyük harf yapılmaz ama tamamen küçük harfli adlar baş harf büyütülür (`the office us` → `The Office US`; `US/UK` gibi bilinen kısaltmalar büyük kalır).
- [x] Dizi grup anahtarı `seriesGroupKey` = Türkçe duyarsız normalize edilmiş dizi adı + dizi kök klasörü (dizi klasörü varsa) — aynı dizinin farklı sezon klasörlerindeki bölümler aynı anahtarı alır (test).
- [x] Uzantı/örnek filtresi ayrı saf fonksiyonlardadır: `isVideoFile(name)` yalnızca `mkv, mp4, m4v, avi, mov, webm, ts, m2ts, wmv` (büyük/küçük harf duyarsız) için true; `isSample(name, size)` adında `sample` geçen ve <150 MB dosyalar için true (testli).
- [x] Fonksiyon saf ve hızlıdır: 10.000 yol ayrıştırması ≤1 sn (`perf` etiketli test).

## Teknik notlar
- `src/core/` — yalnızca Qt Core (`QRegularExpression`). Desen sırası: (1) `SxxEyy`/`sxey`, (2) `NxNN`, (3) klasör yapısı `Season N`/`Sezon N` + `Bölüm NN`/`Episode NN`/`E NN`, (4) film: son 4 haneli yıl (1900-2099) ve öncesi ad.
- Türkçe normalizasyon için `src/core/TextNormalize` (ı/İ/ş/ğ/ç/ö/ü katlama, aksan kaldırma) burada yazılır; T-041 arama da kullanacak.
- Belirsiz durumda Unknown dön; yanlış eşleştirmektense Eşleşmeyenler'e düşmek tercih edilir (US-004).

## Muhtemel dosyalar
- `src/core/MediaNameParser.{h,cpp}`
- `src/core/TextNormalize.{h,cpp}`
- `tests/unit/tst_media_name_parser.cpp`
- `tests/unit/tst_text_normalize.cpp`

---
## Developer notları
**Ne yapıldı**
- `src/core/MediaNameParser.{h,cpp}`: `ParsedMedia { Kind kind; title; year; season; episode; seriesGroupKey }`
  (mimarideki taslak; `Kind` `enum class`, sırası veri katmanındaki `ParsedKind` ile aynı), `parseMediaPath(relPath)`,
  `cleanMediaTitle(raw)`, `seriesGroupKey(title, rootPath)`, `isVideoFile(name)`, `isSample(name, size)`,
  `kSampleMaxBytes`. Saf, yalnızca Qt Core; desenler `static const QRegularExpression` (reentrant, worker thread'den çağrılabilir).
- Desen sırası görev notlarındaki gibi: (1) `SxxEyy`/`sxey` (`S01.E02`, `S01E01E02` → ilk bölüm), (2) `NxNN`,
  (3) sezon klasörü (`Season N`, `Sezon N`, `S01`, `1. Sezon`, `Staffel/Saison N`, sürüm adı içinde `...S01.1080p`,
  `Specials`/`Özel Bölümler` = 0) + bölüm işareti (`Bölüm 04`, `Episode 4`, `Ep 4`, `E04`, `4. Bölüm`, baştaki sayı
  `04 - Pilot`), (4) film: dosya adındaki **son** 1900–2099 yılı ve önünde boş olmayan ad; dosya adında yıl yoksa
  ebeveyn klasör `Ad (Yıl)` biçimindeyse (Plex düzeni) oradan. Hiçbiri tutmazsa `Unknown` (tüm alanlar boş).
- Girdi önce NFC'ye çevrilir (macOS'tan kopyalanan NFD adlar aynı sonucu verir; test var).
- `src/core/TextNormalize.{h,cpp}`: `fold()` (NFKD, birleşik işaretler atılır, ı/I/İ/i → i, ß→ss, æ→ae, œ→oe, ø→o,
  đ→d, ł→l, Unicode case folding; yerelden bağımsız) ve `foldKey()` (fold + harf/rakam dışı diziler tek boşluk). T-041 aynı
  fonksiyonları kullanabilir.
- `seriesGroupKey` = `foldKey(dizi adı)` + (dizi kök klasörü varsa) `"|"` + kök klasörün kütüphane klasörüne göre yolu,
  ör. `dizi adi|Diziler/Dizi Adı`. Kök klasör: sezon klasörünün ebeveyni; sezon klasörü yoksa dosyanın klasörü, ancak dosya
  adında dizi adı yoksa (`Lost/S01E01.mkv`) ya da klasör adı dizi adıyla aynıysa (`Dark/Dark - S01E01.mkv`). Kategori
  klasörü (`Diziler/Breaking.Bad.S01E01.mkv`) kök sayılmaz → anahtar yalnızca ad. `foldKey` çıktısında `|` olmadığı için
  ayırıcı belirsiz değildir.
- Dizi yılı: dosya adındaki ad sonu yılı (`Doctor.Who.2005.S01E01`) ya da adı aynı olan kök klasörün yılı (`Severance (2022)`).

**Değişen / yeni dosyalar**
- yeni: `src/core/MediaNameParser.h`, `src/core/MediaNameParser.cpp`, `src/core/TextNormalize.h`, `src/core/TextNormalize.cpp`
- yeni: `tests/unit/tst_media_name_parser.cpp`, `tests/unit/tst_text_normalize.cpp`, `tests/unit/tst_media_name_parser_perf.cpp` (`perf` etiketi)
- değişen: `src/CMakeLists.txt` (makara_core kaynakları), `tests/CMakeLists.txt` (3 test)

**Varsayımlar / sapmalar**
- `ParsedMedia::Kind` core'da ayrı tanımlı; `src/data` `ParsedKind`'ı core'a taşımak kapsam dışı. T-012 `ScannedFile`'a
  doldururken 1:1 eşler (`Movie→Movie`, `Episode→Episode`, `Unknown→Unknown` + `UnmatchedReason::ParseFailed`).
  `parsedTitle`/`parsedYear`/`parsedSeason`/`parsedEpisode`/`seriesGroupKey` alanları birebir karşılık gelir.
- `Unknown` için `title` boş (US-003 tablosu "-"); UI'da gösterilecek ad gerekiyorsa T-012/T-029 dosya adını kullanır.
- 150 MB = 150 MiB (157.286.400 bayt) kabul edildi; sınır dahil değil (`size < kSampleMaxBytes`).
- Nokta → boşluk yalnızca ad parçasında hiç boşluk yoksa uygulanır (`Mr. Nobody (2009)` → `Mr. Nobody`; `The.Matrix` → `The Matrix`).
  Alt çizgi her zaman boşluk olur.
- Küçük harfli adlarda baş harf büyütme yerelden bağımsız (`istanbul` → `Istanbul`, Türkçe `İstanbul` değil; dil
  bilinmiyor). Büyük kalan kısaltmalar: US, UK, USA, NZ ve Roma rakamları (ii–xii arası seçilmiş).
- Kalite etiketi listesine görevdeki etiketlere ek olarak `2160p/480p…`, `4k/8k/uhd`, `h264/h.265`, `avc`, `bdrip`, `brrip`,
  `hdtv`, `dvdrip`, `hdrip`, `xvid`, `divx`, `hdr10(+)`, `dovi`, `ac3/eac3`, `dd/ddp5`, `truehd`, `atmos`, `10bit/8bit`
  eklendi; başlıklarda da geçebilen `web`, `extended`, `dual` bilinçli olarak yok.
- Bilinen sınır: yılsız ve sonu yıl gibi biten film adı (`Blade Runner 2049.mkv`) "Blade Runner" / 2049 olur; TMDB
  eşleştirmesi (T-015) yıl tutmazsa Eşleşmeyenler'e düşer. Kalite etiketinden sonra gelen yıl (`Film.1080p.2019`) bulunmaz → Unknown.

**Testler**
- `tst_media_name_parser`: US-003 tablosu (10 satır, birebir), görevdeki 7 ek örnek, 26 ek düzen satırı (Türkçe/NFD,
  büyük harf `DİZİ/SEZON 2/BÖLÜM 10`, Unknown durumları), `cleanMediaTitle` 23 satır, grup anahtarı senaryoları,
  `isVideoFile` 28 satır, `isSample` 8 satır + sınır.
- `tst_text_normalize`: `fold` 12, `foldKey` 7 satır, T-041 eşdeğerlikleri (`isik`/`Işık`, `IŞIK`/`ışık`).
- `tst_media_name_parser_perf` (`perf`): 10.000 yol ≈50 ms (bütçe 1 sn).

**Düzeltme turu 1** (QA FAIL + orkestratör kararları)
- *Sezon sözcükleri dizi adında (QA 1, Major):* `episode()` bölüm işaretinden önceki önekin sonundaki sezon belirtecini
  (`N. Sezon`, `Sezon N`, `Season N`, `Staffel/Saison N`, `SNN`) atar. `Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv` →
  `Dizi Adı` S1 B5, anahtar `dizi adi|Dizi Adı` (tüm sezonlarda aynı). QA'nın 5 kırmızı satırı yeşil.
- *Yılsız film (orkestratör kararı, US-003 tablosunun bilinçli genişletmesi):* dosya adında ve `Ad (Yıl)` klasöründe yıl yoksa,
  temizlenmiş dosya adı ebeveyn klasör adına (`foldKey`) eşitse `Movie`, yıl boş (`Filmler/İstanbul Hatırası/İstanbul Hatırası.mkv`).
  Sezon klasöründe ve extras klasöründe uygulanmaz; `rastgele_video_final2.mp4`, `Inception.mkv`, `Filmler/Inception.mkv` Unknown kalır.
- *Türkçe bölüm düzenleri (QA 3):* (a) sezon klasörü yoksa yalnızca açık bölüm sözcükleri (`Bölüm N`, `Bolum N`, `Episode N`,
  `N. Bölüm`; çıplak `E4`/sayı değil) ve yalnızca dosya dizi klasöründeyse (önekteki ad klasör adına eşit ya da boş) bölüm sayılır;
  sezon önekteki `N. Sezon`/`Season N`'den, yoksa **1 varsayılır** (`Ezel/Ezel 1. Bölüm.mkv` → S1 B1). Not: Türk dizileri bölümleri
  sezonlar boyunca mutlak numaralandırabilir (`Ezel/45. Bölüm`→ S1 B45); TMDB'de sezon 1'de bu bölüm yoksa T-015'in mutlak
  numara eşlemesi gerekebilir (önerilen takip işi). Kategori klasörü (`Diziler/Ezel 1. Bölüm.mkv`) Unknown kalır.
  (b) sezon klasöründe addan sonra gelen en çok 3 haneli sayı bölümdür (`Sezon 1/Ezel - 01.mkv` → S1 B1); 4 hane yıl sayılır.
- *Extras (QA 4):* yeni saf `isExtra(relPath)`: herhangi bir düzeyde `Extras`, `Featurettes`, `Trailers`, `Behind The Scenes`,
  `Deleted Scenes`, `Interviews`, `Sample(s)`, `Ekstralar`, `Fragman(lar)`, `Kamera Arkası` klasörü ya da Plex son eki
  (`-trailer`, `-featurette`, `-behindthescenes`, `-deleted`, `-deletedscene`, `-interview`, `-scene`, `-short`, `-other`,
  ardından isteğe bağlı sayı). `parseMediaPath` bunlar için Unknown döner; **T-012 `isSample` gibi `isExtra`'yı da filtre olarak
  uygulamalı** (Eşleşmeyenler'i şişirmemek için).
- *QA 5 (küçük harfli Türkçe adda `i`→`I`):* düzeltilmedi, bilinen sınır (eşleşmede başlık TMDB'den gelir).
- Kendi testimdeki `Show/Bölüm 04.mkv` → Unknown beklentisi yeni kural (3a) ile çeliştiği için `Bölüm 04.mkv` (klasörsüz) → Unknown
  olarak değiştirildi. `tst_media_name_parser`'a eklenenler: `seasonWordsInFileName` (5), `seasonWordsKeepOneGroup`,
  `yearlessMovie` (10), `turkishEpisodeLayouts` (10), `turkishEpisodeGroupKey`, `extras` (15). QA testlerine dokunulmadı.
- Değişen: `src/core/MediaNameParser.{h,cpp}`, `tests/unit/tst_media_name_parser.cpp`.

**Düzeltme turu 2** (QA yeniden kontrol FAIL; QA testleri değiştirilmedi, 174/174 yeşil)
- *Sayıyla başlayan dizi adları (Major):* sezon klasöründe dosya adı dizi kök klasörünün adıyla (`foldKey`, kelime sınırında)
  başlıyorsa ad önce atılır ve bölüm yalnızca adın **ardında** aranır (bölüm sözcüğü, `N. Bölüm`, addan hemen sonraki ≤3 haneli
  sayı, sondaki sayı). Baştaki sayı kuralı yalnızca dosya adı dizi adıyla başlamıyorsa uygulanır (`24/Season 1/01 - 12-00 AM.mkv`).
  `24 - 01` → B1, `9-1-1 - 01` → B1, `1883 - 01` → B1, `13 Reasons Why - 01` → B1, `3 Body Problem - 02` → B2; ad dışında bir şey
  yoksa (`24/Season 1/24.mkv`) Unknown. SxxEyy/NxNN ve açık bölüm sözcüğü yolları ad içindeki sayılardan etkilenmiyor (testli).
- *`isExtra` yanlış pozitifleri:* extras klasörü yalnızca bir başlık klasörünün içindeyse sayılır: kütüphane kökünde değil,
  genel/kategori klasörünün (aşağıdaki liste) hemen altında değil, altında sezon klasörü yok ve dosya klasörün adını taşımıyor
  (aynı adlı film ya da aynı adlı dizinin SxxEyy bölümü). Plex son eki yalnızca son ekten önceki kısım yıl taşıyorsa
  (`Film (2019)-trailer2`) ya da bir klasörün başlığına eşitse (`Big/Big-trailer`) sayılır; `Big-Short/Big-Short.mkv`,
  `Love-Scene`, `Another-Other` film olarak kalır. *Extras* dizisi ve `Filmler/Kamera Arkası/Kamera Arkası.mkv` artık extra değil.
  **T-012 notu:** yanlış pozitifler giderildiği için T-012 `isExtra` dosyalarını `isSample` gibi kütüphane dışında tutmalı
  (Eşleşmeyenler'e de eklememeli).
- *Genel klasör adları yılsız film olmuyor:* yılsız film kuralı, başlık genel klasör adı listesindeyse (`isGenericFolderName`,
  `foldKey` ile: video(s), videolar, movie(s), film(s), filmler, dizi, diziler, series, tv, tv shows, shows, belgesel(ler),
  documentaries, anime, download(s), indirilenler, desktop, masaüstü, documents, belgeler, new folder, yeni klasör, dcim, camera,
  kamera, tmp, temp, media, medya, sample(s), archive, arşiv, misc, other, diğer, library, kütüphane, home, public, torrents,
  complete(d)), 2'den az harf içeriyorsa, yalnız sayıysa ya da bölüm/sezon gibi okunuyorsa (`Bölüm 9`, `Sezon 1`) uygulanmaz.
  Aynı liste `isExtra`'da kategori klasörü tespiti için kullanılır.
- *`Ad (Yıl)` film klasörü önceliği:* dosya adı kendi klasörünün adıyla aynıysa klasör kuralları (3, 3b) hiç denenmez, doğrudan film
  kuralına gidilir: `Filmler/Episode 50 (2017)/Episode 50 (2017).mkv` → Movie `Episode 50` 2017. Karar: yılsız
  `Filmler/Bölüm 9/Bölüm 9.mkv` ve `Filmler/Sezon 1/Sezon 1.mkv` → **Unknown**.
- *`ParsedMedia::seasonAssumed`:* yalnızca sezon klasörü, SxxEyy/NxNN ve önekte `N. Sezon`/`Season N` yokken 1 varsayıldığında
  true (`Ezel/Ezel 45. Bölüm.mkv`). T-015 bayraklı bölümlerde mutlak numara → (sezon, bölüm) eşlemesi yapmalı, eşleyemezse bölüm
  metadata'sını boş bırakmalı (önerilen takip işi). T-012'de `ScannedFile`/DB'ye taşınması gerekiyorsa sütun eklenmeli (şu an
  `media_files`'ta karşılığı yok; T-012/T-015 kararı).
- *Bilinçli olarak yapılmadı:* QA 5 (küçük harfli Türkçe adda `i`→`I`) ve `Show/Season 1/Ocean 11.mkv` → `Ocean` B11 (ayrı grup);
  sezon klasöründe film beklenmediği için bilinen sınır olarak bırakıldı.
- Perf: 10.000 yol ≈100 ms (`isExtra` her ayrıştırmada çalıştığı için 50 → 100 ms; bütçe 1 sn).
- Yeni testler (`tst_media_name_parser`, toplam 210 kontrol): `numericSeriesNames` (15), `yearlessStoplist` (14),
  `movieFolderWins` (5), `extraFalsePositives` (15), `extraFalsePositivesParse`, `seasonAssumed` (10).
- Değişen: `src/core/MediaNameParser.{h,cpp}`, `tests/unit/tst_media_name_parser.cpp`, bu dosya.

**Düzeltme turu 3 (review)** (orkestratör kararıyla istisnai tur; QA testleri değiştirilmedi)
- *[major] Kalite etiketi bölüm numarası sayılıyordu:* sözcük tabanlı bölüm desenleri (`folderEpisodeMarker`, `episodeWord`)
  sayıdan sonra `(?![\p{L}\p{N}])` istiyor (`Bölüm 1080p` artık B1080 değil); ayrıca kural 3 ve 3b bölümü dosya adının
  `preClean` ile köşeli parantezleri ve ilk kalite etiketinden sonrası atılmış hâlinde arıyor (`episodeSearchText`; SxxEyy/NxNN
  etkilenmez). `Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv` → `Dizi` S1B5 (anahtar `dizi|Dizi`), `Ezel/Ezel 1. Bölüm 720p.mkv` → S1B1;
  `2160p`, `x264`, `HDTV`, `WEB-DL`, `Bölüm 5 1080p`, `Episode 5 720p`, `Ezel - 05 720p`, `24 - 03 1080p` testli. Deneme sırası
  değişmedi (sözcük önce, "N. Bölüm" sonra; `Ezel 2019 Bölüm 4` gibi adlarda "N. Bölüm"ün yılı yakalamaması için); her deneme
  listesine "neden bu sıra" yorumu eklendi.
- *[minor] Genel/kategori klasöründen dizi adı:* dosya adında ad yoksa ve ad kök klasörden geliyorsa, klasör `isGenericFolderName`
  ise Unknown (`Filmler/Episode 4.mkv`, `Downloads/Episode 4.mkv`, `Videos/S01E01.mkv`, `Downloads/Season 1/E01.mkv`,
  `Diziler/Sezon 1/Bölüm 04.mkv`). Dosya adında ad varsa (`Downloads/Season 1/Show - E01.mkv`) bölüm olarak kalır.
  **Sapma:** stoplist'ten tekil `dizi`, `film`, `video`, `movie` çıkarıldı (yalnız çoğul/kategori biçimleri kaldı); QA'nın
  `Dizi/Sezon 1/Bölüm 1.mkv` → dizi `Dizi` satırları ve tekil adların gerçek başlık olarak kullanılması bunu gerektiriyor.
- *[minor] Koleksiyon filmleri:* kural 3b'de bölüm numarasından sonra 1900–2099 yılı geliyorsa bölüm sayılmaz, film kuralına
  düşülür: `Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.1080p.mkv` → Movie
  `Star Wars Episode 5 The Empire Strikes Back` 1980; yıl bölümden önceyse dizi yılıdır (`Doctor Who 2005 Episode 3` → bölüm).
- *Nit'ler:* kod yorumlarındaki "fix round" geçmişi kaldırıldı (kural açıklamaları kaldı); perf karışımına en pahalı yollar
  (sayıyla başlayan dizi adı, extras klasörü, yılsız film, `N. Sezon N. Bölüm 720p`) eklendi ve her yolun türü ölçüm dışında
  doğrulanıyor: 10.000 yol ≈150 ms (bütçe 1 sn). `isExtra`'nın `parseMediaPath` içinde yeniden split etmesi not olarak kaldı.
- Review'daki ürün önerileri (US-003 tablosunun `docs/02-product.md`'ye işlenmesi, ekstraların Eşleşmeyenler'de ayrı grupta
  tutulması / `UnmatchedReason::Extra`, Unknown dosyada düzeltme diyaloğunun `cleanMediaTitle` ile dolması) PM/T-012/T-030
  kararıdır; bu görevde kod değişikliği yapılmadı (önerilen takip işi).
- Yeni testler (`tst_media_name_parser`, toplam 239 kontrol): `qualityTagAfterEpisode` (17), `qualityTagKeepsOneGroup`,
  `genericFolderSeriesName` (7), `collectionMovies` (4). QA testi 204/204.
- Değişen: `src/core/MediaNameParser.{h,cpp}`, `tests/unit/tst_media_name_parser.cpp`, `tests/unit/tst_media_name_parser_perf.cpp`, bu dosya.

## QA sonucu
**Sonuç:** FAIL (ilk tur; nihai sonuç aşağıda "fix turu 2": PASS)
**Komut:** `ctest --preset dev` → 66/67 (yalnızca `tst_media_name_parser_qa` kırmızı: 135/140 alt kontrol geçti, 5 kalmadı) ·
`ctest --preset dev -L perf -R media` → 1/1 (10.000 yol 54 ms) · `tools/lint.sh` → temiz · `cmake --build --preset dev` → uyarısız.
QA testleri: `tests/unit/tst_media_name_parser_qa.cpp` (`unit` etiketi, `tests/CMakeLists.txt`'e eklendi).

| Kriter | Sonuç | Test |
|---|---|---|
| US-003 tablosu, 10 satır birebir | PASS | `qaProductTable` (bağımsız tekrar; dizi satırlarında grup anahtarı da dolu) |
| Ek örnekler (S01E01E02, s1e5, HDR, Director's Cut, S00, 1917) | PASS | `qaSeriesPatterns`, `qaSceneNames`, `qaNumericNames` |
| Ad normalizasyonu (nokta/alt çizgi, kalite etiketleri, küçük harf → baş harf, US/UK) | PASS | `qaSceneNames` (gerçek sahne adları), `qaTurkishNames` (NFD dahil) |
| `seriesGroupKey`: aynı dizinin farklı sezon klasörleri aynı anahtar | **FAIL** | `qaGroupKeyAcrossSeasons` (12 düzenin 9'u geçer, 3'ü kalır), `qaSeasonWordsNotInTitle` |
| `isVideoFile` / `isSample` (<150 MiB, sınır dahil değil) | PASS | `qaVideoFile` (25 satır), `qaSample` (9 satır) |
| Saf ve hızlı (10.000 yol ≤1 sn) + reentrant | PASS | `tst_media_name_parser_perf` (54 ms), `qaReentrantAcrossThreads` (4 thread) |
| Kenar: yıl sınırları 1900/2099, extras/trailer klasörleri, kamera adları, boş/garip girdi | PASS | `qaYearBounds`, `qaExtrasAndJunk`, `qaLongAndOddInputsDoNotCrash` |

**Bulunan hatalar (önem sırasıyla):**

1. **[Major] Dosya adı sezonu tekrar ediyorsa sezon sözcükleri dizi adına giriyor; sezonlar ayrı dizi olarak gruplanıyor (AC4 ihlali).**
   Türkçe arşivlerde çok yaygın `Dizi Adı N. Sezon N. Bölüm` adlandırması ve İngilizce `Show - Season N - Episode N` bozuk.
   Yeniden üretme: `parseMediaPath("Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv")` ve
   `parseMediaPath("Dizi Adı/Sezon 2/Dizi Adı 2. Sezon 1. Bölüm.mkv")`.
   Beklenen: ikisinde de başlık `Dizi Adı`, anahtar `dizi adi|Dizi Adı` (aynı).
   Gerçekleşen: başlık `Dizi Adı 1. Sezon` / `Dizi Adı 2. Sezon`, anahtar `dizi adi 1 sezon|Dizi Adı` / `dizi adi 2 sezon|Dizi Adı`.
   Aynı hata `Dizi.Adi.1.Sezon.5.Bolum.mkv` ve `Show/Season 1/Show - Season 1 - Episode 5.mkv` (başlık `Show - Season 1`) için de var.
   Etkisi: her sezon ayrı dizi olur (US-004 "aynı dizinin bölümleri tek dizi altında"), TMDB araması `Dizi Adı 1. Sezon` ile
   yapılır ve büyük olasılıkla boş döner, US-020 grup düzeltmesi yalnızca bir sezonu kapsar. Kök neden: `episode()` içinde
   bölüm işaretinden önceki önek (`hit.prefix`) içindeki sezon belirteci (`N. Sezon`, `Season N`, `Sezon N`, `SNN`) atılmıyor.
   Testler: `qaGroupKeyAcrossSeasons` (3 satır), `qaSeasonWordsNotInTitle` (2 satır).

2. **[Orta, ürün kararı gerekli] Yılsız film her zaman Unknown → doğrudan Eşleşmeyenler.** `Inception.mkv`,
   `Filmler/İstanbul Hatırası/İstanbul Hatırası.mkv` → Unknown. Görev notu (film = son yıl; belirsizse Unknown) ve US-003 tablosu
   (`rastgele_video_final2.mp4` → Belirsiz) ile uyumlu, yani T-011 kriterini çiğnemiyor. Ancak US-004 4. kriteri ("yıl yoksa ve birden
   fazla güçlü aday varsa Eşleşmeyenler") ve T-015 `TmdbMatcher`'ın "yıl yok" dalı yılsız filmin TMDB'de aranacağını varsayıyor; bu
   ayrıştırıcıyla o dal filmler için hiç çalışmaz. Kullanıcı arşivinde yılsız film çoksa hepsi elle eşleştirme bekler (dosyalar kaybolmaz:
   US-019 listesi + Oynat). Öneri (PM/mimar kararı): en azından güçlü sinyal olan "dosya adı = ebeveyn klasör adı" (yılsız) durumunda
   `Movie` (yıl boş) dönmek; kök klasördeki tek kelimelik yılsız adlar Unknown kalabilir.

3. **[Düşük-Orta] Türkçe dizilerde sezon klasörsüz/numara biçimli bölümler Unknown.** `Ezel/Ezel 1. Bölüm.mkv` (sezon klasörü yok) ve
   `Diziler/Ezel/Sezon 1/Ezel - 01.mkv` (adın ardından çıplak numara) → Unknown. Görev desen 3'ü sezon klasörü şart koştuğu için
   kriter dışı; Türkçe dizi arşivlerinde yaygın olduğu için kayda değer (T-015/T-029'da Eşleşmeyenler'i şişirir).

4. **[Düşük] Film klasörü içindeki trailer/featurette dosyaları filmin ikinci kopyası olarak ayrıştırılıyor.**
   `Inception (2010)/Inception (2010)-trailer.mkv` ve `... - Behind The Scenes-featurette.mkv` → Movie `Inception` 2010
   (Plex `-trailer`/`-featurette` son ekleri). `Extras/`, `Featurettes/`, `Trailers/` klasörlerindeki dosyalar ise Unknown olup
   Eşleşmeyenler'e düşer. Kriter dışı; T-012'de ya da burada son ek/klasör filtresi düşünülmeli.

5. **[Düşük, kozmetik] Küçük harfli Türkçe adda `i` → `I`:** `istanbul.hatırası.2010.mkv` → `Istanbul Hatırası` (`İstanbul` değil).
   Görünür: eşleşme olmadan (ağ/anahtar yok, US-004 son 2. kriter) kart başlığında ve US-020 düzeltme diyaloğunun ön dolu "ad"
   alanında. TMDB aramasını pratikte etkilemez (TMDB büyük/küçük harf ve aksana duyarsız arar; kütüphane araması `fold` ile
   ı/i/I/İ'yi eşler). Orijinali Türkçe harf içermeyen küçük harfli adlarda (`istanbul hatirasi`) dil bilinmediği için doğru davranış
   belirsiz; büyük harfli girdiler (`İstanbul Hatırası`) korunuyor. Eşleşen öğelerde başlık TMDB'den geldiğinden etkisi sınırlı.

6. **[Bilgi] Kozmetik başlıklar:** `x-men.2000` → `X-men`, `e.t.the.extra-terrestrial.1982` → `E T The Extra-terrestrial`;
   `IMG_2019.mp4` / `holiday 2019.mp4` → Movie (`IMG`, `Holiday`) olup TMDB'ye boşuna sorulur. Geliştiricinin bildirdiği
   `Blade Runner 2049.mkv` ve `Film.1080p.2019.mkv` sınırları doğrulandı (`qaExtrasAndJunk` ikincisini belgeliyor).

### Yeniden kontrol (fix turu 1)
**Sonuç:** FAIL
**Komut:** `ctest --preset dev` → 66/67 (yalnızca `tst_media_name_parser_qa` kırmızı: 167/174; ilk turun 140 kontrolü yeşil,
yeni eklenen 34 kontrolün 7'si kırmızı) · `tst_media_name_parser` 150/150 · perf 10.000 yol 83 ms · `tools/lint.sh` → temiz · derleme uyarısız.
Yeni QA testleri (aynı dosya): `qaRound1Layouts` (33 satır), `qaRound1TurkishGroupKey`, `qaRound1IsExtraFalsePositives` (5 satır).

| Önceki bulgu | Durum |
|---|---|
| 1 (Major) sezon sözcükleri dizi adında, AC4 | **Düzeldi**: `qaGroupKeyAcrossSeasons` 12/12, `qaSeasonWordsNotInTitle` 2/2 |
| 2 yılsız film | Orkestratör kararıyla uygulandı (dosya adı = klasör adı → Movie, yıl yok); sezon/kategori klasöründe Unknown kalıyor (doğrulandı) |
| 3 Türkçe sezon klasörsüz / `Ad - NN` | Düzeldi (`Ezel/Ezel 1. Bölüm`, `Sezon 1/Ezel - 01`; kategori klasörü ve çıplak `E07` Unknown) |
| 4 trailer/featurette | Düzeldi (Plex son ekleri ve extras klasörleri Unknown) |
| 5, 6 | Değişmedi (bilinen sınır) |

Doğrulanan yanlış pozitif yok: `Ocean's 11 (2001)`, `Apollo 13`, `300 (2006)`, `Se7en`, `Season of the Witch (2011)`,
`Sezon/Film (2019).mkv`, `Kamera Arkası (2015).mkv`, `The-Big-Short-2015`, `Something-other.2019`, `Star Wars Episode IV ... (1977)`
doğru Movie; `Dizi - 2019.mkv` (4 hane) yıl sayılıyor.

**Yeni bulgular (önem sırasıyla):**

1. **[Major] Sayıyla başlayan dizi adında, sezon klasöründe `Ad - NN` biçiminde bölüm numarası adın baştaki sayısından alınıyor.**
   Yeni "addan sonra gelen ≤3 haneli sayı" kuralı eski `leadingNumber` kuralından sonra deneniyor; baştaki sayı kazanıyor.
   Yeniden üretme / beklenen → gerçekleşen:
   `24/Season 1/24 - 01.mkv` S1 B1 → **B24** · `9-1-1/Season 1/9-1-1 - 01.mkv` → **B9** · `1883/Season 1/1883 - 01.mkv` → **B1883** ·
   `13 Reasons Why/Season 1/13 Reasons Why - 01.mkv` → **B13** · `3 Body Problem/Season 1/3 Body Problem - 02.mkv` B2 → **B3**.
   Başlık ve grup anahtarı doğru, bölüm sessizce yanlış: T-015 yanlış bölüm metadata'sına bağlar, aynı sezonun tüm dosyaları aynı
   bölüm numarasını alır (sıralama/sonraki bölüm bozulur). US-004 ilkesine (yanlış eşleştirmektense Eşleşmeyenler) aykırı.
   Öneri: önek (ad) dizi klasörü/adıyla eşleşiyorsa sayıyı addan sonra ara; baştaki sayı yalnızca dosya adı sayıyla başlıyor ve
   ad klasör adıyla eşleşmiyorsa (`01 - Pilot`) bölüm olsun. Test: `qaRound1Layouts` (5 satır).

2. **[Orta] `isExtra` gerçek dizi/filmleri yakalıyor; T-012 bunları filtreleyeceği için dosyalar Eşleşmeyenler'de bile görünmez (US-019).**
   - `isExtra("Diziler/Extras/Season 1/Extras - S01E01.mkv")` → true (Ricky Gervais'in *Extras* dizisi, tüm dizi kaybolur).
   - `isExtra("Filmler/Kamera Arkası/Kamera Arkası.mkv")` → true (yılsız `Kamera Arkası` filmi kaybolur; yıllı Plex klasörü doğru).
   - Aynı nedenle yılsız kendi klasöründe `Big-Short`, `Love-Scene`, `Another-Other` (Plex son eki) → Unknown/extra.
   Öneri: extras klasörü yalnızca bir film/dizi klasörünün **alt** klasörüyse say (kütüphane kökü/kategori altındaki ilk düzey ya da
   dosya adı klasör adına eşitse değil); en azından T-012'de extras'ı tamamen atmak yerine Eşleşmeyenler'e düşürmek "dosya kaybolmaz"
   ilkesini korur. Test: `qaRound1IsExtraFalsePositives` (2 satır).

3. **[Düşük] Yılsız film kuralının beklenen yan etkisi: genel klasör adları film oluyor.** `Videos/Videos.mp4`, `Downloads/Downloads.mkv`,
   `New folder/New folder.mkv`, `Yeni Klasör/Yeni Klasör.mkv`, `tmp/tmp.mkv`, `DCIM/DCIM.mp4`, `a/a.mkv`, `1/1.mkv`, `2019/2019.mkv` →
   Movie (yıl yok). Kişisel film arşivinde nadir; risk T-015'te tek güçlü aday çıkarsa yanlış eşleşme. Öneri (T-015): yılsız filmde
   tek aday olsa bile ad tam eşitliği + makul bir eşik; ya da 1-2 karakterlik/yalnız sayı adlar Unknown.

4. **[Düşük] Sezon/bölüm sözcüğü taşıyan film klasörleri bölüm sayılıyor:** `Filmler/Episode 50 (2017)/Episode 50 (2017).mkv` → Episode
   S1 B50 (Plex `Ad (Yıl)` film klasörü olduğu halde), `Filmler/Bölüm 9/Bölüm 9.mkv` → Episode, `Filmler/Sezon 1/Sezon 1.mkv` →
   Episode `Sezon` (anahtar `sezon|Filmler`). Gerçek arşivde nadir. Öneri: `Ad (Yıl)` klasöründe dosya adı = klasör adı ise film kuralı önce gelsin.

5. **[Düşük] Sezon klasöründe adla ilgisiz sayı:** `Show/Season 1/Ocean 11.mkv` → Episode `Ocean` B11 (anahtar `ocean|Show`, ayrı grup).
   Sezon klasöründe film beklenmediği için kabul edilebilir.

**Sezon 1 varsayımı (Türkçe düz numaralı diziler) değerlendirmesi:** `Ezel/Ezel 45. Bölüm.mkv` → S1 B45,
`Muhteşem Yüzyıl/... 139. Bölüm (Final).mkv` → S1 B139. Türk dizileri TMDB'de çoğunlukla sezonlara bölünmüş, dosyalar ise mutlak
numaralı olduğundan B > (TMDB S1 bölüm sayısı) için bölüm bulunamaz; daha tehlikelisi, gerçekten sezon başına numaralanmış ama
sezon klasörü olmayan bir arşivde (`Ezel 3. Bölüm` aslında S2B3) sessizce S1B3'e bağlanır. Ayrıştırma düzeyinde kabul edilebilir
(dosya bilgisi bunu ayırt edemez), ancak T-015 takibi **gerekli**: (a) `ParsedMedia`'ya "sezon varsayıldı" bayrağı (ya da T-012'de
ayrı sütun) eklenmeli, (b) bayraklı bölümlerde TMDB sezon listesinden mutlak numara → (sezon, bölüm) eşlemesi yapılmalı,
(c) eşlenemezse dizi eşleşir ama bölüm metadata'sı boş kalmalı (yanlış bölüm adı yazılmamalı). Şu an `ParsedMedia`'da bu bilgi
yok; T-015 "S1 varsayıldı" ile "dosyada S1 yazıyor"u ayırt edemez.

### Yeniden kontrol (fix turu 2) — nihai sonuç
**Sonuç:** PASS
**Komut:** `ctest --preset dev` → 67/67 · `tst_media_name_parser_qa` 204/204 (önceki 174 + fix turu 2 için 30 yeni kontrol) ·
`tst_media_name_parser` 210/210 · perf 10.000 yol 97 ms (bütçe 1 sn) · `tools/lint.sh` → temiz · derleme uyarısız.
Yeni QA testleri: `qaRound2Layouts` (21 satır), `qaRound2IsExtra` (8 satır), `qaRound2SeasonAssumed`.

| Fix turu 1 bulgusu | Durum |
|---|---|
| 1 (Major) sayıyla başlayan dizi adı → yanlış bölüm | **Düzeldi** (`24`, `9-1-1`, `1883`, `13 Reasons Why`, `3 Body Problem`; ayrıca `24 - 101`, `24 - 2x05`, `24 - 1. Bölüm`, `Dark (2017) - 01`) |
| 2 (Orta) `isExtra` gerçek başlıkları yakalıyor | **Düzeldi** (*Extras*/*Trailers*/*Interviews* dizileri kategori altında ve kökte, yılsız `Kamera Arkası`, `Fragman`, `Big-Short`, `Love-Scene`) |
| 3 genel klasör adları yılsız film | Düzeldi (`Downloads`, `Videos`, `Yeni Klasör` → Unknown) |
| 4 `Episode 50 (2017)` film klasörü | Düzeldi (Movie); `Bölüm 9`/`Sezon 1` yılsız → Unknown |
| Sezon 1 varsayımı | `seasonAssumed` bayrağı eklendi, doğru (yalnız `Ezel/Ezel 45. Bölüm` true) |

İç içe extras (`Inception (2010)/Extras/Deleted Scenes/x.mkv`, kategori altında da) extra sayılıyor; `Masters of Sex` gibi
genel kelime içeren dizi adları etkilenmiyor; `Downloaded`, `Up`, `It`, `Us`, `Her` yılsız kendi klasöründe Movie.

**Kalan bulgular (hepsi engelleyici değil; kabul kriterlerini ve US-003/US-004 kurallarını bozmuyor):**
- *Takip işi (T-012):* `isExtra` dosyalarının kütüphane ve Eşleşmeyenler dışında tutulması US-003'te yazılı değil (yalnızca sample);
  US-019 "hiçbir dosya kaybolmasın" ilkesiyle gerilim var. Yanlış pozitifler artık dar, ama bu bir ürün kararı olarak STATE/PM notuna
  geçmeli.
- *Takip işi (T-015):* `seasonAssumed` bölümlerde mutlak numara → (sezon, bölüm) eşlemesi; eşlenemezse bölüm metadata'sı boş.
  `media_files`'ta sütun yok (T-012 kararı).
- *Bilinen sınır:* stoplist gerçek yılsız başlıkları da Unknown yapar (`Filmler/Camera/Camera.mkv`, `Home`, `Anime`, `Other`) ve yalnız
  sayı olan yılsız adlar Unknown (`Filmler/300/300.mkv`, `1917/1917.mkv`). Sonuç Eşleşmeyenler; yanlış eşleşme yok. Yıllı biçimleri
  doğru Movie.
- *Bilinen sınır:* yılsız, adla ilgisiz dosya `Ad (Yıl)` film klasöründe filmin ikinci dosyası olur
  (`Filmler/Inception (2010)/Trailer.mkv` → Movie `Inception` 2010); ilk turdan beri var.
- *Bilinen sınır (düşük):* dizi klasöründe sezon klasörü olmadan `Extras/` alt klasörü ve içinde bölüm sözcüğü olan dosya
  (`Dizi/Extras/Bölüm 1 Kamera Arkası.mkv`) `Extras` adlı dizinin S1B1'i olur (`seasonAssumed`); TMDB'de *Extras* dizisine
  bağlanabilir. Nadir düzen.
- *Bilinen sınır:* QA 5 (küçük harfli Türkçe `i` → `I`), `Show/Season 1/Ocean 11.mkv` → `Ocean` B11.

### Yeniden kontrol (tur 3, review düzeltmesi)
**Sonuç:** PASS
**Komut:** `ctest --preset dev` → 67/67 · `tst_media_name_parser_qa` 228/228 (önceki 204 + tur 3 için 24 yeni kontrol) ·
`tst_media_name_parser` 239/239 · perf 10.000 yol 146 ms (bütçe 1 sn) · `tools/lint.sh` → temiz · derleme uyarısız.
Yeni QA testleri: `qaRound3Layouts` (23 satır), `qaRound3GroupKeys`.

Doğrulananlar:
- Bölüm işaretinden sonra kalite etiketi: TR (`Dizi 5. Bölüm 1080p`, `- 5. Bölüm [1080p]`, `Dizi.5.Bolum.1080p.WEB-DL`, `Bölüm 05 - 720p`,
  `Dizi - 05 HEVC 10bit`, `Dizi 05 [x265 10bit]`, sezon klasörsüz `Ezel 12. Bölüm 720p`) ve EN (`Episode 3 [1080p]`,
  `.Episode.3.1080p.HEVC`, `03 [1080p]`, `- 03 - 10bit`) doğru sezon/bölüm; sezonlar arası grup anahtarı aynı.
- Kategori klasörü: `Filmler/Episode 4.mkv`, `Diziler/Bölüm 1.mkv`, `Diziler/Sezon 1/Bölüm 1.mkv` → Unknown; tekil `Dizi/Sezon 1/Bölüm 1.mkv`
  hâlâ dizi `Dizi` (US-003 tablosu satır 9 da yeşil).
- Yıllı dizi klasörü (`Doctor Who (2005)`, `(1963)`) bölüm olarak kalıyor, yıl doğru, iki dizi ayrı grup; koleksiyon klasöründeki
  `Star Wars Episode 5 ... 1980`, `Star Wars Episode 4 (1977)`, `Harry Potter Collection/...2005.1080p` → Movie.
- `2012 (2009)` (yıl gibi başlık + kalite etiketi) → Movie `2012` 2009.

**Kalan bulgu (engelleyici değil, bilinen sınır):** başlığın içindeki kalite benzeri sözcük (`4K`) başlığı keser:
`Ultra 4K (2019).mkv` ve `Planet Earth II 4K (2016).mkv` → Unknown (Eşleşmeyenler, kabul edilebilir); ancak
`Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv` → Movie `Ultra`, **yıl yok** (yılsız film kuralı kesilmiş adları eşitliyor). Yanlış
eşleşme riski düşük ama var; ilk turdan beri olan `[48]k` etiket davranışından geliyor, tur 3 değişikliği değil. Öneri (takip): yılsız
film kuralını, kalite etiketiyle kesilmiş klasör adlarında uygulamamak. Diğer bilinen sınırlar tur 2'deki gibi.

## Review sonucu
**Sonuç:** CHANGES_REQUESTED (1 major; düzeltmesi küçük ve yerel)

İncelenen: `src/core/MediaNameParser.{h,cpp}`, `src/core/TextNormalize.{h,cpp}`, 4 test dosyası, iki CMakeLists. Derleme uyarısız
(`ninja: no work to do`). Core kuralına uygun: yalnızca Qt Core; desenler `static const QRegularExpression`, sabit kümeler
`static const QSet/QStringList` (sihirli statik başlatma thread-safe, yalnızca const erişim, detach yok) → worker thread'den
çağrılabilir; QA'nın 4 thread testi bunu doğruluyor. Gizli bilgi, ağ, dosya sistemi erişimi yok. US-003 tablosu ve görevdeki ek
örnekler birebir testli. Aşağıdaki bulgular, derlenmiş `makara_core`'a karşı yazılan küçük bir sonda programıyla yeniden üretildi.

**Bulgular:**
- [major] `src/core/MediaNameParser.cpp:105`, `:139` (+ deneme sırası `:371`, `:382`, `:395`): **"N. Bölüm" ardından kalite
  etiketi gelince bölüm numarası çözünürlükten alınıyor.** `folderEpisodeMarker()` ve `episodeWord()` sayıdan sonra yalnızca
  `(?!\d)` istiyor; bu nedenle `Bölüm 1080p` içindeki `1080` bölüm sayılıyor ve bu desenler `folderEpisodeTurkishOrder()`'dan
  önce deneniyor. Türk dizi arşivlerinde çok yaygın olan `Ad N. Bölüm 720p` adlandırmasında:
  `Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv` → Episode **`Dizi 5`** S1 **B1080**, anahtar `dizi 5|Dizi` ·
  `Dizi/Sezon 1/Dizi 5. Bölüm 720p HD.mkv` → `Dizi 5` B720 · `Dizi/Sezon 1/5. Bölüm 1080p.mkv` → `5` B1080 ·
  `Show/Season 1/Show 5.Bölüm.1080p.mkv` → `Show 5` B1080 · sezon klasörsüz `Ezel/Ezel 1. Bölüm 720p.mkv` → Unknown.
  Neden önemli: bölüm sessizce yanlış oluyor, her bölüm ayrı bir dizi grubuna düşüyor (AC4 ve US-004 "aynı dizinin bölümleri tek
  dizi altında" ilkesi bozuluyor), TMDB `Dizi 5` adıyla aranıyor. Bu, fix turu 1'de düzeltilen bulgunun (sezon sözcükleri dizi
  adında) etiketli karşılığı. Öneri: sözcük tabanlı bölüm desenlerinde (`episodeWord`, `folderEpisodeMarker`) sayı sonrası için
  `(?![\p{L}\p{N}])` kullanılsın (`E05.720p`, `Bölüm 04 - 1080p` etkilenmez), ayrıca `folderEpisodeTurkishOrder()` sözcük-sayı
  desenlerinden önce denensin ya da bölüm aramasından önce kalite etiketleri `preClean` ile atılsın (SxxEyy etkilenmemeli).
  Yukarıdaki 5 yol + `Ezel/Ezel 1. Bölüm [1080p].mkv` (bugün doğru) test satırı olarak eklenmeli.
- [minor] `src/core/MediaNameParser.cpp:432-446`: **dosya adında ad yoksa dizi adı genel/kategori klasöründen alınıyor.**
  `Filmler/Episode 4.mkv` → Episode `Filmler` S1B4 (seasonAssumed), `Downloads/Episode 4.mkv` → `Downloads`,
  `Videos/S01E01.mkv` → `Videos`, `Downloads/Season 1/E01.mkv` → `Downloads`. `isGenericFolderName` zaten var ama burada
  uygulanmıyor; TMDB'de "Downloads" adlı bir dizi bulunursa yanlış eşleşme olur (US-004 ilkesi). Öneri: başlık kök klasörden
  geliyorsa ve `isGenericFolderName` true ise Unknown dönülsün; test satırı eklensin.
- [minor] `src/core/MediaNameParser.cpp:393-405` (kural 3b): **koleksiyon klasöründeki "Episode N" içeren filmler dizi
  bölümü oluyor.** `Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.1080p.mkv` ve
  `Star Wars/Star Wars Episode 4 A New Hope (1977).mkv` → Episode `Star Wars` S1B5 / S1B4 (seasonAssumed). Öneri: kural 3b'de
  bölüm numarasından sonraki kısım bir yıl (1900–2099) taşıyorsa bölüm sayılmasın, film kuralına düşülsün. Sık değil ama
  koleksiyon klasörü yaygın bir düzen.
- [nit] `src/core/MediaNameParser.cpp:490-494`, `MediaNameParser.h:64`: kod yorumlarında "T-011 fix round 1/2" geçmişi var.
  Gerekçe (neden) kalsın, süreç geçmişi görev dosyasına aittir; ileride kural eklerken yorumlar tarihçe yerine kuralı anlatmalı.
- [nit] `tests/unit/tst_media_name_parser_perf.cpp:23-32`: şablonlarda en pahalı yollar (sayıyla başlayan dizi adı →
  `leadingNameLength`, extras klasörü, yılsız film, `N. Bölüm`) yok; ölçüm gerçek bir karışımı temsil etsin diye 3–4 şablon eklenebilir.
- [nit] `src/core/MediaNameParser.cpp:519`: `parseMediaPath` parçaları `join` edip `isExtra`'ya veriyor, `isExtra` yeniden
  NFC + `split` yapıyor; T-012 de `isExtra`'yı ayrıca çağıracak. Bütçe içinde (10k yol ~100 ms), yalnızca not.

**Okunabilirlik / bakım değerlendirmesi:** Kural seti büyük (644 satır) ama izlenebilir: başlıktaki yorum kuralları ve
önceliği sırasıyla anlatıyor, her regex'in üstünde örnekli bir satır var, `parseMediaPath` akışı kısa (SxxEyy/NxNN → "klasör adıyla
aynı dosya" → sezon klasörü → 3b → film). Yeni kural eklemenin doğru yeri belli (bir desen fonksiyonu + ilgili deneme listesine
ekleme). Zayıf nokta: bölüm desenlerinin deneme sırası üç ayrı listeye dağılmış (`:371`, `:382`, `:395`) ve sıra bağımlılığı
(yukarıdaki major) yalnızca testlerle korunuyor; her listenin üstüne "neden bu sıra" yorumu eklenmesi önerilir. Testler veri
güdümlü ve gerçek düzenlerden türetilmiş; yalnızca geçmek için yazılmış test görmedim.

**Sorulan konular hakkında değerlendirme:**
- *Yılsız film = dosya adı klasör adıyla aynı + stoplist:* Doğru ve tutucu bir karar. Hata yönü "Eşleşmeyenler"e düşmek
  (US-004 ilkesine uygun), yanlış eşleşme değil. Stoplist tek yerde, belgeli ve `foldKey` ile karşılaştırılıyor. `Camera`, `Home`,
  `Anime`, `300`, `1917` gibi yılsız gerçek başlıkların Unknown olması kabul edilebilir; bu dosyalar Eşleşmeyenler'de görünür ve
  US-020 ile tek adımda düzeltilir. Bunu kolaylaştırmak için Unknown dosyada düzeltme diyaloğunun ad alanı boş değil
  `cleanMediaTitle(dosya adı)` ile dolmalı (T-029/T-030 notu). US-003 tablosunun genişletilmesi `docs/02-product.md`'ye bir satır
  olarak işlenmeli; yoksa kural ile ürün dokümanı ayrışır.
- *`isExtra` vs US-019:* Ekstraları sessizce atmak, US-003'te yalnızca `sample` için yazılmış bir istisnayı genişletiyor ve
  US-019'un "hiçbir dosya kaybolmasın" amacıyla çelişiyor (yanlış pozitif olursa kullanıcı dosyayı hiçbir yerde göremez). Önerim:
  **kayıt tutulsun, raflarda gösterilmesin, Eşleşmeyenler'de ayrı ve varsayılan kapalı bir "Ekstralar (N)" grubunda listelensin,
  rozet sayısına dahil edilmesin.** T-012: `media_files`'a yazılsın, `UnmatchedReason::Extra` (yeni değer, ya da ayrı bir `is_extra`
  kolonu) ile işaretlensin, TMDB'ye sorulmasın. T-030: grup + "Oynat" (ekstralar oynatılabilir olmalı) + "Eşleştir" (yanlış pozitifi
  kullanıcı düzeltir). US-019'a bir kriter eklenmesi PM kararıdır; bu karar verilene kadar en güvenli yol ekstraları normal
  Eşleşmeyenler'e düşürmektir (dosya kaybolmaz, yalnızca liste kalabalıklaşır). Görev dosyasındaki "T-012 `isExtra` dosyalarını
  kütüphane dışında tutmalı" notu bu kararla değiştirilmeli.
- *`seasonAssumed` ve DB kolonu:* Bayrak doğru tanımlı ve dar (yalnızca hiçbir sezon bilgisi yokken true). Eşleştirme ayrıştırmadan
  ayrı zamanda çalışır (çevrimdışı ilk tarama → sonra eşleştirme, dil değişiminde yenileme, US-020), bu yüzden bilgi kalıcı olmalı.
  Öneri: T-012 yeni bir migration ile `media_files.parsed_season_assumed INTEGER NOT NULL DEFAULT 0` eklesin (diğer `parsed_*`
  alanlarıyla tutarlı). Alternatif (kolonsuz): T-015 `relPath`'i yeniden ayrıştırır; saf ve ucuz ama ayrıştırıcı sürümü değişince
  DB'deki sezon ile bayrak ayrışabilir, önermiyorum.
- *QA'nın kalan sınırları (3–6):* Kabul edilebilir. Hepsi ya Eşleşmeyenler'e düşüyor ya da kozmetik; yalnızca
  `Filmler/Inception (2010)/Trailer.mkv` → ikinci bir `Inception` film kaydı T-012/T-029'da aynı (başlık, yıl, TMDB id) için çoklu
  dosya davranışının tanımlı olmasını gerektiriyor (aşağıda not). Ek olarak bulduğum bilinen sınırlar: `Show/Season 3/Show 302.mkv` →
  B302 (S3E02 değil), aynı kök altında dosya adları farklı yazılmış dizi (`The Office US - S01E01` / `The.Office.S02E01`) iki gruba
  ayrılır. İkincisi US-020'deki "aynı ayrıştırılmış dizi adı + aynı klasör kökü" tanımıyla birebir uyumlu, hata değil.

**Sonraki görevlere aktarılacak notlar:**
- *T-012 (ScanService):* (1) `ParsedMedia::Kind` → `ParsedKind` 1:1, Unknown → `UnmatchedReason::ParseFailed`. (2) Ekstralar için
  yukarıdaki öneri (kayıt tut, raf dışı, Eşleşmeyenler'de ayrı grup); PM kararı gelene kadar sessizce atma. (3) `seasonAssumed` için
  migration. (4) Unknown dosyada `parsed_title` boş; görünen ad dosya adından. (5) Aynı filme bağlanan birden fazla dosya
  (fragman, kopya, CD1/CD2) için davranış tanımlansın; ayrıştırıcı `Ad (Yıl)` klasöründeki yılsız dosyaları o filme bağlıyor.
  (6) `isExtra` + `isSample` çağrı sırası: önce `isVideoFile`, sonra `isSample`, sonra `isExtra` (ucuzdan pahalıya).
- *T-015 (eşleştirme):* (1) `seasonAssumed` bölümlerde TMDB sezon listesinden mutlak numara → (sezon, bölüm) eşlemesi; eşlenemezse
  dizi eşleşir, bölüm metadata'sı boş kalır. (2) Yılsız filmlerde (`year` boş) tek aday olsa bile ad tam eşitliği (fold ile) + eşik;
  aksi halde Eşleşmeyenler. (3) Başlığı kök klasörden gelen dizilerde aynı temkin (minor bulgu düzeltilmezse "Downloads" gibi adlar
  gelebilir). (4) `Blade Runner 2049.mkv` → "Blade Runner"/2049 bilinen sınırı: yıl tutmazsa Eşleşmeyenler'e düşmeli, yıl
  yok sayılarak eşleştirilmemeli.
- *T-020 / T-029 / T-030 (düzeltme diyaloğu, Eşleşmeyenler):* Unknown dosyada diyaloğun ad alanı `cleanMediaTitle(stem)` ile ön
  dolu gelsin (US-020 1. kriter "mevcut ayrıştırma sonucuyla dolu" Unknown için boş kalmasın). Ekstralar grubu kararı T-030'u etkiler.
  US-020 dizi grubu uygulaması `seriesGroupKey`'i olduğu gibi kullanmalı (anahtar `foldKey(ad)|kök yolu`, `|` ayırıcısı güvenli).
- *T-041 (arama):* `TextNormalize::fold/foldKey` kullanılsın. `fold` uzunluk koruyan bir dönüşüm değil (NFKD, `ß`→`ss`, işaret
  atma); arama sonucunda eşleşen kısım vurgulanacaksa katlanmış metindeki konumlar özgün metne doğrudan eşlenemez, ayrı bir
  indeks haritası gerekir.

**Kullanıcının dikkatine:**
- **Ürün kararı (US-019):** ekstra/fragman dosyalarının nasıl gösterileceği. Mevcut not "kütüphane dışında tut" diyor, bu US-019
  "hiçbir dosya kaybolmasın" ile çelişiyor. Öneri: kayıtta tut, raflarda gösterme, Eşleşmeyenler'de rozete sayılmayan ayrı bir
  "Ekstralar" grubunda listele. Karar `docs/02-product.md` US-019'a işlenmeli.
- **US-003 tablosunun bilinçli genişletmesi:** yılsız film yalnızca dosya adı klasör adıyla aynıysa film sayılıyor, ~50 kelimelik
  genel klasör adı stoplist'i (`Camera`, `Home`, `Anime` vb.) ve yalnızca sayıdan oluşan adlar (`300`, `1917`) yılsızken
  Eşleşmeyenler'e düşüyor. Ürün dokümanına işlenmeli.
- **Şema değişikliği:** T-012'de `media_files`'a `seasonAssumed` için bir kolon (yeni migration) önerildi.
- Yeni bağımlılık yok; mimari sapma yok (`ParsedMedia::Kind` mimarideki düz `enum` yerine `enum class`, zararsız).

### Yeniden review (tur 3)
**Sonuç:** APPROVE

İncelenen: tur 3 değişiklikleri (`MediaNameParser.cpp`: `folderEpisodeMarker`/`episodeWord` sayı sonrası `(?![\p{L}\p{N}])`,
`episodeSearchText`, `episodeInSeasonFolder`/`episodeWithoutSeasonFolder` deneme sırası yorumları, sonda yıl → film kontrolü,
`episode()` içinde genel klasör kontrolü, stoplist'ten tekil adların çıkarılması; perf karışımı). `ctest -R "media_name|text_normalize"`
yeşil, derleme uyarısız. Önceki sonda yolları yeniden çalıştırıldı.

| Önceki bulgu | Durum |
|---|---|
| [major] `N. Bölüm 1080p` → B1080 | **Düzeldi**: `Dizi/Sezon 1/Dizi 5. Bölüm 1080p` → `Dizi` S1B5 `dizi\|Dizi`; `5. Bölüm 1080p`, `Show 5.Bölüm.1080p`, `Ezel 1. Bölüm 720p` (S1B1, assumed), `Kurtlar Vadisi 100. Bölüm 720p` (S1B100) doğru. SxxEyy yolu etkilenmemiş (`Dark - S02E05 - Lost and Found` doğru). |
| [minor] genel klasörden dizi adı | **Düzeldi**: `Filmler/Episode 4`, `Videos/S01E01` → Unknown. |
| [minor] koleksiyon filmleri | **Düzeldi**: `Star Wars/...Episode.5...1980` → Movie; yıl bölümden önceyse dizi yılı (`Ezel 2019 Bölüm 4` → bölüm, yıl 2019). |
| [nit] yorumlarda tur geçmişi, perf karışımı | Düzeldi (perf ~150 ms / 10k, bütçe 1 sn). |
| [nit] `isExtra` yeniden split | Bilinçli olarak bırakıldı; kabul. |

**Tur 3 sonrası notlar (hiçbiri engelleyici değil):**
- [minor, takip işi] QA'nın kalan bulgusu `Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv` → Movie `Ultra`, **yıl yok**: doğruladım.
  Kök neden ilk turdan beri var: `preClean` ilk kalite etiketinden (`4K`) sonrasını kesiyor, bu yüzden klasördeki `(2019)` de gidiyor ve
  yılsız film kuralı kesik adları eşitliyor. Risk: T-015 yılsız `Ultra` ile tek adayı yanlış bağlayabilir. Engelleyici değil:
  T-015 notundaki "yılsız filmde ad tam eşitliği + eşik" kuralı bunu büyük ölçüde karşılar. Kalıcı düzeltme için takip işi önerisi
  (küçük, `src/core`): kalite etiketi kesmesi, kendisinden sonra bir yıl geliyorsa uygulanmasın (yıldan önceki `4K`/`HDR` başlığın
  parçasıdır) ve/veya yılsız film kuralı etiketle kesilmiş klasör adlarında uygulanmasın. Yeni bir T-0xx olarak ya da T-015'e ek
  kriter olarak backlog'a girmeli.
- [nit, bilinen sınır] köşeli parantez içindeki bölüm numarası (`Show/Season 1/Show [05].mkv`, `[01] Pilot.mkv`) Unknown. Tur 3
  öncesinde de böyleydi (gerileme değil); Eşleşmeyenler'e düşer. `[Grup] Show - 05 [1080p]` anime düzeni doğru çalışıyor.
- [nit, kabul edilen sapma] stoplist'ten tekil `dizi/film/video/movie` çıkarıldı: `Video/S01E01.mkv` → dizi `Video`,
  `Film/Film.mkv` → yılsız film `Film`. US-003 tablosunun 9. satırı (`Dizi Adı/...`) ve QA'nın `Dizi/Sezon 1/Bölüm 1` satırları bunu
  gerektiriyor; risk düşük, T-015'teki ad eşitliği + eşik kuralı kapsar.

**Önceki "Sonraki görevlere aktarılacak notlar" ve "Kullanıcının dikkatine" maddeleri aynen geçerli** (ekstralar/US-019 ürün kararı,
US-003 genişletmesinin ürün dokümanına işlenmesi, `seasonAssumed` migration'ı, Unknown dosyada diyaloğun `cleanMediaTitle` ile
dolması). Ek olarak T-015'e: kalite etiketiyle kesilmiş yılsız başlıklar (`Ultra`) için temkin.

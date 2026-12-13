# T-016: Ana sayfa v1: kurulum/boş durum, tarama ilerlemesi, öne çıkan alan, Son eklenenler

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-005, US-002 (boş durum), US-003 (ilerleme), US-004 (yer tutucu)
- **Bağımlılık:** T-009, T-015

## Hedef
Batch 3'ün denenebilir çıktısı: boş kütüphanede kurulum ekranı (S-01), klasör eklenince tarama ilerlemesi, ardından
öne çıkan alan ve TMDB posterleriyle dolan "Son eklenenler" rafı. Poster bileşeninin temel hali burada yazılır; hover/odak
ve rozet durumları T-018'de tamamlanır.

## Kabul kriterleri
- [ ] Kütüphanede klasör yokken ana sayfa S-01 kurulum ekranını gösterir: açıklama, TMDB adımı (anahtar varsa "tamam" durumu, yoksa "Anahtarı gir" → Ayarlar > TMDB), "Kütüphane klasörü ekle" butonu (klasör seçici → FolderService.addFolder); hatalar toast olarak (`err_folder_dup`, `err_folder_read`).
- [ ] Tarama sürerken ilerleme kartı "N / M dosya" (`scan_progress`, sayılar `Fmt.count`) ve "şu ana kadar N öğe eklendi" (çoğul) görünür; üst çubukta durum hapı görünür, bitince kaybolur.
- [ ] Kütüphanede en az bir öğe varken üstte öne çıkan alan: arka plan görseli (yoksa `surface-2→bg-base` gradient), scrim gradient'leri, başlık (hero tipografisi, <1440 genişlikte küçük), yıl, kısa özet (3 satır, elide), "Oynat" ve "Detaylar" butonları. Bu görevde seçim kuralı "Son eklenenler"in ilk öğesi (İzlemeye devam et kuralı T-028'de eklenir).
- [ ] "Son eklenenler" rafı eklenme tarihine göre en yeni 20 öğeyi (film veya dizi; dizi en son eklenen bölümüne göre) 2:3 posterlerle yatay listeler; eşleşmemiş (`unmatched`) öğeler rafta görünmez, `pending` öğeler yer tutucu posterle görünür (DB fixture ile QML testi).
- [ ] Poster v1: görsel (`Image`, `asynchronous: true`, `sourceSize` poster boyutu, `cache: true`) + görsel yoksa yer tutucu (surface-2 zemin, film/dizi ikonu, başlık); tıklanınca `Router.openMovie/openSeries` (detay sayfaları T-020/T-021'e kadar yer tutucu).
- [ ] "Oynat" film için oynatıcıyı (T-005 sayfası) dosyayla açar; dizi için ilk bölümü açar.
- [ ] Sıcak önbellekle 2.000 öğelik DB'de ana sayfa açılışı (QML yüklendi → ilk raf modeli dolu) ≤2 sn (`perf` QML testi ya da C++ zamanlaması).
- [ ] Kütüphane boşken ve dolu iken iki dilde 1024×640'ta metinler taşmaz (QML testi: ilgili `Text` öğelerinde `truncated` yalnızca elide izinli olanlarda).

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] Gerçek TMDB anahtarıyla gerçek bir klasör ekle: posterler indirilir, "Son eklenenler" dolar; interneti kapatıp uygulamayı yeniden açınca posterler yine görünür.

## Teknik notlar
- Tasarım: `docs/design/prototype/s01-setup.html`, `s02-home.html` (normal, yükleniyor, tarama, TMDB anahtarı yok). Ölçüler `docs/03-design.md` "Pencere boyutu ve uyarlama" tablosu.
- `Library` singleton'ı (C++) `homeHero`, `recentModel`, `scanState` sağlar; QML yalnızca bağlar. Ayrıntılı modeller T-017'de genişletilir; bu görev `recentModel`'i ve hero'yu yazar.
- Görseller `file://` + `images/` yolu (`AppPaths`).

## Muhtemel dosyalar
- `qml/pages/HomePage.qml`
- `qml/pages/SetupView.qml`
- `qml/components/Hero.qml`
- `qml/components/Poster.qml`
- `qml/components/Shelf.qml`
- `qml/components/ScanProgressCard.qml`
- `src/ui/HomeViewModel.{h,cpp}`
- `src/ui/RecentShelfModel.{h,cpp}`
- `tests/qml/tst_HomePage.qml`
- `tests/support/LibraryFixtureBuilder.{h,cpp}`

---
## Developer notları
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

**Ne yapıldı**
- `LibraryQueries` (`src/library/`): "Son eklenenler" sorgusu. Kapsamı: mevcut, extra olmayan, `matched` ya da `pending` dosyalar. Gruplama: eşleşmiş film `movie_id`'ye, dizi `series_id`'ye, bekleyen film `parsed_title`+`parsed_year`'a, bekleyen bölüm `series_group_key`'e göre. Sıra: `MAX(added_at) DESC, MAX(id) DESC`, en fazla 20. `shelfItemCount()` aynı kümeyi sayar. `firstPlayable()` "Oynat" dosyasını seçer: film için en büyük mevcut dosya; dizi için sezon/bölüm sırasıyla ilk bölüm, özel bölümler (S00) sonda; bekleyen öğeler için parse edilmiş alanlar.
- `RecentShelfModel` (`src/ui/`). Roller: `itemId`, `kind` (movie/series), `title`, `year` (0 = yok), `posterUrl` (`file://…/images/<göreli>`, boşsa ""), `pending`. Satır kimlikleri aynıysa yalnızca `dataChanged` yayılır (eşleştirme posterleri getirdikçe raf kaydırması ve odak korunur), değilse reset.
- `HomeViewModel` QML'e `Library` singleton'ı olarak açıldı (QML_FOREIGN, `UiRegistration.h`).
  - Özellikler: `mode` (setup / preparing / home), `homeHero` (value type), `recentModel`, `itemCount`, `scanning`, `scanState`.
  - Çağrılar: `openRecent(row)`, `openHeroDetails()`, `playHero()` (klasör yolu + `relPath` → `Router.openPlayer`).
  - Yenileme: `FolderService`/`ScanService`/`MatchService` sinyalleri bir QTimer ile tek yenilemede birleştirilir.
  - Mod kuralları C++'ta. Boş kütüphanede tarama başlarsa `preparing` olur, tarama bitince `home` ya da `setup`. Dolu kütüphanede yeniden tarama modu değiştirmez.
- `FolderService.addFromUrlId()`: hata **kimliği** döner (`err_folder_read`/`err_folder_dup`); `errorMessageId()` `QT_TRID_NOOP`, `errorMessage()` bunun üstünde.
- Toast (T-010 aktarılan not): `showMessage(messageId, kind, args, detail)`. Metin `qsTrId(messageId)` + `.arg()` ile bağlamada kurulduğu için açık toast dil değişince çevrilir. `detail` (ör. klasör yolu) ikinci satırda mono yazıyla gösterilir. `AppPage.toastRequested` sinyalini AppShell dinler. `tst_SettingsQa.qml`'deki `expectFail` kaldırıldı.
- QML: `SetupView`, `Hero`, `Poster` (v1), `Shelf`, `ScanProgressCard`, `ScanStatusPill`; `HomePage` yeniden yazıldı (`noKeyBanner` ve hero `header` yuvasında); `TopBar`'a durum hapı eklendi (`Loader`, `Library.scanning` iken). Lucide `play.svg`, `check.svg` eklendi. Theme'e hero/raf/yer tutucu/hap/kurulum ölçüleri eklendi.
- Test desteği:
  - `LibraryFixtureBuilder` (`tests/support/`): DB'ye doğrudan klasör, film, dizi, bölüm ve dosya satırı yazar; `buildMatchedLibrary()` perf testi için büyük kütüphaneyi tek transaction'da kurar.
  - `QmlTestEnvironment`: `addLibraryFolder`, `addShelfItem`, `refreshLibrary`, `writeImage`.

**Değişen / eklenen dosyalar**
- Yeni:
  - `src/library/LibraryQueries.{h,cpp}`, `src/ui/HomeViewModel.{h,cpp}`, `src/ui/RecentShelfModel.{h,cpp}`
  - `qml/components/{Hero,Poster,Shelf,ScanProgressCard,ScanStatusPill}.qml`, `qml/pages/SetupView.qml`
  - `assets/icons/{play,check}.svg`
  - `tests/support/LibraryFixtureBuilder.{h,cpp}`
  - `tests/integration/tst_library_home.cpp`, `tests/integration/tst_home_perf.cpp`, `tests/qml/tst_HomePage.qml`
- Değişen:
  - `src/CMakeLists.txt`, `src/app/AppContext.{h,cpp}`, `src/library/FolderService.{h,cpp}`
  - `qml/CMakeLists.txt`, `qml/Theme.qml`, `qml/AppShell.qml`, `qml/registration/UiRegistration.h`
  - `qml/components/{AppPage,Toast,TopBar}.qml`, `qml/pages/HomePage.qml`
  - `tests/CMakeLists.txt`, `tests/support/QmlTestEnvironment.{h,cpp}`
  - `tests/qml/{tst_Components,tst_Router,tst_SettingsQa,tst_ShellQa}.qml`: Home artık kurulum ekranı gösteriyor; Toast kimlik alıyor.

**Testler**
- `tst_library_home` (integration, 15 test): sıralama ve gruplama, hariç tutulanlar, bekleyen gruplama, 20 limiti, `firstPlayable`, model güncellemeleri, modlar, hero, yönlendirme, `playHero` yolu. Ayrıca sahte TMDB ile uçtan uca: setup → preparing → home, posterler `images/posters/` altında, bir de dolu kütüphanede yeniden tarama.
- `tst_home_perf` (perf): 2.000 öğe / 5.000 dosya. AppContext kurulumu ile HomePage.qml yüklenip raf 20 öğeye dolana kadar geçen süre: ilk çalıştırma ~70 ms, sıcak ~25 ms (bütçe 2.000 ms). Tek yenileme ~8 ms.
- `tst_HomePage` (qml, 21 test, kabuk içinde 1024×640):
  - TR/EN kurulum ekranı, TMDB adımı (tamam / yok → Ayarlar > TMDB), Tab sırası.
  - Hata toast'ları, yol satırı ve dil takibi.
  - `Scanner.scanFolder` ile preparing kartı ve hap, tarama bitince hapın kaybolması.
  - Hero: metinler, backdrop/gradient, scrim'ler; banner varken yerleşim.
  - Raf: sıra, 20 limiti, yer tutucular, Image özellikleri, eşleşmemiş/eksik/extra öğelerin hariç tutulması.
  - Fare ve klavyeyle detay sayfalarına gitme; bekleyen öğede gitmeme.
  - Kompakt ve geniş ölçüler; iki dilde taşma kontrolü; üst çubukta hap için yer.
  - Bileşen testleri.

**Sapmalar / kararlar**
- İlerleme kartı yalnızca `preparing` modunda (boş kütüphanenin ilk taraması) görünür, prototip `s02-home #scanning` ile aynı. Dolu kütüphane yeniden taranırken ana sayfa değişmez; ilerleme yalnızca üst çubuktaki hapta görünür.
- Klasör var ama rafta öğe yoksa (ör. hepsi eşleşmemiş) ve tarama da yoksa kurulum ekranı gösterilir. Eşleşmemiş öğeler için yönlendirme T-03x'te.
- Bekleyen öğe: postere tıklayınca bir şey olmaz (detay sayfası yok); hero'da "Detaylar" gizlenir, "Oynat" çalışır.
- "Oynat", çevrimdışı klasörde de dosyayı açmayı dener; uygun hata T-033'te.
- Durum hapı 1024 px'te tablar ile arama arasındaki boşluğa sığdırılır (`availableWidth`). EN'de boşluk ~193 px, TR'de ~172 px. "412 / 1,380 files" sığar ama 56 px'lik ilerleme çubuğu sığmaz: yer yetmezse önce çubuk düşer, sonra metin elide olur. Geniş pencerede çubuk görünür. Hap tabları hiç sıkıştırmaz.
- Raf kimliği değişince model reset olur ve raftaki odak kaybolabilir; T-017/T-018 iyileştirebilir.
- Poster görseli köşeden kırpılmıyor (yuvarlatma T-018'de). Hero'da "kicker" satırı yok. Yıl `Fmt.count` ile değil düz sayı olarak yazılıyor (yılda binlik ayırıcı olmamalı).
- SetupView'daki "Dosya aç" (spike) düğmesi T-044'e kadar korundu.
- Yeni çeviri kimliği eklenmedi; kullanılan anahtarların hepsi iki `.ts` dosyasında zaten var (`found_so_far` numerus).
- Yeni bağımlılık yok.

**Elle doğrulama**
1. Sahte servislerle: `./build/dev/tests/fake_services --port 8099 &`, sonra `MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf MAKARA_TMDB_BASE_URL=http://127.0.0.1:8099/tmdb/3 MAKARA_TMDB_IMAGE_BASE_URL=http://127.0.0.1:8099/tmdb-img/ MAKARA_TMDB_API_KEY=test-key-0000 ./build/dev/makara`.
   - Kurulum ekranından "Inception (2010).mkv" ve "Breaking.Bad.S01E02.720p.mkv" içeren bir klasör ekle.
   - Beklenen: "Kütüphanen hazırlanıyor" kartı ve üst çubukta hap görünür, ardından hero ve posterli raf gelir.
2. Gerçek TMDB anahtarıyla gerçek arşiv (kabul kriterindeki elle doğrulama):
   - Posterler iner ve raf dolar.
   - İnterneti kapatıp yeniden açınca posterler yine görünür.
   - İlk taramada arayüzün akıcılığını gözle kontrol et (T-012 notu).
3. 1024×640 pencerede tarama sırasında hapın üst çubukta tabları ve arama alanını ezmediğini gözle kontrol et.

**Önerilen takip işi**
- Poster yer tutucusundaki `AppIcon` her örnekte bir MultiEffect kullanıyor (T-008 notu). 20 posterde sorun yok; T-018/T-022 ızgarasında (yüzlerce poster) ölçülmeli.
- Dolu kütüphanede yeniden tarama sırasında ana sayfada da küçük bir gösterge istenirse tasarım kararı gerekir.

**Düzeltme turu 1** (Review: CHANGES_REQUESTED)
- [major] `HomeViewModel::onScanStateChanged`: tarama biterken son grubun bekleyen yenilemesi önce uygulanıyor (`refresh()`, `m_preparing` henüz true). Böylece mod doğrudan preparing → home geçiyor; arada setup yanıp sönmüyor ve raftaki odak kaybolmuyor. `tst_library_home::firstScanPreparesThenMatchesWithPosters` artık `modeChanged` dizisinin tamamını `{preparing, home}` ile karşılaştırıyor.
- [nit] `Toast.qml`: argümanlar tek geçişte yerleştiriliyor (`%N` → `args[N-1]`, `QString::arg(a, b, …)` gibi). İçinde `%2` geçen bir argüman (ör. klasör yolu) artık sonraki argümanı yutmuyor; kullanılmayan yer tutucu olduğu gibi kalıyor. Test: `tst_Components::test_toastArgumentsAreSubstitutedTogether`.
- [nit] `Poster.qml`: `Accessible.focusable` kaldırıldı. Poster kendi başına Tab durağı değil, rafın kendisi tek Tab durağı. Bunun yerine `Accessible.focused: showFocus` ile o anki poster yardımcı teknolojiye bildiriliyor (`tst_HomePage` klavye testi bunu doğruluyor).

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->
**Sonuç:** PASS

**Komut:**
- `cmake --build --preset dev`: uyarısız.
- `ctest --preset dev -j1` → 94/94. QA'dan önce 92/92'ydi; `tst_database_perf` bu çalıştırmada takılmadı.
- `tools/lint.sh` → temiz.
- Doğrudan çalıştırma: `tst_library_home_qa` 8/8, `tst_HomeQa` 10/10.

**QA'nın eklediği testler**
- `tests/integration/tst_library_home_qa.cpp`:
  - Ekleme, tarama ve sahte TMDB eşleştirmesi boyunca arşiv ağacı (boyut, mtime, izin) değişmiyor (NFR-08).
  - Gerçek tarama ve eşleştirme sırasında `HomeViewModel` sinyalleri ve model reset'leri ana thread'de; "foreign thread" logu yok.
  - Bekleyen film ve dizi hero'sunda "Oynat" dosyayı açıyor (dizide S01E01, sonra eklense de). "Detaylar" bir şey yapmıyor.
  - Hatalı `openRecent`/`playHero` çağrıları zararsız.
  - Ulaşılamayan klasörün öğeleri rafta ve hero'da kalıyor.
  - Gösterilecek öğesi olmayan klasörlerde karar 4'ün mevcut davranışı test ile sabitlendi.
- `tests/qml/tst_HomeQa.qml`:
  - TR/EN 1024×640'ta "hazırlanıyor" sayfası gerçek taramayla ve uzun klasör adıyla açıldı. Geliştiricinin taşma testi yalnızca setup/home'u kapsıyordu.
  - Kart büyük sayılarla da sığıyor. Hap tablar ile arama alanı arasında kalıyor.
  - Dolu kütüphane yeniden taranırken ana sayfa değişmiyor; yalnızca hap görünüyor.
  - Bekleyen postere fare, Return ya da Space ile basınca gezinme olmuyor.
  - Hero, raf ve posterlerde `Accessible.name` dolu ve dil değişimini izliyor.
  - Açık toast EN→TR→EN çevriliyor; yol satırı korunuyor.

| Kriter | Sonuç | Test |
|---|---|---|
| S-01 kurulum ekranı: TMDB adımı tamam/yok → Ayarlar > TMDB, klasör ekle, `err_folder_dup`/`err_folder_read` toast | PASS | `tst_HomePage::test_setupScreenWhenTheLibraryIsEmpty`, `test_setupKeyboardOrder`, `test_addFolderErrorsAreToasts`; `tst_HomeQa::test_openToastFollowsLanguageBothWays` |
| Tarama kartı "N / M dosya" (`Fmt.count`) + "şu ana kadar N öğe" (çoğul); üst çubuk hapı, bitince kaybolur | PASS | `tst_HomePage::test_preparingWhileTheFirstScanRuns`, `test_scanProgressCardTexts`, `test_scanStatusPill`; `tst_HomeQa::test_preparingPageFits`, `test_rescanKeepsHomeAndShowsOnlyThePill` |
| Öne çıkan alan: backdrop/gradient, scrim, hero tipografisi (<1440 küçük), yıl, 3 satır özet, Oynat/Detaylar; ilk "Son eklenenler" öğesi | PASS (not 3) | `tst_HomePage::test_heroAndRecentlyAdded`, `test_heroWithoutBackdropUsesTheGradient`, `test_compactAndWideSizes`; `tst_library_home::heroIsTheNewestItem` |
| "Son eklenenler": en yeni 20, dizi en son bölüme göre, unmatched yok, pending yer tutucu (DB fixture + QML) | PASS | `tst_library_home::recentIsNewestFirstAndSeriesByLatestEpisode`, `unmatchedExtrasAndMissingAreNotOnTheShelf`, `pendingFilesAreGroupedLikeMatching`, `recentIsLimitedToTwenty`; `tst_HomePage::test_shelfShowsTheTwentyNewest` |
| Poster v1: `Image` async/sourceSize/cache, yer tutucu; tıklanınca `openMovie/openSeries` | PASS | `tst_HomePage::test_heroAndRecentlyAdded`, `test_posterPlaceholderAndImage`, `test_postersAndDetailsOpenDetailPages`; `tst_HomeQa::test_pendingPostersDoNothing` |
| "Oynat": film dosyası, dizi ilk bölüm | PASS | `tst_library_home::playHeroOpensThePlayerWithTheFile`, `firstPlayableFile`; `tst_library_home_qa::pendingHeroPlaysItsFile`. QML'de Oynat tıklaması test edilmedi; oynatıcı sayfası QML testinde açılamıyor. Bağlantı `HomePage.qml:59` |
| 2.000 öğe, sıcak önbellek ≤2 sn | PASS | `tst_home_perf` (0,7 sn; ölçüm ~25–70 ms) |
| 1024×640 TR/EN taşma yok (boş ve dolu) | PASS | `tst_HomePage::test_nothingCutOffAtMinimumSize`, `test_topBarHasRoomForTheScanPill`; `tst_HomeQa::test_preparingCardFitsAtMinimumSize`, `test_preparingPageFits` |
| Ek: arşive yazılmaz (NFR-08), DB ana thread, çevrimdışı klasör kaydı korunur | PASS | `tst_library_home_qa::archiveIsNeverWritten`, `homeFollowsTheLibraryOnTheMainThread`, `unreachableFolderKeepsItsItems` |
| Elle doğrulama (gerçek TMDB anahtarı, çevrimdışı posterler) | Yapılmadı | Kullanıcıda |

**Geliştirici kararlarının değerlendirmesi**
1. **İlerleme kartı yalnızca boş kütüphanenin ilk taramasında görünür: tutarlı.**
   - `s01-setup #scanning`'de kart ve hap birlikte; `s02-home #scanning`'de yalnızca hap var.
   - US-003 "ilerleme N / M dosya" hapta karşılanıyor.
   - Kart açıkken (`preparing`) öğe olsa da hero gösterilmiyor. AC 3'ün "en az bir öğe varken" ifadesinden küçük bir sapma ama prototip de böyle.
2. **1024 px'te hapın mini çubuğu düşüyor: tasarımdan küçük, kabul edilebilir sapma (zayıflatma değil).**
   - AC yalnızca hapın görünmesini istiyor.
   - Prototip 1024 davranışını tanımlamıyor (HTML'de `flex:none` aramayı ezerdi).
   - Metin sığıyor; uzun klasör adında elide ve tooltip var. Hap tablara ve aramaya binmiyor (QA testi).
3. **Bekleyen öğe tıklaması bir şey yapmıyor, hero'da "Detaylar" gizli: zayıflatma, ama bu görevin AC'sine aykırı değil.**
   - US-005 "tıklanınca detay sayfası açılır" bekleyen öğede karşılanmıyor. Fare veya klavyede geri bildirim de yok; sessizce hiçbir şey olmuyor.
   - Bekleyen öğenin detay kimliği yok; T-018/T-020'de karar gerekir (en azından "eşleşme bekliyor" rozeti).
   - "Oynat" çalışıyor (doğrulandı).
4. **Klasör var ama rafta gösterilecek öğe yok → kurulum ekranı: ürün kararı gerekiyor (bug değil, şüpheli).**
   - Görev AC'si ve US-002 "klasör yokken" diyor. US-005 ("hiç öğe yok → boş durum") ve 03-design ("Boş kütüphane = kurulum") öğe tabanlı. Yani doğrudan çelişki yok.
   - Ancak S-01 "Kütüphanen boş" diyor ve klasör adımını "tamam" göstermiyor. Kullanıcı aynı klasörü tekrar eklemeye yönlendiriliyor ve `err_folder_dup` alıyor.
   - Eşleşmeyen dosyalar (US-003 "Belirsiz → Eşleşmeyenler") aslında kütüphanede, ama kullanıcıya hiçbir yönlendirme yok.
   - Yeniden üretme: `tst_library_home_qa::folderWithNothingDisplayableShowsSetup`.
     1. Yalnızca `rastgele_video_final2.mp4` içeren klasör ekle.
     2. Tarama bitince `mode` setup → preparing → setup olur. Klasör listede durduğu halde kurulum ekranı gelir.
   - Video içermeyen klasörde de aynı. Öneri: product karar versin (ör. klasör adımı "tamam" + "Eşleşmeyenler"e bağlantı ya da boş raflı home).

**Diğer kontroller**
- **Toast:** kimlik + argüman alıyor ve dil değişince çevriliyor. `tst_SettingsQa`'daki `expectFail` kaldırıldı, test geçiyor. Üretim kodunda tek çağıran HomePage, o da kimlik veriyor (testlerdeki serbest metinler `qsTrId` üzerinden aynen görünüyor).
- **Header ve banner:** `AppPage.header` ve `noKeyBanner` korundu; banner hero'nun üstünde (`test_noKeyBannerSitsAboveTheHero`).
- **Klavye ve erişilebilirlik:**
  - Tab sırası: banner, adım düğmeleri, Oynat, Detaylar, raf.
  - Odak halkası görünür; `Accessible.name` dolu.
  - Poster tek başına Tab durağı değil; raf ve oklarla geziliyor (T-018'de genişleyecek).
- **Sihirli değerler:** yeni QML dosyalarında sihirli renk veya sayı yok. Theme eklemeleri proto.css ile uyumlu.
- **i18n:**
  - Handler içi metin ataması ya da `Binding` yok.
  - Tek literal, ilerleme satırındaki `" · "` ayırıcı (`ScanProgressCard.qml:76`). Prototiple aynı; kabul edilebilir, minor.
  - Yıl `String(year)` ile yazılıyor, binlik ayırıcı yok (doğru).
- **DB ve arşiv:** DB yalnızca ana thread'de kullanılıyor; kütüphane klasörüne yazma yok (QA testleriyle doğrulandı).

**Minor gözlemler (FAIL sebebi değil)**
- Eşleşmiş bir filmin/dizinin yeni eklenen dosyası eşleşene kadar `pending` olarak ikinci bir poster oluşturabilir (`LibraryQueries.cpp:28-40`; matched ve pending grupları ayrı). Bu geçici bir durum.
- Raf kimliği değişince model reset ediliyor ve odak kaybolabiliyor (geliştirici notunda var).

**Bulunan hatalar:** Yok (FAIL gerektiren). Karar 4 product kararı için açık soru.

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->
**Sonuç:** CHANGES_REQUESTED (1 major; düzeltmesi birkaç satır)

Kontrol: `cmake --build --preset dev` (iş yok, uyarısız), `tools/lint.sh` temiz, `ctest --preset dev -R "home|Home"` 5/5.

**Bulgular:**
- [major] `src/ui/HomeViewModel.cpp:66-79` (`onScanStateChanged`, `!now` dalı): İlk tarama bitince mod kısa süreliğine
  `setup`'a düşüyor. Son batch'in `scanStateChanged`'i yenilemeyi 0 ms timer'a bırakıyor. Hemen ardından aynı olay
  döngüsü turunda bitiş `scanStateChanged`'i geliyor. O anda `m_preparing = false` yapılıyor ve `mode()` eski `m_itemCount`
  (0) ile hesaplanıyor. Sıra şu: `preparing` → `setup` → (timer) `home`.
  - Doğrulama: `tst_library_home firstScanPreparesThenMatchesWithPosters`, gdb ile `modeChanged`'e breakpoint koyuldu.
    3 emisyon var: 1) `onScanStateChanged:77` (preparing), 2) `onScanStateChanged:77` (setup), 3) `refresh:115` (home).
  - Neden önemli: Ana akışta (ilk klasör ekleme) "Kütüphanen boş" kurulum ekranı bir an görünebilir. Daha önemlisi
    `preparing`'de görünen raf `setup`'ta gizleniyor, yani rafta klavye odağı varsa kesin olarak kayboluyor.
    Ekran okuyucuya da yanlış durum değişimi gidiyor.
  - Test bunu maskeliyor: `tst_library_home.cpp:530-531` yalnızca ilk ve son modu karşılaştırıyor.
  - Öneri: Tarama bittiğinde de başlangıç dalındaki gibi bekleyen yenilemeyi önce uygula.
    `else if (!now) { if (m_refreshTimer.isActive()) refresh(); m_preparing = false; }` (ya da koşulsuz `refresh()`).
    Testte `QCOMPARE(modes, (QStringList{u"preparing"_s, u"home"_s}))` ile tam diziyi sabitle.
- [minor] `src/library/LibraryQueries.cpp:28-40`: Eşleşmiş bir film/dizinin yeni eklenen dosyası eşleşene kadar ayrı
  bir `pending` poster olarak görünüyor (QA notu). Geçici bir durum; otomatik eşleştirme tarama sonrasında koşuyor.
  → T-017'ye not (aşağıda).
- [minor] `qml/components/Poster.qml:96-100`: Bekleyen posterde de `cursorShape: Qt.PointingHandCursor` var ama
  tıklama bir şey yapmıyor (karar 3). Kullanıcıya "tıklanabilir" deyip sessiz kalıyor. → T-018'de rozetle birlikte ele alınmalı.
- [minor] `qml/components/ScanProgressCard.qml:76`: `" · "` ayırıcı literal. Dil bağımsız tipografik ayırıcı,
  prototip de aynı. Kabul edilebilir. İleride `i18n-allow` + gerekçe ile işaretlenebilir (T-048 ifade taraması bunu yakalarsa).
- [nit] `qml/components/Toast.qml:21-26`: `args` sırayla `.arg()` ile uygulanıyor. Kullanıcı verisi içeren bir argüman
  `%2` içerirse sonraki argüman onun içine yerleşir. Şu an argümanlı çağıran yok. T-025 argüman kullanacaksa tek
  çağrıda çok argümanlı `arg(a, b)` eşdeğeri düşünülsün.
- [nit] `qml/components/Poster.qml:31`: `Accessible.focusable: true`, ama poster kendisi odak almıyor (odak `ListView`'da).
  T-018 poster odağını yeniden ele alırken düzelt.
- [nit] `qml/pages/SetupView.qml:209-212`: Anahtar varken "Doğrulandı" (`tmdb_verified`) yazıyor, oysa `hasKey`
  doğrulama anlamına gelmiyor. Prototip ve AC böyle istediği için kabul.

**Düzeltme listesi:**
1. `HomeViewModel::onScanStateChanged`: Tarama bitince, `m_preparing`'i kapatmadan önce bekleyen yenilemeyi uygula.
   Mod ara `setup` olmadan `preparing` → `home` geçsin.
2. `tst_library_home::firstScanPreparesThenMatchesWithPosters`: Mod dizisini tam karşılaştır (`{preparing, home}`).
   İsteğe bağlı: tek dosyalı klasörde de aynı kontrol (sonuç ile bitişin aynı turda geldiği durum).
3. `tst_library_home_qa::folderWithNothingDisplayableShowsSetup` beklentisi (`preparing, setup, …`) değişmemeli. Kontrol et.

**Açık kararlar hakkında görüş:**
- **Karar 4 (klasör var, gösterilecek öğe yok → kurulum ekranı):** Bu görevde düzeltilecek bir bug değil.
  US-005 ("hiç öğe yok → boş durum") ve AC ile uyumlu. Ancak UX açığı gerçek: kullanıcı aynı klasörü yeniden ekleyip
  `err_folder_dup` alıyor ve eşleşmeyenlere yolu yok. Öneri: T-029'a (Eşleşmeyenler sayfası) taşı. Somut iş:
  - Klasör varken kurulum ekranının 2. adımı "tamam" gösterilsin, düğmesi "Klasörleri yönet" olsun (`manage_folders`
    anahtarı i18n.js'te var → `Router.openSettings("library")`).
  - Eşleşmeyen dosya > 0 ise "N eşleşmeyen dosya" (`unmatched_count`, var) bağlantısı Eşleşmeyenler'e gitsin.
  - Yeni metin anahtarı gerekmiyor. Mod kuralı C++'ta kalsın (ör. `HomeViewModel.folderCount` / `unmatchedCount`).
  - Bu sırada T-029'a kadar kullanıcı en azından Ayarlar > Kütüphane'den klasörü görebiliyor.
- **Karar 3 (bekleyen postere tıklama sessiz, hero'da "Detaylar" gizli):** Kabul edilebilir.
  T-018 AC'si zaten `matchPending` → "Eşleşme bekliyor" rozetini (`awaiting_match`) istiyor. Orada şunlar yapılsın:
  - Bekleyen poster için el imlecini kaldır.
  - `Accessible.name`'e durumu ekle ("<başlık>, Eşleşme bekliyor").
  - Tıklama/Enter ya bir şey yapmasın ya da "Oynat"a gitsin; ürün kararıyla seçilsin. Önerim: hiçbir şey yapmasın,
    rozet yeterli geri bildirim.
- **Minor (geçici çift poster):** Bu görevde düzeltme gerekmiyor. T-017 sorguyu genişletirken şu kural eklensin: aynı
  `parsed_title`+`parsed_year` (film) ya da `series_group_key` (dizi) ile eşleşmiş bir dosyası olan bekleyen dosyalar o
  eşleşmiş öğenin grubuna katılsın (ya da raftan düşsün). Regresyon testi eklensin.

**Kullanıcının dikkatine:**
- Yeni bağımlılık yok. Yeni çeviri kimliği yok.
- Toast API'si değişti: `show(messageId, kind)` / `showMessage(messageId, kind, args, detail)` artık **çeviri kimliği**
  alıyor, çevrilmiş metin değil. Dil değişince açık toast da çevriliyor (T-010 notu kapandı). Sonraki çağıranlar
  (T-025) kimlik + `QT_TRID_NOOP` kullanmalı.
- Ürün davranışı (tasarımdan küçük sapmalar):
  - İlerleme kartı yalnızca boş kütüphanenin ilk taramasında görünüyor; dolu kütüphanede yalnızca üst çubuk hapı var.
  - 1024 px'te hapın mini ilerleme çubuğu düşüyor.
  - Klasör var ama gösterilecek öğe yoksa kurulum ekranı geliyor (karar 4, T-029'a önerildi).
- Elle doğrulama (gerçek TMDB anahtarı, çevrimdışı posterler) kullanıcıda.

**Sonraki görevlere notlar:**
- (T-017) Geçici çift poster (bekleyen dosyayı eşleşmiş gruba katma), yukarıdaki kural.
  Raf kimliği değişince model reset ediliyor ve odak kaybolabiliyor: satır ekleme/kaydırma için `beginInsertRows`/`beginMoveRows` düşün.
- (T-018) Bekleyen poster: rozet, el imleci, `Accessible.name` durum eki, `Accessible.focusable` tutarlılığı (karar 3).
  Poster köşe yuvarlatması.
- (T-019) Yer tutucu posterdeki `AppIcon` her örnekte bir `MultiEffect` kullanıyor. Izgarada (yüzlerce poster) ölç;
  gerekirse ikonu önceden renklendirilmiş SVG/`ColorImage` yerine tek paylaşılan efektle çiz.
- (T-029) Karar 4: klasör var ama öğe yok durumunda kurulum ekranında "klasör tamam / Klasörleri yönet" ve
  eşleşmeyenlere bağlantı (`manage_folders`, `unmatched_count`).
- (T-025) Toast kimlik + argüman API'sini kullan. Argümanlarda `%N` enjeksiyonuna dikkat et (nit).

### Yeniden inceleme (tur 1 sonrası)
**Sonuç:** APPROVE

**Kontrol:** `tools/lint.sh` temiz. `ctest --preset dev -R "home|Home|Components"` 6/6. `tst_library_home` 15/15.

**Bulgular:**
- [major → düzeltildi] `src/ui/HomeViewModel.cpp` (`onScanStateChanged`, `!now` dalı): tarama biterken
  (`m_wasScanning`) önce `refresh()` çalışıyor, `m_preparing` hâlâ true.
  - `refresh()` içinde mod preparing → preparing kalıyor, yani emisyon yok. Ardından `m_preparing = false` ile tek
    `modeChanged` (home) geliyor. Mantık doğru.
  - Koşul `m_wasScanning` olduğu için tarama dışı `scanStateChanged`'ler (kuyruk güncellemesi) gereksiz yenileme yapmıyor.
- **Testin düzeltme olmadan başarısız olduğu doğrulandı.** Tek satırlık düzeltme çalışma ağacında geçici olarak geri
  alındı, derlendi ve test çalıştırıldı:
  - `tst_library_home::firstScanPreparesThenMatchesWithPosters` FAIL verdi
    ("Actual (modes) size: 3 / Expected size: 2", `tst_library_home.cpp:531`).
  - Dosya özgün haline döndürüldü; md5 aynı. Yeniden derlendi, 15/15 geçti. Test anlamlı.
- [nit → düzeltildi] `qml/components/Toast.qml`: argümanlar tek geçişte, `%N` → `args[N-1]` olarak yerleşiyor.
  - Argümanın kendi içindeki `%2` dokunulmadan kalıyor; kullanılmayan yer tutucu olduğu gibi duruyor.
  - Değiştirme işlevi kullanıldığı için `$&` gibi özel desenler sorun olmuyor.
  - Test (`tst_Components::test_toastArgumentsAreSubstitutedTogether`) iki durumu da doğruluyor.
- [nit → düzeltildi] `qml/components/Poster.qml:29`: `Accessible.focusable` kaldırıldı, yerine
  `Accessible.focused: showFocus` geldi. `tst_HomePage` bunu doğruluyor.
- Diğer minor bulgular (çift pending poster, pending posterde el imleci, `" · "`) yukarıda belirtilen sonraki
  görevlere (T-017, T-018) bırakıldı. Bu görevi engellemiyorlar.

**Kullanıcının dikkatine:** Önceki maddeler geçerli; yeni madde yok.

## Önceki görevlerden aktarılan notlar

- (T-008 review) `AppIcon` her ikon için bir `MultiEffect` kullanıyor; poster ızgarasında yüzlerce örnekte maliyetli olabilir, ölç.
- (T-010 QA/review, minor) `qml/components/Toast.qml:22-33`: `show()` çevrilmiş metni sabit yazıyor; açık toast dil değişince çevrilmiyor (US-034). Toast'u ilk kullanan görev bu (`err_folder_dup`, `err_folder_read`). Öneri: `show()` metin yerine kimlik + argüman alsın, metin `LanguageManager.revision`'a bağlı kurulsun. Düzelince `tests/qml/tst_SettingsQa.qml:278`'deki `expectFail` satırını kaldır. T-025 de aynı API'yi kullanacak.
- (T-012 review) İlerleme göstergesi `Scanner.scanState` (`running`, `folderName`, `done`, `total`, `queued`) okur; `total` 0 iken belirsiz gösterge. `ScanState`'in `MEMBER` özellikleri QML'den yazılabilir görünüyor (kopya, servisi etkilemez): QML'de yazma.
- (T-012 review, minor) Birikmiş sonuç olayları aynı olay döngüsü turunda art arda birden çok transaction yazabilir (`ScanService.cpp:230-263`); 1.000 dosyada en uzun boşluk 17 ms. Büyük gerçek arşivle ilk taramada arayüz akıcılığını gözle kontrol et.
- (T-014 review) Ana sayfa yeniden yazılırken `AppPage.header` yuvası ve `noKeyBanner` korunmalı; offline/uuid şeritleri de aynı yuvaya girer.
- (T-015 review) Görsel kolonları `images/`'a göreli yol tutar ("posters/abc.jpg"); `ImageCache::absolutePath()` / `imagesDir` ile çöz. Boş değer → yer tutucu. Bekleyen (`pending`) öğe `parsedTitle` + yer tutucu posterle gösterilir (T-015 AC 6'nın UI kısmı).
- (T-015 review) Eşleştirme ilerlemesi için `Matcher.matchState {running, done, total}` hazır.

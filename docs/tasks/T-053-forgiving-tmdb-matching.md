# T-053: Hoşgörülü TMDB eşleştirme

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 7 (T-029'dan sonra, T-030'dan önce)
- **Story:** US-004
- **Bağımlılık:** T-011, T-015
- **Kaynak:** Kullanıcı 2026-12-15: gerçek kütüphanede 13 dosya (5 film, 1 dizinin 8 bölümü) eşleşmiyordu.

## Hedef
Adı doğru okunan ama katı karşılaştırma yüzünden eşleşmeyen dosyalar da bulunsun; emin olunamayan yine sorulsun.

## Kabul kriterleri
- [x] Kesme işareti ve 2-10 arası rakam / Roma rakamı farkı eşleşmeyi engellemez ("Jacobs Ladder", "Part 3"); birebir aynı ad önceliklidir.
- [x] Filmde sonuç yoksa sırayla: sondaki sürüm eki atılmış ad ("... Extended"), aynı yılı taşıyan üst klasörlerin adı, Roma rakamlı ad aranır.
- [x] Ad ve yıl aynıysa diğerlerinden açık ara (10 kat) bilinen kayıt seçilir; yoksa "belirsiz" kalır. Yıl yoksa bu kural işlemez.
- [x] Yılı olmayan dizi, aynı adlı adaylardan yalnız biri kütüphanede varsa ona bağlanır (klasör sırasından bağımsız).
- [x] Var olan kütüphanede otomatik eşleşmeyenler bir kez yeniden denenir; elle düzeltilenler ve ayrıştırılamayanlar değişmez.

## Developer notları
- `TmdbMatcher::titleKey` + `clearLeader` (en az 50 oy ve 10 kat; oy azsa popülerlik en az 10 ve 10 kat), `Decision::tied`;
  `alternativeMovieTitles()` (`MediaNameParser`); `MatchService::searchMovie` / `knownSeries`; şema v5 `0005_rematch_unmatched.sql`.
- `parseMediaPath()` çıktısı değişmedi, `kMediaNameParserVersion` aynı. `TextNormalize::foldKey` da aynı (dizi grup anahtarları saklı).
- Risk: yılsız dizi, kütüphanedeki aynı adlı başka yapıma bağlanabilir (sezon sayısına bakılmaz); düzeltme yolu T-030.
- Testler: `tst_tmdb_matcher`, `tst_media_name_parser`, `tst_match_service`, `tst_database`. `tst_database_perf` (duvar saati) tüm
  set `-j4` ile koşarken bir kez süreyi aştı, tek başına 4/4 geçti (bilinen dalgalanma).
- Elle doğrulama: uygulamayı gerçek TMDB anahtarıyla aç; 13 dosya eşleşmeli (gerçek TMDB yanıtıyla denenmedi).

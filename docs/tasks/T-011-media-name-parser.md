# T-011: MediaNameParser: dosya adından film/dizi ayrıştırma

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-003
- **Bağımlılık:** T-002

## Hedef
Göreli dosya yolundan tür (film/dizi/belirsiz), ad, yıl, sezon ve bölüm çıkaran saf fonksiyonu yaz. US-003'teki
ayrıştırma tablosunun tamamı data-driven birim testi olarak geçmelidir.

## Kabul kriterleri
- [ ] `parseMediaPath(relPath)` US-003 tablosundaki 10 örneğin her biri için beklenen tür, ad, yıl, sezon, bölümü üretir (Qt Test data-driven, tablo birebir): `Filmler/Inception (2010)/Inception (2010).mkv`, `The.Matrix.1999.1080p.BluRay.x264.mkv`, `Blade Runner 2049 (2017) [2160p].mkv`, `2001.A.Space.Odyssey.1968.mkv`, `Breaking.Bad.S01E02.720p.mkv`, `Dark/Season 2/Dark - S02E05 - Lost and Found.mkv`, `the.office.us.2x03.mp4`, `Severance (2022)/S01/Severance.S01E01.mkv`, `Dizi Adı/Sezon 1/Bölüm 04.mkv`, `rastgele_video_final2.mp4` → Unknown.
- [ ] Ek örnekler testte bulunur ve geçer: `S01E01E02` → ilk bölüm (S1 B1); `Show.Name.s1e5.mkv` (küçük harf, tek haneli); `Movie.Name.2019.2160p.HDR.mkv`; `Film (1999) - Director's Cut.mkv` → ad `Film`, yıl 1999; `Seri/Specials/Seri - S00E03.mkv` → sezon 0; yıl gibi görünen ad (`1917 (2019).mkv` → ad `1917`, yıl 2019).
- [ ] Ad normalizasyonu: nokta/alt çizgi boşluğa çevrilir, köşeli/normal parantez içindeki kalite etiketleri (`1080p, 2160p, 720p, x264, x265, HEVC, BluRay, WEB-DL, WEBRip, HDR, DV, AAC, DTS, REMUX, PROPER, REPACK`…) atılır, kelime başları büyük harf yapılmaz ama tamamen küçük harfli adlar baş harf büyütülür (`the office us` → `The Office US`; `US/UK` gibi bilinen kısaltmalar büyük kalır).
- [ ] Dizi grup anahtarı `seriesGroupKey` = Türkçe duyarsız normalize edilmiş dizi adı + dizi kök klasörü (dizi klasörü varsa) — aynı dizinin farklı sezon klasörlerindeki bölümler aynı anahtarı alır (test).
- [ ] Uzantı/örnek filtresi ayrı saf fonksiyonlardadır: `isVideoFile(name)` yalnızca `mkv, mp4, m4v, avi, mov, webm, ts, m2ts, wmv` (büyük/küçük harf duyarsız) için true; `isSample(name, size)` adında `sample` geçen ve <150 MB dosyalar için true (testli).
- [ ] Fonksiyon saf ve hızlıdır: 10.000 yol ayrıştırması ≤1 sn (`perf` etiketli test).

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
<!-- developer doldurur: ne yapıldı, sapmalar, eklenen bağımlılıklar -->

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

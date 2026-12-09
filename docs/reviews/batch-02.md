# Batch 02 Raporu

- **Dal:** batch-02
- **Tarih:** 2026-12-08 – 2026-12-09 (2026-12-08'de kullanım limiti nedeniyle T-008 düzeltme turunda kesildi, 2026-12-09'da devam edildi)
- **Sonuç:** 6/6 görev tamam, 0 blocked

## Bu batch'te ne geldi (kullanıcı gözünden)
- Makara artık bir uygulama kabuğuyla açılıyor: üstte gezinme çubuğu (Ana sayfa, Filmler, Diziler, Eşleşmeyenler, Ayarlar),
  henüz yapılmamış sayfalar için yer tutucular. Esc / Alt+Sol / fare geri tuşu bir önceki sayfaya döner.
- **Ayarlar > Genel:** arayüz dili (Sistem dili / Türkçe / English). Yeniden başlatmadan anında değişir, seçim kalıcıdır.
- **Ayarlar > Kütüphane:** sistem klasör seçicisiyle klasör ekle/kaldır. Her klasörde disk adı, güncel tam yol, durum
  ("Bağlı" / "Bağlı değil" / "Klasör diskte bulunamadı" / "Disk kimliği çakışıyor") ve ayrıntıda disk UUID'si görünür.
- Disk çıkarılınca/takılınca ya da farklı yola bağlanınca durum en geç 5 sn'de güncellenir; farklı yola bağlanan diskte
  "Disk yeni yola bağlandı (önceki: …)" notu çıkar. Çevrimdışı klasörün kaydı asla silinmez.
- Pencere boyutu ve büyütülmüş durumu sonraki açılışta geri gelir.
- Veriler `~/.local/share/makara/library.sqlite` içinde (SQLite); arşive hiçbir şey yazılmaz.
- Batch 1'deki oynatıcı kabuğun içinde çalışmaya devam ediyor (`makara <video>` doğrudan oynatır).
- Henüz tarama, poster, TMDB yok (Batch 3).

## Elle nasıl denerim
```bash
cmake --build --preset dev
```
```bash
./build/dev/makara
```
Kendi profilini kirletmek istemezsen:
```bash
MAKARA_DATA_DIR=/tmp/mk/data MAKARA_CONFIG_DIR=/tmp/mk/conf ./build/dev/makara
```
Disk olaylarını logda görmek için:
```bash
QT_LOGGING_RULES="makara.volume.debug=true" ./build/dev/makara
```

1. **Dil:** Ayarlar > Genel → Türkçe / English arasında geç. Üst çubuk ve ayarlar metinleri anında değişmeli; uygulamayı
   kapatıp aç, seçim korunmalı.
2. **Klasör ekle:** "Elements" diskini tak → Ayarlar > Kütüphane → "Kütüphane klasörü ekle" → diskteki bir klasörü seç.
   Satırda disk adı "Elements", durum "Bağlı" görünmeli. Ayrıntılar'da UUID ve bağlama noktası.
3. **Çıkar/tak:** diski GNOME'dan çıkar → en geç 5 sn'de "Bağlı değil". Tekrar tak → "Bağlı". Kayıt hiç kaybolmamalı.
4. **Farklı yol (isteğe bağlı):** GNOME Disks ile diski başka bir bağlama noktasına bağla → güncel yol değişmeli,
   "Disk yeni yola bağlandı (önceki: …)" notu çıkmalı.
5. **Pencere:** pencereyi büyüt/küçült veya büyütülmüş bırak, kapat, aç → aynı boyut/durum.
6. **Oynatıcı:** `./build/dev/makara <video>` → F ile tam ekran → Esc ya da Alt+Sol → Ana sayfaya dönülmeli ve pencere
   tam ekrandan çıkmalı. Tam ekrandan çıktıktan sonraki **ilk tuş** çalışıyor mu? (Testte bir kez tuş kaçırma görüldü,
   zamanlama olarak teşhis edildi; insan elinde doğrulanması gerekiyor.)
7. **Klavye:** Tab ile tüm sayfalarda gezin; odak halkası hep görünmeli, sayfa odaklanan öğeye kaymalı.

## Görevler
| Görev | Durum | Test | Review | Commit |
|---|---|---|---|---|
| T-046 QML_FOREIGN kayıt + i18n_check kapsamı | done | QA PASS (34/34) | APPROVE | 9ae022a |
| T-006 Veritabanı, göçler, repository'ler | done | QA PASS (41/41) | APPROVE | 0e60d8b |
| T-007 VolumeSource + FolderLocator | done | QA PASS (48/48) | APPROVE | b142ccf |
| T-008 Uygulama kabuğu, Router, bileşenler | done (1 düzeltme turu) | QA FAIL → PASS (54/54, gpu 12/12) | APPROVE | 678932d |
| T-009 FolderService + Ayarlar > Kütüphane + AppContext | done (1 düzeltme turu) | QA FAIL → PASS (59/59) | APPROVE | 6ac0ce8 |
| T-010 Ayarlar iskeleti + arayüz dili | done | QA PASS (63/63) | APPROVE | 6a61d4e |

## Senden karar istediğim noktalar
1. **Veritabanı açılamazsa ne olsun?** Şu an uygulama yalnızca terminale hata yazıp kod 1 ile kapanıyor; masaüstünden
   açan kullanıcı hiçbir şey görmez, `makara <video>` de oynamaz. Öneri: basit bir hata penceresi (sebep + profil yolu)
   ve doğrudan oynatma için DB'siz devam. Bir göreve (örn. T-016 ya da ayrı küçük görev) eklensin mi?
2. **Ürün kararı (story tanımlamıyordu):** bir sekme bölümü her zaman Ana sayfanın üstüne açılıyor; Esc/geri her
   bölümden doğrudan Ana sayfaya döner. Ayarlar içinde bölüm değiştirmek geri geçmişine girmez. Onaylıyor musun?
3. **Tasarım onayı (designer, işi bekletmiyor):** prototipteki sabit değerlerden `tokens.css`'e 52 bileşen token'ı
   eklendi (birebir prototipten); kaynağı olmayan tek değer araç ipucu gecikmesi `600ms`. Ayrıca `Theme.qml`'de
   tokens.css karşılığı olmayan 4 Ayarlar ölçüsü (prototipten). Designer'ın tokenlaştırması önerilir.
4. **Takip görevi önerisi:** `i18n_check` satır satır çalışıyor; birden çok satıra bölünmüş ifadelerdeki çevrilmemiş
   metni kaçırıyor (qmlformat uzun ifadeleri böler). Ekran görevleri yoğunlaşmadan (Batch 3–4) ifade bazlı taramaya
   geçen küçük bir görev eklensin mi?

## Dikkatini istediğim noktalar
1. **Ağ paylaşımları:** GNOME'un dosya yöneticisiyle (gvfs) bağlanan SMB/NFS paylaşımları ve `/tmp` altındaki
   klasörler sistem diskinin kimliğiyle kaydoluyor. NAS kullanacaksan paylaşımı fstab ya da `mount.cifs` ile bağlamak
   "yolla tanınan klasör" kuralının doğru çalışmasını sağlar. Bağlı olmayan paylaşım "Bağlı değil" görünür, dosyaları
   asla "Bulunamadı" işaretlenmez.
2. **QA'nın yakaladığı ve düzeltilen hatalar:**
   - T-008: tam ekran oynatıcıdan Alt+Sol / fare geri ile çıkınca pencere tam ekranda kalıyordu. Kökten düzeltildi:
     oynatıcıdan hangi yolla çıkılırsa çıkılsın pencere önceki durumuna (normal/büyütülmüş) döner.
   - T-009: klavyeyle Tab'la ilerlerken sayfa odaklanan öğeye kaymıyordu (NFR-11) → ortak sayfa bileşeninde düzeltildi,
     tüm sayfalar yararlanıyor. Çevrimdışı ağ paylaşımı ikinci kez eklenebiliyordu → düzeltildi.
3. **Önceki batch notları kapandı:** doğrudan çalıştırılan testler artık gerçek profiline yazmıyor (QA iki kez
   doğruladı: `~/.local/share/makara`, `~/.config/makara` oluşmadı); CTest zaman aşımında SIGTERM; LogCapture çökmesi;
   fixture üretiminde atomik taşıma; QSettings açık yol + IniFormat; QML_FOREIGN deseni (T-046).
4. **Ikonlar:** 19 Lucide 1.8.0 ikonu (ISC, Feather MIT dahil) `assets/icons/` altında; ADR-001'in tek vendoring
   istisnası. Bu batch'te eklenen ikonların hepsi makinedeki Lucide paketinin verisiyle birebir doğrulandı
   (bir developer ajanı 4 ikonu ezberden yazmıştı; orkestratör paketten yeniden üretti).
5. **Bilinen sınırlar / teknik borç:**
   - Açık bir bildirim (toast) dil değişince eski dilde kalıyor; uygulama henüz toast göstermediği için görünmüyor.
     T-016'ya aktarıldı.
   - Radyo grubunda (dil seçimi) ok tuşuyla seçim yok; Tab ile her satıra ulaşılıyor (NFR-11 ihlali değil). T-036'ya.
   - Wayland pencere konumunu uygulamaya bıraktırmıyor; yalnız boyut/büyütülmüş durum geri gelir.
   - Sistem "hareketi azalt" ayarı okunamıyor (Qt sunmuyor); tek etkilenen animasyon buton basma ölçeği.
6. **Mimari dokümanı güncel değil:** `docs/04-architecture.md` şunları yansıtmıyor: şemaya eklenen 3 madde (uuid
   CHECK, `idx_folders_path`, `idx_subtitles_file`), göç dosyalarının `qt_add_resources` ile gömülmesi,
   `FolderLocator::resolve` imzası ve ek alanları, gerçek `Folders` API'si (`addFromUrl`, `remove`, sinyaller),
   Router'ın kaydırma konumunu değil StackView'in tuttuğu, `makara.ui` log kategorisi, Batch 1'deki T-004/T-005 ekleri.
   Batch 3 başında architect güncellemesi önerilir.
7. **Kararsız testler (izleniyor):** `tst_lint_tools` bir kez nedensiz düştü, tekrarlanmadı; `tst_database_perf`
   paralel ctest (`-j8`) altında bir kez zaman eşiğini aştı (seri koşuda geçiyor). İkisi de ürün hatası değil.
8. **Yeni bağımlılık:** libudev'e bağlanıldı (paket zaten CLAUDE.md'de vardı; yeni apt paketi yok).

## Sonraki görevlere aktarılan notlar
Her biri ilgili görev dosyasının sonundaki "Önceki görevlerden aktarılan notlar" bölümünde:
T-012 (ayrıştırılamayan dosya `unmatched`; yalnız Online klasörde "bulunamadı"; `scanRequested`/`statusChanged`;
path modunda bağlama noktası), T-015/T-030 (otomatik eşleştirme elle düzeltmeyi ezmesin), T-016 (toast çevirisi;
AppIcon/MultiEffect maliyeti), T-019 (aynı ölçüm), T-022 (`openPlayer` → `play(request)`; oynatıcı üstüne detay
itilmesin), T-023 (arama çubuğunda Alt+Sol; PlayerButton → ortak bileşenler), T-034 (yeniden tarama/temizleme kartı),
T-036 (`dlg_remove_text` çoğulu, satır butonlarının erişilebilir adları, radyo grubu ok tuşu, RadioRow metin kaydırma).

## Test özeti
- `ctest --preset dev` → 63/63 geçti (T-010 review'ında son durum).
- `ctest --test-dir build/dev -L gpu` → `tst_shell_player_gpu` 12/12, `tst_diag_run_gpu` geçti (Wayland oturumu).
- ASan: T-006'da yeni/değişen 8 test ASan ile 8/8; tam `ctest --preset asan` bu batch'te koşulmadı.
- `tools/lint.sh` temiz; dev build `-Werror` ile uyarısız.

## Diff'e bakmak için
```bash
git diff main...batch-02 --stat
```
(203 dosya, ~19.300 satır eklendi; büyük kısmı testler, QML bileşenleri ve görev/QA/review notları.)

## Sonraki batch önizleme
**Batch 3: Tarama ve TMDB eşleştirme** (T-011–T-016). Sonunda: klasör ekleyince "N / M dosya" ilerlemesi görünür;
ana sayfada öne çıkan alan ve "Son eklenenler" rafı TMDB posterleriyle dolar; Ayarlar > TMDB'de anahtar kaydedilip
test edilir; anahtar yoksa uyarı şeridi çıkar. Anahtar olmadan sahte TMDB sunucusuyla (`fake_services`) da denenebilir.
Bu batch'te kendi TMDB API anahtarına ihtiyaç olacak (Ayarlar'dan girilir, repoya yazılmaz).

## Süreç notu
Batch 2 toplam 20 ajan çalıştırması sürdü (6 developer + 2 düzeltme turu, 6 QA + 2 yeniden kontrol, 6 review).
2026-12-08'de 5 saatlik kullanım limiti doldu; `docs/STATE.md`'deki "Devam notu" sayesinde 2026-12-09'da kayıpsız
devam edildi. Not artık her görev commit'inden sonra güncelleniyor.

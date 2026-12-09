# Proje Durumu: Masaüstü Video Player

```yaml
phase: build             # idea | research | product | design | architecture | build | done
status: in_progress       # in_progress | awaiting_approval | needs_revision | approved
has_ui: yes              # yes | no | unknown (G2'de netleşir)
current_batch: 2         # build aşamasında: 1, 2, ...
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
| 2 | T-046, T-006–T-010 | in_progress (5/6 done: T-046, T-006, T-007, T-008, T-009) | batch-02 | - |

## Açık sorular (kullanıcı için)

- Dağıtım hedefi cevaplanmadı; sadece kendi makinen varsayıldı.

## Devam notu (oturum kesilirse buradan devam et)

Son güncelleme: 2026-12-08. Batch 2, `batch-02` dalı.

- **Bitti ve commit edildi** (developer → qa → reviewer, hepsi PASS/APPROVE): T-046 `9ae022a`, T-006 `0e60d8b`, T-007 `b142ccf`, T-008 `678932d` (1 düzeltme turu), T-009 (1 düzeltme turu).
- **Sürüyordu:** T-010 QA PASS (63/63), review aşamasında (commit edilmemiş). Sonra, commit, ardından batch raporu.
  Devam ederken: `git status` ile bak. Görev dosyasında Developer notları doluysa T-008'i QA'dan başlat; değilse
  çalışma ağacındaki T-008 değişikliklerini gözden geçir, developer'ı "kaldığın yerden tamamla" diye yeniden çalıştır.
- **Sırada:** T-009 (T-006/T-007/T-008'e bağlı), T-010 (T-008'e bağlı), sonra `docs/reviews/batch-02.md` raporu ve G5.
- **Akış (her görev):** developer → qa → reviewer → (gerekirse en fazla 2 düzeltme turu) → görev `Durum: done` →
  commit `T-NNN: <başlık>` + `Co-Authored-By` satırı. Ajanlara commit ettirilmez; orkestratör commit eder.
- **Görev dosyalarına aktarılmış review notları:** T-009 (AppContext'te tek LinuxVolumeSource, path modunda bağlı olmayan
  ağ paylaşımı Offline, canonical path, iç içe mount), T-012 (unmatched başlangıç durumu, yalnızca Online klasörde
  "bulunamadı"), T-015/T-030 (manual_match ezilmesin). Bunlar ilgili görev dosyalarının sonundaki
  "Önceki görevlerden aktarılan notlar" bölümünde.
- **Batch 2 raporuna girecekler (T-008):** designer onayı (tokens.css'e 52 token + `--tooltip-delay: 600ms`); ürün kararı: sekme bölümü yığını [Home, bölüm], Esc hep Home; `Router.openPlayer` küçük kapsam eki; reduced-motion yok; elle testler: prototiple görsel karşılaştırma (200% ölçek), pencere boyutu/büyütülmüş durum geri gelir mi, tam ekrandan çıkınca ilk tuş çalışır mı, Orca.
- **Batch 2 raporuna girecekler (T-009):** kullanıcı kararı: profil/DB açılamazsa yalnız stderr + exit 1, masaüstünden açan hiçbir şey görmez → hata penceresi eklensin mi?; /tmp (tmpfs) ve gvfs ile bağlanan ağ paylaşımları sistem diski kimliğiyle kaydolur (NAS için fstab/mount.cifs önerisi); `tst_database_perf` paralel ctest (-j8) altında bir kez düştü (zamanlama eşiği); `docs/04-architecture.md:249` Folders API'si güncellenmeli; elle test: gerçek diskte klasör ekle → Bağlı, çıkar → ≤5 sn Bağlı değil, tak → Bağlı, GNOME Disks ile farklı yola bağla → yeni yol + önceki yol notu.
- **Batch 2 raporuna girecekler:** i18n_check satır bazlı (çok satırlı ifadeler için takip görevi önerisi);
  `tst_lint_tools` bir kez nedensiz düştü (izleniyor); `docs/04-architecture.md` güncellemesi gerekiyor (şemaya 3 ek,
  `qt_add_resources`, FolderLocator imzası, T-004/T-005 arayüz ekleri); kullanıcı için elle test: Elements diskini
  çıkar/tak → logda ≤5 sn'de "volume gone"/"volume mounted" (`QT_LOGGING_RULES="makara.volume.debug=true" ./build/dev/makara`).

## v1.0 sonrası hedefler

- **MpvQt 1.1.1 bellek sızıntısı (optimizasyon):** her async komut/özellik çağrısında birkaç on bayt (QVariant → `mpv_node` dönüşümü, `MpvController::commandAsync/setProperty/setPropertyAsync/init`). Pratik etkisi önemsiz; ASan'da `tools/lsan.supp` ile susturuluyor. v1.0 sonrası: upstream'e (invent.kde.org/libraries/mpvqt) bildirmek, düzeltilmiş sürüme geçmek ya da sızıntıyı kendi tarafımızda (örn. çağrı sayısını azaltarak) sınırlamak. Kaynak: T-004 QA bulgusu 2.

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

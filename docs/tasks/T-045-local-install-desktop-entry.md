# T-045: Yerel kurulum: .desktop girdisi, uygulama ikonu, cmake --install

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 11
- **Story:** NFR-01 (kullanım kolaylığı; dağıtım = kendi makine)
- **Bağımlılık:** T-001

## Hedef
Uygulama GNOME uygulama menüsünden açılabilsin: `.desktop` girdisi, ikon ve kullanıcı dizinine kurulum hedefi.

## Kabul kriterleri
- [x] `cmake --install build/release --prefix ~/.local` ikiliyi `~/.local/bin/makara`'ya, `makara.desktop`'ı `~/.local/share/applications/`'a, ikonu `~/.local/share/icons/hicolor/scalable/apps/`'a kurar.
- [x] `.desktop` dosyası `desktop-file-validate` ile hatasızdır; `Name=Makara`, `Name[tr]=Makara`, `Comment`/`Comment[tr]`, `Exec=makara %f`, `MimeType` video türleri (`video/x-matroska;video/mp4;video/webm;video/x-msvideo;video/quicktime;video/mp2t;`), `Categories=AudioVideo;Video;Player;`, `StartupWMClass=makara`; uygulamanın `QGuiApplication::setDesktopFileName("makara")` çağrısı Wayland'da doğru ikon/grubu sağlar.
- [x] Uygulama ikonu (kehribar halka wordmark'tan türetilmiş SVG) tasarım tokens renkleriyle hazırlanır.
- [x] `tools/run-nvidia.sh` gerekliyse (spike sonucuna göre) `.desktop`'ta `PrefersNonDefaultGPU=true` ayarlanır ve bu karar ADR-002'ye işlenir.
- [x] README benzeri kurulum notu `CLAUDE.md`'nin Komutlar tablosuna eklenir.

### Elle doğrulama (kullanıcı/QA, otomatik test edilemez)
- [ ] GNOME Etkinlikler'de "Makara" aranınca ikonla görünür ve açılır; Dosyalar'da bir videoya sağ tık → "Birlikte aç" listesinde Makara var.

## Teknik notlar
- GNOME `PrefersNonDefaultGPU` anahtarı switcheroo-control ile NVIDIA'da başlatır; T-005 spike raporuna göre karar verilir.

## Muhtemel dosyalar
- `packaging/makara.desktop`
- `packaging/makara.svg`
- `CMakeLists.txt`
- `CLAUDE.md`

---
## Developer notları
- `packaging/makara.desktop`, `packaging/makara.svg` (wordmark'ın makarası, `color-bg-surface` + `color-accent`), CMake
  `install()` kuralları; lisans metinleri `share/doc/makara/` altına.
- `setDesktopFileName("makara")` (Wayland app id).
- `PrefersNonDefaultGPU` konmadı (T-005 sonucu); gerekçe ADR-002'de.
- `tst_install`: boş bir dizine kurar, dosya listesini ve `desktop-file-validate`'i denetler (araç yoksa atlanır).
- Release derlemesi geçici bir dizine kurulup denendi; kullanıcının `~/.local` dizinine kurulmadı.

## QA sonucu
<!-- qa doldurur: PASS/FAIL, çalıştırılan komut, kriter bazında sonuç -->

## Review sonucu
<!-- reviewer doldurur: APPROVE / CHANGES_REQUESTED, bulgular -->

## Önceki görevlerden aktarılan notlar

- (T-035) Hakkında ekranı "Lisans metinlerinin tamamı uygulamayla birlikte dağıtılır" der: `LICENSE`, `THIRD_PARTY.md` ve
  `assets/icons/LICENSE-lucide.txt` de kurulmalı.

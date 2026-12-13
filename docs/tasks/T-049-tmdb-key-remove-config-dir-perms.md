# T-049: Ayarlar > TMDB'de "Anahtarı kaldır" + config dizini 0700

- **Durum:** done   <!-- todo | in_progress | done | blocked -->
- **Batch:** 3
- **Story:** US-001, NFR-07
- **Bağımlılık:** T-014
- **Kaynak:** T-014 review "Kullanıcının dikkatine"; kullanıcı kararı 2026-12-10 (orkestratör tarafından eklendi)

## Hedef
Bugün bir kez kaydedilen TMDB anahtarı arayüzden silinemiyor ve `MAKARA_TMDB_API_KEY` ortam değişkenini kalıcı olarak
gölgeliyor. Ayarlar > TMDB'ye kayıtlı anahtarı kaldıran bir buton eklensin. Ayrıca gizli bilgi dosyasının bulunduğu
`~/.config/makara` dizini yalnız kullanıcıya açık (0700) oluşturulsun.

## Kabul kriterleri
- [ ] Kayıtlı anahtar varken Ayarlar > TMDB'de "Anahtarı kaldır" butonu görünür; anahtar yokken görünmez.
- [ ] Butona basınca onay istenir (`AppDialog`); onaylanırsa `SecretStore::remove` (keychain ve dosya yedeği) çağrılır,
      başarıda durum "anahtar yok"a döner, ana sayfadaki anahtar yok şeridi görünür.
- [ ] Kaldırma sonrası `MAKARA_TMDB_API_KEY` tanımlıysa anahtar kaynağı ortam değişkenine döner (test).
- [ ] Kaldırma başarısız olursa hata metni gösterilir, kayıtlı anahtar ve durum değişmez (test, InMemorySecretStore hata enjeksiyonu).
- [ ] Yeni metinler `qsTrId` + iki `.ts`'te bitmiş çeviri; buton klavyeyle erişilebilir, `Accessible.name` dolu.
- [ ] `~/.config/makara` (AppPaths config dizini) yoksa 0700 ile oluşturulur; zaten varsa izinlerine dokunulmaz
      (kullanıcının dizinini değiştirmeyiz). `secrets.ini` 0600 kalır. Test: izole config dizininde oluşturma modu 0700.
- [ ] Arşive hiçbir şey yazılmaz; anahtar loga girmez (en fazla son 4 karakter).

## Muhtemel dosyalar
src/ui/TmdbSettingsViewModel.*, src/library/TmdbKeyProvider.*, qml/pages/settings/TmdbSection.qml, src/platform/AppPaths.cpp,
src/platform/FileSecretStore.cpp, i18n/makara_tr.ts, i18n/makara_en.ts, tests/integration/tst_tmdb_key_settings*.cpp,
tests/qml/tst_TmdbSection.qml, tests/integration/tst_secret_store.cpp

---
## Developer notları

- `TmdbKeyProvider::removeStoredKey()` kaydetme ile aynı işlem kilidini kullanır. Başarılı silme, daha önce
  başlayan okumaları geçersiz kılar ve etkin anahtarı yeniden belirler. Hata durumunda son doğrulama sonucu korunur.
- Ayarlar yalnızca kayıtlı anahtar için kaldırma düğmesini gösterir. Onay penceresinde ilk odak İptal düğmesindedir.
- Yeniden başlatmada eski bir anahtarın geri gelmemesi için önce etkin olmayan depodaki kopya, sonra etkin
  kayıt silinir. Anahtarlığa erişilemiyorsa işlem başarısız olur ve dosyadaki kayıt korunur. Erişim geri
  geldiğinde kullanıcı yeniden deneyebilir.
- Yapılandırma klasörü ilk QSettings kullanımından önce 0700 ile oluşturulur. Dosya deposu bağımsız kullanıldığında
  da eksik üst klasörleri 0700 ile oluşturur. Var olan klasörlerin izinlerine dokunulmaz.
- Otomatik kontroller için `tst_app_paths`, `tst_secret_store`, `tst_tmdb_key_settings` ve `tst_TmdbSection` genişletildi.
- Elle doğrulama için gerçek GNOME Anahtarlığı üzerinde silme denenmedi. Bu işlem kullanıcının kayıtlı anahtarını siler.

- Geliştirici doğrulaması (2026-12-13) kapsamında dev derlemesi uyarısız tamamlandı, 97/97 test geçti ve lint temiz çıktı.

## QA sonucu

- **PASS (orkestratör, 2026-12-13).** Görev pipeline dışında (Codex) geliştirildi; ayrı qa ajanı çalıştırılmadı.
  Kabul kriterleri diff ve testlerle eşleştirildi: buton görünürlüğü ve klavye/onay akışı (`tst_TmdbSection`), ortam
  değişkenine dönüş ve yeniden başlatma (`tst_tmdb_key_settings`), hata enjeksiyonunda anahtar/durum korunması
  (iki katmanda), 0700 oluşturma ve var olan dizine dokunmama (`tst_app_paths`, `tst_secret_store`). `ctest --preset dev`
  97/97, `tools/lint.sh` temiz, dev derlemesi uyarısız.

## Review sonucu

- **APPROVE (orkestratör, 2026-12-13).** Kapsam görevle sınırlı, mimari kurallara uygun; anahtar loga girmiyor.
  Kullanıcının dikkatine:
  - Silme artık iki depoda da başarı istiyor. Secret Service hiç olmayan bir sistemde anahtar arayüzden silinemez
    (bu makinede anahtarlık çalışıyor; sorun değil). Eksik girdi silme iki depoda da başarı sayılıyor.
  - Var olan `~/.config/makara` bu makinede 0775; kriter gereği dokunulmadı. İstenirse elle `chmod 700 ~/.config/makara`.
  - Elle doğrulama (gerçek GNOME Anahtarlığı'nda kaldırma) yapılmadı; Batch 3 raporunda kullanıcıya bırakılacak.

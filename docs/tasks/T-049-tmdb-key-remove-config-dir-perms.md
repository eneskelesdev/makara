# T-049: Ayarlar > TMDB'de "Anahtarı kaldır" + config dizini 0700

- **Durum:** todo   <!-- todo | in_progress | done | blocked -->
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

## QA sonucu

## Review sonucu

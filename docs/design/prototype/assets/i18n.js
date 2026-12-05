/* Arayüz metinleri (TR / EN). Gerçek uygulamada Qt çeviri dosyalarına (.ts) aktarılacak metin kaynağı budur.
   {x} = değişken. _one / _other = çoğul biçim (NFR-13 f). Sayı biçimi: TR virgül, EN nokta (US-034). */
(function () {
  const S = { tr: {}, en: {} };
  function add(key, tr, en) { S.tr[key] = tr; S.en[key] = en; }
  window.I18N_ADD = add;
  const missing = [];
  window.I18N = {
    S, missing,
    t(lang, key, vars) {
      let s = S[lang][key];
      if (vars && vars.n !== undefined && S[lang][key + '_one'] !== undefined) s = S[lang][key + (Number(vars.n) === 1 && String(vars.n) === '1' ? '_one' : '_other')];
      if (s === undefined) { s = S.en[key]; if (s === undefined) { missing.push(key); return '⟦' + key + '⟧'; } }
      return vars ? s.replace(/\{(\w+)\}/g, (m, k) => (vars[k] !== undefined ? vars[k] : m)) : s;
    },
    num(lang, n, d) {
      return Number(n).toLocaleString(lang === 'tr' ? 'tr-TR' : 'en-US', d === undefined ? {} : { minimumFractionDigits: d, maximumFractionDigits: d });
    },
    dur(lang, m) {
      const h = Math.floor(m / 60), mm = m % 60;
      if (lang === 'tr') return (h ? h + ' sa ' : '') + (mm ? mm + ' dk' : '');
      return (h ? h + ' h ' : '') + (mm ? mm + ' min' : '');
    }
  };
})();

/* ======================================================================= metinler */
(function (a) {
  // gezinme ve genel
  a('nav_label', 'Ana gezinme', 'Main navigation');
  a('nav_home', 'Ana sayfa', 'Home'); a('nav_movies', 'Filmler', 'Movies'); a('nav_series', 'Diziler', 'TV Shows');
  a('nav_unmatched', 'Eşleşmeyenler', 'Unmatched'); a('nav_settings', 'Ayarlar', 'Settings');
  a('unmatched_count', '{n} eşleşmeyen dosya', '{n} unmatched files'); a('unmatched_count_one', '{n} eşleşmeyen dosya', '{n} unmatched file'); a('unmatched_count_other', '{n} eşleşmeyen dosya', '{n} unmatched files');
  a('search_label', 'Kütüphanede ara', 'Search library'); a('search_ph', 'Film veya dizi ara', 'Search movies or shows');
  a('close', 'Kapat', 'Close'); a('cancel', 'İptal', 'Cancel'); a('ok', 'Tamam', 'OK'); a('back', 'Geri', 'Back'); a('details', 'Detaylar', 'Details');
  a('more', 'Daha fazla', 'More'); a('retry', 'Tekrar dene', 'Try again'); a('remove', 'Kaldır', 'Remove'); a('change', 'Değiştir', 'Change');
  a('go_settings', 'Ayarlara git', 'Go to Settings'); a('reset', 'Sıfırla', 'Reset'); a('apply', 'Uygula', 'Apply'); a('applying', 'Uygulanıyor…', 'Applying…');
  a('optional', 'İsteğe bağlı', 'Optional'); a('see_all', 'Tümünü gör', 'See all'); a('scroll_left', 'Sola kaydır', 'Scroll left'); a('scroll_right', 'Sağa kaydır', 'Scroll right');
  a('ctx_menu', 'Bağlam menüsü', 'Context menu'); a('normal', 'Normal', 'Normal'); a('off', 'Kapalı', 'Off'); a('sec_short', 'sn', 's');
  a('movie', 'Film', 'Movie'); a('series', 'Dizi', 'TV show'); a('type', 'Tür', 'Type'); a('name', 'Ad', 'Title'); a('year', 'Yıl', 'Year');
  a('results', 'Sonuçlar', 'Results'); a('no_results', 'Sonuç bulunamadı', 'No results found');

  // durumlar
  a('scan_progress', '{a} / {b} dosya', '{a} / {b} files');
  a('not_connected', 'Bağlı değil', 'Not connected'); a('not_connected_on', '{disk} bağlı değil', '{disk} not connected');
  a('watched', 'İzlendi', 'Watched'); a('pct_watched', '%{n} izlendi', '{n}% watched');
  a('awaiting_match', 'Eşleşme bekliyor', 'Awaiting match');
  a('st_online', 'Bağlı', 'Connected'); a('st_offline', 'Bağlı değil', 'Not connected'); a('st_missing', 'Klasör diskte bulunamadı', 'Folder not found on disk'); a('st_dup', 'Disk kimliği çakışıyor', 'Disk ID conflict');

  // şeritler
  a('banner_offline', '{disk} bağlı değil. Bu diskteki öğeler soluk gösteriliyor; oynatmak için diski takın.', '{disk} is not connected. Items on this disk are dimmed; connect the disk to play them.');
  a('banner_nokey', 'TMDB anahtarı yok: posterler ve film bilgileri indirilemiyor.', 'No TMDB key: posters and details can’t be downloaded.');
  a('banner_uuid', 'Disk kimliği birden fazla diskte bulundu: {disk}. İlgili klasörler güvenlik için çevrimdışı tutuluyor.', 'Disk ID found on more than one disk: {disk}. Affected folders are kept offline for safety.');

  // ana sayfa
  a('continue_watching', 'İzlemeye devam et', 'Continue watching'); a('recently_added', 'Son eklenenler', 'Recently added');
  a('season_ep_title', 'S{s} B{e} · {title}', 'S{s} E{e} · {title}');
  a('resume_ep', 'Devam et · S{s} B{e}', 'Resume · S{s} E{e}');
  a('min_left', '{n} dk kaldı', '{n} min left');
  a('cw_ep', 'S{s} B{e}', 'S{s} E{e}'); a('cw_next', 'Sıradaki: S{s} B{e}', 'Up next: S{s} E{e}');
  a('mark_watched', 'İzlendi olarak işaretle', 'Mark as watched'); a('mark_unwatched', 'İzlenmedi olarak işaretle', 'Mark as unwatched');
  a('remove_from_row', 'Listeden kaldır', 'Remove from row');

  // türler
  a('g_scifi', 'Bilim kurgu', 'Science Fiction'); a('g_drama', 'Dram', 'Drama'); a('g_thriller', 'Gerilim', 'Thriller'); a('g_mystery', 'Gizem', 'Mystery');
  a('g_adventure', 'Macera', 'Adventure'); a('g_comedy', 'Komedi', 'Comedy'); a('g_romance', 'Romantik', 'Romance'); a('g_documentary', 'Belgesel', 'Documentary');
  a('g_animation', 'Animasyon', 'Animation'); a('g_family', 'Aile', 'Family'); a('g_crime', 'Suç', 'Crime');

  // kurulum
  a('empty_lib_title', 'Kütüphanen henüz boş', 'Your library is empty');
  a('empty_lib_text', 'Film ve dizilerinin bulunduğu klasörü ekle. Dosya adlarından filmleri ve bölümleri tanıyıp poster ve bilgileri getiririz. Harici diskteki klasörler de olur: disk takılı değilken bile kütüphanen görünür.', 'Add the folder that holds your movies and shows. We recognise films and episodes from file names and fetch posters and details. Folders on external disks work too: your library stays visible even when the disk is unplugged.');
  a('step_tmdb', 'TMDB API anahtarı', 'TMDB API key'); a('step_tmdb_text', 'Poster, özet ve tür bilgileri için gerekli. Kendi ücretsiz anahtarını kullanırsın.', 'Needed for posters, overviews and genres. You use your own free key.');
  a('enter_key', 'Anahtarı gir', 'Enter key');
  a('step_folder', 'Kütüphane klasörü', 'Library folder'); a('step_folder_text', 'Örneğin harici diskteki Filmler ve Diziler klasörleri.', 'For example, the Movies and TV folders on your external disk.');
  a('add_folder', 'Kütüphane klasörü ekle', 'Add library folder');
  a('setup_later_hint', 'İkisini de daha sonra Ayarlar’dan değiştirebilirsin.', 'You can change both later in Settings.');
  a('lib_preparing', 'Kütüphane hazırlanıyor', 'Preparing your library');
  a('scanning_folder', '{f} taranıyor', 'Scanning {f}');
  a('found_so_far', 'şu ana kadar {n} öğe eklendi', '{n} items added so far'); a('found_so_far_one', 'şu ana kadar {n} öğe eklendi', '{n} item added so far'); a('found_so_far_other', 'şu ana kadar {n} öğe eklendi', '{n} items added so far');
  a('err_folder_dup', 'Bu klasör zaten kütüphanede', 'This folder is already in the library');
  a('err_folder_read', 'Klasör okunamıyor', 'Folder can’t be read');

  // ızgara
  a('sort', 'Sırala:', 'Sort:'); a('sort_title', 'Başlık (A–Z)', 'Title (A–Z)'); a('sort_added', 'Son eklenen', 'Recently added'); a('sort_year', 'Yıl', 'Year');
  a('movie_count_one', '{n} film', '{n} movie'); a('movie_count_other', '{n} film', '{n} movies'); a('movie_count', '{n} film', '{n} movies');
  a('series_count_one', '{n} dizi', '{n} show'); a('series_count_other', '{n} dizi', '{n} shows'); a('series_count', '{n} dizi', '{n} shows');
  a('title_count_one', '{n} başlık', '{n} title'); a('title_count_other', '{n} başlık', '{n} titles'); a('title_count', '{n} başlık', '{n} titles');
  a('season_count_one', '{n} sezon', '{n} season'); a('season_count_other', '{n} sezon', '{n} seasons'); a('season_count', '{n} sezon', '{n} seasons');
  a('search_results_for', '“{q}” için sonuçlar', 'Results for “{q}”');
  a('no_results_for', '“{q}” için sonuç yok', 'No results for “{q}”');
  a('no_results_hint', 'Başlığı farklı yazmayı dene. Arama Türkçe karakterlere duyarsızdır.', 'Try spelling the title differently. Search ignores accents.');
  a('no_movies', 'Henüz film yok', 'No movies yet'); a('no_series', 'Henüz dizi yok', 'No TV shows yet');
  a('no_items_hint', 'Kütüphane klasörlerin tarandıkça burada görünecekler.', 'They will appear here as your library folders are scanned.');
  a('manage_folders', 'Klasörleri yönet', 'Manage folders');

  // detay
  a('play', 'Oynat', 'Play'); a('pause', 'Duraklat', 'Pause');
  a('resume_at', 'Devam et ({time})', 'Resume ({time})'); a('start_over', 'Baştan başla', 'Start over');
  a('fix_match', 'Eşleşmeyi düzelt', 'Fix match');
  a('file', 'Dosya', 'File'); a('resolution', 'Çözünürlük', 'Resolution'); a('folder', 'Klasör', 'Folder'); a('disk', 'Disk', 'Disk');
  a('eps_watched', '{a}/{b} bölüm izlendi', '{a}/{b} episodes watched');
  a('season_n', 'Sezon {n}', 'Season {n}'); a('specials', 'Özel bölümler', 'Specials');
  a('ep_count_one', '{n} bölüm', '{n} episode'); a('ep_count_other', '{n} bölüm', '{n} episodes'); a('ep_count', '{n} bölüm', '{n} episodes');
  a('season_actions', 'Sezon seçenekleri', 'Season options'); a('mark_season_watched', 'Sezonu izlendi işaretle', 'Mark season as watched');
  a('up_next', 'Sıradaki', 'Up next'); a('special_ov', 'Yapım ekibiyle söyleşi ve çekim görüntüleri.', 'Interviews with the crew and on-set footage.');
  a('ep_choice_text', 'Bu bölümü {time} noktasında bırakmıştın.', 'You stopped this episode at {time}.');

  // disk diyalogları
  a('dlg_insert_title', 'Diski takın', 'Connect the disk');
  a('dlg_insert_text', 'Bu içerik {disk} üzerinde. Oynatmak için diski takın.', 'This title is on {disk}. Connect the disk to play it.');
  a('waiting_disk', 'Disk bekleniyor. Takıldığında oynatma kendiliğinden başlar.', 'Waiting for the disk. Playback starts automatically when it is connected.');
  a('disk_still_missing', 'Disk hâlâ bulunamadı.', 'Disk still not found.');
  a('disk_found_starting', 'Disk bulundu, oynatma başlıyor…', 'Disk found, starting playback…');
  a('dlg_notfound_title', 'Dosya bulunamadı', 'File not found');
  a('dlg_notfound_text', '{disk} bağlı, ancak bu dosya diskte beklenen yerde yok:', '{disk} is connected, but this file isn’t where it should be:');
  a('dlg_notfound_hint', 'Dosya taşındıysa veya yeniden adlandırıldıysa kütüphaneyi yeniden tarayın.', 'If the file was moved or renamed, rescan the library.');
  a('rescan', 'Yeniden tara', 'Rescan');
  a('dlg_disk_lost_title', 'Disk bağlantısı kesildi', 'Disk disconnected');
  a('dlg_disk_lost_text', '{disk} çıkarıldı ya da bağlantısı koptu. Kaldığın yer kaydedildi: {time}.', '{disk} was removed or lost connection. Your position was saved: {time}.');

  // oynatıcı
  a('player_label', 'Video oynatıcı', 'Video player'); a('seek', 'Oynatma konumu', 'Playback position');
  a('mute', 'Sesi kapat', 'Mute'); a('unmute', 'Sesi aç', 'Unmute'); a('volume', 'Ses düzeyi', 'Volume');
  a('ab_loop', 'A-B tekrar', 'A-B repeat'); a('subs_audio', 'Altyazı ve ses', 'Subtitles & audio'); a('speed', 'Hız', 'Speed'); a('fullscreen', 'Tam ekran', 'Full screen');
  a('speed_keys_hint', '[ ve ] ile 0,1 adım · Backspace: 1,0x', '[ and ] change by 0.1 · Backspace: 1.0x');
  a('subtitles', 'Altyazı', 'Subtitles'); a('audio', 'Ses', 'Audio');
  a('lang_tr', 'Türkçe', 'Turkish'); a('lang_en', 'İngilizce', 'English');
  a('sub_external', 'Harici', 'External'); a('sub_embedded', 'Gömülü', 'Embedded'); a('sub_downloaded', 'İndirildi', 'Downloaded');
  a('load_from_file', 'Dosyadan yükle', 'Load from file'); a('search_online', 'İnternette ara', 'Search online');
  a('sub_delay', 'Altyazı gecikmesi', 'Subtitle delay'); a('sub_delay_sec', 'Altyazı gecikmesi, saniye', 'Subtitle delay, seconds');
  a('delay_minus', '100 ms erken', '100 ms earlier'); a('delay_plus', '100 ms geç', '100 ms later');
  a('delay_help', 'Artı değer altyazıyı geciktirir. Aralık −60 ile +60 sn.', 'A positive value shows subtitles later. Range −60 to +60 s.');
  a('drop_sub', 'Altyazıyı yüklemek için bırakın', 'Drop to load subtitles');
  a('sub_load_failed', 'Altyazı yüklenemedi', 'Couldn’t load subtitles');
  a('sub_load_failed_text', 'Dosya okunamadı ya da altyazı biçimi tanınmadı. Oynatma devam ediyor.', 'The file couldn’t be read or the format wasn’t recognised. Playback continues.');
  a('err_unplayable', 'Bu dosya oynatılamıyor', 'This file can’t be played');
  a('err_unplayable_text', 'Dosya bozuk olabilir ya da biçimi desteklenmiyor.', 'The file may be damaged or its format isn’t supported.');
  a('next_in', '{n} sn içinde başlıyor', 'Starting in {n} s'); a('next_ep', 'Sıradaki: S{s} B{e}', 'Up next: S{s} E{e}'); a('play_now', 'Şimdi oynat', 'Play now');

  // OSD
  a('osd_paused', 'Duraklatıldı', 'Paused'); a('osd_playing', 'Oynatılıyor', 'Playing');
  a('osd_fwd', '+{n} sn', '+{n} s'); a('osd_back', '−{n} sn', '−{n} s');
  a('osd_volume', 'Ses: %{n}', 'Volume: {n}%'); a('osd_muted', 'Ses kapalı', 'Muted');
  a('osd_fullscreen', 'Tam ekran', 'Full screen'); a('osd_esc', 'Esc: oynatıcıdan çıkılır (prototipte devre dışı)', 'Esc: leaves the player (disabled in prototype)');
  a('osd_speed', 'Hız: {v}', 'Speed: {v}');
  a('ab_a_set', 'A: {time}', 'A: {time}'); a('ab_b_set', 'A-B döngüsü: {a} – {b}', 'A-B loop: {a} – {b}');
  a('ab_cleared', 'A-B döngüsü temizlendi', 'A-B loop cleared'); a('osd_loop_closed', 'Döngü kapandı', 'Loop ended');
  a('ab_b_before_a', 'B, A’dan sonra olmalı', 'B must be after A');
  a('osd_delay', 'Altyazı gecikmesi: {v}', 'Subtitle delay: {v}'); a('osd_no_sub', 'Altyazı yok', 'No subtitles');
  a('osd_sub', 'Altyazı: {v}', 'Subtitles: {v}'); a('osd_audio', 'Ses: {v}', 'Audio: {v}');
  a('osd_sub_downloaded', 'Altyazı yüklendi – bugün kalan: {n}', 'Subtitles loaded – left today: {n}');

  // OpenSubtitles paneli
  a('search_online_title', 'İnternette altyazı ara', 'Search subtitles online');
  a('searching', 'Aranıyor…', 'Searching…');
  a('downloads', '{n} indirme', '{n} downloads'); a('download', 'İndir', 'Download');
  a('matches_file', 'Bu dosyayla uyumlu', 'Matches this file');
  a('quota_left', 'Bugün kalan: {a} / {b}', 'Left today: {a} / {b}');
  a('quota_full', 'Günlük indirme hakkı doldu. Sıfırlanma: {time}. Oynatma etkilenmez.', 'Daily download limit reached. Resets at {time}. Playback is not affected.');
  a('os_none', 'Altyazı bulunamadı', 'No subtitles found'); a('os_none_text', 'Dil filtresini değiştir ya da bilgisayarındaki bir dosyayı yükle.', 'Change the language filter or load a file from your computer.');
  a('os_neterr', 'Bağlantı kurulamadı', 'Couldn’t connect'); a('os_neterr_text', 'OpenSubtitles’a ulaşılamadı. Oynatma etkilenmedi.', 'OpenSubtitles couldn’t be reached. Playback was not affected.');
  a('os_autherr', 'Giriş yapılamadı', 'Sign-in failed'); a('os_autherr_text', 'Kullanıcı adı, şifre veya API anahtarı geçersiz.', 'Username, password or API key is invalid.');
  a('os_noaccount', 'OpenSubtitles hesabı tanımlı değil', 'No OpenSubtitles account set up'); a('os_noaccount_text', 'Altyazı aramak için Ayarlar > Altyazılar bölümünden hesap bilgilerini gir.', 'Enter your account details in Settings > Subtitles to search for subtitles.');

  // eşleşmeyenler
  a('file_count_one', '{n} dosya', '{n} file'); a('file_count_other', '{n} dosya', '{n} files'); a('file_count', '{n} dosya', '{n} files');
  a('unmatched_lead', 'Bu dosyalar raflarda ve ızgaralarda görünmez. Eşleştirerek kütüphaneye katabilir ya da eşleştirmeden oynatabilirsin.', 'These files don’t appear in rows or grids. Match them to add them to your library, or play them as they are.');
  a('reason_unparsed', 'Ad çözümlenemedi', 'Couldn’t parse name'); a('reason_ambiguous', 'Birden fazla aday', 'Several candidates'); a('reason_noresult', 'TMDB’de sonuç yok', 'Not found on TMDB');
  a('match', 'Eşleştir', 'Match');
  a('all_matched', 'Tüm dosyalar eşleşti', 'All files are matched'); a('all_matched_text', 'Kütüphanendeki her dosya bir film ya da diziye bağlı.', 'Every file in your library is linked to a movie or show.');
  a('search_btn', 'Ara', 'Search');
  a('fix_none_hint', 'Adı kısaltmayı, yılı silmeyi ya da türü değiştirmeyi dene.', 'Try a shorter title, removing the year or switching the type.');
  a('fix_err_net', 'TMDB’ye ulaşılamadı. İnternet bağlantını kontrol edip tekrar dene.', 'Couldn’t reach TMDB. Check your internet connection and try again.');
  a('fix_err_key', 'TMDB anahtarı geçersiz ya da tanımlı değil.', 'The TMDB key is invalid or not set.');
  a('fix_series_note', 'Bu dizi grubundaki {n} bölümün tümü seçtiğin diziye bağlanacak.', 'All {n} episodes in this group will be linked to the show you choose.');

  // ayarlar
  a('set_general', 'Genel', 'General'); a('set_library', 'Kütüphane', 'Library'); a('set_tmdb', 'TMDB', 'TMDB'); a('set_subs', 'Altyazılar', 'Subtitles'); a('set_about', 'Hakkında', 'About');
  a('gen_lead', 'Uygulamanın genel tercihleri.', 'General app preferences.');
  a('ui_language', 'Arayüz dili', 'Interface language');
  a('ui_language_sub', 'Değişiklik hemen uygulanır, yeniden başlatma gerekmez. Film ve dizi bilgileri de bu dilde getirilir.', 'Changes apply immediately, no restart needed. Movie and show details are fetched in this language too.');
  a('system_language', 'Sistem dili', 'System language'); a('system_language_sub', 'Şu an: {l}', 'Currently: {l}');
  a('meta_refresh', 'Film ve dizi bilgileri yeni dilde yenileniyor: {a} / {b}. Bu sırada eski bilgiler görünür.', 'Refreshing movie and show details in the new language: {a} / {b}. Old details stay visible meanwhile.');
  a('meta_refresh_pill', 'Bilgiler yenileniyor {a} / {b}', 'Refreshing details {a} / {b}');
  a('lib_lead', 'Kütüphanene dahil olan klasörler. Diskler kimliğiyle tanınır; farklı bir yola bağlansa da kayıtların korunur.', 'Folders included in your library. Disks are recognised by their ID, so your records are kept even if a disk is mounted at a different path.');
  a('system_disk', 'Sistem diski', 'System disk'); a('by_path', 'Yolla tanınıyor', 'Identified by path');
  a('item_count_one', '{n} öğe', '{n} item'); a('item_count_other', '{n} öğe', '{n} items'); a('item_count', '{n} öğe', '{n} items');
  a('path_updated', 'Disk yeni yola bağlandı (önceki: {old})', 'Disk mounted at a new path (was: {old})');
  a('disk_label', 'Disk etiketi', 'Disk label'); a('disk_id', 'Disk kimliği (UUID)', 'Disk ID (UUID)'); a('rel_path', 'Disk içindeki yol', 'Path on disk');
  a('mount_point', 'Bağlama noktası', 'Mount point'); a('last_scan', 'Son tarama', 'Last scan'); a('last_scan_val', 'Bugün 14:32', 'Today 2:32 PM');
  a('uuid_dup_text', '{disk} kimliği aynı anda birden fazla bağlı diskte bulundu (ör. klonlanmış disk). Hangisinin doğru olduğu bilinemediği için ilgili klasörler çevrimdışı tutuluyor; hiçbir kayıt silinmedi. Disklerden birini çıkarın.', 'The ID of {disk} was found on more than one connected disk (e.g. a cloned disk). Because the right one can’t be determined, affected folders are kept offline; no records were deleted. Disconnect one of the disks.');
  a('missing_items_title', 'Bulunamayan dosyalar', 'Missing files');
  a('missing_items_text', 'Disk bağlıyken yerinde bulunamayan {n} öğe raflarda gösterilmiyor. İzleme kayıtları korunuyor.', '{n} items that weren’t found while the disk was connected are hidden from rows. Their watch history is kept.');
  a('clean_missing', 'Bulunamayanları temizle', 'Clear missing files');
  a('dlg_clean_text', '{n} öğenin kaydı ve izleme geçmişi kalıcı olarak silinecek. Diskteki dosyalara dokunulmaz.', 'The records and watch history of {n} items will be permanently deleted. Files on disk are not touched.');
  a('dlg_remove_title', '“{f}” klasörü kaldırılsın mı?', 'Remove the “{f}” folder?');
  a('dlg_remove_text', 'Bu klasördeki {n} öğe ve izleme kayıtları kütüphaneden kaldırılacak.', 'The {n} items in this folder and their watch history will be removed from the library.');
  a('dlg_remove_note', 'Diskteki dosyalar silinmez.', 'Files on disk are not deleted.');
  a('tmdb_lead', 'Poster, özet ve tür bilgileri The Movie Database (TMDB) üzerinden, kendi API anahtarınla getirilir.', 'Posters, overviews and genres come from The Movie Database (TMDB) using your own API key.');
  a('api_key', 'API anahtarı', 'API key');
  a('tmdb_ph', 'TMDB API anahtarını yapıştır', 'Paste your TMDB API key');
  a('tmdb_env_ph', 'Boş: ortam değişkeni kullanılıyor', 'Empty: environment variable in use');
  a('save_test', 'Kaydet ve test et', 'Save and test');
  a('tmdb_help', 'Anahtar yalnızca bu bilgisayarda saklanır.', 'The key is stored only on this computer.');
  a('testing', 'Test ediliyor…', 'Testing…');
  a('tmdb_verified', 'Doğrulandı', 'Verified');
  a('tmdb_invalid', 'Anahtar geçersiz. Kaydedilmedi.', 'Invalid key. Not saved.');
  a('tmdb_offline', 'Doğrulanamadı, ağ yok. Anahtar yine de kaydedildi.', 'Couldn’t verify, no network. The key was saved anyway.');
  a('tmdb_env', 'Ortam değişkeninden okunuyor ({v})', 'Read from environment variable ({v})');
  a('tmdb_get_key', 'Anahtarı themoviedb.org hesabının Ayarlar > API bölümünden alabilirsin.', 'You can get a key from Settings > API in your themoviedb.org account.');
  a('subs_lead', 'Altyazı dili tercihleri ve OpenSubtitles hesabı.', 'Subtitle language preferences and OpenSubtitles account.');
  a('sub_lang_order', 'Altyazı dil sırası', 'Subtitle language order');
  a('sub_lang_order_sub', 'Otomatik altyazı seçimi ve internette arama bu sırayı kullanır. Arayüz dilinden bağımsızdır.', 'Automatic subtitle selection and online search use this order. It is independent of the interface language.');
  a('move_up', 'Yukarı taşı', 'Move up'); a('move_down', 'Aşağı taşı', 'Move down'); a('add_language', 'Dil ekle', 'Add language');
  a('os_account_sub', 'Altyazı indirmek için kendi hesabın ve API anahtarın kullanılır. Bilgiler yalnızca bu bilgisayarda saklanır.', 'Your own account and API key are used to download subtitles. Details are stored only on this computer.');
  a('os_key_ph', 'OpenSubtitles API anahtarı', 'OpenSubtitles API key');
  a('username', 'Kullanıcı adı', 'Username'); a('password', 'Şifre', 'Password');
  a('os_login_ok', 'Giriş başarılı · Bugün kalan: {n}', 'Signed in · Left today: {n}');
  a('os_login_err', 'Kullanıcı adı veya şifre hatalı. Bilgiler kaydedilmedi.', 'Wrong username or password. Details were not saved.');
  a('remove_account', 'Hesabı kaldır', 'Remove account');
  a('version', 'Sürüm', 'Version'); a('data_sources', 'Veri kaynakları', 'Data sources');
  a('os_attr', 'Altyazı araması ve indirme OpenSubtitles.com tarafından sağlanır.', 'Subtitle search and download provided by OpenSubtitles.com.');
  a('oss', 'Açık kaynak bileşenler', 'Open-source components');
  a('oss_note', 'Lisans metinlerinin tamamı uygulamayla birlikte dağıtılır.', 'Full licence texts are distributed with the app.');
})(window.I18N_ADD);

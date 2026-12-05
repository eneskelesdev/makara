/* Prototip kabuğu: araç çubuğu (dil, pencere boyutu, durum), çerçeve ölçekleme, ortak bileşen üreticileri,
   taşma denetimi. Harici bağımlılık yok. Sayfa, window.PAGE = { title, states:[[id,label]], render(state) } tanımlar. */
(function () {
  'use strict';

  /* ------------------------------------------------------------------ ikonlar (24x24, 1.8 stroke) */
  const ICONS = {
    play: '<path d="M7 4.5v15l12-7.5z" fill="currentColor" stroke="none"/>',
    pause: '<rect x="6" y="4.5" width="4" height="15" rx="1" fill="currentColor" stroke="none"/><rect x="14" y="4.5" width="4" height="15" rx="1" fill="currentColor" stroke="none"/>',
    info: '<circle cx="12" cy="12" r="9"/><path d="M12 11v5M12 8h.01"/>',
    check: '<path d="M5 12.5l4.5 4.5L19 7.5"/>',
    'chev-l': '<path d="M15 5l-7 7 7 7"/>', 'chev-r': '<path d="M9 5l7 7-7 7"/>', 'chev-d': '<path d="M6 9l6 6 6-6"/>', 'chev-u': '<path d="M6 15l6-6 6 6"/>',
    search: '<circle cx="11" cy="11" r="7"/><path d="M20 20l-4-4"/>',
    settings: '<path d="M4 7h10M18 7h2M4 17h4M12 17h8"/><circle cx="16" cy="7" r="2"/><circle cx="10" cy="17" r="2"/>',
    back: '<path d="M19 12H5M11 6l-6 6 6 6"/>',
    volume: '<path d="M4 9.5v5h4l5 4v-13l-5 4z"/><path d="M16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"/>',
    mute: '<path d="M4 9.5v5h4l5 4v-13l-5 4z"/><path d="M17 9.5l5 5M22 9.5l-5 5"/>',
    fullscreen: '<path d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/>',
    subs: '<rect x="3" y="5" width="18" height="14" rx="2"/><path d="M7 15h4M13 15h4M7 11h2M11 11h6"/>',
    audio: '<path d="M4 14v-2a8 8 0 0 1 16 0v2"/><rect x="3" y="14" width="4" height="6" rx="1"/><rect x="17" y="14" width="4" height="6" rx="1"/>',
    speed: '<path d="M4 17a8 8 0 1 1 16 0"/><path d="M12 17l4-5"/>',
    ab: '<path d="M17 3l3 3-3 3"/><path d="M4 11V9a3 3 0 0 1 3-3h13"/><path d="M7 21l-3-3 3-3"/><path d="M20 13v2a3 3 0 0 1-3 3H4"/>',
    folder: '<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>',
    'folder-plus': '<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/><path d="M12 10v6M9 13h6"/>',
    disk: '<rect x="3" y="13" width="18" height="7" rx="2"/><path d="M5 13l2.5-8h9L19 13"/><path d="M7 16.5h.01M10 16.5h.01"/>',
    'disk-off': '<rect x="3" y="13" width="18" height="7" rx="2"/><path d="M5 13l2.5-8h9L19 13"/><path d="M2 2l20 20"/>',
    warn: '<path d="M12 3.5l9.5 17h-19z"/><path d="M12 10v5M12 18h.01"/>',
    error: '<circle cx="12" cy="12" r="9"/><path d="M9 9l6 6M15 9l-6 6"/>',
    close: '<path d="M6 6l12 12M18 6L6 18"/>',
    more: '<circle cx="12" cy="5" r="1.6" fill="currentColor"/><circle cx="12" cy="12" r="1.6" fill="currentColor"/><circle cx="12" cy="19" r="1.6" fill="currentColor"/>',
    refresh: '<path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/>',
    reset: '<path d="M4 11a8 8 0 1 1 2.3 5.7"/><path d="M4 4v7h7"/>',
    download: '<path d="M12 4v11M7 10l5 5 5-5M5 20h14"/>',
    key: '<circle cx="8" cy="15" r="4"/><path d="M11 12l9-9M17 6l3 3M15 8l2 2"/>',
    globe: '<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18"/>',
    film: '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M7 4v16M17 4v16M3 9h4M3 15h4M17 9h4M17 15h4"/>',
    tv: '<rect x="3" y="6" width="18" height="12" rx="2"/><path d="M8 21h8M9 2l3 4 3-4"/>',
    eye: '<path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>',
    'eye-off': '<path d="M3 3l18 18"/><path d="M10.6 5.1A10 10 0 0 1 12 5c6.5 0 10 7 10 7a17 17 0 0 1-3 3.9M6.6 6.6C3.8 8.4 2 12 2 12s3.5 7 10 7a9.6 9.6 0 0 0 5.4-1.6"/>',
    plus: '<path d="M12 5v14M5 12h14"/>', minus: '<path d="M5 12h14"/>',
    trash: '<path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13"/>',
    file: '<path d="M14 3H6v18h12V7z"/><path d="M14 3v4h4"/><path d="M12 17v-6M9 14l3-3 3 3"/>',
    grip: '<path d="M9 6h.01M15 6h.01M9 12h.01M15 12h.01M9 18h.01M15 18h.01" stroke-width="3"/>',
    star: '<path d="M12 3l2.7 5.6 6.1.9-4.4 4.3 1 6.1L12 17l-5.4 2.9 1-6.1-4.4-4.3 6.1-.9z" fill="currentColor" stroke="none"/>',
    clock: '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>',
    link: '<path d="M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1 1"/><path d="M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1-1"/>',
    home: '<path d="M4 11l8-7 8 7v9H4z"/><path d="M10 20v-5h4v5"/>',
    user: '<circle cx="12" cy="8" r="4"/><path d="M4 21a8 8 0 0 1 16 0"/>',
    arrows: '<path d="M8 7l4-4 4 4M8 17l4 4 4-4M12 3v18"/>'
  };
  function icon(name, cls) { return '<svg class="i ' + (cls || '') + '" viewBox="0 0 24 24" aria-hidden="true">' + (ICONS[name] || '') + '</svg>'; }

  /* ------------------------------------------------------------------ yardımcılar */
  const LS = { get: (k, d) => { try { return localStorage.getItem(k) || d; } catch (e) { return d; } }, set: (k, v) => { try { localStorage.setItem(k, v); } catch (e) {} } };
  const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  const SIZES = [[1024, 640], [1440, 900], [1920, 1080]];
  let state = { lang: LS.get('proto.lang', 'tr'), size: LS.get('proto.size', '1920x1080'), fit: LS.get('proto.fit', '1') === '1', check: false, st: null };
  if (/[?&]lang=(tr|en)/.test(location.search)) state.lang = location.search.match(/lang=(tr|en)/)[1];
  if (/[?&]size=(\d+x\d+)/.test(location.search)) state.size = location.search.match(/size=(\d+x\d+)/)[1];
  if (/[?&]check=1/.test(location.search)) state.check = true;
  if (/[?&]fit=([01])/.test(location.search)) state.fit = location.search.match(/fit=([01])/)[1] === '1';

  const t = (k, v) => window.I18N.t(state.lang, k, v);

  /* ------------------------------------------------------------------ sahte görseller */
  function art(item, mode) {
    const a = item.art; const ttl = item.title[state.lang];
    const shapes = (a.shapes || []).map(s => '<i class="shape" style="' + s + '"></i>').join('');
    if (mode === 'poster') {
      const long = ttl.length > 16 ? ' long' : '';
      return '<div class="art' + long + '" style="background:' + a.bg + '">' + shapes +
        '<div class="art-title ' + (a.pos || 'bot') + '" style="font-family:' + (a.font === 'serif' ? '\'Noto Serif Display\',\'Noto Serif\',serif' : 'var(--font-family-ui)') +
        ';font-weight:' + (a.w || 800) + ';font-stretch:' + (a.stretch || '100%') + ';letter-spacing:' + (a.ls || '0') + ';color:' + (a.color || '#fff') + '">' + esc(a.upper ? ttl.toLocaleUpperCase(state.lang === 'tr' ? 'tr-TR' : 'en-US') : ttl) +
        '<span class="art-year">' + item.year + '</span></div></div>';
    }
    // backdrop / thumb: metinsiz
    return '<div class="art" style="background:' + (a.bd || a.bg) + '">' + shapes + '</div>';
  }
  function thumbArt(item, n) {
    const a = item.art; const ang = (n * 47) % 360;
    return '<div class="art" style="background:linear-gradient(' + ang + 'deg, rgba(0,0,0,.35), rgba(0,0,0,0) 60%),' + (a.bd || a.bg) + ';filter:none"></div>';
  }

  /* ------------------------------------------------------------------ bileşenler */
  const UI = {
    icon, esc, t, art, thumbArt,
    get lang() { return state.lang; },
    offline: false,
    title: it => it.title[state.lang],
    num: (n, d) => window.I18N.num(state.lang, n, d),
    dur: m => window.I18N.dur(state.lang, m),
    isOff(it) { return UI.offline && it.disk === 'arsiv'; },
    genres: it => it.genres.map(g => t('g_' + g)).join(', '),

    topbar(active, opts) {
      opts = opts || {};
      const nav = [['home', 's02-home.html'], ['movies', 's03-browse.html#movies'], ['series', 's03-browse.html#series'], ['unmatched', 's07-unmatched.html']];
      const unmatched = opts.unmatched === undefined ? 3 : opts.unmatched;
      return '<header class="topbar' + (opts.solid ? ' always-solid' : '') + '" role="banner">' +
        '<a class="wordmark" href="s02-home.html" aria-label="Makara"><span class="mark"></span>Makara</a>' +
        '<nav class="nav" aria-label="' + t('nav_label') + '">' + nav.map(([k, href]) =>
          '<a href="' + href + '"' + (active === k ? ' aria-current="page"' : '') + ' style="position:relative">' + t('nav_' + k) +
          (k === 'unmatched' && unmatched > 0 ? '<span class="count" aria-label="' + t('unmatched_count', { n: unmatched }) + '">' + unmatched + '</span>' : '') + '</a>').join('') + '</nav>' +
        '<div class="spacer"></div>' + (opts.status || '') +
        '<label class="search"' + (opts.searchValue ? ' style="border-color:var(--color-accent)"' : '') + '>' + icon('search', 'sm') + '<span class="vh">' + t('search_label') + '</span><input type="search" placeholder="' + t('search_ph') + '" value="' + esc(opts.searchValue || '') + '"><kbd>Ctrl F</kbd></label>' +
        '<a class="icon-btn ghost" href="s08-settings.html" title="' + t('nav_settings') + '" aria-label="' + t('nav_settings') + '"' + (active === 'settings' ? ' aria-pressed="true"' : '') + '>' + icon('settings') + '</a>' +
        '</header>';
    },

    scanPill(done, total) {
      return '<span class="status-pill" role="status"><span class="spinner" style="width:12px;height:12px"></span><span>' + t('scan_progress', { a: UI.num(done), b: UI.num(total) }) + '</span><span class="mini-bar"><i style="width:' + Math.round(done / total * 100) + '%"></i></span></span>';
    },

    banner(kind, iconName, html, actions, closable) {
      return '<div class="banner ' + kind + '" role="status"><span class="b-icon">' + icon(iconName) + '</span><div class="b-text">' + html + '</div>' + (actions || '') +
        (closable ? '<button class="icon-btn ghost" style="width:32px;height:32px" aria-label="' + t('close') + '" title="' + t('close') + '">' + icon('close', 'sm') + '</button>' : '') + '</div>';
    },

    href(it) { return it.kind === 'series' ? 's05-series.html' : 's04-movie.html'; },

    posterItem(it, o) {
      o = o || {};
      const off = UI.isOff(it);
      const cls = ['poster-item', off ? 'offline' : '', o.hover ? 'is-hover' : '', o.focus ? 'is-focus' : ''].join(' ');
      let badges = '';
      if (it.watched) badges += '<span class="check-dot" title="' + t('watched') + '" aria-label="' + t('watched') + '">' + icon('check') + '</span>';
      const inner = it.placeholder
        ? '<div class="placeholder">' + icon(it.kind === 'series' ? 'tv' : 'film') + '<span class="ph-title">' + esc(it.title[state.lang]) + '</span>' + (it.awaiting ? '<span class="badge badge-neutral">' + icon('clock') + t('awaiting_match') + '</span>' : '') + '</div>'
        : art(it, 'poster');
      const prog = (it.progress && !it.watched) ? '<div class="p-progress" aria-label="' + t('pct_watched', { n: Math.round(it.progress * 100) }) + '"><i style="width:' + Math.round(it.progress * 100) + '%"></i></div>' : '';
      const offB = off ? '<div class="p-bottom"' + (prog ? ' style="bottom:20px"' : '') + '><span class="badge badge-offline">' + icon('disk-off') + t('not_connected') + '</span></div>' : '';
      const sub = it.kind === 'series' ? it.yearRange : it.year;
      const cap = o.under ? '' : '<div class="cap"><b class="clamp">' + esc(UI.title(it)) + '</b><span>' + sub + '</span></div>';
      const under = o.under ? '<div class="under"><div class="u-title clamp">' + esc(UI.title(it)) + '</div><div class="u-sub"><span>' + sub + '</span>' + (it.kind === 'series' && it.seasons ? '<span>·</span><span class="clamp">' + t('season_count', { n: it.seasons }) + '</span>' : '') + '</div></div>' : '';
      return '<a class="' + cls + '" href="' + UI.href(it) + '" aria-label="' + esc(UI.title(it)) + (off ? ', ' + t('not_connected') : '') + '"><div class="poster">' + inner + cap + '<div class="p-badges">' + badges + '</div>' + offB + prog + '</div>' + under + '</a>';
    },

    landItem(cw, o) {
      o = o || {};
      const it = cw.item; const off = UI.isOff(it);
      let sub;
      if (cw.next) sub = t('cw_next', { s: cw.s, e: cw.e });
      else if (cw.s) sub = t('cw_ep', { s: cw.s, e: cw.e }) + ' · ' + t('min_left', { n: cw.left });
      else sub = t('min_left', { n: cw.left });
      return '<a class="land-item' + (off ? ' offline' : '') + (o.hover ? ' is-hover' : '') + '" href="s06-player.html"><div class="land">' + art(it, 'backdrop') +
        '<div class="l-shade"></div><div class="play-hint"><span>' + icon('play') + '</span></div>' +
        (off ? '<div class="p-badges"><span class="badge badge-offline">' + icon('disk-off') + t('not_connected') + '</span></div>' : '') +
        '<div class="l-text"><b class="clamp">' + esc(UI.title(it)) + '</b><span class="clamp" style="display:block">' + sub + '</span></div>' +
        (cw.p ? '<div class="p-progress"><i style="width:' + Math.round(cw.p * 100) + '%"></i></div>' : '') + '</div></a>';
    },

    rail(id, title, items, opts) {
      opts = opts || {};
      return '<section class="rail" aria-labelledby="rh-' + id + '"><div class="rail-head"><h2 id="rh-' + id + '">' + title + '</h2>' +
        (opts.seeAll ? '<a href="' + opts.seeAll + '">' + t('see_all') + icon('chev-r', 'sm') + '</a>' : '') + '</div>' +
        '<div class="rail-wrap"><button class="rail-arrow left" aria-label="' + t('scroll_left') + '">' + icon('chev-l') + '</button>' +
        '<div class="rail-track" tabindex="-1">' + items + '</div>' +
        '<button class="rail-arrow right" aria-label="' + t('scroll_right') + '">' + icon('chev-r') + '</button></div></section>';
    },

    skeletonRail(n, w) {
      let s = ''; for (let i = 0; i < n; i++) s += '<div class="sk" style="flex:none;width:' + (w || 'var(--poster-w)') + ';aspect-ratio:' + (w ? '16/9' : '2/3') + '"></div>';
      return '<section class="rail"><div class="rail-head"><div class="sk" style="width:220px;height:24px"></div></div><div class="rail-track" style="overflow:hidden">' + s + '</div></section>';
    },

    _dlg: 0,
    dialog(o) {
      const id = 'dlg-t' + (++UI._dlg);
      return '<div class="dialog ' + (o.cls || '') + '" role="' + (o.alert ? 'alertdialog' : 'dialog') + '" aria-modal="true" aria-labelledby="' + id + '">' +
        (o.icon ? '<div class="d-icon ' + (o.tone || '') + '">' + icon(o.icon, 'lg') + '</div>' : '') +
        '<h2 id="' + id + '">' + o.title + '</h2>' + (o.body || '') + '<div class="d-actions">' + (o.actions || '') + '</div></div>';
    },
    layer(inner) { return '<div class="layer">' + inner + '</div>'; },

    afterRender(root) {
      // raf okları
      root.querySelectorAll('.rail-wrap').forEach(w => {
        const tr = w.querySelector('.rail-track'); if (!tr) return;
        const l = w.querySelector('.rail-arrow.left'), r = w.querySelector('.rail-arrow.right');
        const upd = () => { if (!l) return; l.disabled = tr.scrollLeft < 4; r.disabled = tr.scrollLeft + tr.clientWidth >= tr.scrollWidth - 4; };
        if (l) { l.onclick = () => { tr.scrollLeft -= tr.clientWidth * 0.8; }; r.onclick = () => { tr.scrollLeft += tr.clientWidth * 0.8; }; }
        tr.addEventListener('scroll', upd); upd();
      });
      // kısaltılmış metne tam metin ipucu
      root.querySelectorAll('.clamp, .clamp-2, .clamp-3').forEach(el => {
        el.addEventListener('mouseenter', () => { if (el.scrollWidth > el.clientWidth + 1 || el.scrollHeight > el.clientHeight + 1) el.title = el.textContent; });
      });
      // klavye: raf içinde ←/→ odak gezinmesi (US-005)
      root.querySelectorAll('.rail-track').forEach(tr => {
        tr.addEventListener('keydown', e => {
          if (e.key !== 'ArrowRight' && e.key !== 'ArrowLeft') return;
          const items = [...tr.querySelectorAll('a')]; const i = items.indexOf(document.activeElement); if (i < 0) return;
          const n = items[i + (e.key === 'ArrowRight' ? 1 : -1)]; if (n) { n.focus(); n.scrollIntoView({ block: 'nearest', inline: 'nearest' }); e.preventDefault(); }
        });
      });
      const sc = root.querySelector('.app-scroll'), tb = root.querySelector('.topbar');
      if (sc && tb) sc.addEventListener('scroll', () => tb.classList.toggle('solid', sc.scrollTop > 24));
    }
  };
  window.UI = UI;

  /* ------------------------------------------------------------------ kabuk */
  function build() {
    const P = window.PAGE || { title: document.title, states: [['default', 'Varsayılan']] };
    const h = (location.hash || '').slice(1);
    state.st = P.states.some(s => s[0] === h) ? h : P.states[0][0];

    const bar = document.createElement('div'); bar.className = 'pbar';
    bar.innerHTML = '<a href="index.html">&larr; Prototip dizini</a><span class="pb-sep"></span><span class="pb-title">' + esc(P.title) + '</span><span class="pb-sep"></span>' +
      '<span class="pb-group"><span>Dil</span><button data-lang="tr">TR</button><button data-lang="en">EN</button></span>' +
      '<span class="pb-group"><span>Pencere</span>' + SIZES.map(s => '<button data-size="' + s[0] + 'x' + s[1] + '">' + s[0] + '×' + s[1] + '</button>').join('') + '</span>' +
      '<span class="pb-group"><button data-fit>Sığdır</button></span>' +
      (P.states.length > 1 ? '<span class="pb-group"><span>Durum</span><select data-state>' + P.states.map(s => '<option value="' + s[0] + '">' + esc(s[1]) + '</option>').join('') + '</select></span>' : '') +
      '<span class="pb-group"><button data-check title="Kesilen/taşan metinleri işaretler: pembe = taşma (hata), mavi kesik = kısaltma (…, izinli)">Taşma denetimi</button><span class="pb-report" hidden></span></span>';
    document.body.prepend(bar);

    const stage = document.createElement('main'); stage.className = 'stage';
    const frame = document.createElement('div'); frame.className = 'frame';
    const app = document.getElementById('app'); app.classList.add('app');
    app.parentNode.insertBefore(stage, app); frame.appendChild(app); stage.appendChild(frame);

    bar.addEventListener('click', e => {
      const b = e.target.closest('button'); if (!b) return;
      if (b.dataset.lang) { state.lang = b.dataset.lang; LS.set('proto.lang', state.lang); render(); }
      if (b.dataset.size) { state.size = b.dataset.size; LS.set('proto.size', state.size); layout(); render(); }
      if (b.hasAttribute('data-fit')) { state.fit = !state.fit; LS.set('proto.fit', state.fit ? '1' : '0'); layout(); }
      if (b.hasAttribute('data-check')) { state.check = !state.check; runCheck(); }
      sync();
    });
    const sel = bar.querySelector('[data-state]');
    if (sel) sel.addEventListener('change', () => { state.st = sel.value; history.replaceState(null, '', '#' + state.st); render(); });
    window.addEventListener('hashchange', () => { const x = location.hash.slice(1); if (P.states.some(s => s[0] === x)) { state.st = x; render(); sync(); } });
    window.addEventListener('resize', layout);

    function sync() {
      bar.querySelectorAll('[data-lang]').forEach(b => b.setAttribute('aria-pressed', b.dataset.lang === state.lang));
      bar.querySelectorAll('[data-size]').forEach(b => b.setAttribute('aria-pressed', b.dataset.size === state.size));
      bar.querySelector('[data-fit]').setAttribute('aria-pressed', state.fit);
      bar.querySelector('[data-check]').setAttribute('aria-pressed', state.check);
      if (sel) sel.value = state.st;
    }
    function layout() {
      const [w, hgt] = state.size.split('x').map(Number);
      app.style.width = w + 'px'; app.style.height = hgt + 'px';
      app.classList.toggle('compact', w < 1440);
      app.style.setProperty('--hero-h', Math.round(hgt * (w < 1440 ? 0.74 : 0.72)) + 'px');
      app.style.setProperty('--vh-scale', (hgt / 1080).toFixed(3));
      app.style.setProperty('--detail-h', Math.round(hgt * 0.68) + 'px');
      stage.classList.toggle('fit', state.fit);
      if (state.fit) {
        const s = Math.min((stage.clientWidth - 24) / w, (stage.clientHeight - 24) / hgt, 1);
        frame.style.transform = 'scale(' + s + ')'; frame.style.width = w + 'px'; frame.style.height = hgt + 'px';
        frame.style.marginBottom = (hgt * s - hgt) + 'px'; frame.style.transformOrigin = 'top center';
        frame.style.marginLeft = frame.style.marginRight = ((w * s - w) / 2) + 'px';
      } else { frame.style.transform = 'none'; frame.style.margin = '0'; }
    }
    function render() {
      document.documentElement.lang = state.lang;
      window.I18N.missing.length = 0;
      app.innerHTML = P.render(state.st);
      UI.afterRender(app);
      if (P.after) P.after(app, state.st);
      runCheck();
    }
    function runCheck() {
      app.classList.toggle('proto-check', state.check);
      app.querySelectorAll('.ovf-bad,.ovf-ok').forEach(e => e.classList.remove('ovf-bad', 'ovf-ok'));
      const rep = bar.querySelector('.pb-report');
      if (!state.check) { rep.hidden = true; return; }
      requestAnimationFrame(() => {
        let bad = 0, ok = 0; const bads = [];
        const ar = app.getBoundingClientRect(); const scale = ar.width / app.offsetWidth;
        app.querySelectorAll('*').forEach(el => {
          if (!el.offsetParent || el.closest('.rail-track .poster') && !el.closest('.cap')) return;
          if (el.matches('.vh, svg, svg *, input, .art, .art *, .rail-track, .app-scroll, .sp-body, .dialog, .layer, .stage, .bar, .bar *, .seek, .seek *, .sk, .subtitle, .backdrop, .backdrop *')) return;
          const hasText = [...el.childNodes].some(n => n.nodeType === 3 && n.textContent.trim());
          if (!hasText) return;
          const cs = getComputedStyle(el);
          const clamped = el.matches('.clamp, .clamp-2, .clamp-3') || cs.textOverflow === 'ellipsis';
          const over = el.scrollWidth > el.clientWidth + 1 && cs.overflow !== 'visible' || (cs.whiteSpace === 'nowrap' && el.scrollWidth > el.clientWidth + 1 && !clamped && cs.display !== 'inline');
          const r = el.getBoundingClientRect();
          const outside = !el.closest('.rail-track') && (r.right > ar.right + 1 || r.left < ar.left - 1) && r.width > 0;
          if ((over && clamped)) { el.classList.add('ovf-ok'); ok++; }
          else if (over || outside) { el.classList.add('ovf-bad'); bad++; bads.push(el.textContent.trim().slice(0, 40)); }
        });
        const miss = window.I18N.missing;
        rep.hidden = false; rep.className = 'pb-report' + (bad || miss.length ? ' bad' : '');
        rep.textContent = 'Taşma: ' + bad + ' · Kısaltma (…): ' + ok + (miss.length ? ' · Eksik çeviri: ' + miss.length : '');
        rep.title = bads.concat(miss).join(' | ');
        if (/[?&]check=1/.test(location.search)) {
          let n = document.getElementById('proto-auto-report');
          if (!n) { n = document.createElement('div'); n.id = 'proto-auto-report'; n.className = 'proto-note'; document.body.appendChild(n); }
          n.textContent = state.lang.toUpperCase() + ' ' + state.size + ' [' + state.st + '] taşma=' + bad + ' kısaltma=' + ok + ' eksik=' + miss.length + (bads.length ? ' :: ' + bads.slice(0, 6).join(' | ') : '') + (miss.length ? ' :: ' + miss.slice(0, 6).join(',') : '');
        }
      });
    }
    sync(); layout(); render();
    if (document.fonts && document.fonts.ready) document.fonts.ready.then(() => { layout(); runCheck(); });
  }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', build); else build();
})();

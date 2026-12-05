/* Kurgusal örnek kütüphane. Tüm adlar, özetler ve "posterler" uydurmadır; gerçek eser veya görsel yoktur.
   Posterler CSS gradient + tipografi ile üretilir (proto.js > art()). disk: 'arsiv' = harici disk ARSIV, 'home' = iç disk. */
(function () {
  const C = (s) => s; // okunabilirlik
  const M = [
    { id: 'tuz', kind: 'movie', year: 2023, min: 124, rating: 7.4, genres: ['thriller', 'drama'], disk: 'arsiv', progress: 0.58,
      title: { tr: 'Tuz ve Kül', en: 'Salt and Ash' },
      overview: { tr: 'Kuruyan bir tuz gölünün kıyısındaki kasabada, kayıp bir jeoloğun izini süren kız kardeşi, kasabanın yıllardır sakladığı sırrı adım adım ortaya çıkarır.', en: 'In a town on the shore of a drying salt lake, a missing geologist’s sister follows his trail and slowly uncovers the secret the town has kept for years.' },
      file: 'Tuz.ve.Kul.2023.2160p.WEB-DL.HEVC.10bit.mkv', res: '3840×2160 · HEVC 10-bit', folder: '/media/kullanici/ARSIV/Filmler/Tuz ve Kül (2023)',
      art: { bg: C('radial-gradient(circle at 50% 30%, #f8dca8 0 13%, rgba(248,220,168,0) 14%), linear-gradient(170deg, #2b1a12 0%, #8a4524 52%, #e2a96a 78%, #f1d3a2 100%)'), bd: 'radial-gradient(circle at 70% 36%, #f8dca8 0 44px, rgba(248,220,168,0) 46px), linear-gradient(180deg, #3a2215 0%, #a0552c 55%, #e6b277 75%, #efd9b0 100%)', pos: 'bot', font: 'serif', w: 700, upper: true, ls: '.06em' } },
    { id: 'kuzey', kind: 'movie', year: 2021, min: 112, rating: 7.9, genres: ['scifi', 'drama'], disk: 'arsiv',
      title: { tr: 'Kuzey Işığı', en: 'Northern Light' },
      overview: { tr: 'Kutup istasyonunda tek başına kışlayan bir telsizci, gökyüzündeki ışıkların bir mesaj taşıdığına inanmaya başlar.', en: 'A radio operator wintering alone at a polar station begins to believe the lights in the sky carry a message.' },
      art: { bg: 'linear-gradient(180deg, #04101c 0%, #0b3442 40%, #1d8a6f 62%, #0a1d26 100%)', shapes: ['left:-20%;right:-20%;top:28%;height:22%;border-radius:50%;background:rgba(120,255,200,.25);transform:rotate(-8deg)'], pos: 'top', w: 300, ls: '.12em', upper: true } },
    { id: 'vapur', kind: 'movie', year: 2019, min: 98, rating: 7.1, genres: ['drama'], disk: 'arsiv', watched: true,
      title: { tr: 'Son Vapur', en: 'The Last Ferry' },
      overview: { tr: 'Boğaz’daki son gece seferinde karşılaşan iki yabancının bir saatlik yolculuğu.', en: 'Two strangers share the hour-long crossing of the last night ferry.' },
      art: { bg: 'radial-gradient(circle at 30% 62%, #ffcf7a 0 2%, rgba(255,207,122,0) 3%), radial-gradient(circle at 62% 60%, #ffcf7a 0 1.5%, rgba(255,207,122,0) 2.5%), linear-gradient(180deg, #0c1530 0%, #1b2a55 55%, #0a0f20 56%, #121b38 100%)', pos: 'top', font: 'serif', w: 400 } },
    { id: 'yorunge', kind: 'movie', year: 2024, min: 131, rating: 6.8, genres: ['scifi', 'adventure'], disk: 'arsiv',
      title: { tr: 'Yörünge 7', en: 'Orbit Seven' },
      overview: { tr: 'Arızalı bir ikmal mekiğinde mahsur kalan yedi kişilik mürettebat, Dünya’ya dönmek için 40 saatlik bir plan yapmak zorundadır.', en: 'Stranded on a crippled supply shuttle, a crew of seven has 40 hours to plan their way home.' },
      art: { bg: 'radial-gradient(circle at 50% 46%, #0a0a12 0 24%, #e9eef7 24.5% 25.5%, rgba(0,0,0,0) 26%), radial-gradient(circle at 50% 46%, #2a3a6a 0 40%, #05060c 70%)', pos: 'bot', w: 800, stretch: '75%', upper: true, ls: '.04em' } },
    { id: 'liman', kind: 'movie', year: 2018, min: 105, rating: 6.9, genres: ['thriller', 'mystery'], disk: 'arsiv', watched: true,
      title: { tr: 'Sessiz Liman', en: 'Quiet Harbor' },
      art: { bg: 'linear-gradient(180deg, #8d9aa6 0%, #5c6b78 45%, #2a333c 100%)', shapes: ['left:58%;top:30%;width:4%;height:42%;background:#1c232a'], pos: 'top', font: 'serif', w: 400, color: '#10161c' },
      overview: { tr: 'Sisli bir liman kasabasında bir deniz fenerinin bekçisi ortadan kaybolur.', en: 'In a fog-bound harbor town, a lighthouse keeper vanishes.' } },
    { id: 'cam', kind: 'movie', year: 2022, min: 118, rating: 7.2, genres: ['scifi'], disk: 'arsiv',
      title: { tr: 'Cam Şehir', en: 'Glass City' },
      overview: { tr: 'Her duvarın ekran olduğu bir şehirde, görünmez olmayı seçen bir kadın.', en: 'In a city where every wall is a screen, one woman chooses to become invisible.' },
      art: { bg: 'linear-gradient(135deg, #12e0e0 0%, #2a46d8 45%, #c022c8 100%)', shapes: ['left:20%;top:20%;width:30%;height:60%;border:2px solid rgba(255,255,255,.6)', 'left:45%;top:35%;width:35%;height:45%;border:2px solid rgba(255,255,255,.45)'], pos: 'bot', w: 700, upper: true } },
    { id: 'agustos', kind: 'movie', year: 2016, min: 101, rating: 6.5, genres: ['romance', 'drama'], disk: 'arsiv',
      title: { tr: 'Ağustos Gecesi', en: 'An August Night' },
      overview: { tr: 'Ege’de bir yaz düğününde yıllar sonra karşılaşan iki eski sevgili.', en: 'Two former lovers meet again at a summer wedding on the Aegean coast.' },
      art: { bg: 'linear-gradient(180deg, #2b1846 0%, #8b3a7a 50%, #f08a6b 100%)', pos: 'mid', font: 'serif', w: 400 } },
    { id: 'bozkir', kind: 'movie', year: 2020, min: 127, rating: 8.1, genres: ['drama'], disk: 'arsiv', progress: 0.3,
      title: { tr: 'Bozkırda Bir Ses', en: 'A Voice on the Steppe' },
      overview: { tr: 'Köyünün son öğretmeni, okulun kapanmasından önceki son dönemde öğrencileriyle bir radyo programı hazırlar.', en: 'In the last term before the school closes, a village’s only teacher makes a radio show with her pupils.' },
      art: { bg: 'linear-gradient(180deg, #f3e2b3 0%, #e0b65e 55%, #9a6b2a 56%, #5a3d17 100%)', pos: 'top', font: 'serif', w: 700, color: '#3b2608' } },
    { id: 'kumpanya', kind: 'movie', year: 2017, min: 109, rating: 6.6, genres: ['adventure', 'comedy'], disk: 'arsiv',
      title: { tr: 'Gölgeler Kumpanyası', en: 'The Shadow Company' },
      overview: { tr: 'Batmak üzere olan bir gezici tiyatro kumpanyası, son bir turneye çıkar.', en: 'A failing travelling theatre troupe sets off on one last tour.' },
      art: { bg: 'radial-gradient(ellipse at 50% 100%, #2f6b3a 0 40%, #0d2412 75%)', pos: 'top', w: 800, upper: true, stretch: '80%' } },
    { id: 'saat', kind: 'movie', year: 2015, min: 96, rating: 7.0, genres: ['mystery', 'thriller'], disk: 'arsiv', watched: true,
      title: { tr: 'Saat Kulesi', en: 'The Clock Tower' },
      overview: { tr: 'Her gece 03.17’de duran bir saat kulesi ve onu tamir etmeye gelen saatçi.', en: 'A clock tower that stops at 3:17 every night, and the clockmaker sent to fix it.' },
      art: { bg: 'radial-gradient(circle at 50% 38%, #e9d9b8 0 18%, #6b4a2a 18.5% 20%, rgba(0,0,0,0) 20.5%), linear-gradient(180deg, #3b2a1c, #1a120b)', pos: 'bot', font: 'serif', w: 700 } },
    { id: 'derin', kind: 'movie', year: 2021, min: 88, rating: 8.3, genres: ['documentary'], disk: 'home',
      title: { tr: 'Derin Mavi Sessizlik', en: 'Deep Blue Silence' },
      overview: { tr: 'Okyanusun 4.000 metre altındaki yaşamı izleyen bir belgesel.', en: 'A documentary about life 4,000 metres below the ocean surface.' },
      art: { bg: 'linear-gradient(180deg, #1b6fa8 0%, #0b2f5a 40%, #020814 100%)', shapes: ['left:30%;top:58%;width:8px;height:8px;border-radius:50%;background:#9ff', 'left:62%;top:70%;width:5px;height:5px;border-radius:50%;background:#9ff'], pos: 'top', w: 300, ls: '.1em', upper: true } },
    { id: 'pusula', kind: 'movie', year: 2019, min: 114, rating: 6.4, genres: ['adventure'], disk: 'home',
      title: { tr: 'Pusula', en: 'Compass' },
      overview: { tr: 'Dedesinden kalan bir pusulayla Kaçkarlar’a çıkan iki kardeş.', en: 'Two siblings climb the Kaçkar Mountains with their grandfather’s compass.' },
      art: { bg: 'linear-gradient(160deg, #ff8a3d 0%, #d2552a 45%, #134e5e 100%)', shapes: ['left:50%;top:22%;width:2px;height:40%;background:#fff;transform:rotate(30deg)'], pos: 'bot', w: 800, upper: true, ls: '.2em' } },
    { id: 'kagit', kind: 'movie', year: 2023, min: 92, rating: 7.7, genres: ['animation', 'family'], disk: 'home',
      title: { tr: 'Kâğıttan Kuşlar', en: 'Paper Birds' },
      overview: { tr: 'Bir kâğıt fabrikasında canlanan origami kuşların şehirden kaçışı.', en: 'Origami birds come alive in a paper mill and plan their escape from the city.' },
      art: { bg: 'linear-gradient(180deg, #ffe9d6 0%, #ffd1dc 50%, #c9e4ff 100%)', shapes: ['left:30%;top:30%;width:0;height:0;border-left:30px solid transparent;border-right:30px solid transparent;border-bottom:44px solid #ff8fa3;transform:rotate(-20deg)'], pos: 'bot', w: 800, color: '#2c2440' } },
    { id: 'sinir', kind: 'movie', year: 2014, min: 103, rating: 7.3, genres: ['thriller', 'drama'], disk: 'home',
      title: { tr: 'Sınırdaki Ev', en: 'The House on the Border' },
      overview: { tr: 'İki ülkenin sınırında kalan bir evin sahipleri, bir gece kapılarını çalan yabancıyı içeri alır.', en: 'A couple whose house sits on a national border lets in a stranger one night.' },
      art: { bg: 'linear-gradient(90deg, #3a3f46 0 50%, #6a2f2f 50% 100%)', shapes: ['left:38%;top:44%;width:24%;height:22%;background:#11151a'], pos: 'top', w: 700, upper: true } }
  ];

  const S = [
    { id: 'frekans', kind: 'series', year: 2022, yearRange: '2022–', seasons: 2, rating: 8.0, genres: ['scifi', 'mystery'], disk: 'arsiv', progress: 0.62,
      title: { tr: 'Kayıp Frekans', en: 'Lost Frequency' },
      overview: { tr: 'Küçük bir sahil kasabasının yerel radyosunda gece yarısı beliren yabancı bir yayın, yıllar önce kaybolan bir çocuğun sesini taşımaktadır. Yayın sorumlusu Deniz, sinyalin kaynağını bulmaya çalıştıkça kasabanın geçmişiyle yüzleşmek zorunda kalır.', en: 'A strange midnight broadcast on a small coastal town’s local radio carries the voice of a child who vanished years ago. As station manager Deniz tries to trace the signal, she is forced to confront the town’s past.' },
      art: { bg: 'repeating-linear-gradient(90deg, rgba(255,255,255,.06) 0 2px, rgba(0,0,0,0) 2px 9px), radial-gradient(circle at 50% 40%, #3ce0d0 0 2%, rgba(60,224,208,.25) 2.5% 16%, rgba(0,0,0,0) 30%), linear-gradient(180deg, #061a24 0%, #0d3b4d 60%, #04121a 100%)',
        bd: 'repeating-linear-gradient(90deg, rgba(255,255,255,.04) 0 2px, rgba(0,0,0,0) 2px 12px), radial-gradient(circle at 72% 38%, #5ff0df 0 6px, rgba(60,224,208,.30) 9px 90px, rgba(60,224,208,0) 260px), linear-gradient(180deg, #071c27 0%, #0f4558 58%, #06161f 100%)', pos: 'bot', w: 800, upper: true, ls: '.08em', stretch: '85%' } },
    { id: 'ekspres', kind: 'series', year: 2020, yearRange: '2020–2023', seasons: 3, rating: 7.8, genres: ['drama', 'mystery'], disk: 'arsiv',
      title: { tr: 'Anadolu Ekspresi', en: 'Anatolia Express' },
      overview: { tr: 'Kars’a giden bir yataklı vagonda, her sezon farklı bir yolcunun hikâyesi.', en: 'Each season follows a different passenger aboard a sleeper train bound for Kars.' },
      art: { bg: 'linear-gradient(180deg, #f2f0ea 0%, #c7c2b6 55%, #6b2a22 56%, #3d1712 100%)', pos: 'top', font: 'serif', w: 700, color: '#3d1712' } },
    { id: 'vardiya', kind: 'series', year: 2021, yearRange: '2021–', seasons: 2, rating: 7.5, genres: ['crime', 'drama'], disk: 'arsiv',
      title: { tr: 'Gece Vardiyası', en: 'Night Shift' },
      overview: { tr: 'İstanbul’da bir acil servisin gece ekibi ve kapıdan giren her vakanın arkasındaki suç.', en: 'The night crew of an Istanbul emergency room, and the crime behind every case that walks in.' },
      art: { bg: 'linear-gradient(180deg, #0a0a0a 0%, #1a1f2e 70%, #2e3f8f 100%)', shapes: ['left:15%;right:15%;top:42%;height:3px;background:#ffd166'], pos: 'bot', w: 800, upper: true, stretch: '75%' } },
    { id: 'mavi', kind: 'series', year: 2019, yearRange: '2019', seasons: 1, rating: 8.4, genres: ['documentary'], disk: 'arsiv', watched: true,
      title: { tr: 'Mavi Yolculuk', en: 'Blue Voyage' },
      overview: { tr: 'Bodrum’dan Kaş’a altı bölümlük bir tekne belgeseli.', en: 'A six-part boat documentary from Bodrum to Kaş.' },
      art: { bg: 'linear-gradient(180deg, #8fd3ff 0%, #2a8fd6 50%, #0a4d8c 100%)', pos: 'top', font: 'serif', w: 400 } },
    { id: 'labirent', kind: 'series', year: 2023, yearRange: '2023–', seasons: 1, rating: 7.2, genres: ['mystery'], disk: 'arsiv',
      title: { tr: 'Labirent Sokak', en: 'Labyrinth Street' },
      overview: { tr: 'Haritalarda görünmeyen bir sokakta yaşayan komşuların birbirine bağlı sırları.', en: 'Neighbours on a street missing from every map share interlocking secrets.' },
      art: { bg: 'repeating-linear-gradient(45deg, #2b2b2b 0 14px, #3a3a3a 14px 28px)', shapes: ['left:15%;top:15%;right:15%;bottom:15%;border:3px solid #e8c547'], pos: 'mid', w: 800, upper: true, color: '#e8c547' } },
    { id: 'akademi', kind: 'series', year: 2018, yearRange: '2018–2020', seasons: 3, rating: 7.6, genres: ['animation', 'comedy'], disk: 'home',
      title: { tr: 'Yıldız Tozu Akademisi', en: 'Stardust Academy' },
      overview: { tr: 'Uzay korsanlığı okulunda sınıfta kalmak üzere olan dört öğrenci.', en: 'Four students about to flunk out of a school for space pirates.' },
      art: { bg: 'radial-gradient(circle at 70% 25%, #fff6a8 0 6%, rgba(0,0,0,0) 7%), linear-gradient(180deg, #2a0f5c 0%, #6a2bb8 60%, #ff7ac3 100%)', pos: 'bot', w: 800 } },
    { id: 'marti', kind: 'series', year: 2024, yearRange: '2024–', seasons: 1, rating: 7.0, genres: ['thriller'], disk: 'home',
      title: { tr: 'Kod Adı: Martı', en: 'Codename: Seagull' },
      overview: { tr: 'Emekliliğine bir hafta kalan bir istihbarat analistinin son operasyonu.', en: 'An intelligence analyst one week from retirement takes on a final operation.' },
      art: { bg: 'linear-gradient(180deg, #d9dde2 0%, #9aa4ae 100%)', shapes: ['left:30%;top:28%;width:40%;height:6px;background:#111;transform:rotate(-12deg)', 'left:44%;top:28%;width:40%;height:6px;background:#111;transform:rotate(12deg)'], pos: 'bot', w: 800, upper: true, color: '#111', stretch: '80%' } }
  ];

  const AWAIT = { id: 'wander', kind: 'movie', year: 2022, placeholder: true, awaiting: true, disk: 'home', genres: [],
    title: { tr: 'Ada Masali', en: 'Ada Masali' }, art: { bg: '#1D222D' } };

  const EP = { // Kayıp Frekans bölümleri
    1: [
      ['Pilot', 'Pilot', 52], ['Parazit', 'Static', 47], ['Kıyı İstasyonu', 'Shore Station', 49], ['Eski Kasetler', 'Old Tapes', 50],
      ['Deniz Feneri', 'The Lighthouse', 46], ['Sinyal Kulesi', 'Signal Tower', 51], ['Karşı Yayın', 'Counter Broadcast', 48], ['Sessizlik', 'Silence', 58]
    ],
    2: [
      ['Sessiz Kanal', 'Silent Channel', 47], ['Yankı', 'Echo', 51], ['Paralel Hat', 'Parallel Line', 49], ['Kırık Anten', 'Broken Antenna', 52],
      ['Kayıp Sinyal', 'Lost Signal', 48], ['Gece Yayını', 'Night Broadcast', 50], ['Beyaz Gürültü', 'White Noise', 55], ['Son Frekans', 'Final Frequency', 61]
    ],
    0: [['Kamera Arkası', 'Behind the Scenes', 24], ['Kasabanın Sesleri', 'Voices of the Town', 18]]
  };
  const EP_OV = {
    tr: ['Deniz, gece yarısı yayınının kaydını ilk kez dinler.', 'Kasabanın eski radyo mühendisi konuşmayı reddeder.', 'İki farklı frekansta aynı ses duyulur.', 'Fırtınada devrilen anten yeni bir ipucu bırakır.', 'Deniz sinyalin kaynağına bir adım daha yaklaşır; ama yayın bu kez onun adını söyler.', 'Kasaba halkı radyo istasyonunun önünde toplanır.', 'Kayıtlardaki parazitin içinde bir koordinat gizlidir.', 'Sezon finali: sinyalin kaynağı ortaya çıkar.'],
    en: ['Deniz listens to the midnight broadcast recording for the first time.', 'The town’s former radio engineer refuses to talk.', 'The same voice is heard on two different frequencies.', 'The antenna felled by the storm leaves a new clue.', 'Deniz gets one step closer to the source of the signal, but this time the broadcast says her name.', 'Townspeople gather outside the radio station.', 'A coordinate is hidden in the static of the recordings.', 'Season finale: the source of the signal is revealed.']
  };

  const byId = Object.fromEntries(M.concat(S, [AWAIT]).map(x => [x.id, x]));
  window.DATA = {
    movies: M, series: S, all: M.concat(S), byId, EP, EP_OV, awaiting: AWAIT,
    continueWatching: [
      { item: byId.frekans, s: 2, e: 5, p: 0.62, left: 18 },
      { item: byId.tuz, p: 0.58, left: 52 },
      { item: byId.ekspres, s: 3, e: 1, next: true, p: 0 },
      { item: byId.bozkir, p: 0.3, left: 89 },
      { item: byId.akademi, s: 1, e: 3, p: 0.2, left: 17 }
    ],
    recent: ['marti', 'kagit', 'yorunge', 'labirent', 'wander', 'tuz', 'cam', 'derin', 'vardiya', 'kuzey', 'bozkir', 'pusula', 'mavi', 'sinir', 'vapur', 'akademi', 'saat'].map(id => byId[id]),
    disks: { arsiv: { label: 'ARSIV' } },
    unmatched: [
      { file: 'rastgele_video_final2.mp4', folder: '/home/kullanici/Videolar', reason: 'unparsed', size: '1,2 GB' },
      { file: 'The.Lantern.Keepers.1080p.WEBRip.x264.mkv', folder: '/media/kullanici/ARSIV/Filmler', reason: 'ambiguous', size: '2,4 GB', guess: { kind: 'movie', name: 'The Lantern Keepers', year: '' } },
      { file: 'Kasaba.Hikayeleri.S01E03.720p.mkv', folder: '/media/kullanici/ARSIV/Diziler/Kasaba Hikayeleri', reason: 'noresult', size: '640 MB', guess: { kind: 'series', name: 'Kasaba Hikayeleri', year: '' } }
    ]
  };
})();

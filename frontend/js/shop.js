/* TOKO: bingkai, latar, karakter. Data dari GET /api/shop, beli lewat POST /api/shop/buy, pasang lewat POST /api/shop/equip. */
(function () {
  'use strict';

  var $ = function (id) { return document.getElementById(id); };
  var shop = null;          // balasan terakhir dari server
  var selected = null;      // id bingkai yang sedang dilihat di panel pratinjau
  var canBuy = false;       // false untuk tamu
  var initial = '?';
  var tiles = {};           // id -> { btn, tag }
  var GRIDS = { frame: 'shGridFrame', background: 'shGridBg', character: 'shGridChar' };
  var BG_SWATCH = {   // pratinjau latar sementara dari warna, sampai gambar latarnya dipasang
    malam: 'linear-gradient(#0d2a2e 0 55%, #1b4a4f 55% 78%, #2b3a3a 78%)',
    padang: 'linear-gradient(#f4d58a 0 55%, #e0b25c 55% 78%, #c48f45 78%)',
    hutan_siang: 'url(assets/bg/hutan_siang/scene.png) center / cover no-repeat',
    hutan_malam: 'url(assets/bg/hutan_malam/scene.png) center / cover no-repeat'
  };
  var busy = false;

  function avatar(frameId, unit, side) {
    var wrap = document.createElement('span');
    wrap.className = 'mv-fr mv-fr--' + frameId;
    if (unit) {   // tanpa ukuran: ukuran diatur CSS (panel pratinjau, berbeda di HP)
      wrap.style.setProperty('--u', unit + 'px');
      wrap.style.setProperty('--s', side + 'px');
    }
    wrap.setAttribute('aria-hidden', 'true');
    var frame = document.createElement('span');
    frame.className = 'mv-frame';
    var inner = document.createElement('span');
    inner.className = 'mv-frame-in';
    inner.textContent = initial;
    frame.appendChild(inner);
    wrap.appendChild(frame);
    return wrap;
  }

  // gambar kecil sesuai jenis barang: bingkai (avatar), latar (kotak warna), karakter (sprite berdiri)
  function visual(item, big) {
    if (item.kind === 'background') {
      var sw = document.createElement('span');
      sw.className = 'sh-swatch' + (big ? ' sh-swatch--big' : '');
      sw.style.background = BG_SWATCH[item.id] || BG_SWATCH.malam;
      sw.setAttribute('aria-hidden', 'true');
      return sw;
    }
    if (item.kind === 'character') {
      var img = document.createElement('img');
      img.className = 'sh-char' + (big ? ' sh-char--big' : '');
      img.alt = '';
      img.src = 'assets/characters/' + item.id + '_idle.png';
      img.addEventListener('error', function () { img.style.visibility = 'hidden'; });
      return img;
    }
    return big ? avatar(item.id) : avatar(item.id, 3, 44);
  }

  function find(id) { return shop.items.filter(function (i) { return i.id === id; })[0]; }

  function say(text, isError) {
    var m = $('shMsg');
    m.textContent = text || '';
    m.classList.toggle('is-error', !!isError);
  }

  function showNote(html) {
    var n = $('shNote');
    n.innerHTML = html;
    n.hidden = false;
    $('shLayout').hidden = true;
  }

  function tagFor(item) {
    if (item.equipped) return { text: 'Terpasang', on: true };
    if (item.owned) return { text: 'Dimiliki', on: false };
    return { text: item.price + ' koin', on: false };
  }

  function buildTiles() {
    Object.keys(GRIDS).forEach(function (k) { $(GRIDS[k]).replaceChildren(); });
    tiles = {};
    shop.items.forEach(function (item) {
      var li = document.createElement('li');
      var btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'sh-tile';
      btn.appendChild(visual(item, false));
      var name = document.createElement('span');
      name.className = 'sh-tile-name';
      name.textContent = item.name;
      var tag = document.createElement('span');
      tag.className = 'sh-tile-tag';
      btn.appendChild(name);
      btn.appendChild(tag);
      btn.addEventListener('click', function () { select(item.id); });
      li.appendChild(btn);
      $(GRIDS[item.kind] || GRIDS.frame).appendChild(li);
      tiles[item.id] = { btn: btn, tag: tag };
    });
  }

  function select(id) {
    selected = id;
    say('');
    update();
  }

  // memperbarui teks dan status di tempat, supaya fokus keyboard tidak hilang
  function update() {
    $('shCoins').textContent = shop.coins;
    shop.items.forEach(function (item) {
      var t = tiles[item.id];
      var tag = tagFor(item);
      t.tag.textContent = tag.text;
      t.tag.classList.toggle('is-on', tag.on);
      t.btn.setAttribute('aria-pressed', String(item.id === selected));
    });

    var it = find(selected);
    $('shStage').replaceChildren(visual(it, true));
    $('shName').textContent = it.name;
    $('shDesc').textContent = it.description;
    $('shState').textContent = it.equipped ? 'Terpasang' : it.owned ? 'Dimiliki' : it.price + ' koin';

    var act = $('shAct');
    act.disabled = busy;
    if (it.kind === 'character' && it.owned) { act.textContent = 'Dimiliki: pilih saat mulai main'; act.disabled = true; }
    else if (it.equipped) { act.textContent = 'Terpasang'; act.disabled = true; }
    else if (it.owned) act.textContent = 'Pasang';
    else if (!canBuy) { act.textContent = 'Masuk untuk membeli'; act.disabled = true; }
    else if (shop.coins < it.price) { act.textContent = 'Koin kurang ' + (it.price - shop.coins); act.disabled = true; }
    else act.textContent = 'Beli ' + it.price + ' koin';

    $('shHint').textContent = !canBuy
      ? 'Kamu masuk sebagai tamu. Tamu bisa melihat isi toko, tetapi hanya akun yang masuk yang bisa membeli.'
      : shop.coins === 0
        ? 'Kumpulkan koin lewat mode Survival. Setiap poin yang kamu amankan jadi satu koin.'
        : '';
  }

  async function act() {
    var it = find(selected);
    if (busy || it.equipped || (it.kind === 'character' && it.owned)) return;
    var buying = !it.owned;
    busy = true;
    update();
    try {
      var res = await fetch(buying ? '/api/shop/buy' : '/api/shop/equip', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ item_id: it.id })
      });
      var data = await res.json().catch(function () { return {}; });
      if (!res.ok) throw new Error(data.error || 'Permintaan gagal. Coba lagi.');
      shop = data;
      selected = it.id;
      say(it.name + (buying ? ' dibeli.' : ' dipasang.'));
    } catch (err) {
      say(err instanceof TypeError ? 'Tidak bisa terhubung ke server. Coba lagi.' : err.message, true);
    }
    busy = false;
    update();
    $('shAct').focus();
  }

  async function load() {
    var res;
    try { res = await fetch('/api/shop', { credentials: 'same-origin' }); }
    catch (e) { res = null; }
    if (res && res.status === 401) {
      showNote('<p>Masuk dulu untuk melihat toko.</p><p><a href="login.html">Masuk atau daftar</a></p>');
      return;
    }
    if (!res || !res.ok) {
      showNote('<p>Toko gagal dimuat.</p><p><a href="shop.html">Muat ulang halaman</a></p>');
      return;
    }
    shop = await res.json();

    try {
      var me = await fetch('/api/auth/me', { credentials: 'same-origin' });
      if (me.ok) {
        var u = await me.json();
        initial = (u.name || u.username || '?').charAt(0).toUpperCase();
        canBuy = u.role !== 'guest';
      }
    } catch (e) { /* tanpa nama: huruf awal "?" dan tombol beli tetap dinonaktifkan */ }

    buildTiles();
    selected = shop.equipped;
    $('shLayout').hidden = false;
    $('shAct').addEventListener('click', act);
    update();
  }

  load();
})();

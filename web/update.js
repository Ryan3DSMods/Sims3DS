// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
// Sims3DS Updater: replaces only the app on a card that already has the game (the "Update the game" half of index.html). Two ways to run:
//   - on the site: the app files come from dist/ (filled from the latest release by pages.yml);
//   - as one file (tools/release/make_updater.py): they are inside the page (window.SIMS3DS_EMBED), works offline.
'use strict';
(() => {
  const $ = (id) => document.getElementById(id);
  const embed = window.SIMS3DS_EMBED || null;
  // which 3DS: 'new' (New 3DS family) or 'old' (3DS, 3DS XL, 2DS); app.js reads it from the page too
  let model = '';
  const ciaName = () => (model === 'old' ? 'sims-old3ds.cia' : 'sims.cia');
  const files = () => ['sims.3dsx', ciaName()]; // -> 3ds/sims/sims.3dsx, cia/<name>
  async function choose(m) {
    model = m;
    let there = !embed || !!embed.files[ciaName()];
    if (!embed && m === 'old') { // the site hands out the latest release, which can be older than this page
      try { there = (await fetch('dist/update-old3ds.txt', { cache: 'no-cache' })).ok; } catch (e) { there = true; }
      if (model !== m) return;
    }
    $('notYet').hidden = there;
    if (there) document.documentElement.dataset.console = m; else delete document.documentElement.dataset.console;
    document.querySelectorAll('.cianame').forEach((e) => { e.textContent = ciaName(); });
    links();
    document.dispatchEvent(new Event('console'));
  }

  async function appFile(name) {
    if (embed) return Uint8Array.from(atob(embed.files[name]), (c) => c.charCodeAt(0));
    const r = await fetch('dist/' + name, { cache: 'no-cache' });
    if (!r.ok) throw new Error('Could not download ' + name + ' (' + r.status + '). Check your internet connection and try again.');
    return new Uint8Array(await r.arrayBuffer());
  }
  // a cut download or an error page must never end up on the card
  function check(name, b) {
    const ok = name.endsWith('.3dsx') ? b.length > 100000 && b[0] === 0x33 && b[1] === 0x44 && b[2] === 0x53 && b[3] === 0x58
      : b.length > 100000 && b[0] === 0x20 && b[1] === 0x20 && b[2] === 0 && b[3] === 0;
    if (!ok) throw new Error(name + ' did not arrive complete. Nothing was changed on your card; please try again.');
  }

  // FAT32 names are case-insensitive, the browser's are not everywhere: find what is really on the card
  async function sub(dir, name) {
    for await (const [n, h] of dir.entries()) if (h.kind === 'directory' && n.toLowerCase() === name.toLowerCase()) return h;
    return null;
  }
  /// The card's root and its 3ds/sims folder. Also when the 3ds or sims folder itself was picked.
  async function findGame(picked) {
    const tds = await sub(picked, '3ds');
    const sims = tds && await sub(tds, 'sims');
    if (sims && await sub(sims, 'GameData')) return { root: picked, sims };
    if ((await sub(picked, 'GameData')) || ((await sub(picked, 'sims')) && await sub(await sub(picked, 'sims'), 'GameData')))
      throw new Error('You picked a folder inside the card. Please pick the SD card itself (the drive).');
    throw new Error('Sims3DS was not found on "' + picked.name + '" (no 3ds/sims/GameData folder). Pick the SD card itself. If you don\'t have the game yet, choose "Set up the game" instead.');
  }

  const same = (a, b) => { if (a.length !== b.length) return false; for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return false; return true; };
  async function readFile(dir, name) {
    try { return new Uint8Array(await (await (await dir.getFileHandle(name)).getFile()).arrayBuffer()); }
    catch (e) { if (e.name === 'NotFoundError') return null; throw e; }
  }
  async function writeFile(dir, name, data) {
    // createWritable writes a side file and swaps it in on close: an interrupted write leaves the old version
    const w = await (await dir.getFileHandle(name, { create: true })).createWritable({ keepExistingData: false });
    try { await w.write(data); await w.close(); }
    catch (e) { try { await w.abort(); } catch (_) { /* already closed */ } throw e; }
  }

  async function listFiles(dir, path = []) {
    const out = [];
    for await (const [n, h] of dir.entries()) {
      if (h.kind === 'directory') out.push({ path, name: n, dir: true }, ...await listFiles(h, [...path, n]));
      else out.push({ path, name: n, handle: h });
    }
    return out;
  }
  async function backup(sims) {
    const saves = await sub(sims, 'Saves');
    if (!saves) return '';
    setPhase('Looking at your saves...', 0.02);
    const files = await listFiles(saves);
    if (!files.length) return '';
    const taken = new Set();
    for await (const [n] of sims.entries()) taken.add(n.toLowerCase());
    const d = new Date(), day = [d.getFullYear(), d.getMonth() + 1, d.getDate()].map((v) => String(v).padStart(2, '0')).join('-');
    let name = 'Saves-backup-' + day;
    for (let i = 2; taken.has(name.toLowerCase()); i++) name = 'Saves-backup-' + day + '-' + i;
    const to = await sims.getDirectoryHandle(name, { create: true });
    const dirs = new Map([['', to]]);
    try {
      let i = 0;
      for (const f of files) {
        const parent = dirs.get(f.path.join('/'));
        if (f.dir) dirs.set([...f.path, f.name].join('/'), await parent.getDirectoryHandle(f.name, { create: true }));
        else {
          const src = await f.handle.getFile();
          await writeFile(parent, f.name, src);
          if ((await (await parent.getFileHandle(f.name)).getFile()).size !== src.size) throw new Error(f.name + ' was not copied completely');
        }
        i++;
        setPhase('Backing up your saves: ' + i + ' of ' + files.length, 0.05 + 0.75 * i / files.length);
      }
    } catch (e) {
      try { await sims.removeEntry(name, { recursive: true }); } catch (_) { /* leave the partial copy */ }
      throw new Error('Your saves could not be backed up, so nothing was updated. Is the card full or write-protected? (' + e.message + ')');
    }
    return name;
  }

  function setPhase(t, f) { $('uPhase').textContent = t; if (f !== undefined) $('uFill').style.width = Math.round(f * 100) + '%'; }
  function add(parent, tag, text) { const e = document.createElement(tag); e.textContent = text; parent.appendChild(e); return e; }

  async function update() {
    $('uErr').hidden = $('uDone').hidden = true;
    let picked;
    try { picked = await window.showDirectoryPicker({ id: 'sims3ds-sd', mode: 'readwrite' }); }
    catch (e) { if (e.name === 'AbortError') return; showError(e); return; }
    $('uStart').disabled = $('optBackup').disabled = true;
    $('uRun').hidden = false;
    try {
      setPhase('Looking for the game...', 0.01);
      const { root, sims } = await findGame(picked);
      const data = {};
      for (const name of files()) { data[name] = await appFile(name); check(name, data[name]); }
      let cia = await sub(root, 'cia');
      const todo = [];
      for (const name of files()) {
        const dir = name.endsWith('.cia') ? cia : sims, old = dir && await readFile(dir, name);
        if (!old || !same(old, data[name])) todo.push(name);
      }
      const changed = todo.length;
      const saved = changed && $('optBackup').checked ? await backup(sims) : '';
      if (!cia) cia = await root.getDirectoryHandle('cia', { create: true });
      let i = 0;
      for (const name of todo) {
        setPhase('Writing ' + name + '...', 0.82 + 0.08 * i++);
        const dir = name.endsWith('.cia') ? cia : sims;
        await writeFile(dir, name, data[name]);
        const back = await readFile(dir, name);
        if (!back || !same(back, data[name])) throw new Error(name + ' did not read back correctly. Try again; if it keeps happening, the SD card may be failing.');
      }
      setPhase('Done', 1);
      const box = $('uDone');
      box.textContent = '';
      add(box, 'h3', changed ? 'The new version is on your card.' : 'Your card already had this version.');
      if (saved) add(box, 'p', 'Your saves were copied to 3ds/sims/' + saved + '.');
      add(box, 'p', 'One last step, on the 3DS:');
      const ol = add(box, 'ol', '');
      add(ol, 'li', 'Eject the card safely, put it back and turn the 3DS on.');
      add(ol, 'li', 'Open FBI, then SD, cia, ' + ciaName() + ', and choose "Install CIA".');
      add(ol, 'li', 'Start Sims Complete Collection from the HOME Menu.');
      add(box, 'p', 'Do you start the game from the Homebrew Launcher? Then you can skip FBI: it is already updated.').className = 'hint';
      box.hidden = false;
      $('uRun').hidden = true;
    } catch (e) { showError(e); }
    $('uStart').disabled = $('optBackup').disabled = false;
  }
  function showError(e) {
    $('uRun').hidden = true;
    const t = e && e.name === 'QuotaExceededError' ? 'The SD card is full. Free some space and try again.'
      : e && (e.name === 'NoModificationAllowedError' || e.name === 'NotAllowedError') ? 'The card could not be written. Check the lock switch on the side of the SD card, and allow access when the browser asks.'
      : (e && e.message) || String(e);
    $('uErr').textContent = t;
    $('uErr').hidden = false;
  }

  // shown inside another page (a chat or mail preview): browsers refuse the folder picker there
  if (window.self !== window.top) { $('inPreview').hidden = false; $('canPick').hidden = true; }
  else if (typeof window.showDirectoryPicker === 'function') $('uStart').addEventListener('click', update);
  else {
    $('canPick').hidden = true; $('noPick').hidden = false;
  }
  function links() {
    if ($('noPick').hidden) return;
    for (const [id, name] of [['dlCia', ciaName()], ['dl3dsx', 'sims.3dsx']]) {
      $(id).download = name;
      if (!embed) $(id).href = 'dist/' + name;
      else appFile(name).then((b) => { $(id).href = URL.createObjectURL(new Blob([b], { type: 'application/octet-stream' })); });
    }
  }
  document.querySelectorAll('input[name="console"]').forEach((r) => {
    r.addEventListener('change', () => choose(r.value));
    if (r.checked) choose(r.value); // the browser filled it in again after a reload
  });
  // the version is on the page once for both halves (app.js fills it on the site)
  const showVer = (v) => { if (v) $('ver').textContent = v.trim(); };
  if (embed) {
    showVer(embed.version);
    // the QR code always installs the published release: hidden in a test build
    if (!embed.qr) { $('qrCard').hidden = true; $('sdStep').textContent = '1'; }
  }
})();

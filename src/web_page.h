// Self-contained web page served in Wi-Fi setup mode (no external assets).
#pragma once

static const char WEB_PAGE_HTML[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RF Remote</title>
<style>
  :root { color-scheme: dark; }
  body { margin: 0; font-family: system-ui, sans-serif; background: #111; color: #eee; }
  header { padding: 14px 16px; background: #0a2540; border-bottom: 2px solid #0ff; }
  h1 { margin: 0; font-size: 1.2rem; color: #0ff; letter-spacing: .05em; }
  main { padding: 12px 16px 32px; max-width: 640px; margin: 0 auto; }
  h2 { font-size: 1rem; color: #9ab; margin: 20px 0 8px; text-transform: uppercase; }
  .file { display: flex; align-items: center; gap: 8px; padding: 10px 0; border-bottom: 1px solid #333; }
  .info { flex: 1; min-width: 0; }
  .name { font-weight: 600; overflow-wrap: anywhere; }
  .meta { font-size: .8rem; color: #9ab; }
  .error { color: #f66; }
  .ok { color: #6f6; }
  button { font: inherit; padding: 8px 12px; border: 0; border-radius: 6px; color: #fff; background: #1d4ed8; }
  button.danger { background: #7f1d1d; }
  button:disabled { opacity: .5; }
  #log { font-size: .85rem; white-space: pre-wrap; margin-top: 8px; }
  .empty { color: #9ab; padding: 10px 0; }
  input[type=file] { width: 100%; margin: 4px 0 10px; }
</style>
</head>
<body>
<header><h1>RF REMOTE</h1></header>
<main>
  <h2>Gate codes</h2>
  <div id="files"><div class="empty">Loading...</div></div>
  <div id="status" class="meta"></div>

  <h2>Upload .sub files</h2>
  <input id="picker" type="file" multiple>
  <button id="upload">Upload</button>
  <div id="log"></div>
</main>
<script>
const filesEl = document.getElementById('files');
const statusEl = document.getElementById('status');
const logEl = document.getElementById('log');

function esc(text) {
  return String(text).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}

async function loadFiles() {
  try {
    const files = await (await fetch('/api/files')).json();
    if (!files.length) {
      filesEl.innerHTML = '<div class="empty">No codes yet. Upload a .sub file below.</div>';
      return;
    }
    filesEl.innerHTML = files.map((f, i) => `
      <div class="file">
        <div class="info">
          <div class="name">${esc(f.name.replace(/\.sub$/i, ''))}</div>
          <div class="meta ${f.error ? 'error' : ''}">${f.error ? esc(f.error)
              : esc(f.protocol) + ' &middot; ' + f.freq_mhz.toFixed(2) + ' MHz &middot; ' + f.size + ' B'}</div>
        </div>
        <button data-i="${i}" data-action="send" ${f.error ? 'disabled' : ''}>Send</button>
        <button data-i="${i}" data-action="rename">Rename</button>
        <button data-i="${i}" data-action="delete" class="danger">Delete</button>
      </div>`).join('');
    filesEl.querySelectorAll('button').forEach(b => {
      const actions = { send: sendFile, rename: renameFile, delete: deleteFile };
      b.onclick = () => actions[b.dataset.action](files[b.dataset.i].name);
    });
  } catch (e) {
    filesEl.innerHTML = '<div class="error">Cannot load the list: ' + esc(e) + '</div>';
  }
}

async function post(url) {
  const r = await fetch(url, { method: 'POST' });
  return r.json();
}

async function sendFile(name) {
  statusEl.textContent = 'Sending ' + name + '...';
  const r = await post('/api/send?name=' + encodeURIComponent(name));
  statusEl.innerHTML = r.ok ? '<span class="ok">Sent ' + esc(name) + '</span>'
                            : '<span class="error">' + esc(name) + ': ' + esc(r.error) + '</span>';
}

async function renameFile(name) {
  const typed = prompt('New name for ' + name.replace(/\.sub$/i, ''), name.replace(/\.sub$/i, ''));
  if (typed === null || !typed.trim()) return;
  const r = await post('/api/rename?name=' + encodeURIComponent(name) + '&to=' + encodeURIComponent(typed));
  statusEl.innerHTML = r.ok ? 'Renamed ' + esc(name) : '<span class="error">' + esc(r.error) + '</span>';
  loadFiles();
}

async function deleteFile(name) {
  if (!confirm('Delete ' + name + '?')) return;
  const r = await post('/api/delete?name=' + encodeURIComponent(name));
  statusEl.innerHTML = r.ok ? 'Deleted ' + esc(name) : '<span class="error">' + esc(r.error) + '</span>';
  loadFiles();
}

document.getElementById('upload').onclick = async () => {
  const picked = Array.from(document.getElementById('picker').files);
  if (!picked.length) { logEl.textContent = 'Choose one or more .sub files first.'; return; }
  logEl.innerHTML = '';
  for (const file of picked) {
    const form = new FormData();
    form.append('file', file, file.name);
    let line;
    try {
      const r = await (await fetch('/api/upload', { method: 'POST', body: form })).json();
      line = r.ok ? '<span class="ok">' + esc(file.name) + ': OK</span>'
                  : '<span class="error">' + esc(file.name) + ': ' + esc(r.error) + '</span>';
    } catch (e) {
      line = '<span class="error">' + esc(file.name) + ': upload failed</span>';
    }
    logEl.innerHTML += line + '\n';
    await loadFiles();
  }
  document.getElementById('picker').value = '';
};

loadFiles();
</script>
</body>
</html>
)HTML";

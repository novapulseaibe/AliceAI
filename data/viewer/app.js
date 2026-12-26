// Every string from the server (LLM output) goes through textContent, never innerHTML.
const list = document.getElementById('list');
const q = document.getElementById('q');
const empty = document.getElementById('empty');
const errorBox = document.getElementById('error');
const count = document.getElementById('count');
const tabs = document.querySelectorAll('.seg .tab');
const taskList = document.getElementById('tasks');
const taskEmpty = document.getElementById('tasks-empty');
const taskCount = document.getElementById('task-count');
let notes = [];
let gcal = [];   // Google-only events of the synced month (/api/agenda), shown next to the appointments of the notes
let filter = 'all';

const norm = (s) => (s || '').normalize('NFD').replace(/[̀-ͯ]/g, '').toLowerCase();
const fmt = new Intl.DateTimeFormat('fr', { dateStyle: 'medium', timeStyle: 'short' });
const fmtDay = new Intl.DateTimeFormat('fr', { dateStyle: 'medium' });
const fmtMonth = new Intl.DateTimeFormat('fr', { month: 'long', year: 'numeric' });
const $ = (id) => document.getElementById(id);

function el(tag, props = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) {
    if (k === 'class') e.className = v; else if (k === 'text') e.textContent = v; else e.setAttribute(k, v);
  }
  kids.forEach((c) => c && e.append(c));
  return e;
}

function duration(ms) {
  const s = Math.round(ms / 1000);
  return Math.floor(s / 60) + ' min ' + String(s % 60).padStart(2, '0') + ' s';
}

function card(n, i) {
  const id = encodeURIComponent(n.id);
  const pending = n.status === 'pending';
  const title = n.title || (pending ? 'Idée en attente de traitement' : 'Sans titre');
  const head = el('div', { class: 'head' },
    el('div', { class: 'meta' },
      n.recorded_at > 1700000000 ? el('span', { text: fmt.format(new Date(n.recorded_at * 1000)) }) : null,
      n.duration_ms ? el('span', { text: duration(n.duration_ms) }) : null),
    el('span', { class: pending ? 'chip pending' : 'chip', text: pending ? 'En attente' : 'Traitée' }));
  const tags = n.tags && n.tags.length
    ? el('ul', { class: 'tags' }, ...n.tags.map((t) => el('li', { text: t }))) : null;
  const holder = el('div');

  const read = el('button', { type: 'button', class: 'act primary', text: 'Lire la note' });
  read.onclick = async () => {
    if (holder.firstChild) { holder.replaceChildren(); read.textContent = 'Lire la note'; return; }
    const r = await fetch('/api/notes/' + id + '/note');
    holder.replaceChildren(el('p', { class: 'body', text: r.ok ? await r.text() : 'Note indisponible.' }));
    read.textContent = 'Masquer';
  };
  const del = el('button', { type: 'button', class: 'act danger', text: 'Supprimer' });
  del.onclick = async () => {
    if (!confirm('Supprimer cette idée et son audio ? Cette action est définitive.')) return;
    const r = await fetch('/api/notes/' + id, { method: 'DELETE' });
    if (r.ok) { notes = notes.filter((x) => x.id !== n.id); render(); } else showError('Suppression impossible.');
  };
  const edit = el('button', { type: 'button', class: 'act', text: 'Modifier' });
  edit.onclick = () => {
    read.textContent = 'Lire la note';
    holder.replaceChildren(editForm(n, () => holder.replaceChildren()));
  };
  const actions = el('div', { class: 'actions' },
    n.status === 'done' ? read : null,
    n.status === 'done' ? edit : null,
    el('a', { class: 'act', href: '/api/notes/' + id + '/audio', download: n.id + '.wav', text: 'Audio' }),
    n.status === 'done' ? el('a', { class: 'act', href: '/api/notes/' + id + '/note', download: n.id + '.md', text: 'Note' }) : null,
    del);

  const li = el('li', { class: 'note' },
    head, el('h2', { text: title }),
    n.summary ? el('p', { class: 'summary', text: n.summary }) : null,
    tags,
    el('audio', { controls: '', preload: 'none', src: '/api/notes/' + id + '/audio' }),
    actions, holder);
  li.style.setProperty('--i', Math.min(i, 8));
  return li;
}

// The full text of a note (transcription included) is not in the list: it is fetched the first time a search needs it,
// one request at a time (the device serves them one by one).
const texts = new Map();
let loadingTexts = false;
const inMeta = (n, term) => norm([n.title, n.summary, (n.tags || []).join(' ')].join(' ')).includes(term);
const matches = (n, term) => !term || inMeta(n, term) || (texts.get(n.id) || '').includes(term);

async function loadTexts() {
  if (loadingTexts) return;
  loadingTexts = true;
  for (const n of notes.filter((x) => x.status === 'done' && !texts.has(x.id))) {
    try {
      const r = await fetch('/api/notes/' + encodeURIComponent(n.id) + '/note');
      texts.set(n.id, r.ok ? norm(await r.text()) : '');
    } catch (e) { break; }   // device gone: retried at the next keystroke
    const term = norm(q.value.trim());   // redraw only when this text adds a result
    if (term && !inMeta(n, term) && texts.get(n.id).includes(term)) render();
  }
  loadingTexts = false;
  if (q.value.trim() && !list.firstChild) render();
}

// Correction of a transcribed note: title, tags (comma separated) and tasks. The device applies the same limits
// as for a server reply.
function editForm(n, close) {
  const field = (label, input) => el('label', { class: 'field' }, el('span', { text: label }), input);
  const input = (props, value) => { const i = el('input', props); i.value = value; return i; };
  const title = input({ type: 'text', maxlength: '120', required: '' }, n.title || '');
  const tags = input({ type: 'text' }, (n.tags || []).join(', '));
  const rows = el('ul', { class: 'edit-tasks' });
  const addRow = (t) => {
    const text = input({ type: 'text', maxlength: '100', 'aria-label': 'Tâche' }, t.text);
    const due = input({ type: 'date', 'aria-label': 'Échéance' }, t.due);
    const remove = el('button', { type: 'button', class: 'act danger', text: 'Retirer' });
    const li = el('li', {}, text, due, remove);
    li.task = () => ({ text: text.value.trim(), due: due.value, done: !!t.done });
    remove.onclick = () => { li.remove(); add.disabled = false; };
    rows.append(li);
    add.disabled = rows.children.length >= 8;
  };
  const add = el('button', { type: 'button', class: 'act', text: 'Ajouter une tâche' });
  add.onclick = () => addRow({ text: '', due: '' });
  (n.tasks || []).forEach(addRow);
  const cancel = el('button', { type: 'button', class: 'act', text: 'Annuler' });
  cancel.onclick = close;
  const form = el('form', { class: 'edit' }, field('Titre', title), field('Tags, séparés par des virgules', tags), rows,
    el('div', { class: 'actions' }, add, el('button', { type: 'submit', class: 'act primary', text: 'Enregistrer' }), cancel));
  form.onsubmit = async (ev) => {
    ev.preventDefault();
    const body = {
      title: title.value.trim(),
      tags: tags.value.split(',').map((t) => t.trim()).filter(Boolean),
      tasks: [...rows.children].map((li) => li.task()).filter((t) => t.text) };
    try {
      const r = await fetch('/api/notes/' + encodeURIComponent(n.id), { method: 'PUT', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
      if (!r.ok) throw new Error(r.status);
      const fresh = await fetch('/api/notes');   // what is really stored (clamped)
      if (!fresh.ok) throw new Error(fresh.status);
      notes = await fresh.json();
      texts.delete(n.id);
      errorBox.hidden = true;
      render();
    } catch (e) {
      showError("Correction impossible. Vérifie le titre et que l'appareil est toujours en mode Connexion.");
    }
  };
  return form;
}

function render() {
  const term = norm(q.value.trim());
  const shown = notes.filter((n) => (filter === 'all' || n.status === filter) && matches(n, term));
  list.setAttribute('aria-busy', 'false');
  list.replaceChildren(...shown.map(card));
  empty.hidden = shown.length > 0;
  empty.textContent = !notes.length ? "Aucune idée pour le moment. Touche REC sur l'appareil pour en enregistrer une."
    : loadingTexts ? 'Recherche dans les transcriptions…' : 'Aucun résultat pour cette recherche.';
  const waiting = notes.filter((n) => n.status === 'pending').length;
  renderTasks();
  count.textContent = notes.length
    ? notes.length + (notes.length > 1 ? ' idées' : ' idée') + (waiting ? ', ' + waiting + ' en attente' : '') : '';
}

// Tasks live inside each note (n.tasks), flattened here. Open first (soonest due date first), then done.
function allTasks() {
  const out = [];
  for (const n of notes) (n.tasks || []).forEach((t, idx) => out.push({ n, idx, t }));
  const key = (x) => x.t.due || '9999-99-99';
  return out.sort((a, b) => (a.t.done - b.t.done) || key(a).localeCompare(key(b)) || b.n.recorded_at - a.n.recorded_at);
}

function today() {
  const d = new Date();
  return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0');
}

function taskRow({ n, idx, t }, i) {
  const check = el('button', {
    type: 'button', class: 'check', role: 'checkbox', 'aria-checked': String(t.done),
    'aria-label': (t.done ? 'Rouvrir : ' : 'Terminer : ') + t.text });
  check.onclick = async () => {
    const next = !t.done;
    const r = await fetch('/api/notes/' + encodeURIComponent(n.id) + '/tasks/' + idx + '/' + (next ? 'done' : 'open'), { method: 'PUT' });
    if (!r.ok) return showError('Mise à jour de la tâche impossible.');
    errorBox.hidden = true;
    t.done = next;
    renderTasks();
  };
  const late = t.due && !t.done && t.due < today();
  const meta = el('div', { class: 'task-meta' },
    t.due ? el('span', { class: late ? 'late' : '', text: (late ? 'En retard, ' : 'Pour le ') + fmtDay.format(new Date(t.due + 'T12:00')) }) : null,
    el('span', { text: n.title || 'Idée sans titre' }));
  const li = el('li', { class: t.done ? 'task done' : 'task' }, check,
    el('div', {}, el('p', { class: 'task-text', text: t.text }), meta),
    el('span', { class: 'chip', text: t.done ? 'Faite' : 'Ouverte' }));
  li.style.setProperty('--i', Math.min(i, 8));
  return li;
}

function eventRow({ n, e }, i) {
  const li = el('li', { class: 'task' }, el('span', { class: 'mark', 'aria-hidden': 'true' }),
    el('div', {}, el('p', { class: 'task-text', text: e.text }),
      el('div', { class: 'task-meta' },
        el('span', { class: 'when', text: e.time || 'Toute la journée' }),
        el('span', { text: n ? n.title || 'Idée sans titre' : 'Google Agenda' }))),
    el('span', { class: 'chip', text: n ? 'Rendez-vous' : 'Google' }));
  li.style.setProperty('--i', Math.min(i, 8));
  return li;
}

function renderTasks() {
  const all = allTasks();
  const open = all.filter((x) => !x.t.done).length;
  taskList.replaceChildren(...all.map(taskRow));
  taskEmpty.hidden = all.length > 0;
  taskCount.textContent = all.length
    ? open + (open > 1 ? ' ouvertes' : ' ouverte') + ', ' + all.length + ' au total' : '';
  renderCalendar();
}

// Calendar: appointments (n.events) and dated tasks on one grid. Weeks start on Monday.
const now = new Date();
const cal = { y: now.getFullYear(), m: now.getMonth(), sel: '' };
const iso = (y, m, d) => y + '-' + String(m + 1).padStart(2, '0') + '-' + String(d).padStart(2, '0');

function renderCalendar() {
  const prefix = iso(cal.y, cal.m, 1).slice(0, 7);
  // events first within a day (by time), then tasks: that is the order of the agenda
  const items = [];
  for (const n of notes) for (const e of n.events || []) if (e.date.startsWith(prefix)) items.push({ kind: 'event', n, e, day: e.date, at: e.time || '00:00' });
  for (const e of gcal) if (e.date.startsWith(prefix)) items.push({ kind: 'event', n: null, e, day: e.date, at: e.time || '00:00' });
  items.sort((a, b) => a.at.localeCompare(b.at));
  for (const x of allTasks()) if (x.t.due.startsWith(prefix)) items.push({ kind: 'task', ...x, day: x.t.due });
  const byDay = {};
  for (const it of items) (byDay[it.day] = byDay[it.day] || []).push(it);
  $('cal-label').textContent = fmtMonth.format(new Date(cal.y, cal.m, 1));

  const wd = [0, 1, 2, 3, 4, 5, 6].map((i) =>
    el('span', { class: 'wd', text: new Intl.DateTimeFormat('fr', { weekday: 'short' }).format(new Date(2024, 0, 1 + i)) }));
  const lead = (new Date(cal.y, cal.m, 1).getDay() + 6) % 7;
  const blanks = Array.from({ length: lead }, () => el('span', { class: 'day blank', 'aria-hidden': 'true' }));
  const days = [];
  for (let d = 1; d <= new Date(cal.y, cal.m + 1, 0).getDate(); d++) {
    const k = iso(cal.y, cal.m, d), list = byDay[k] || [];
    const b = el('button', {
      type: 'button', class: k === today() ? 'day today' : 'day', 'aria-pressed': String(cal.sel === k),
      'aria-label': fmtDay.format(new Date(cal.y, cal.m, d)) + (list.length ? ', ' + list.length + (list.length > 1 ? ' éléments' : ' élément') : '') },
      el('span', { class: 'num', text: String(d) }),
      list.length ? el('span', { class: 'dots' }, ...list.slice(0, 3).map((x) => el('i', { class: x.kind === 'event' ? 'dot ev' : x.t.done ? 'dot done' : 'dot' }))) : null);
    b.onclick = () => { cal.sel = cal.sel === k ? '' : k; renderCalendar(); };
    days.push(b);
  }
  $('cal-grid').replaceChildren(...wd, ...blanks, ...days);

  const rows = cal.sel ? (byDay[cal.sel] || []) : Object.keys(byDay).sort().flatMap((k) => byDay[k]);
  $('agenda-title').textContent = cal.sel ? fmtDay.format(new Date(cal.sel + 'T12:00')) : 'Agenda du mois';
  $('agenda-all').hidden = !cal.sel;
  $('agenda').replaceChildren(...rows.map((x, i) => x.kind === 'event' ? eventRow(x, i) : taskRow(x, i)));
  $('agenda-empty').hidden = rows.length > 0;
  $('agenda-empty').textContent = cal.sel ? 'Rien de prévu ce jour-là.' : 'Rien de prévu ce mois-ci.';
}

function shiftMonth(delta) {
  const d = new Date(cal.y, cal.m + delta, 1);
  cal.y = d.getFullYear(); cal.m = d.getMonth(); cal.sel = '';
  renderCalendar();
}
$('cal-prev').onclick = () => shiftMonth(-1);
$('cal-next').onclick = () => shiftMonth(1);
$('cal-today').onclick = () => { cal.y = now.getFullYear(); cal.m = now.getMonth(); cal.sel = ''; renderCalendar(); };
$('agenda-all').onclick = () => { cal.sel = ''; renderCalendar(); };

// Google Calendar sync: one rolling month, title and time only. The device does the work through the server.
function showAgenda(a) {
  gcal = (a.items || []).filter((x) => x.date && x.text);
  $('cal-status').textContent = a.synced
    ? 'Google Agenda synchronisé ' + fmt.format(new Date(a.synced * 1000)) + ' (du ' + fmtDay.format(new Date(a.from + 'T12:00')) + ' au ' + fmtDay.format(new Date(a.to + 'T12:00')) + ').'
    : 'Pas encore synchronisé avec Google Agenda.';
  renderCalendar();
}

async function loadAgenda() {
  try {
    const r = await fetch('/api/agenda');
    if (r.ok) showAgenda(await r.json());
  } catch (e) { /* the calendar still works from the notes alone */ }
}

$('cal-sync').onclick = async () => {
  const b = $('cal-sync');
  b.disabled = true;
  b.textContent = 'Synchronisation…';
  try {
    const r = await fetch('/api/agenda/sync', { method: 'PUT' });
    if (!r.ok) throw new Error(await r.text());
    const a = await r.json();
    const n = await fetch('/api/notes');   // linked, moved or deleted appointments changed the notes
    if (n.ok) notes = await n.json();
    errorBox.hidden = true;
    render();
    showAgenda(a);
  } catch (e) {
    showError(e.message && e.message.length < 200 ? e.message : 'Synchronisation Google impossible.');
  }
  b.disabled = false;
  b.textContent = 'Synchroniser Google';
};

// ---- tags: the list the device offers after each recording (stored on the device, sanitized there)
const MAX_TAGS = 10;
let tagList = [];

function renderTags() {
  const full = tagList.length >= MAX_TAGS;
  $('tag-count').textContent = tagList.length + ' / ' + MAX_TAGS + ' tags';
  $('tag-empty').hidden = tagList.length > 0;
  $('tag-input').disabled = full;
  $('tag-add').disabled = full;
  $('tag-input').placeholder = full ? 'Liste pleine : supprime un tag' : 'Nouveau tag';
  $('tag-list').replaceChildren(...tagList.map((name, i) => {
    const btn = (label, aria, fn, off) => {
      const b = el('button', { type: 'button', class: 'act', 'aria-label': aria + ' : ' + name, text: label });
      b.disabled = off;
      b.onclick = fn;
      return b;
    };
    const move = (d) => () => { const n = tagList.slice(); [n[i], n[i + d]] = [n[i + d], n[i]]; saveTags(n); };
    return el('li', { class: 'tagrow' },
      el('span', { class: 'pos', text: String(i + 1) }),
      el('span', { class: 'name', text: name }),
      btn('\u2191', 'Monter', move(-1), i === 0),
      btn('\u2193', 'Descendre', move(1), i === tagList.length - 1),
      btn('Supprimer', 'Supprimer', () => saveTags(tagList.filter((_, j) => j !== i)), false));
  }));
}

async function saveTags(next) {
  try {
    const r = await fetch('/api/tags', { method: 'PUT', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ tags: next }) });
    if (!r.ok) throw new Error(r.status);
    tagList = (await r.json()).tags;
    errorBox.hidden = true;
    renderTags();
  } catch (e) {
    showError("Enregistrement des tags impossible. Vérifie que l'appareil est toujours en mode Connexion.");
  }
}

async function loadTags() {
  try {
    const r = await fetch('/api/tags');
    if (!r.ok) throw new Error(r.status);
    tagList = (await r.json()).tags;
    renderTags();
  } catch (e) {
    showError('Impossible de charger les tags.');
  }
}

$('tag-form').addEventListener('submit', (ev) => {
  ev.preventDefault();
  const name = $('tag-input').value.trim();
  if (!name) return;
  $('tag-input').value = '';
  saveTags([...tagList, name]);
});

const pages = { '#/': ['page-ideas', 'nav-ideas'], '#/taches': ['page-tasks', 'nav-tasks'], '#/calendrier': ['page-calendar', 'nav-calendar'], '#/tags': ['page-tags', 'nav-tags'] };

function route() {
  const key = pages[location.hash] ? location.hash : '#/';
  for (const [h, [page, nav]] of Object.entries(pages)) {
    $(page).hidden = h !== key;
    if (h === key) $(nav).setAttribute('aria-current', 'page'); else $(nav).removeAttribute('aria-current');
  }
  for (const l of [taskList, $('agenda')]) {  // entrance stagger when a page opens
    l.classList.add('enter');
    setTimeout(() => l.classList.remove('enter'), 1500);
  }
}

function showError(msg) { errorBox.textContent = msg; errorBox.hidden = false; }

async function load() {
  list.replaceChildren(...[1, 2, 3, 4].map(() => el('li', { class: 'skeleton' })));
  try {
    const r = await fetch('/api/notes');
    if (!r.ok) throw new Error(r.status);
    notes = await r.json();
    errorBox.hidden = true;
    list.classList.add('enter');  // entrance stagger on first paint only
    render();
    setTimeout(() => list.classList.remove('enter'), 1500);
  } catch (e) {
    list.setAttribute('aria-busy', 'false');
    list.replaceChildren();
    showError("Impossible de charger les idées. Vérifie que l'appareil est toujours en mode Connexion.");
  }
}

tabs.forEach((t) => t.addEventListener('click', () => {
  filter = t.dataset.f;
  tabs.forEach((x) => x.setAttribute('aria-pressed', String(x === t)));
  list.classList.remove('enter');
  render();
}));
window.addEventListener('hashchange', route);
route();
loadTags();
loadAgenda();
q.addEventListener('input', () => { list.classList.remove('enter'); if (q.value.trim()) loadTexts(); render(); });
load();

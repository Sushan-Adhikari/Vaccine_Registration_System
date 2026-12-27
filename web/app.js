import { howView, startHow } from './how.js';
import createModule from './vax.js';

const KEY = 'vaccine-registry-v1';
const cpp = await createModule();
const main = document.getElementById('main');
const notice = document.getElementById('notice');
const realToday = Math.floor(Date.now() / 864e5);

const state = { view: location.hash === '#how' ? 'how' : 'card', user: null, today: realToday, fresh: null };
try {
  const saved = JSON.parse(localStorage.getItem(KEY));
  if (saved && cpp.load(saved.data).ok) Object.assign(state, { user: saved.user, today: Math.max(saved.today, realToday) });
} catch { /* no usable save, start with the demo data */ }

const esc = s => String(s).replace(/[&<>"']/g, c => `&#${c.charCodeAt(0)};`);
const fmt = d => new Date(d * 864e5).toLocaleDateString('en-GB', { day: 'numeric', month: 'short', year: 'numeric', timeZone: 'UTC' });
const persist = () => { try { localStorage.setItem(KEY, JSON.stringify({ data: cpp.save(), user: state.user, today: state.today })); } catch { /* private mode */ } };
const salt = () => [...crypto.getRandomValues(new Uint8Array(16))].map(b => b.toString(16).padStart(2, '0')).join('');
const say = (text, ok = true) => { notice.textContent = text; notice.className = ok ? 'ok' : 'bad'; };

// Runs a C++ call, reports a failure, and redraws on success.
function run(result, message) {
  if (!result.ok) { say(result.error, false); return null; }
  persist();
  if (message) say(typeof message === 'function' ? message(result.value) : message);
  draw();
  return result.value;
}

// ------------------------------------------------------------------ my card

function cardView() {
  if (!state.user) return `
    <div class="split">
      <section class="cover">
        <img src="logo.svg" alt="" width="112" height="112">
        <h1>Vaccination card</h1>
        <p>Book your doses, collect the stamps, and see when the next one is due.</p>
        <button type="button" class="go" id="sample">Try it with a sample card</button>
      </section>
      <section>${state.returning ? `
        <h2>Open your card</h2>
        <form id="signin">
          <label>Username<input name="username" required autocomplete="username"></label>
          <label>Password<input name="password" type="password" required autocomplete="current-password"></label>
          <button class="go">Sign in</button>
        </form>
        <p><button class="link" data-returning="">I need a new card</button></p>` : `
        <h2>Fill in a new card</h2>
        <form id="signup">
          <label>Full name<input name="name" required autocomplete="name"></label>
          <div class="row">
            <label>Age<input name="age" type="number" min="0" max="120" required></label>
            <label>Phone<input name="phone" required inputmode="tel" autocomplete="tel"></label>
          </div>
          <label>Where you live<input name="location" autocomplete="address-level2"></label>
          <div class="row">
            <label>Username<input name="username" required autocomplete="username"></label>
            <label>Password<input name="password" type="password" minlength="8" required autocomplete="new-password"></label>
          </div>
          <button class="go">Make my card</button>
        </form>
        <p>Everything stays in this browser, so made-up details are fine. <button class="link" data-returning="1">I already have a card</button></p>`}
      </section>
    </div>`;

  const p = state.user, hist = cpp.history(p.username).filter(b => b.status !== 'cancelled');
  const cat = cpp.catalogue(), e = cpp.eligibility(p.username, state.today).value;
  const first = hist.find(b => b.dose === 1);
  const doses = first ? cat.vaccines.find(v => v.name === first.vaccine).doses : 2;
  const rows = [];
  for (let n = 1; n <= doses + 1; n++) {
    const b = hist.find(x => x.dose === n), label = n > doses ? 'Booster' : `Dose ${n}`;
    rows.push(`<li><b>${label}</b><div>${b ? `${esc(b.vaccine)}<small>${esc(b.site)}, ${fmt(b.day)}</small>` : '<small>Not booked</small>'}</div>${
      b?.status === 'given' ? `<div class="stamp ${state.fresh === b.id ? 'new' : ''}">Given<br>${fmt(b.day).replace(/ \d+$/, '')}</div>` : b ? '<div>Booked</div>' : '<div></div>'}</li>`);
  }
  state.fresh = null;

  const open = hist.find(b => b.status === 'booked');
  let side;
  if (open) {
    const due = state.today >= open.day;
    side = `<h2>${due ? 'Your appointment is today' : `Your appointment is on ${fmt(open.day)}`}</h2>
      <p>${esc(open.vaccine)} at ${esc(open.site)}.</p>
      <div class="acts">${due ? `<button class="go" data-give="${open.id}">Get the dose</button>` : `<button class="go" data-jump="${open.day}">Go to the appointment</button>`}
      <button class="quiet" data-cancel="${open.id}">Cancel booking</button></div>`;
  } else if (!e.ok) {
    side = `<h2>You are all done</h2><p>${esc(e.reason)}</p>`;
  } else {
    const name = e.dose > doses ? 'your booster' : `dose ${e.dose}`;
    const options = cat.vaccines.filter(v => !e.vaccine || v.id === e.vaccine);
    side = `<h2>Book ${name}</h2>
      <p>${e.earliest > state.today ? `The earliest date is ${fmt(e.earliest)}, because doses need time between them.` : 'You can be seen from today.'}</p>
      <form id="book">
        <label>Vaccine<select name="vaccine">${options.map(v => `<option value="${v.id}">${esc(v.name)} (${v.doses === 1 ? 'one dose' : `${v.doses} doses, ${v.gapDays} days apart`}, ages ${v.minAge}+)</option>`).join('')}</select></label>
        <fieldset class="clinics" id="clinics"><legend>Clinic</legend></fieldset>
        <button class="go">Book ${name}</button>
      </form>`;
  }
  return `<div class="split">
    <section class="vcard"><h1>Vaccination card</h1>
      <dl><dt>Name</dt><dd>${esc(p.name)}</dd><dt>Age</dt><dd>${p.age}</dd><dt>Lives in</dt><dd>${esc(p.location || 'Not given')}</dd><dt>Phone</dt><dd>${esc(p.phone)}</dd></dl>
      <ol class="doses">${rows.join('')}</ol>
    </section>
    <section>${side}${doctorsFor(open?.siteId)}<p style="margin-top:2.5rem"><button class="link" id="signout">Sign out</button></p></section></div>`;
}

// With a booking, the doctors of that clinic. Without one, all of them.
function doctorsFor(site) {
  const cat = cpp.catalogue(), list = cat.doctors.filter(d => !site || d.site === site);
  if (!list.length) return '';
  return `<h3>Ask a doctor</h3><ul class="doctors">${list.map(d => `<li><b>${esc(d.name)}</b><span>${esc(d.phone)}</span><small>${esc(cat.sites.find(s => s.id === d.site).name)}</small></li>`).join('')}</ul>`;
}

function drawClinics() {
  const box = document.getElementById('clinics');
  if (!box) return;
  const v = +document.querySelector('[name=vaccine]').value;
  let picked = false;
  box.innerHTML = '<legend>Clinic</legend>' + cpp.catalogue().sites.map(s => {
    const n = s.stock[v], check = n && !picked ? (picked = true, 'checked') : '';
    return `<label><input type="radio" name="site" value="${s.id}" ${n ? '' : 'disabled'} ${check}><span><b>${esc(s.name)}</b>${esc(s.district)}</span><span>${n ? `${n} left` : 'Out of stock'}</span></label>`;
  }).join('');
}

// --------------------------------------------------------------- clinic desk

function deskView() {
  const cat = cpp.catalogue(), open = cpp.bookings().filter(b => b.status === 'booked').sort((a, b) => a.day - b.day);
  return `<h2>Clinic desk</h2><p>The staff side. It is open to everyone here so you can try it.</p>
    <h3>Stock</h3><div class="scroll"><table><thead><tr><th>Clinic</th>${cat.vaccines.map(v => `<th>${esc(v.name)}</th>`).join('')}</tr></thead>
    <tbody>${cat.sites.map(s => `<tr><td><input value="${esc(s.name)}" data-site="${s.id}" aria-label="Name of the clinic"><br>${s.capacity} people a day</td>${cat.vaccines.map(v => `<td><input type="number" min="0" value="${s.stock[v.id]}" data-stock="${s.id},${v.id}" aria-label="${esc(v.name)} at ${esc(s.name)}"></td>`).join('')}</tr>`).join('')}</tbody></table></div>
    <h3>Upcoming appointments</h3>${open.length ? `<div class="scroll"><table><thead><tr><th>Date</th><th>Person</th><th>Vaccine</th><th>Clinic</th><th></th></tr></thead><tbody>${open.map(b => `<tr><td>${fmt(b.day)}</td><td>${esc(b.name)}</td><td>${esc(b.vaccine)}, dose ${b.dose}</td><td>${esc(b.site)}</td><td><button class="quiet" data-give="${b.id}">Mark as given</button></td></tr>`).join('')}</tbody></table></div>` : '<p>Nobody is booked. Book a dose from My card and it will show up here.</p>'}
    <h3>Doctors</h3>${cat.doctors.length ? `<div class="scroll"><table><thead><tr><th>Name</th><th>Phone</th><th>Clinic</th><th></th></tr></thead><tbody>${cat.doctors.map(d => `<tr><td><input value="${esc(d.name)}" data-doctor="${d.id}" data-part="name" aria-label="Name"></td><td><input value="${esc(d.phone)}" data-doctor="${d.id}" data-part="phone" aria-label="Phone of ${esc(d.name)}"></td><td>${esc(cat.sites.find(s => s.id === d.site).name)}</td><td><button class="quiet" data-remove="${d.id}">Remove</button></td></tr>`).join('')}</tbody></table></div>` : '<p>There are no doctors yet.</p>'}
    <form id="doctor" class="acts"><input name="name" required aria-label="Name of a new doctor" placeholder="Name"><input name="phone" required aria-label="Phone of the new doctor" placeholder="Phone"><select name="site" aria-label="Clinic of the new doctor">${cat.sites.map(s => `<option value="${s.id}">${esc(s.name)}</option>`).join('')}</select><button class="go">Add doctor</button></form>
    <h3>Find a person</h3><form id="find" class="acts"><input name="q" aria-label="Name or phone number" placeholder="Start of a name, or a full phone number" style="max-width:24rem"><button class="go">Search</button></form><div id="found"></div>`;
}

// ---------------------------------------------------------------- emergencies

function queueView() {
  const q = cpp.emergencies();
  return `<div class="split"><section><h2>Emergency queue</h2><p>The most severe case is always next. Equal cases keep the order they arrived in.</p>
    ${q.length ? `<table><thead><tr><th>Severity</th><th>Patient</th><th>What happened</th></tr></thead><tbody>${q.map(e => `<tr><td><span class="sev" data-s="${e.severity}">${e.severity}</span></td><td>${esc(e.name)}</td><td>${esc(e.reason)}</td></tr>`).join('')}</tbody></table><p><button class="go" id="next">Call next patient</button></p>` : '<p>Nobody is waiting. Add a few cases to see how they are ordered.</p>'}</section>
    <section><h2>Add a case</h2><form id="emergency"><label>Patient’s name<input name="name" required></label><label>What happened<input name="reason"></label>
    <label>Severity<select name="severity"><option value="5">5, immediate</option><option value="4">4</option><option value="3" selected>3</option><option value="2">2</option><option value="1">1, can wait</option></select></label><button class="go">Add to queue</button></form></section></div>`;
}

function draw() {
  document.getElementById('today').textContent = fmt(state.today);
  for (const b of document.querySelectorAll('nav button')) b.toggleAttribute('aria-current', b.dataset.view === state.view);
  main.innerHTML = { card: cardView, desk: deskView, queue: queueView, how: howView }[state.view]();
  drawClinics();
  if (state.view === 'how') startHow(main, state.today);
}

function skipTo(day) { state.today = day; notice.textContent = ''; persist(); draw(); }

document.addEventListener('submit', ev => {
  ev.preventDefault();
  const f = Object.fromEntries(new FormData(ev.target)), id = ev.target.id;
  if (id === 'signup' || id === 'signin') {
    const r = id === 'signup'
      ? cpp.signUp(f.username.trim(), f.name, +f.age, '', f.location, f.phone, f.password, salt())
      : cpp.signIn(f.username.trim(), f.password);
    if (r.ok) state.user = r.value;
    run(r, v => `Signed in as ${v.name}.`);
  } else if (id === 'book') {
    if (!f.site) return say('No clinic has that vaccine in stock. Pick another one.', false);
    run(cpp.book(state.user.username, +f.vaccine, +f.site, state.today, state.today), b => `Booked for ${fmt(b.day)} at ${b.site}.`);
  } else if (id === 'emergency') {
    run(cpp.addEmergency(f.name, f.reason, +f.severity), `${f.name} is in the queue.`);
  } else if (id === 'doctor') {
    run(cpp.addDoctor(f.name, f.phone, +f.site), `${f.name} was added.`);
  } else if (id === 'find') {
    const hits = cpp.search(f.q);
    document.getElementById('found').innerHTML = hits.length ? `<ul>${hits.map(p => `<li><b>${esc(p.name)}</b>, ${p.age}, ${esc(p.phone)}</li>`).join('')}</ul>` : '<p>No match. Try the first few letters of a name.</p>';
  }
});

document.addEventListener('click', ev => {
  const b = ev.target.closest('button');
  if (!b) return;
  if (b.dataset.view) { state.view = b.dataset.view; history.replaceState(null, '', state.view === 'how' ? '#how' : location.pathname); notice.textContent = ''; draw(); }
  else if (b.dataset.returning !== undefined) { state.returning = !!b.dataset.returning; draw(); }
  else if (b.dataset.jump) skipTo(+b.dataset.jump);
  else if (b.dataset.give) { state.fresh = +b.dataset.give; run(cpp.markGiven(+b.dataset.give, state.today), 'Dose recorded.'); }
  else if (b.dataset.cancel) run(cpp.cancel(+b.dataset.cancel), 'Booking cancelled. The dose is back in stock.');
  else if (b.dataset.remove) run(cpp.removeDoctor(+b.dataset.remove), 'Doctor removed.');
  else if (b.id === 'next') run(cpp.nextEmergency(), n => `Calling ${n}.`);
  else if (b.id === 'signout') { state.user = null; persist(); say('Signed out.'); draw(); }
  else if (b.id === 'sample') {
    const n = String(Date.now()).slice(-7);
    const r = cpp.signUp(`sample-${n}`, 'Asha Rai', 29, '', 'Dhulikhel', `98${n}`, salt(), salt());
    if (r.ok) state.user = r.value;
    run(r, 'Here is a sample card. Book a first dose to start.');
  } else if (b.id === 'reset') {
    cpp.reset(); Object.assign(state, { user: null, today: realToday, view: 'card' });
    localStorage.removeItem(KEY); say('All data cleared.'); draw();
  }
});

document.addEventListener('change', ev => {
  if (ev.target.name === 'vaccine') drawClinics();
  if (ev.target.dataset.site && !run(cpp.renameSite(+ev.target.dataset.site, ev.target.value), 'Clinic renamed.')) draw();
  if (ev.target.dataset.doctor) {
    const d = cpp.catalogue().doctors.find(x => x.id === +ev.target.dataset.doctor);
    d[ev.target.dataset.part] = ev.target.value;
    if (!run(cpp.editDoctor(d.id, d.name, d.phone), 'Doctor updated.')) draw();
  }
  if (ev.target.dataset.stock) {
    const [s, v] = ev.target.dataset.stock.split(',').map(Number);
    if (!run(cpp.setStock(s, v, Math.trunc(+ev.target.value)), 'Stock updated.')) draw();
  }
});

draw();

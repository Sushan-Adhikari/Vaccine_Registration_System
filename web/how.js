// The page on how the program works. It runs a second copy of the C++ program, so the pictures are real and your card stays as it is.
import createModule from './vax.js';

const node = (x, y, text, kind = '') => `<g class="${kind}"><rect x="${x - 78}" y="${y - 19}" width="156" height="38" rx="19"/><text x="${x}" y="${y + 5}">${text}</text></g>`;
const person = (x, y, name) => `<g class="who"><circle cx="${x}" cy="${y}" r="8"/><path d="M${x} ${y + 8}v24M${x - 14} ${y + 16}h28M${x} ${y + 32}l-11 18M${x} ${y + 32}l11 18"/><text x="${x}" y="${y + 68}">${name}</text></g>`;

const useCases = `<svg viewBox="0 0 360 330" role="img" aria-label="Use cases. A patient makes a card, books a dose, cancels it and calls a doctor. The clinic's staff set the stock, mark a dose as given and call the next emergency.">
  <path d="M48 98L102 28M48 104L102 74M48 110L102 120M48 116L102 166M312 208L258 212M312 214L258 258M312 220L258 304"/>
  ${['Make a card', 'Book a dose', 'Cancel it', 'Call a doctor', 'Set the stock', 'Stamp a dose', 'Call next emergency'].map((t, i) => node(180, 28 + i * 46, t)).join('')}${person(30, 82, 'Patient')}${person(330, 192, 'Staff')}</svg>`;

const CHECKS = [
  ['Is no other booking open?', 'Cancel it first'],
  ['Is a dose still missing?', 'The course is complete'],
  ['Is the person old enough?', 'Not for this age'],
  ['Same vaccine as dose 1?', 'A first course is never mixed'],
  ['Is it in stock there?', 'Pick another clinic'],
  ['Is there a free day within 60?', 'The clinic is full'],
];

export const howView = () => `<article class="how">
  <h1>How it works</h1>
  <p class="lead">A vaccine is only useful if the right dose reaches the right person at the right time, and no clinic promises what it does not have. This program keeps those promises. The rules are written in C++, and the examples on this page are calculated by them.</p>
  <section class="pair"><div><h2>Who does what</h2><p>A patient has a card and books on it. The staff of a clinic look after the stock and stamp each dose. When something urgent comes in, the worst case goes first.</p><p>In the original from 2023 these were two menus in a terminal, for users and for the admin.</p></div>${useCases}</section>

  <section><h2>Before a booking counts</h2><p>The program asks six questions, one after the other. If one answer is wrong, it stops and says why, and nothing has changed yet. Only after the last one does it take a dose from the stock and write the booking, both together. The old version took the dose first, so a cancelled form lost it.</p>
  <ol class="checks">${CHECKS.map(([q, no]) => `<li><b>${q}</b><span>${no}</span></li>`).join('')}<li class="done"><b>Booked</b></li></ol></section>

  <section><h2>The days between doses</h2><p>The body needs time to learn from one dose before the next one helps. The program adds the gap to the day on which the dose was really given, not to the day it was planned for:</p>
  <math display="block"><mtext>earliest</mtext><mo>=</mo><mi>max</mi><mo stretchy="false">(</mo><mtext>today</mtext><mo>,</mo><mtext>last dose</mtext><mo>+</mo><mtext>gap</mtext><mo stretchy="false">)</mo></math>
  <div id="gaps"></div><p>The gaps are simplified. A doctor or a health office gives the real ones.</p></section>

  <section class="pair"><div><h2>Finding the first free day</h2><p>A clinic can treat only so many people in a day. For each clinic and day the program keeps one number, the bookings so far. It starts at the first allowed day and walks on until the number is below the limit.</p><p id="booked" role="status"></p><p><button type="button" class="go" id="more">Book one more person</button></p></div><div id="days"></div></section>

  <section class="pair"><div><h2>Who is called first</h2><p>The queue is always sorted, so nobody has to search it. Each case has a key of two numbers: the severity with a minus sign, and the number of its arrival. The smallest key comes first.</p><p>The minus puts severity 5 before severity 1. For equal cases the second number decides, so whoever came first is first.</p></div>
  <div class="scroll"><table><thead><tr><th>Key</th><th>Patient</th><th>Severity</th></tr></thead><tbody id="keys"></tbody></table></div></section>

  <section><h2>Why it stays fast</h2><p>The old version read a file from top to bottom for every search. Now the names are kept in order, and each step throws away half of what is left, as you do in a dictionary.</p>
  <math display="block"><mtext>steps</mtext><mo>≈</mo><msub><mi>log</mi><mn>2</mn></msub><mi>n</mi></math>
  <label for="people">People in the register: <output id="n"></output></label><input id="people" type="range" min="1" max="7" step="1" value="4"><div id="steps"></div>
  <div class="scroll"><table><thead><tr><th>Question</th><th>Kept in</th><th>Work</th></tr></thead><tbody><tr><td>Whose name starts with “As”?</td><td>Ordered multimap</td><td>log n + matches</td></tr><tr><td>Whose phone number is this?</td><td>Hash map</td><td>The same for any n, on average</td></tr><tr><td>Who is the next emergency?</td><td>Ordered map</td><td>log n</td></tr><tr><td>Is this day full?</td><td>Ordered map of clinic and day</td><td>log n for each day</td></tr></tbody></table></div></section>

  <section class="pair"><div><h2>What happens to a password</h2><p>In 2023 it was saved as plain text, and anybody with the file could read it. Now the program mixes it with a salt, which is a random text for each person, and scrambles it 20,000 times. Only the end result is saved.</p>
  <math display="block"><msub><mi>U</mi><mn>1</mn></msub><mo>=</mo><mtext>HMAC</mtext><mo stretchy="false">(</mo><mtext>password</mtext><mo>,</mo><mtext>salt</mtext><mo stretchy="false">)</mo></math>
  <math display="block"><msub><mi>U</mi><mi>k</mi></msub><mo>=</mo><mtext>HMAC</mtext><mo stretchy="false">(</mo><mtext>password</mtext><mo>,</mo><msub><mi>U</mi><mrow><mi>k</mi><mo>−</mo><mn>1</mn></mrow></msub><mo stretchy="false">)</mo></math>
  <math display="block"><mtext>saved</mtext><mo>=</mo><msub><mi>U</mi><mn>1</mn></msub><mo>⊕</mo><msub><mi>U</mi><mn>2</mn></msub><mo>⊕</mo><mo>…</mo><mo>⊕</mo><msub><mi>U</mi><mn>20000</mn></msub></math></div>
  <div><h3>Why so often?</h3><p>You do it once when you sign in. A thief who tries a million passwords has to do it a million times. <span id="slow"></span></p><p>The salt makes two people with the same password look different, so one list of ready answers cannot open many cards.</p><p>SHA-256, HMAC and PBKDF2 are written out in the code, so that every step can be read, and tested against the published examples. A real service should use a known library and many more rounds.</p></div></section>

  <section><h2>How I know that no dose is lost</h2><p>Whatever people do, this has to stay true:</p>
  <math display="block"><mtext>in stock</mtext><mo>+</mo><mtext>booked</mtext><mo>+</mo><mtext>given</mtext><mo>=</mo><mtext>delivered</mtext></math>
  <p>A test makes 4,000 random moves, bookings, cancellations and stamps, and after each one it checks this sum over all clinics, and the daily limits. I did not have to think of every strange order of events, because chance finds them.</p></section>

  <section class="pair"><div><h2>One program, two faces</h2><p>The rules know nothing about screens. The terminal program calls them directly. For this page a compiler called Emscripten turns the same files into WebAssembly, which the browser can run. JavaScript only draws the card.</p><p>Everything is saved as lines of text, one for each person, booking or clinic. Here they stay in your browser.</p></div>
  <svg viewBox="0 0 360 230" role="img" aria-label="The C++ rules are used by the terminal program and, through WebAssembly, by this page. The terminal saves to a file and the page to the browser."><path d="M150 42L95 92M210 42L265 92M95 130V186M265 130V186"/>${node(180, 24, 'Rules in C++17', 'main')}${node(95, 111, 'Terminal')}${node(265, 111, 'WebAssembly')}${node(95, 205, 'One text file')}${node(265, 205, 'This web page')}</svg></section>

  <section><h2>What is missing</h2><ul><li><b>Many people at once.</b> A real system needs a shared server, so that two clinics cannot sell the same dose.</li><li><b>Boxes with dates.</b> Vaccines expire, and each dose belongs to a batch that may have to be called back.</li><li><b>Reminders.</b> A text message before the second dose would help more than any screen.</li><li><b>Roles.</b> The staff page is open here so that you can try it. In the terminal it needs a PIN.</li></ul>
  <p><a href="https://github.com/Sushan-Adhikari/Vaccine_Registration_System">Read the code</a></p></section></article>`;

export async function startHow(root, today) {
  const $ = id => root.querySelector(`#${id}`), copy = await createModule(), site = copy.catalogue().sites[0];
  if (!$('days')) return; // the visitor has left the page already
  let count = 0, ms = 0;
  const add = () => {
    const name = `p-${++count}`, { vaccines, sites } = copy.catalogue(), first = vaccines[0].id;
    if (!sites[0].stock[first]) copy.setStock(site.id, first, 20);
    const t = performance.now();
    copy.signUp(name, `Person ${count}`, 30, '', '', `980000${String(count).padStart(4, '0')}`, 'a sample password', 'a sample salt');
    ms = performance.now() - t;
    return copy.book(name, first, site.id, today, today).value;
  };
  const drawDays = last => {
    const perDay = Map.groupBy(copy.bookings(), b => b.day), days = Math.max(5, perDay.size);
    $('days').innerHTML = `<ol class="days">${Array.from({ length: days }, (_, i) => { const n = perDay.get(today + i)?.length ?? 0; return `<li class="${last?.day === today + i ? 'last' : ''}"><span>${i ? `In ${i} day${i > 1 ? 's' : ''}` : 'Today'}</span><span class="dots" role="img" aria-label="${n} of ${site.capacity} booked">${'<i class="on"></i>'.repeat(n)}${'<i></i>'.repeat(site.capacity - n)}</span></li>`; }).join('')}</ol>`;
    const free = last.day - today;
    $('booked').textContent = `${count} people are booked at ${site.name}, which treats ${site.capacity} a day. The last one got ${free ? `a place in ${free} day${free > 1 ? 's' : ''}` : 'a place today'}.`;
    $('more').disabled = count >= 40;
  };
  let last; for (let i = 0; i < 9; i++) last = add();
  drawDays(last);
  $('more').onclick = () => drawDays(add());
  $('slow').textContent = `On this device one try takes about ${ms.toFixed(ms < 10 ? 1 : 0)} thousandths of a second, so a million would take ${ms * 1000 > 5400 ? `about ${Math.round(ms / 3.6)} hours` : `about ${Math.round(ms * 1000 / 60)} minutes`}.`;

  for (const [name, severity] of [['Maya', 2], ['Hari', 4], ['Sita', 5], ['Dev', 4]]) copy.addEmergency(name, '', severity);
  const queue = copy.emergencies(), arrivals = queue.map(q => q.id).sort((a, b) => a - b);
  $('keys').innerHTML = queue.map(q => `<tr><td>(−${q.severity}, ${arrivals.indexOf(q.id) + 1})</td><td>${q.name}</td><td><span class="sev" data-s="${q.severity}">${q.severity}</span></td></tr>`).join('');

  const booster = 180, longest = Math.max(...copy.catalogue().vaccines.map(v => (v.doses - 1) * v.gapDays)) + booster;
  $('gaps').innerHTML = `<ul class="gaps">${copy.catalogue().vaccines.map(v => { const end = (v.doses - 1) * v.gapDays, at = [...Array(v.doses).keys()].map(i => i * v.gapDays); return `<li><b>${v.name}</b><span class="line" role="img" aria-label="${v.doses > 1 ? `Dose 2 after ${v.gapDays} days, ` : 'One dose, '}booster after ${booster} more">${at.map((d, i) => `<i style="left:${d / longest * 100}%">${i + 1}</i>`).join('')}<i class="plus" style="left:${(end + booster) / longest * 100}%">B</i></span><span>${v.doses > 1 ? `${v.gapDays} days, then` : 'One dose, then'} ${booster}</span></li>`; }).join('')}</ul>`;

  const drawSteps = () => {
    const n = 10 ** $('people').value, steps = Math.ceil(Math.log2(n));
    $('n').textContent = n.toLocaleString('en-GB');
    $('steps').innerHTML = `<p>From top to bottom, up to <b>${n.toLocaleString('en-GB')}</b> steps. In order, about <b>${steps}</b>.</p><p class="dots" aria-hidden="true">${'<i class="on"></i>'.repeat(steps)}</p>`;
  };
  $('people').oninput = drawSteps;
  drawSteps();
}

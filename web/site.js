/* SecuroServ — shared header for every page.
   Fills <div id="topnav"> with one button per feature page, plus Sign in
   (or the signed-in name and Sign out, from the session login.html sets).
   On narrow screens the feature buttons fold into a "Features" menu.
   Guests (Skip sign-in) get no feature buttons, and links to feature pages on the page they can
   see are locked: they lead to the sign-in page instead. */
(function () {
  var PAGES = [
    ['dashboard.html', 'Dashboard'],
    ['traffic.html', 'Traffic'],
    ['connections.html', 'Connections'],
    ['intrusions.html', 'Intrusion types'],
    ['brute-force.html', 'Brute force & web'],
    ['confidence.html', 'Confidence']
  ];
  var host = document.getElementById('topnav');
  if (!host) return;
  var here = (location.pathname.split('/').pop() || 'index.html').toLowerCase();

  var nav = document.createElement('nav');
  nav.className = 'fnav';
  nav.id = 'fnav';
  nav.setAttribute('aria-label', 'Features');
  PAGES.forEach(function (p) {
    var a = document.createElement('a');
    a.className = 'fbtn';
    a.href = p[0];
    a.textContent = p[1];
    if (p[0] === here) a.setAttribute('aria-current', 'page');
    nav.appendChild(a);
  });

  var menu = document.createElement('button');
  menu.type = 'button';
  menu.className = 'menu-btn';
  menu.textContent = 'Features';
  menu.setAttribute('aria-expanded', 'false');
  menu.setAttribute('aria-controls', 'fnav');
  menu.addEventListener('click', function (e) {
    e.stopPropagation();
    var open = nav.classList.toggle('open');
    menu.setAttribute('aria-expanded', String(open));
  });
  document.addEventListener('click', function (e) {
    if (!nav.contains(e.target)) { nav.classList.remove('open'); menu.setAttribute('aria-expanded', 'false'); }
  });
  document.addEventListener('keydown', function (e) {
    if (e.key === 'Escape' && nav.classList.contains('open')) { nav.classList.remove('open'); menu.setAttribute('aria-expanded', 'false'); menu.focus(); }
  });

  var acct = document.createElement('span');
  acct.className = 'acct';
  var session = null;
  try { session = JSON.parse(sessionStorage.getItem('securoserv.session') || 'null'); } catch (err) { session = null; }
  var member = !!(session && session.email);
  if (member) {
    var who = document.createElement('span');
    who.className = 'who';
    who.textContent = (session.name || '') + ' · ' + session.email;
    var out = document.createElement('button');
    out.type = 'button';
    out.className = 'btn ghost';
    out.textContent = 'Sign out';
    out.addEventListener('click', function () {
      try { sessionStorage.removeItem('securoserv.session'); sessionStorage.removeItem('securoserv.guest'); } catch (err) {}
      if (window.SSgo) window.SSgo('login.html'); else location.href = 'login.html';
    });
    acct.appendChild(who);
    acct.appendChild(out);
  } else {
    var guestTag = document.createElement('span');
    guestTag.className = 'who';
    guestTag.textContent = 'Guest';
    acct.appendChild(guestTag);
    var signIn = document.createElement('a');
    signIn.className = 'btn primary';
    signIn.href = 'login.html';
    signIn.textContent = 'Sign in';
    acct.appendChild(signIn);
  }

  if (member) {
    host.appendChild(nav);
    host.appendChild(menu);
  } else {
    // Guest: every link to a feature page goes to the sign-in page, which then opens that page.
    document.querySelectorAll('a[href]').forEach(function (a) {
      var target = (a.getAttribute('href') || '').split(/[?#]/)[0].toLowerCase();
      if (!/^[a-z-]+\.html$/.test(target) || target === 'index.html' || target === 'login.html') return;
      a.href = 'login.html?next=' + encodeURIComponent(target);
      a.classList.add('locked');
      a.title = 'Sign in to open';
      var cta = a.classList.contains('fcard') && a.querySelector('span:last-child');
      if (cta) cta.textContent = 'Sign in to open →';
    });
  }
  host.appendChild(acct);

  // Shared type matrix (dashboard.html, confidence.html): rows = dataset label, columns = prediction,
  // by kind of traffic. Cells are buttons with data-a / data-p (group keys); the page handles clicks.
  window.SSmatrix = function (el, flows, selA, selP) {
    var S = window.SS, G = S.groups, M = {};
    G.forEach(function (a) { M[a.key] = {}; G.forEach(function (p) { M[a.key][p.key] = 0; }); });
    flows.forEach(function (f) { M[S.group(f.label)][S.group(f.predLabel)]++; });
    el.style.gridTemplateColumns = 'minmax(5.5em,auto) repeat(' + G.length + ',minmax(0,1fr)) 3.4em';
    var h = '<span></span>' + G.map(function (g) { return '<span class="h" title="' + S.esc(g.name) + '">' + g.short + '</span>'; }).join('') + '<span class="h">Right</span>';
    G.forEach(function (a) {
      var row = G.reduce(function (s, p) { return s + M[a.key][p.key]; }, 0);
      h += '<span class="rh">' + S.esc(a.name) + '</span>';
      G.forEach(function (p) {
        var v = M[a.key][p.key], sh = row ? v / row : 0, bg = '#16161a', cls = '';
        if (v && a.key === p.key) { var g = Math.round(70 + 150 * sh); bg = 'rgb(' + g + ',' + g + ',' + (g + 6) + ')'; cls = sh > .5 ? 'right' : 'diag'; }
        else if (v) { bg = 'rgba(225,6,0,' + (.3 + .7 * Math.min(1, Math.sqrt(sh * 2))).toFixed(2) + ')'; cls = 'wrong'; }
        h += '<button type="button" class="' + cls + '" style="background:' + bg + '" data-a="' + a.key + '" data-p="' + p.key + '" aria-pressed="' + (a.key === selA && p.key === selP) +
             '" aria-label="Labelled ' + S.esc(a.name) + ', predicted ' + S.esc(p.name) + ': ' + v + ' flows">' + (v ? S.fmt(v) : '·') + '</button>';
      });
      h += '<span class="rc">' + (row ? S.pct(M[a.key][a.key] / row) : '–') + '</span>';
    });
    el.innerHTML = h;
  };

  // Shared footer: <footer class="foot" id="sitefoot"></footer>
  var foot = document.getElementById('sitefoot');
  if (foot) {
    var links = [['index.html', 'Home']].concat(member ? PAGES : [['login.html', 'Sign in']]).map(function (p) {
      return '<a href="' + p[0] + '">' + p[1] + '</a>';
    }).join('');
    foot.innerHTML = '<div class="wrap"><nav aria-label="Pages">' + links + '</nav>' +
      '<p>SecuroServ is a semester project prototype for learning, not a production intrusion-detection system. ' +
      'Feature pages use generated sample data laid out like CIC-IDS2017 (Canadian Institute for Cybersecurity, University of New Brunswick).</p></div>';
  }
})();

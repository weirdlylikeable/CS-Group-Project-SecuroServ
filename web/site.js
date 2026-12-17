/* SecuroServ — shared header for every page.
   Fills <div id="topnav"> with one button per feature page, plus Sign in
   (or the signed-in name and Sign out, from the session login.html sets).
   On narrow screens the feature buttons fold into a "Features" menu. */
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
  if (session && session.email) {
    var who = document.createElement('span');
    who.className = 'who';
    who.textContent = (session.name || '') + ' · ' + session.email;
    var out = document.createElement('button');
    out.type = 'button';
    out.className = 'btn ghost';
    out.textContent = 'Sign out';
    out.addEventListener('click', function () {
      try { sessionStorage.removeItem('securoserv.session'); } catch (err) {}
      if (window.SSgo) window.SSgo('login.html'); else location.href = 'login.html';
    });
    acct.appendChild(who);
    acct.appendChild(out);
  } else {
    var signIn = document.createElement('a');
    signIn.className = 'btn primary';
    signIn.href = 'login.html';
    signIn.textContent = 'Sign in';
    acct.appendChild(signIn);
  }

  host.appendChild(nav);
  host.appendChild(menu);
  host.appendChild(acct);

  // Shared footer: <footer class="foot" id="sitefoot"></footer>
  var foot = document.getElementById('sitefoot');
  if (foot) {
    var links = [['index.html', 'Home']].concat(PAGES).map(function (p) {
      return '<a href="' + p[0] + '">' + p[1] + '</a>';
    }).join('');
    foot.innerHTML = '<div class="wrap"><nav aria-label="Pages">' + links + '</nav>' +
      '<p>SecuroServ is a semester project prototype for learning, not a production intrusion-detection system. ' +
      'Feature pages use generated sample data laid out like CIC-IDS2017 (Canadian Institute for Cybersecurity, University of New Brunswick).</p></div>';
  }
})();

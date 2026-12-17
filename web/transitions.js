/* SecuroServ — page transitions (works with transitions.css).
   Load it in <head> without async/defer so the 'pagereveal' handler is ready before the
   new page is first painted.
   - Native cross-document View Transitions: tags each transition 'forward' or 'back' from
     the order of the pages (or, for the Back/Forward buttons, from history), so the page
     slides the right way.
   - Other browsers: fades the page out on same-site link clicks, then in on arrival.
   - Prefetches a page when the pointer or focus reaches its link, so it is ready to show.
   window.SSgo(url) navigates with the same effect from script (sign in, sign out).
   Also the sign-in gate: the site opens on the sign-in page. A signed-in visitor sees every page;
   a guest ("Skip sign-in") sees only the landing page; anyone else, or a guest opening any other
   page, is sent to the sign-in page, which then goes on to the page they asked for. */
(function () {
  // Sign-in gate. Runs before the page is drawn. The accounts live in this browser, so this
  // sets which pages a visitor is shown; it is not real access control (that needs a server).
  var here = (location.pathname.split('/').pop() || 'index.html').toLowerCase();
  var signedIn = true, guest = false;
  try {
    signedIn = !!sessionStorage.getItem('securoserv.session');
    guest = !signedIn && sessionStorage.getItem('securoserv.guest') === '1';
  } catch (err) { /* no storage: let them in */ }
  if (here !== 'login.html' && !signedIn && !(guest && here === 'index.html')) {
    location.replace('login.html?next=' + encodeURIComponent(here + location.search + location.hash));
    return;
  }

  var ORDER = ['login.html', 'index.html', 'dashboard.html', 'traffic.html', 'connections.html',
               'intrusions.html', 'brute-force.html', 'confidence.html'];
  var root = document.documentElement;
  var reduce = window.matchMedia ? matchMedia('(prefers-reduced-motion: reduce)') : { matches: false };
  var native = 'CSSViewTransitionRule' in window;   // supports @view-transition

  function page(u) {
    try { return (new URL(u, location.href).pathname.split('/').pop() || 'index.html').toLowerCase(); }
    catch (err) { return ''; }
  }
  function direction(from, to) {
    var a = ORDER.indexOf(page(from)), b = ORDER.indexOf(page(to));
    if (a < 0 || b < 0 || a === b) return '';
    return b > a ? 'forward' : 'back';
  }
  function samePage(url) {
    return url.origin === location.origin && url.pathname === location.pathname;
  }
  function isSitePage(url) {
    return url.origin === location.origin && /(\.html|\/)$/i.test(url.pathname);
  }

  if (native) {
    // Old page: knows where it is going
    window.addEventListener('pageswap', function (e) {
      if (!e.viewTransition || !e.activation || !e.activation.entry) return;
      var nav = window.navigation, d;
      if (e.activation.navigationType === 'traverse' && nav && nav.currentEntry)   // Back / Forward buttons
        d = e.activation.entry.index < nav.currentEntry.index ? 'back' : 'forward';
      else d = direction(location.href, e.activation.entry.url);
      if (d) e.viewTransition.types.add(d);
    });
    // New page: knows where it came from
    window.addEventListener('pagereveal', function (e) {
      var nav = window.navigation;
      if (!e.viewTransition || !nav || !nav.activation || !nav.activation.from) return;
      var act = nav.activation, d;
      if (act.navigationType === 'traverse' && act.entry)   // Back / Forward buttons follow history
        d = act.entry.index < act.from.index ? 'back' : 'forward';
      else d = direction(act.from.url, location.href);
      if (d) e.viewTransition.types.add(d);
    });
  } else {
    root.classList.add('ss-fallback');
    document.addEventListener('click', function (e) {
      if (e.defaultPrevented || e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
      var a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
      if (!a || (a.target && a.target !== '_self') || a.hasAttribute('download')) return;
      var url = new URL(a.href, location.href);
      if (!isSitePage(url) || samePage(url)) return;   // other sites, and #links on this page
      e.preventDefault();
      leave(url.href);
    });
    // Coming back with the Back button can restore a faded-out page from cache
    window.addEventListener('pageshow', function () { root.classList.remove('ss-leaving'); });
  }

  function leave(href) {
    if (reduce.matches) { location.href = href; return; }
    root.classList.add('ss-leaving');
    setTimeout(function () { location.href = href; }, 200);
  }

  window.SSgo = function (href) {
    if (native) location.href = href; else leave(href);
  };

  // Prefetch on hover or focus
  var fetched = {};
  function prefetch(e) {
    var a = e.target && e.target.closest ? e.target.closest('a[href]') : null;
    if (!a) return;
    var url = new URL(a.href, location.href);
    if (!isSitePage(url) || samePage(url) || fetched[url.pathname]) return;
    fetched[url.pathname] = true;
    var link = document.createElement('link');
    link.rel = 'prefetch';
    link.href = url.pathname;
    document.head.appendChild(link);
  }
  document.addEventListener('pointerover', prefetch, { passive: true });
  document.addEventListener('focusin', prefetch);
})();

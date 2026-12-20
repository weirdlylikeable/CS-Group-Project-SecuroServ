/* SecuroServ — sample data shared by the feature pages.
   About 3,400 made-up flows over one capture week (Mon 3 – Fri 7 July 2017), laid out like
   CIC-IDS2017: the same victim network, attacker addresses and attack schedule, but every
   flow here is generated. Predictions imitate a multi-class gradient-boosting model: for every
   flow it gives one probability per class and the highest one wins (XGBoost multi:softprob).
   The simulated model knows every label in this sample; the team's trained model (ml/) groups the
   labels into the six classes listed in REAL_CLASSES.
   Each flow has:
     pred       true if the predicted class is an attack (kept for the older pages)
     predLabel  predicted class, e.g. 'DoS Hulk' or 'BENIGN'
     conf       probability of the predicted class (0-1)
     probs      top three [class, probability] pairs, highest first
     score      P(attack) = 1 - P(BENIGN)
     proto      'TCP', 'UDP' or 'ICMP'
   Same output on every load (seeded random numbers).
   REAL RESULTS: if web/real_data.js exists (written by the desktop app: File > Export results for
   the website), the pages load it first and show its real flows and the trained model's predictions
   instead of this sample. Labels and predictions are then the model's six classes. Delete
   real_data.js to go back to the sample. */
window.SS = (function () {
  var REAL = window.SS_REAL || null;
  var seed = 20170703;
  function rnd() { seed = seed * 16807 % 2147483647; return (seed - 1) / 2147483646; }
  function between(lo, hi) { return lo + rnd() * (hi - lo); }
  function int(lo, hi) { return Math.floor(between(lo, hi + 1)); }
  function pick(a) { return a[Math.floor(rnd() * a.length)]; }

  var DAYS = [
    { short: 'Mon', name: 'Monday', date: '3 July 2017' },
    { short: 'Tue', name: 'Tuesday', date: '4 July 2017' },
    { short: 'Wed', name: 'Wednesday', date: '5 July 2017' },
    { short: 'Thu', name: 'Thursday', date: '6 July 2017' },
    { short: 'Fri', name: 'Friday', date: '7 July 2017' }
  ];
  var START = 8 * 60, END = 18 * 60;   // capture hours, minutes since midnight

  var DEVICES = [
    { ip: '192.168.10.50', role: 'Web server', os: 'Ubuntu 16.04', zone: 'internal' },
    { ip: '192.168.10.51', role: 'App server', os: 'Ubuntu 16.04', zone: 'internal' },
    { ip: '192.168.10.3', role: 'Domain controller and DNS', os: 'Windows Server 2016', zone: 'internal' },
    { ip: '192.168.10.5', role: 'Workstation', os: 'Windows 10', zone: 'internal' },
    { ip: '192.168.10.8', role: 'Workstation', os: 'Windows Vista', zone: 'internal' },
    { ip: '192.168.10.9', role: 'Workstation', os: 'Windows 7', zone: 'internal' },
    { ip: '192.168.10.12', role: 'Workstation', os: 'Ubuntu 16.04', zone: 'internal' },
    { ip: '192.168.10.14', role: 'Workstation', os: 'Windows 10', zone: 'internal' },
    { ip: '192.168.10.15', role: 'Workstation', os: 'Windows 10', zone: 'internal' },
    { ip: '192.168.10.19', role: 'Workstation', os: 'Ubuntu 14.04', zone: 'internal' },
    { ip: '192.168.10.25', role: 'Workstation', os: 'macOS', zone: 'internal' },
    { ip: '192.168.10.1', role: 'Gateway and firewall', os: '', zone: 'internal' },
    { ip: '8.8.8.8', role: 'Public DNS', os: '', zone: 'external' },
    { ip: '23.15.4.24', role: 'Content delivery network', os: '', zone: 'external' },
    { ip: '72.21.91.29', role: 'Cloud service', os: '', zone: 'external' },
    { ip: '104.16.207.165', role: 'Web host', os: '', zone: 'external' },
    { ip: '205.174.165.73', role: 'Attacker', os: 'Kali Linux', zone: 'attacker' },
    { ip: '205.174.165.69', role: 'Attacker', os: 'Windows 8.1', zone: 'attacker' },
    { ip: '205.174.165.70', role: 'Attacker', os: 'Windows 8.1', zone: 'attacker' },
    { ip: '205.174.165.71', role: 'Attacker', os: 'Windows 8.1', zone: 'attacker' }
  ];
  var byIp = {};
  DEVICES.forEach(function (d) { byIp[d.ip] = d; });

  // Categories of intrusion and the CIC-IDS2017 labels in each
  var CATS = {
    dos:   { name: 'DoS / TCP flooding', color: '#e10600', labels: ['DoS slowloris', 'DoS Slowhttptest', 'DoS Hulk', 'DoS GoldenEye', 'DDoS'],
             about: 'Floods the web server with connections or half-finished requests so real users cannot get through.' },
    scan:  { name: 'Port scan', color: '#ff6b5e', labels: ['PortScan'],
             about: 'Knocks on hundreds of ports to find which services are listening, usually before an attack.' },
    brute: { name: 'Password brute force', color: '#ffb4a6', labels: ['FTP-Patator', 'SSH-Patator'],
             about: 'Tries username and password pairs against FTP and SSH logins, one short session per guess.' },
    web:   { name: 'Web attack', color: '#f2f2f3', labels: ['Web Attack - Brute Force', 'Web Attack - XSS', 'Web Attack - Sql Injection'],
             about: 'Abuses the website itself: guessing a login form, injecting script (XSS) or database commands (SQL injection).' },
    bot:   { name: 'Botnet', color: '#a3a3aa', labels: ['Bot'],
             about: 'Infected workstations check in with a command server on a regular beat and wait for orders.' },
    infil: { name: 'Infiltration', color: '#d0507f', labels: ['Infiltration'],
             about: 'A malicious download gives the attacker a foothold inside, then the inside machine scans its neighbours.' },
    heart: { name: 'Heartbleed', color: '#7a7a84', labels: ['Heartbleed'],
             about: 'Exploits an OpenSSL bug to read the server’s memory through very long encrypted sessions.' }
  };
  var LABEL_CAT = {};
  Object.keys(CATS).forEach(function (k) { CATS[k].labels.forEach(function (l) { LABEL_CAT[l] = k; }); });

  // Every class the simulated model can predict, and the six the team's trained model knows today
  var CLASSES = ['BENIGN'].concat([].concat.apply([], Object.keys(CATS).map(function (k) { return CATS[k].labels; })));
  var REAL_CLASSES = ['BENIGN', 'DoS_DDoS', 'PortScan', 'BruteForce', 'WebAttack', 'Bot'];
  // Look-alike attacks the model mixes up: [other label, share of caught flows given that label]
  var MIXUP = {
    'DoS slowloris': ['DoS Slowhttptest', 0.12], 'DoS Slowhttptest': ['DoS slowloris', 0.14],
    'DoS Hulk': ['DoS GoldenEye', 0.03], 'DoS GoldenEye': ['DoS Hulk', 0.07], 'DDoS': ['DoS Hulk', 0.02],
    'Web Attack - Brute Force': ['Web Attack - XSS', 0.22], 'Web Attack - XSS': ['Web Attack - Brute Force', 0.3],
    'Web Attack - Sql Injection': ['Web Attack - XSS', 0.35], 'FTP-Patator': ['SSH-Patator', 0.01], 'SSH-Patator': ['FTP-Patator', 0.02]
  };
  var FALSE_ALARM_AS = ['PortScan', 'DoS Hulk', 'Bot'];

  // How well the (simulated) model catches each label (predicts any attack class)
  var DETECT = {
    'DoS slowloris': .95, 'DoS Slowhttptest': .94, 'DoS Hulk': .99, 'DoS GoldenEye': .97, 'DDoS': .99,
    'PortScan': .98, 'FTP-Patator': .97, 'SSH-Patator': .93, 'Bot': .78,
    'Web Attack - Brute Force': .72, 'Web Attack - XSS': .45, 'Web Attack - Sql Injection': .38,
    'Infiltration': .35, 'Heartbleed': 1
  };

  var flows = [];
  function add(day, t, src, dst, dport, proto, fwd, bwd, bytesPerPkt, durMs, label) {
    var sport = int(49152, 65535);
    var f = {
      id: flows.length, day: day, t: t, src: src, dst: dst, sport: sport, dport: dport, proto: proto,
      fwd: fwd, bwd: bwd, bytes: Math.round((fwd + bwd) * bytesPerPkt), dur: Math.round(durMs),
      label: label, cat: label === 'BENIGN' ? null : LABEL_CAT[label]
    };
    // 1. Which class does the model pick?
    var predLabel;
    if (label === 'BENIGN') {
      predLabel = rnd() < 0.012 ? pick(FALSE_ALARM_AS) : 'BENIGN';
    } else if (rnd() < DETECT[label]) {
      predLabel = MIXUP[label] && rnd() < MIXUP[label][1] ? MIXUP[label][0] : label;
    } else {
      predLabel = 'BENIGN';
    }
    // 2. Probabilities: sure when right, unsure when wrong; the true class usually comes second.
    var right = predLabel === label;
    // Right answers are usually very sure, wrong ones less so, but the two overlap (as in real models).
    var top = right ? 0.995 - Math.pow(rnd(), 2.5) * 0.5 : between(predLabel === 'BENIGN' ? 0.5 : 0.42, 0.94);
    if (predLabel === 'BENIGN') top = Math.max(top, 0.505);   // BENIGN only wins with P(attack) below 0.5 here
    var second = right ? (label === 'BENIGN' ? pick(FALSE_ALARM_AS) : (MIXUP[label] ? MIXUP[label][0] : 'BENIGN')) : label;
    var rest = 1 - top, p2 = Math.min(rest * between(0.55, 0.9), top - 0.03), p3 = (rest - p2) * between(0.4, 0.8);
    var third = ['BENIGN', 'PortScan', 'Bot', 'DoS Hulk'].filter(function (c) { return c !== predLabel && c !== second; })[0];
    f.predLabel = predLabel;
    f.pred = predLabel !== 'BENIGN';
    f.conf = Math.round(top * 1000) / 1000;
    f.probs = [[predLabel, f.conf], [second, Math.round(p2 * 1000) / 1000], [third, Math.round(p3 * 1000) / 1000]];
    var pBenign = predLabel === 'BENIGN' ? top : second === 'BENIGN' ? p2 : third === 'BENIGN' ? p3 : (rest - p2 - p3) * 0.5;
    f.score = Math.round((1 - pBenign) * 1000) / 1000;   // P(attack)
    flows.push(f);
  }
  function busyTime() {   // office hours with a lunch dip
    for (;;) { var t = between(START, END); if (t < 12.5 * 60 || t > 13.5 * 60 || rnd() < 0.4) return t; }
  }

  var WS = ['192.168.10.5', '192.168.10.8', '192.168.10.9', '192.168.10.12', '192.168.10.14', '192.168.10.15', '192.168.10.19', '192.168.10.25'];
  var EXT = ['23.15.4.24', '72.21.91.29', '104.16.207.165'];

  if (!REAL) {   // ---- the made-up sample (when there is no real_data.js) ----
  // Ordinary traffic, every day
  for (var d = 0; d < 5; d++) {
    for (var i = 0; i < 170; i++) add(d, busyTime(), pick(WS), pick(EXT), rnd() < 0.8 ? 443 : 80, 'TCP', int(6, 60), int(5, 90), between(300, 1100), between(2e3, 9e4), 'BENIGN');
    for (i = 0; i < 70; i++) add(d, busyTime(), pick(WS), '192.168.10.3', 53, 'UDP', 1, 1, between(60, 140), between(1, 90), 'BENIGN');
    for (i = 0; i < 18; i++) add(d, busyTime(), '192.168.10.3', '8.8.8.8', 53, 'UDP', 1, 1, between(60, 140), between(5, 120), 'BENIGN');
    for (i = 0; i < 60; i++) add(d, busyTime(), pick(WS), '192.168.10.50', 80, 'TCP', int(5, 25), int(4, 30), between(200, 900), between(50, 4000), 'BENIGN');
    for (i = 0; i < 40; i++) add(d, busyTime(), pick(WS), '192.168.10.51', 445, 'TCP', int(10, 80), int(10, 90), between(400, 1300), between(200, 9000), 'BENIGN');
    for (i = 0; i < 22; i++) add(d, busyTime(), pick(WS), '192.168.10.3', 389, 'TCP', int(4, 12), int(4, 12), between(150, 400), between(20, 600), 'BENIGN');
    for (i = 0; i < 24; i++) add(d, busyTime(), pick(WS.slice(0, 5)), '192.168.10.1', 0, 'ICMP', int(1, 4), int(1, 4), 84, between(1, 8), 'BENIGN');
    for (i = 0; i < 10; i++) add(d, busyTime(), pick(WS.slice(2, 6)), '192.168.10.1', 123, 'UDP', 1, 1, 90, between(1, 40), 'BENIGN');
    for (i = 0; i < 6; i++) add(d, busyTime(), '192.168.10.3', '8.8.8.8', 0, 'ICMP', 1, 1, 84, between(5, 40), 'BENIGN');
    for (i = 0; i < 12; i++) add(d, busyTime(), '192.168.10.50', '23.15.4.24', 443, 'TCP', int(6, 20), int(6, 20), between(400, 1200), between(500, 6000), 'BENIGN');
  }

  // Attacks, at the CIC-IDS2017 times
  var A = '205.174.165.73', WEB = '192.168.10.50', APP = '192.168.10.51';
  function attack(day, from, to, n, fn) { for (var k = 0; k < n; k++) fn(between(from, to)); }
  function hm(h, m) { return h * 60 + m; }
  // Tuesday: password brute force
  attack(1, hm(9, 20), hm(10, 20), 170, function (t) { add(1, t, A, WEB, 21, 'TCP', int(5, 12), int(4, 10), between(60, 110), between(5, 400), 'FTP-Patator'); });
  attack(1, hm(14, 9), hm(15, 11), 130, function (t) { add(1, t, A, WEB, 22, 'TCP', int(12, 24), int(12, 30), between(80, 160), between(800, 6000), 'SSH-Patator'); });
  // Wednesday: denial of service + Heartbleed
  attack(2, hm(9, 47), hm(10, 10), 60, function (t) { add(2, t, A, WEB, 80, 'TCP', int(3, 8), int(1, 3), between(60, 120), between(5e4, 1.2e5), 'DoS slowloris'); });
  attack(2, hm(10, 14), hm(10, 35), 55, function (t) { add(2, t, A, WEB, 80, 'TCP', int(3, 9), int(1, 4), between(60, 140), between(3e4, 1e5), 'DoS Slowhttptest'); });
  attack(2, hm(10, 43), hm(11, 0), 240, function (t) { add(2, t, A, WEB, 80, 'TCP', int(2, 7), int(0, 3), between(80, 400), between(1, 900), 'DoS Hulk'); });
  attack(2, hm(11, 10), hm(11, 23), 95, function (t) { add(2, t, A, WEB, 80, 'TCP', int(3, 9), int(1, 6), between(100, 500), between(100, 9000), 'DoS GoldenEye'); });
  attack(2, hm(15, 12), hm(15, 32), 6, function (t) { add(2, t, A, APP, 444, 'TCP', int(2000, 4000), int(2000, 4500), between(1200, 1500), between(1e5, 1.2e5), 'Heartbleed'); });
  // Thursday: web attacks + infiltration
  attack(3, hm(9, 20), hm(10, 0), 75, function (t) { add(3, t, A, WEB, 80, 'TCP', int(3, 8), int(2, 6), between(150, 600), between(200, 6000), 'Web Attack - Brute Force'); });
  attack(3, hm(10, 15), hm(10, 35), 32, function (t) { add(3, t, A, WEB, 80, 'TCP', int(4, 10), int(3, 8), between(300, 900), between(500, 6000), 'Web Attack - XSS'); });
  attack(3, hm(10, 40), hm(10, 42), 9, function (t) { add(3, t, A, WEB, 80, 'TCP', int(4, 10), int(3, 8), between(300, 900), between(500, 5000), 'Web Attack - Sql Injection'); });
  attack(3, hm(14, 19), hm(14, 25), 4, function (t) { add(3, t, A, '192.168.10.8', 443, 'TCP', int(40, 120), int(60, 200), between(800, 1400), between(2e4, 9e4), 'Infiltration'); });
  attack(3, hm(14, 33), hm(15, 45), 24, function (t) { add(3, t, '192.168.10.8', pick(['192.168.10.5', '192.168.10.9', '192.168.10.12', '192.168.10.14', '192.168.10.15', '192.168.10.3']), pick([135, 139, 445, 3389, 22, 80]), 'TCP', int(1, 3), int(0, 2), between(50, 90), between(1, 300), 'Infiltration'); });
  // Friday: botnet, port scan, DDoS
  var BOTS = ['192.168.10.5', '192.168.10.8', '192.168.10.9', '192.168.10.14', '192.168.10.15'];
  attack(4, hm(10, 2), hm(11, 2), 95, function (t) { add(4, t, pick(BOTS), A, 8080, 'TCP', int(3, 8), int(2, 7), between(120, 400), between(100, 3000), 'Bot'); });
  attack(4, hm(13, 55), hm(14, 35), 270, function (t) { add(4, t, A, WEB, int(1, 1024), 'TCP', 1, int(0, 1), between(40, 60), between(1, 120), 'PortScan'); });
  attack(4, hm(15, 56), hm(16, 16), 250, function (t) { add(4, t, pick(['205.174.165.69', '205.174.165.70', '205.174.165.71']), WEB, 80, 'TCP', int(3, 8), int(0, 4), between(100, 600), between(1, 2e3), 'DDoS'); });
  } else {   // ---- real flows from the desktop app ----
    // The model's class names belong to these categories; Heartbleed is part of DoS_DDoS.
    LABEL_CAT['DoS_DDoS'] = 'dos'; LABEL_CAT['BruteForce'] = 'brute'; LABEL_CAT['WebAttack'] = 'web';
    var other = {};
    REAL.flows.forEach(function (r) {
      var f = {
        id: 0, day: r[0], t: Math.min(END - 1, Math.max(START, r[1])), src: r[2], dst: r[3], sport: r[4], dport: r[5],
        proto: r[6], fwd: r[7], bwd: r[8], bytes: r[9], dur: r[10], label: r[11], predLabel: r[12], conf: r[13], score: r[14],
        probs: [[r[15], r[16]], [r[17], r[18]], [r[19], r[20]]], orig: r[21]
      };
      f.pred = f.predLabel !== 'BENIGN';
      if (f.label !== 'BENIGN' && !LABEL_CAT[f.label]) other[f.label] = true;
      flows.push(f);
    });
    var otherLabels = Object.keys(other);   // labels the model has no class for, e.g. "Unlabelled"
    if (otherLabels.length) {
      CATS.other = { name: 'Other labels', color: '#5c5c64', labels: otherLabels,
                     about: 'Labels in this file that the trained model has no class for.' };
      otherLabels.forEach(function (l) { LABEL_CAT[l] = 'other'; });
    }
    flows.forEach(function (f) { f.cat = f.label === 'BENIGN' ? null : LABEL_CAT[f.label]; });
    // Only the categories that occur in this file, as a label or as a prediction
    var used = {};
    flows.forEach(function (f) { used[f.cat] = true; used[LABEL_CAT[f.predLabel]] = true; });
    Object.keys(CATS).forEach(function (k) { if (!used[k]) delete CATS[k]; });
    CLASSES = REAL_CLASSES.concat(otherLabels);
    // A line at the top of every page says that these are real results.
    document.addEventListener('DOMContentLoaded', function () {
      var bar = document.createElement('div');
      bar.style.cssText = 'background:#e10600;color:#fff;font:14px/1.5 system-ui,sans-serif;padding:8px 16px;text-align:center;position:relative;z-index:50';
      bar.textContent = 'Real results: ' + REAL.source + ' · ' + flows.length.toLocaleString('en-US') + ' of ' +
        REAL.totalFlows.toLocaleString('en-US') + ' flows shown · predictions by the trained XGBoost model · ' +
        (REAL.accuracy * 100).toFixed(2) + '% correct on all ' + REAL.scoredFlows.toLocaleString('en-US') + ' labelled flows';
      document.body.insertBefore(bar, document.body.firstChild);
      // The pages' "Sample data: ..." notes describe the made-up sample; say what is shown instead.
      document.querySelectorAll('p.sample').forEach(function (p) {
        p.textContent = 'Real data: ' + REAL.source + ', ' + flows.length.toLocaleString('en-US') + ' of ' +
          REAL.totalFlows.toLocaleString('en-US') + ' flows (spread evenly over each label; rare labels kept). ' +
          'Predictions by the trained model: ' + REAL.model + '. Labels are the model\u2019s six classes; ' +
          'the file\u2019s own labels are grouped into them.';
      });
      document.querySelectorAll('p.note').forEach(function (p) {
        if (p.textContent.indexOf('In this sample') >= 0)
          p.textContent = 'The model is multi-class: one set of trees per class, and the class with the highest ' +
            'probability wins. It has six classes: BENIGN, DoS_DDoS, PortScan, BruteForce, WebAttack and Bot.';
      });
    });
  }

  flows.sort(function (a, b) { return a.day - b.day || a.t - b.t; });
  flows.forEach(function (f, i) { f.id = i; });

  var SERVICES = { 0: 'ICMP (no port)', 123: 'NTP', 21: 'FTP', 22: 'SSH', 53: 'DNS', 80: 'HTTP', 135: 'RPC', 139: 'NetBIOS', 389: 'LDAP', 443: 'HTTPS', 444: 'HTTPS (alt)', 445: 'SMB', 3389: 'Remote desktop', 8080: 'HTTP (alt)' };

  function esc(s) {
    return String(s).replace(/[&<>"']/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]; });
  }
  function fmt(n) { return Math.round(n).toLocaleString('en-US'); }
  function pct(x, d) { return (x * 100).toFixed(d == null ? 0 : d) + '%'; }
  function clock(min) { var h = Math.floor(min / 60), m = Math.floor(min % 60); return (h < 10 ? '0' : '') + h + ':' + (m < 10 ? '0' : '') + m; }
  function service(port) { return SERVICES[port] || (port < 1024 ? 'Port ' + port : 'Port ' + port); }
  function device(ip) { return byIp[ip] || { ip: ip, role: 'Unknown', os: '', zone: 'external' }; }
  function label(ip) { var d = device(ip); return d.role + (d.os ? ' · ' + d.os : ''); }
  // Short class names for tight spaces
  function short(l) {
    return l.replace('Web Attack - ', 'Web ').replace('Sql Injection', 'SQL injection').replace('Brute Force', 'brute force')
            .replace('-Patator', ' brute force');
  }
  function catOf(l) { return l === 'BENIGN' ? null : LABEL_CAT[l]; }
  // Kinds of traffic for the type matrix: benign + each attack category.
  // short = column heading (soft hyphens let long names break cleanly).
  var GROUPS = [{ key: 'benign', name: 'Benign', short: 'Benign' }].concat(Object.keys(CATS).map(function (k) {
    var shortName = { scan: 'Port scan', brute: 'Brute force', infil: 'Infil&shy;tration', heart: 'Heart&shy;bleed' }[k];
    var nm = CATS[k].name.replace(' / TCP flooding', '');
    return { key: k, name: nm, short: shortName || nm };
  }));
  function group(l) { return l === 'BENIGN' ? 'benign' : LABEL_CAT[l]; }
  function groupName(k) { for (var i = 0; i < GROUPS.length; i++) if (GROUPS[i].key === k) return GROUPS[i].name; return k; }
  var PROTOS = { TCP: { dash: '', note: 'solid' }, UDP: { dash: '7 5', note: 'dashed' }, ICMP: { dash: '1.5 4', note: 'dotted' } };

  return {
    days: DAYS, start: START, end: END, devices: DEVICES, cats: CATS, labelCat: LABEL_CAT,
    flows: flows, classes: CLASSES, realClasses: REAL_CLASSES, protos: PROTOS,
    model: { name: 'Gradient boosting (XGBoost)', objective: 'multi:softprob', rounds: 100, depth: 5, learningRate: 0.1 },
    real: REAL,
    esc: esc, fmt: fmt, pct: pct, clock: clock, service: service, device: device, label: label, short: short, catOf: catOf,
    groups: GROUPS, group: group, groupName: groupName
  };
})();

// 세 페이지가 같이 쓰는 스크립트: 말 바꾸기, 내려받기 버튼, 앱 화면 넘기기, 게임 찾기
(function () {
  'use strict';
  var root = document.documentElement, $ = function (id) { return document.getElementById(id); }, all = function (s) { return [].slice.call(document.querySelectorAll(s)); };
  var FIND = { ko: '게임 이름 검색', en: 'Search by game name', ja: 'ゲーム名で探す' };
  var COUNT = {
    ko: function (a, b) { return a === b ? '게임 ' + b + '개' : a ? b + '개 중 ' + a + '개' : '검색 결과가 없습니다.'; },
    en: function (a, b) { return a === b ? b + ' games' : a ? a + ' of ' + b + ' games' : 'Not listed yet.'; },
    ja: function (a, b) { return a === b ? b + '本' : a ? b + '本中' + a + '本' : 'まだ表にありません。'; }
  };
  var lang = 'ko', sys = '', list = window.KH_GAMES || [];
  function norm(s) { return s.normalize('NFKC').toLowerCase().replace(/[\s·・!！~～:：\-]/g, ''); }

  function draw() {
    if (!$('q')) return;
    var q = norm($('q').value), body = $('rows'), hit = 0; body.textContent = '';
    list.forEach(function (g) {
      if (sys && g.sys !== sys) return;
      if (q && norm([g.name.ko, g.name.en, g.name.ja, g.find, g.sys].join('|')).indexOf(q) < 0) return;
      hit++; var tr = document.createElement('tr');
      [['th', '', g.name[lang]], ['td', 'm', g.sys], ['td', 't', g.text[lang]]].forEach(function (c) {
        var e = document.createElement(c[0]); if (c[1]) e.className = c[1]; else e.scope = 'row'; e.textContent = c[2]; tr.appendChild(e);
      });
      body.appendChild(tr);
    });
    $('n').textContent = COUNT[lang](hit, list.length);
  }
  function setLang(l) {
    lang = l; root.lang = l; document.title = root.getAttribute('data-title-' + l);
    all('.pick button').forEach(function (b) { b.setAttribute('aria-pressed', String(b.dataset.l === l)); });
    if ($('shift')) $('shift').querySelector('input').setAttribute('aria-label', { ko: '화면을 위아래로 이동', en: 'Move the picture up or down', ja: '画面を上下に動かす' }[l]);
    if ($('cmp')) $('cmp').querySelector('input').setAttribute('aria-label', { ko: '효과 적용 전후 비교', en: 'Compare effects off and on', ja: 'エフェクトなしとありを比べる' }[l]);
    if ($('q')) { $('q').placeholder = FIND[l]; $('q').setAttribute('aria-label', FIND[l]); draw(); }
  }

  // 처음 말: 주소의 ?lang= > 전에 고른 것 > 브라우저 말 > 영어
  var first = null; try { first = localStorage.getItem('kh-lang'); } catch (e) {}
  first = (/[?&]lang=(ko|en|ja)\b/.exec(location.search) || [])[1] || first;
  if (!FIND[first]) { first = 'en'; (navigator.languages || [navigator.language || '']).some(function (x) { var s = x.slice(0, 2).toLowerCase(); if (FIND[s]) { first = s; return true; } return false; }); }
  all('.pick button').forEach(function (b) { b.addEventListener('click', function () { setLang(b.dataset.l); try { localStorage.setItem('kh-lang', b.dataset.l); } catch (e) {} }); });
  if ($('q')) $('q').addEventListener('input', draw);
  var chips = all('#chips button');
  function pickSys(b) { sys = b.dataset.sys; chips.forEach(function (c) { c.setAttribute('aria-pressed', String(c === b)); }); draw(); }
  chips.forEach(function (b) { b.addEventListener('click', function () { pickSys(b); }); });
  setLang(first); if (chips.length) pickSys(chips[0]);

  // 앱 화면 넘기기
  var view = $('view');
  if (view) {
    var tabs = [].slice.call($('tabs').children);
    var mark = function () { var i = Math.round(view.scrollLeft / view.clientWidth); tabs.forEach(function (t, k) { t.setAttribute('aria-current', String(k === i)); }); };
    tabs.forEach(function (t, k) { t.addEventListener('click', function () { view.scrollTo({ left: k * view.clientWidth, behavior: matchMedia('(prefers-reduced-motion:reduce)').matches ? 'auto' : 'smooth' }); }); });
    view.addEventListener('scroll', mark, { passive: true }); mark();
  }

  // 기능 탭. 화살표 키로도 넘어감
  var tour = $('tour');
  if (tour) {
    var tb = all('.tt button'), tp = all('.tp');
    var pick = function (i) { tb.forEach(function (b, k) { b.setAttribute('aria-selected', String(k === i)); b.tabIndex = k === i ? 0 : -1; tp[k].hidden = k !== i; }); };
    tb.forEach(function (b, i) {
      b.addEventListener('click', function () { pick(i); });
      b.addEventListener('keydown', function (e) { var d = { ArrowRight: 1, ArrowLeft: -1 }[e.key]; if (d) { var n = (i + d + tb.length) % tb.length; pick(n); tb[n].focus(); } });
    });
    pick(0);
  }

  // 설명서: 장마다 나눠 한 장씩 보임. 주소의 #이름 이 가리키는 장을 엶(도움말에서 오는 링크도 그대로 됨)
  var man = document.querySelector('.man');
  if (man && $('t0')) {
    var book = document.createElement('div'), nav = document.createElement('nav'), body = document.createElement('div'), chs = [], cur = null;
    book.className = 'book'; nav.className = 'nav'; var btn = document.createElement('button'); btn.type = 'button'; nav.appendChild(btn);
    var link = function (id, html, cls) { var a = document.createElement('a'); a.href = '#' + id; a.innerHTML = html; if (cls) a.className = cls; return a; };
    all('.man > h2').forEach(function (h) {
      var d = document.createElement('div'), sub = document.createElement('div'), e = h, n; d.className = 'ch';
      while (e && (e === h || e.tagName !== 'H2')) { n = e.nextElementSibling; d.appendChild(e); if (e.tagName === 'SECTION' && e.id && e.querySelector('h3')) sub.appendChild(link(e.id, e.querySelector('h3').innerHTML)); e = n; }
      var a = link(h.id, h.innerHTML, 'c'); nav.appendChild(a); nav.appendChild(sub); body.appendChild(d); chs.push({ el: d, a: a, id: h.id, html: h.innerHTML });
    });
    chs.forEach(function (c, i) {
      var p = document.createElement('div'); p.className = 'pn';
      if (i) { var b = link(chs[i - 1].id, '← ' + chs[i - 1].html, 'b'); p.appendChild(b); }
      if (i < chs.length - 1) p.appendChild(link(chs[i + 1].id, chs[i + 1].html + ' →'));
      c.el.appendChild(p);
    });
    book.appendChild(nav); book.appendChild(body); man.appendChild(book); man.classList.add('on');
    var open = function (move) {
      var id = decodeURIComponent(location.hash.slice(1)), t = id && $(id), k = chs[0]; chs.forEach(function (c) { if (t && c.el.contains(t)) k = c; });
      chs.forEach(function (c) { c.el.hidden = c !== k; c.a.setAttribute('aria-current', String(c === k)); }); cur = k; btn.innerHTML = '<span>' + k.html + '</span>';
      nav.classList.remove('open'); btn.setAttribute('aria-expanded', 'false');
      if (t && t.tagName === 'SECTION') t.scrollIntoView(); else if (move) window.scrollTo(0, 0);
    };
    btn.addEventListener('click', function () { btn.setAttribute('aria-expanded', String(nav.classList.toggle('open'))); });
    nav.addEventListener('click', function (e) { var a = e.target.closest('a'); if (a && a.hash === location.hash) open(true); });
    window.addEventListener('hashchange', function () { open(true); }); open(false);
  }

  // 효과 끔과 켬 견주기: 손가락, 마우스, 키보드 화살표
  var cmp = $('cmp');
  if (cmp) { var r = cmp.querySelector('input'); r.addEventListener('input', function () { cmp.style.setProperty('--x', r.value + '%'); }); }

  // 세로 이동: 앱과 같은 도트 단위. 처음 화면에 들어오면 한 번 위아래로 움직여 보임
  var sh = $('shift');
  if (sh) {
    var q = sh.querySelector('input'), touched = false, put = function (v) { sh.style.setProperty('--v', v); };
    q.addEventListener('input', function () { touched = true; put(q.value); });
    if (window.IntersectionObserver && !matchMedia('(prefers-reduced-motion:reduce)').matches) {
      var io = new IntersectionObserver(function (e) {
        if (!e[0].isIntersecting) return; io.disconnect(); var t0 = null;
        requestAnimationFrame(function step(t) {
          if (touched) return; if (t0 === null) t0 = t; var k = Math.min(1, (t - t0) / 3200), v = Math.round(-40 * Math.sin(k * 2 * Math.PI));
          put(v); q.value = v; if (k < 1) requestAnimationFrame(step);
        });
      }, { threshold: 0.6 }); io.observe(sh);
    }
  }

  // 최신 판의 파일로 바로 잇기. 안 되면 버튼은 처음 주소(최신 릴리즈 쪽) 그대로
  if ($('win') && window.fetch) {
    var home = 'https://github.com/ataho99/kyuhachi-x/releases/download/';
    fetch('https://api.github.com/repos/ataho99/kyuhachi-x/releases/latest', { headers: { Accept: 'application/vnd.github+json' } })
      .then(function (r) { if (!r.ok) throw 0; return r.json(); })
      .then(function (d) {
        [['win', /windows.*\.zip$/i], ['apk', /\.apk$/i]].forEach(function (p) {
          var f = (d.assets || []).filter(function (x) { return p[1].test(x.name) && String(x.browser_download_url).indexOf(home) === 0; })[0]; if (!f) return;
          var a = $(p[0]); a.href = f.browser_download_url; a.title = f.name;
          a.querySelector('small').textContent = d.tag_name + ' · ' + f.name.split('.').pop() + ' · ' + (f.size / 1048576).toFixed(1) + 'MB';
        });
      }).catch(function () {});
  }
})();

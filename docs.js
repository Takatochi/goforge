/* goforge v1.0.0 Docs Runtime — 23-Page Navigation, Ctrl+K Full-Text Search, Right Scrollspy TOC, Tabs, Download & C++ Highlighting */
(function () {
  const PAGES = [
    { group: 'Prologue & Getting Started', file: 'index.html', title: 'Home & Live Playground', tag: 'v1.0.0' },
    { group: 'Prologue & Getting Started', file: 'getting-started.html', title: 'Getting Started & Install', tag: 'guide' },
    { group: 'Prologue & Getting Started', file: 'architecture.html', title: 'Architecture & Lifecycle', tag: 'SOLID' },

    { group: 'Core & Runtime', file: 'config.html', title: '00. Forge Config & HTTP Kit', tag: 'config' },
    { group: 'Core & Runtime', file: 'di.html', title: '01. Forge Wire (DI Graph)', tag: 'di.hpp' },
    { group: 'Core & Runtime', file: 'lifecycle.html', title: '02. App, Lifecycle & Pool', tag: 'app.hpp' },
    { group: 'Core & Runtime', file: 'platform-kit.html', title: '02b. Crypto, Bus, Cache & Sched', tag: 'kit' },

    { group: 'HTTP & Web Layer', file: 'http.html', title: '03. HTTP/1.1 Server & Parser', tag: 'http/' },
    { group: 'HTTP & Web Layer', file: 'router.html', title: '04. Forge Router & Middleware', tag: 'web/' },
    { group: 'HTTP & Web Layer', file: 'webapp-json.html', title: '05. WebApp, Extractors & JSON', tag: 'json' },
    { group: 'HTTP & Web Layer', file: 'realtime-client.html', title: '05b. Forms, SSE, Client & Push', tag: 'sse' },

    { group: 'Query & Database ORM', file: 'query.html', title: '06. Forge Query AST', tag: 'query' },
    { group: 'Query & Database ORM', file: 'orm.html', title: '07. Forge Data ORM & SQLite 3', tag: 'data/' },

    { group: 'Server-Rendered & Reactive UI', file: 'blade.html', title: '08. Forge Templates Engine', tag: 'tpl' },
    { group: 'Server-Rendered & Reactive UI', file: 'livewire.html', title: '09. Forge Pulse Reactive UI', tag: 'pulse' },

    { group: 'Security, Testing & Ops', file: 'security.html', title: '10. Security, Auth & Hardening', tag: 'sec' },
    { group: 'Security, Testing & Ops', file: 'testing.html', title: '11. Testing & Mocking Guide', tag: 'test' },
    { group: 'Security, Testing & Ops', file: 'observability.html', title: '12. Logging, Metrics & Healthz', tag: 'obs/' },
    { group: 'Security, Testing & Ops', file: 'deployment.html', title: '13. Deployment & Containers', tag: 'prod' },
    { group: 'Security, Testing & Ops', file: 'benchmarks.html', title: '14. Internals & Benchmarks', tag: 'perf' },

    { group: 'Cookbook & Boilerplates', file: 'openapi-cli.html', title: '15. OpenAPI 3.1, SoftDel & CLI', tag: 'v1.0' },
    { group: 'Cookbook & Boilerplates', file: 'cookbook.html', title: '16. Production Cookbook', tag: 'recipes' },
    { group: 'Cookbook & Boilerplates', file: 'templates.html', title: '17. Starter Templates', tag: '4 kits' }
  ];

  const currentFile = (window.location.pathname.split('/').pop() || 'index.html');
  let searchIndexPromise = null;
  let searchSelectedIdx = 0;

  function loadSearchIndex() {
    if (window.GOFORGE_SEARCH_INDEX) return Promise.resolve(window.GOFORGE_SEARCH_INDEX);
    if (searchIndexPromise) return searchIndexPromise;
    searchIndexPromise = new Promise(resolve => {
      const s = document.createElement('script');
      s.src = './search-index.js';
      s.onload = () => resolve(window.GOFORGE_SEARCH_INDEX || []);
      s.onerror = () => resolve([]);
      document.head.appendChild(s);
    });
    return searchIndexPromise;
  }

  function buildMobileBar() {
    if (document.querySelector('.mobile-bar')) return;
    const bar = document.createElement('div');
    bar.className = 'mobile-bar';
    bar.innerHTML = `
      <button type="button" class="mobile-btn" id="gf-mobile-menu">&#9776; Menu</button>
      <a href="./index.html" style="font-weight:800;color:var(--accent);text-decoration:none;">goforge v1.0.0</a>
      <button type="button" class="mobile-btn" id="gf-mobile-search">&#128269; Search</button>
    `;
    document.body.prepend(bar);
    document.getElementById('gf-mobile-menu').addEventListener('click', () => {
      const sb = document.getElementById('gf-sidebar');
      if (sb) sb.classList.toggle('mobile-open');
    });
    document.getElementById('gf-mobile-search').addEventListener('click', openSearchModal);
  }

  function buildSidebar() {
    const aside = document.getElementById('gf-sidebar');
    if (!aside) return;

    let html = `
      <a class="brand" href="./index.html">
        <img src="./logo.png" onerror="this.src='./logo.svg'" alt="goforge logo" />
        <span>goforge</span>
      </a>
      <div class="brand-sub">
        <span>C++20/23 on <code>gorun</code></span>
        <span class="ver-pill">v1.0.0</span>
      </div>
      <button type="button" id="gf-open-search" class="search-trigger">
        <span>&#128269; Search all docs...</span>
        <span class="search-kbd">Ctrl K</span>
      </button>
    `;

    const groups = [];
    PAGES.forEach(p => { if (!groups.includes(p.group)) groups.push(p.group); });

    groups.forEach(g => {
      html += `<div class="nav-section">${g}</div><ul class="nav-list">`;
      PAGES.filter(p => p.group === g).forEach(p => {
        const active = (p.file === currentFile) ? ' class="active"' : '';
        html += `<li><a href="./${p.file}"${active}><span>${p.title}</span><span class="nav-tag">${p.tag}</span></a></li>`;
      });
      html += `</ul>`;
    });

    aside.innerHTML = html;
    const btn = document.getElementById('gf-open-search');
    if (btn) btn.addEventListener('click', openSearchModal);
  }

  function buildRightToc() {
    const main = document.querySelector('main.content');
    if (!main || document.querySelector('aside.right-toc')) return;

    const headings = Array.from(main.querySelectorAll('section[id] > h2, h2[id], h3[id]'));
    if (headings.length < 2) return;

    const aside = document.createElement('aside');
    aside.className = 'right-toc';
    let html = `<div class="rtoc-title">On This Page</div><ul class="rtoc-list">`;
    const items = [];
    headings.forEach(h => {
      const id = h.id || (h.parentElement && h.parentElement.id);
      if (!id) return;
      const isSub = h.tagName === 'H3';
      const label = h.textContent.trim();
      html += `<li class="${isSub ? 'sub' : ''}"><a href="#${id}" data-rtoc="${id}">${label}</a></li>`;
      items.push({ id, el: h });
    });
    html += `</ul>`;
    aside.innerHTML = html;
    document.body.appendChild(aside);

    function updateSpy() {
      let current = items[0] ? items[0].id : '';
      const scrollY = window.scrollY + 120;
      for (const it of items) {
        if (it.el.getBoundingClientRect().top + window.scrollY <= scrollY) {
          current = it.id;
        }
      }
      aside.querySelectorAll('a[data-rtoc]').forEach(a => {
        a.classList.toggle('active', a.getAttribute('data-rtoc') === current);
      });
    }
    window.addEventListener('scroll', updateSpy, { passive: true });
    updateSpy();
  }

  function buildSearchModal() {
    if (document.getElementById('gf-search-backdrop')) return;
    const el = document.createElement('div');
    el.id = 'gf-search-backdrop';
    el.className = 'gf-search-backdrop';
    el.innerHTML = `
      <div class="gf-search-modal" role="dialog" aria-label="Search goforge documentation">
        <div class="gf-search-head">
          <span style="color:var(--accent);font-size:1.05rem;">&#128269;</span>
          <input id="gf-search-input" class="gf-search-input" type="search" placeholder="Search classes, Blade directives, SQL, timeouts, templates..." autocomplete="off" />
          <span class="search-kbd">ESC</span>
        </div>
        <div id="gf-search-results" class="gf-search-results"></div>
        <div class="gf-search-foot">
          <span>&uarr;&darr; navigate &bull; Enter open &bull; Esc close</span>
          <span id="gf-search-count">19 pages indexed</span>
        </div>
      </div>
    `;
    document.body.appendChild(el);

    el.addEventListener('click', e => { if (e.target === el) closeSearchModal(); });
    const input = document.getElementById('gf-search-input');
    input.addEventListener('input', () => renderSearchResults(input.value));
    input.addEventListener('keydown', e => {
      const links = Array.from(document.querySelectorAll('#gf-search-results .gf-search-item'));
      if (e.key === 'ArrowDown') {
        e.preventDefault();
        searchSelectedIdx = Math.min(links.length - 1, searchSelectedIdx + 1);
        highlightSelectedSearch(links);
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        searchSelectedIdx = Math.max(0, searchSelectedIdx - 1);
        highlightSelectedSearch(links);
      } else if (e.key === 'Enter' && links[searchSelectedIdx]) {
        e.preventDefault();
        window.location.href = links[searchSelectedIdx].getAttribute('href');
        closeSearchModal();
      } else if (e.key === 'Escape') {
        closeSearchModal();
      }
    });
  }

  function highlightSelectedSearch(links) {
    links.forEach((a, i) => {
      a.classList.toggle('selected', i === searchSelectedIdx);
      if (i === searchSelectedIdx) a.scrollIntoView({ block: 'nearest' });
    });
  }

  async function openSearchModal() {
    buildSearchModal();
    const bd = document.getElementById('gf-search-backdrop');
    bd.classList.add('open');
    const input = document.getElementById('gf-search-input');
    input.value = '';
    input.focus();
    await loadSearchIndex();
    renderSearchResults('');
  }

  function closeSearchModal() {
    const bd = document.getElementById('gf-search-backdrop');
    if (bd) bd.classList.remove('open');
  }

  async function renderSearchResults(rawQuery) {
    const box = document.getElementById('gf-search-results');
    const countEl = document.getElementById('gf-search-count');
    const idx = await loadSearchIndex();
    const q = rawQuery.trim().toLowerCase();
    const tokens = q ? q.split(/\s+/).filter(Boolean) : [];

    let hits = [];
    if (!tokens.length) {
      hits = PAGES.slice(0, 10).map(p => ({
        title: p.title,
        page: p.group,
        url: './' + p.file,
        snippet: 'Jump directly to ' + p.title + ' (' + p.tag + ')',
        score: 1
      }));
    } else {
      for (const entry of idx) {
        const hay = (entry.t + ' ' + entry.p + ' ' + entry.s + ' ' + (entry.k || '')).toLowerCase();
        let ok = true;
        let score = 0;
        for (const tok of tokens) {
          if (!hay.includes(tok)) { ok = false; break; }
          if (entry.t.toLowerCase().includes(tok)) score += 10;
          if ((entry.k || '').toLowerCase().includes(tok)) score += 6;
          if (entry.p.toLowerCase().includes(tok)) score += 4;
          score += 1;
        }
        if (ok) hits.push({ title: entry.t, page: entry.p, url: entry.u, snippet: entry.s, score });
      }
      hits.sort((a, b) => b.score - a.score);
      hits = hits.slice(0, 24);
    }

    searchSelectedIdx = 0;
    if (countEl) countEl.textContent = tokens.length ? `${hits.length} matches` : `${idx.length} sections indexed`;

    if (!hits.length) {
      box.innerHTML = `<div class="gf-search-empty">No results for "<strong>${rawQuery.replace(/</g, '&lt;')}</strong>". Try <code>BladeEngine</code>, <code>DbSet</code>, <code>rate_limit</code>, <code>gf-poll</code>, or <code>Docker</code>.</div>`;
      return;
    }

    box.innerHTML = hits.map((h, i) => `
      <a class="gf-search-item${i === 0 ? ' selected' : ''}" href="${h.url}">
        <div class="gf-search-item-top">
          <span class="gf-search-item-title">${h.title}</span>
          <span class="gf-search-item-page">${h.page}</span>
        </div>
        <div class="gf-search-item-snippet">${h.snippet}</div>
      </a>
    `).join('');
  }

  function buildPrevNext() {
    const host = document.getElementById('gf-page-nav');
    if (!host) return;
    const idx = PAGES.findIndex(p => p.file === currentFile);
    if (idx < 0) return;
    const prev = idx > 0 ? PAGES[idx - 1] : null;
    const next = idx + 1 < PAGES.length ? PAGES[idx + 1] : null;
    host.innerHTML = `
      ${prev ? `<a href="./${prev.file}"><div class="pn-dir">&larr; Previous</div><div class="pn-title">${prev.title}</div></a>` : '<div></div>'}
      ${next ? `<a class="pn-next" href="./${next.file}"><div class="pn-dir">Next &rarr;</div><div class="pn-title">${next.title}</div></a>` : '<div></div>'}
    `;
  }

  function addCopyButtons() {
    document.querySelectorAll('pre').forEach(pre => {
      if (pre.parentElement && pre.parentElement.classList.contains('code-wrap')) return;
      const wrap = document.createElement('div');
      wrap.className = 'code-wrap';
      pre.parentNode.insertBefore(wrap, pre);
      wrap.appendChild(pre);

      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'copy-btn';
      btn.textContent = 'Copy';
      btn.addEventListener('click', () => {
        navigator.clipboard.writeText(pre.innerText).then(() => {
          btn.textContent = 'Copied!';
          setTimeout(() => { btn.textContent = 'Copy'; }, 1200);
        });
      });
      wrap.appendChild(btn);
    });
  }

  function initTabs() {
    document.querySelectorAll('[data-tab-group]').forEach(group => {
      const btns = Array.from(group.querySelectorAll('.tab-btn[data-tab]'));
      const panels = Array.from(group.querySelectorAll('[data-tab-panel]'));
      btns.forEach(btn => {
        btn.addEventListener('click', () => {
          const target = btn.getAttribute('data-tab');
          btns.forEach(b => b.classList.toggle('active', b === btn));
          panels.forEach(p => { p.style.display = p.getAttribute('data-tab-panel') === target ? '' : 'none'; });
        });
      });
    });
  }

  window.gfDownloadText = function (filename, elementId) {
    const el = document.getElementById(elementId);
    if (!el) return;
    const blob = new Blob([el.innerText], { type: 'text/plain;charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filename;
    document.body.appendChild(a);
    a.click();
    a.remove();
    URL.revokeObjectURL(url);
  };

  function highlightCpp() {
    const KW = new Set([
      'alignas','alignof','auto','bool','break','case','catch','char','class','concept','const','consteval',
      'constexpr','constinit','continue','default','delete','do','double','else','enum','explicit','false',
      'float','for','friend','if','inline','int','long','mutable','namespace','new','noexcept','nullptr',
      'operator','override','private','protected','public','requires','return','short','signed','sizeof',
      'static','static_assert','struct','switch','template','this','throw','true','try','typedef','typename',
      'unsigned','using','virtual','void','volatile','while','final'
    ]);
    const TYPES = new Set([
      'std','string','string_view','vector','optional','shared_ptr','unique_ptr','unordered_map','map',
      'size_t','int64_t','uint64_t','uint32_t','uint16_t','uint8_t','atomic','chrono','milliseconds','seconds',
      'goforge','gorun','ServiceCollection','ServiceProvider','ServiceScope','Lifetime','AppBuilder','App',
      'AppConfig','Lifecycle','LifecycleHook','BlockingPool','HttpServer','HttpServerConfig','HttpRequest',
      'HttpResponse','HeaderMap','Router','RouteGroup','HttpContext','WebApp','WebAppConfig','ControllerGroup',
      'WebGroup','Body','Path','Query','Header','Result','Page','ApiResponse','Json','H','DbContext','DbSet',
      'IDbDriver','SqliteDriver','SqlCompiler','SqlDialect','Migration','RecordingDbDriver','BladeEngine',
      'BladeComponent','BladeError','LiveEngine','LiveConfig','Component','MountContext','ActionEvent',
      'HtmlBuilder','TagBuilder','StructuredLogger','LogLevel','MetricsRegistry','HealthRegistry','HealthCheckResult'
    ]);

    function esc(s) { return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }

    document.querySelectorAll('pre code.lang-cpp').forEach(el => {
      const src = el.textContent;
      let out = '';
      let i = 0;
      while (i < src.length) {
        if (src[i] === '/' && src[i + 1] === '/') {
          let j = src.indexOf('\n', i); if (j < 0) j = src.length;
          out += `<span class="tok-cmt">${esc(src.slice(i, j))}</span>`; i = j;
        } else if (src[i] === '/' && src[i + 1] === '*') {
          let j = src.indexOf('*/', i + 2); j = j < 0 ? src.length : j + 2;
          out += `<span class="tok-cmt">${esc(src.slice(i, j))}</span>`; i = j;
        } else if (src[i] === '"' || src[i] === '\'') {
          const q = src[i]; let j = i + 1;
          while (j < src.length && src[j] !== q) { if (src[j] === '\\') j += 2; else j++; }
          if (j < src.length) j++;
          out += `<span class="tok-str">${esc(src.slice(i, j))}</span>`; i = j;
        } else if (src[i] === '#' && (i === 0 || src[i - 1] === '\n')) {
          let j = src.indexOf('\n', i); if (j < 0) j = src.length;
          out += `<span class="tok-mac">${esc(src.slice(i, j))}</span>`; i = j;
        } else if (/[0-9]/.test(src[i]) && (i === 0 || !/[A-Za-z0-9_]/.test(src[i - 1]))) {
          let j = i; while (j < src.length && /[0-9A-Za-z_.]/.test(src[j])) j++;
          out += `<span class="tok-num">${esc(src.slice(i, j))}</span>`; i = j;
        } else if (/[A-Za-z_]/.test(src[i])) {
          let j = i; while (j < src.length && /[A-Za-z0-9_]/.test(src[j])) j++;
          const w = src.slice(i, j);
          if (KW.has(w)) out += `<span class="tok-kw">${w}</span>`;
          else if (w.startsWith('GOFORGE_') || w.startsWith('GF_') || w.startsWith('GORUN_')) out += `<span class="tok-mac">${w}</span>`;
          else if (TYPES.has(w)) out += `<span class="tok-ty">${w}</span>`;
          else if (src[j] === '(') out += `<span class="tok-fn">${w}</span>`;
          else out += esc(w);
          i = j;
        } else {
          out += esc(src[i++]);
        }
      }
      el.innerHTML = out;
    });
  }

  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') {
      e.preventDefault();
      openSearchModal();
    } else if (e.key === '/' && !['INPUT', 'TEXTAREA', 'SELECT'].includes((document.activeElement || {}).tagName)) {
      e.preventDefault();
      openSearchModal();
    }
  });

  document.addEventListener('DOMContentLoaded', () => {
    buildMobileBar();
    buildSidebar();
    buildRightToc();
    buildPrevNext();
    highlightCpp();
    addCopyButtons();
    initTabs();
  });
})();

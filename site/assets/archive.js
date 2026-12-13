(() => {
  const article = document.querySelector('.cppref-article');
  if (window !== window.top) document.querySelector('.archive-bar').hidden = true;
  const headings = article.querySelectorAll('h2 .mw-headline[id], h3 .mw-headline[id]');
  if (headings.length) {
    const nav = document.createElement('nav');
    nav.className = 'archive-nav';
    nav.setAttribute('aria-label', 'Article contents');
    const summary = document.createElement('b');
    summary.textContent = 'On this page';
    nav.append(summary);
    const anchors = new Map();
    for (const heading of headings) {
      const a = document.createElement('a');
      a.target = '_self';
      a.href = '#' + encodeURIComponent(heading.id);
      a.textContent = heading.textContent.trim();
      anchors.set(heading, a);
      nav.append(a);
    }
    article.before(nav);
    let current;
    function track() {
      let active;
      for (const [heading,a] of anchors) {
        if (heading.getBoundingClientRect().top > 100) break;
        active = a;
      }
      if (active === current) return;
      current?.removeAttribute('aria-current');
      current = active;
      current?.setAttribute('aria-current','location');
    }
    addEventListener('scroll', track, {passive:true});
    track();
  }
  for (const pre of article.querySelectorAll('.source-cpp pre, pre.source-cpp')) {
    const copy = document.createElement('button');
    copy.className = 'archive-copy';
    copy.textContent = 'Copy example';
    copy.onclick = async () => {
      try {
        await navigator.clipboard.writeText(pre.textContent);
        copy.textContent = 'Copied';
      } catch {
        window.getSelection().selectAllChildren(pre);
        copy.textContent = 'Selected';
      }
      setTimeout(() => { copy.textContent = 'Copy example'; }, 1600);
    };
    pre.before(copy);
  }
})();

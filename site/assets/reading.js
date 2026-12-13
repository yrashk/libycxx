// The smallest header has room for the theme controls inside Contents.
(() => {
  const bar = document.querySelector('.mobile-bar');
  const themes = document.createElement('li');
  themes.append(bar.querySelector('.theme-pick').cloneNode(true));
  bar.querySelector('.toc').append(themes);
  bar.querySelector('details').addEventListener('click', event => {
    if (event.target.closest('a')) bar.querySelector('details').open = false;
  });

})();

// Offer a section index on long articles, using the existing heading anchors.
(() => {
  const article = document.querySelector('main > .prose');
  if (!article) return;
  const headings = article.querySelectorAll('h2[id]');
  if (headings.length < 3) return;
  const index = document.createElement('details');
  index.className = 'chapter-list';
  const summary = document.createElement('summary');
  summary.textContent = 'On this page';
  index.append(summary);
  for (const heading of headings) {
    const link = document.createElement('a');
    link.href = '#' + encodeURIComponent(heading.id);
    link.textContent = heading.textContent;
    index.append(link);
  }
  article.before(index);
})();

// Leave the code itself untouched for selection and copying.
for (const code of document.querySelectorAll('.prose pre > code, main figure.code pre > code')) {
  const wrapper = document.createElement('div');
  wrapper.className = 'listing';
  const pre = code.parentNode;
  pre.before(wrapper);
  const button = document.createElement('button');
  button.textContent = 'Copy';
  button.setAttribute('aria-live', 'polite');
  button.onclick = async () => {
    try {
      await navigator.clipboard.writeText(code.textContent);
      button.textContent = 'Copied';
    } catch {
      window.getSelection().selectAllChildren(code);
      button.textContent = 'Selected';
    }
    setTimeout(() => { button.textContent = 'Copy'; }, 1800);
  };
  wrapper.append(pre, button);
}

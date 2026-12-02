// The colour theme (site.css): "system" follows the system's setting, "light" and "dark" override it.
// This file is identical in yrashk/ycxx and yrashk/libycxx (site/assets/theme.js); change it in one
// and copy it to the other. Each page's <head> applies a saved pick before the first paint
// (<html data-theme>). This script wires the pickers ([data-theme-pick] buttons) and tells scripts
// that draw with the theme's colours to draw again ("themechange" on window).
(() => {
  const KEY = 'theme';
  const root = document.documentElement;
  const picked = () => {
    try { const t = localStorage.getItem(KEY); return t === 'light' || t === 'dark' ? t : 'system'; } catch { return 'system'; }
  };
  const show = (t) => {
    for (const b of document.querySelectorAll('[data-theme-pick]')) b.setAttribute('aria-pressed', String(b.dataset.themePick === t));
  };
  const pick = (t) => {
    if (t === 'system') delete root.dataset.theme; else root.dataset.theme = t;
    try { if (t === 'system') localStorage.removeItem(KEY); else localStorage.setItem(KEY, t); } catch { /* not kept */ }
    show(t);
    dispatchEvent(new Event('themechange'));
  };
  document.addEventListener('click', (e) => {
    const b = e.target.closest('[data-theme-pick]');
    if (b) pick(b.dataset.themePick);
  });
  // Following the system: its change is a theme change too.
  matchMedia('(prefers-color-scheme: dark)').addEventListener?.('change', () => {
    if (picked() === 'system') dispatchEvent(new Event('themechange'));
  });
  const ready = () => show(picked());
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', ready); else ready();
})();

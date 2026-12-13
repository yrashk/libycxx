// Local navigation and filtering. Leave the report's generated verdicts and totals intact.
(() => {
  const main = document.querySelector('main');
  const title = main.querySelector('h1');
  if (!title) return;
  const tools = document.createElement('nav');
  tools.className = 'report-tools';
  tools.setAttribute('aria-label', 'Report navigation');
  const sections = Array.from(main.querySelectorAll('h2'));
  if (sections.length) {
    const jump = document.createElement('select');
    jump.setAttribute('aria-label','Jump to section');
    jump.add(new Option('Jump to section', ''));
    sections.forEach((heading, i) => {
      heading.id ||= 'report-section-' + i;
      jump.add(new Option(heading.textContent.trim(),heading.id));
    });
    jump.onchange = () => {
      if (jump.value) location.hash = encodeURIComponent(jump.value);
      jump.value = '';
    };
    tools.append(jump);
  }
  const method = document.createElement('a');
  method.href = 'https://github.com/yrashk/libycxx/blob/HEAD/docs/similarity/METHOD.md';
  method.textContent = 'Read methodology →';
  tools.append(method);
  title.after(tools);

  function filter(items, label, text, before) {
    if (items.length < 2) return;
    const bar = document.createElement('div');
    bar.className = 'report-filter';
    const input = document.createElement('input');
    input.type = 'search';
    input.placeholder = label;
    input.setAttribute('aria-label',label);
    const count = document.createElement('output');
    bar.append(input,count);
    before.before(bar);
    const terms = items.map(item => text(item).toLowerCase());
    function update() {
      const query = input.value.toLowerCase().trim();
      let visible = 0;
      items.forEach((item,i) => {
        item.hidden = !terms[i].includes(query);
        if (!item.hidden) visible++;
      });
      count.textContent = visible + ' / ' + items.length;
    }
    input.oninput = update;
    update();
  }
  const findings = Array.from(main.querySelectorAll('.finding'));
  filter(findings, 'Filter finding titles or severity', item => item.querySelector('h3').textContent, findings[0]);
  for (const table of main.querySelectorAll('table.data')) {
    if (table.querySelector('[rowspan]') || table.closest('.finding')) continue;
    const rows = Array.from(table.rows).filter(row => row.querySelector('td') && !row.closest('thead,tfoot'));
    if (rows.length >= 8) filter(rows, 'Filter table rows', row => row.innerText, table.closest('.table-wrap') || table);
  }
})();

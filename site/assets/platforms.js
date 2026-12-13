// Keep the recorded results and footnotes in one place. Filter the existing
// matrix in place, with the original disclosure as the no-script fallback.
(() => {
  const controls = document.querySelector('.platforms');
  const details = controls.nextElementSibling;
  const tables = [...details.querySelectorAll('table.matrix')];
  const hosted = tables[0];
  const linuxNote = details.querySelector("p.note");
  const buttons = [...controls.children];
  const notes = details.querySelector('.footnotes');
  const sources = document.createElement('details');
  sources.className = 'more';
  const title = document.createElement('summary');
  title.textContent = 'Test dates and notes';
  sources.append(title, notes);
  details.after(sources);
  const show = index => {
    const all = index === 4;
    buttons.forEach((button, i) => button.setAttribute('aria-pressed', String(i === index)));
    tables.forEach((table, i) => {
      table.parentNode.hidden = !all && (i ? index !== i + 1 : index > 1);
    });
    hosted.querySelectorAll('.grp').forEach((cell, i) => { cell.hidden = !all && i !== index; });
    for (const row of [hosted.tHead.rows[1], ...hosted.tBodies[0].rows]) {
      [...row.cells].slice(-4).forEach((cell, i) => { cell.hidden = !all && Math.floor(i / 2) !== index; });
    }
    linuxNote.hidden = !all && index !== 0;
    hosted.classList.toggle('single', !all);
  };
  buttons.forEach((button, i) => button.addEventListener('click', () => show(i)));
  show(0);
  controls.hidden = false;
  details.querySelector('summary').remove();
  details.replaceWith(...details.childNodes);
})();

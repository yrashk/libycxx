// Keep the first example readable even when scripts are disabled.
(() => {
  const controls = document.querySelector('.switches');
  const panels = document.querySelectorAll('.bench .sample');
  const buttons = [...controls.children];
  buttons.forEach((button, index) => {
    button.setAttribute('aria-controls', panels[index].id = 'example-' + index);
    button.setAttribute('aria-pressed', String(!panels[index].hidden));
    button.addEventListener('click', () => {
      panels.forEach((panel, i) => {
        panel.hidden = index !== i;
        buttons[i].setAttribute('aria-pressed', String(index === i));
      });
    });
  });
  controls.hidden = false;
})();

(() => {
  if (!navigator.clipboard) return;
  for (const sample of document.querySelectorAll('[data-copy]')) {
    const button = document.createElement('button');
    button.className = 'copy';
    button.textContent = 'Copy example';
    button.setAttribute('aria-live', 'polite');
    button.onclick = async () => {
      const code = sample.querySelector('code');
      try {
        await navigator.clipboard.writeText(code.textContent);
        button.textContent = 'Copied';
      } catch {
        window.getSelection().selectAllChildren(code);
        button.textContent = 'Selected for copying';
      }
      setTimeout(() => { button.textContent = 'Copy example'; }, 2000);
    };
    sample.querySelector('div').append(button);
  }
})();

// The compiler examples follow docs/guide/cross-compilation.md.
// The library commands come from the generated quick-start snippets.
(() => {
  const panel = document.querySelector('.builder');
  const form = panel.querySelector('form');
  const variant = form.elements.variant;
  const command = form.querySelector('code');
  const hint = form.querySelector('.hint');
  const button = form.querySelector('button');
  const targets = [
    [
      ['x86-64 · static', 'x86_64-linux-ycxx hello.cpp -o hello-x86_64'],
      ['AArch64 · static', 'aarch64-linux-ycxx hello.cpp -o hello-arm64'],
      ['x86-64 · glibc 2.28', 'x86_64-linux-gnu.2.28 app.cpp -o app-x86_64'],
      ['AArch64 · glibc 2.31', 'aarch64-linux-gnu.2.31 app.cpp -o app-arm64']
    ],
    [
      ['Apple silicon · object file', 'arm64-apple-macos14 -c app.cpp -o app-darwin.o'],
      ['Apple silicon · SDK bundle', 'arm64-apple-macos14 --sdk=./macos14-sdk app.cpp -o app']
    ],
    [
      ['Wasm32 · WASI Preview 1', 'wasm32-wasip1 hello.cpp -o hello.wasm'],
      ['Wasm64 · WASI Preview 1', 'wasm64-wasip1 hello.cpp -o hello64.wasm']
    ]
  ];
  function update(event) {
    const index = Number(form.elements.platform.value);
    button.textContent = 'Copy';
    if (variant) {
      const options = targets[index];
      if (event?.target !== variant) {
        variant.replaceChildren(...options.map(([label], i) => new Option(label, i)));
      }
      command.textContent = 'ycxx cxx --target=' + options[variant.value][1];
      hint.textContent = [
        variant.value < 2 ? 'Links a static Linux executable without glibc or musl.' : 'Targets the selected minimum glibc version.',
        variant.value === '0' ? 'Compiles a Mach-O object for macOS 14 without linking.' : 'Requires a prepared SDK bundle in ./macos14-sdk.',
        'Builds a WASI command without a separate C sysroot.'
      ][index];
    } else {
      const [base, gcc] = document.querySelectorAll('#start code.lang-sh');
      command.textContent = index ? base.textContent.replace('cmake -B build -G Ninja', gcc.textContent) : base.textContent;
      hint.textContent = index ? 'Install GCC 16.2 first to avoid building it from source. Use a fresh directory.' :
        'Start in an empty directory. The first build may download about 2 GB for Clang.';
    }
  }
  form.addEventListener('change', update);
  button.onclick = async () => {
    try {
      await navigator.clipboard.writeText(command.textContent);
      button.textContent = 'Copied';
    } catch {
      window.getSelection().selectAllChildren(command);
      button.textContent = 'Selected';
    }
  };
  update();
  panel.hidden = false;
})();

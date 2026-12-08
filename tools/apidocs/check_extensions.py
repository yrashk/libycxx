#!/usr/bin/env python3
"""Check that generated extension API pages are documented, discoverable and locally linked.

Run after tools/gen-apidocs (the Pages workflow does): python tools/apidocs/check_extensions.py
An optional argument names the generated api directory instead of site/api.
"""
from html.parser import HTMLParser
import json
from pathlib import Path
import sys


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = []

    def handle_starttag(self, tag, attrs):
        if tag == 'a':
            self.links.extend(v for k, v in attrs if k == 'href')


def check(api):
    search = json.loads((api / 'search.json').read_text())
    nav = json.loads((api / 'nav.json').read_text())
    extensions = {
        'ycxx/cstring.hpp': ('ycxx.extensions.cstring', ('ycxx::memset_up_to',)),
        'ycxx/functional.hpp': ('ycxx.extensions.functional',
                                ('ycxx::inplace_function', 'ycxx::uses_inline_storage', 'ycxx::uses_inline_storage_v')),
    }
    entries = {entry[0]: entry for entry in search}
    headers = []
    for include, (module, names) in extensions.items():
        indexed = {entry[0] for entry in nav['headers'][include]}
        import_html = f'<code>import {module};</code>'
        for name in names:
            assert name in entries and name in indexed, f'{name}: missing from search/header navigation'
            page = (api / entries[name][2]).read_text()
            assert 'libycxx extension' in page, f'{name}: missing extension status'
            assert include in page, f'{name}: missing include header'
            assert import_html in page, f'{name}: missing named import'
        header = api / f'headers/{include}.html'
        header_page = header.read_text()
        assert 'or <code>import std;</code>' not in header_page, 'extension incorrectly advertised in std module'
        assert import_html in header_page, f'{include}: missing named import'
        headers.append(header)
    bounded_fill = (api / entries['ycxx::memset_up_to'][2]).read_text()
    for text in ('Description', 'Template parameters', '<h2>Parameters</h2>', 'Return value',
                 'writable range', 'original destination pointer', 'AVX-512BW', 'zero count',
                 'unaligned', 'clear_header', 'docs/MEMSET_UP_TO.md'):
        assert text in bounded_fill, f'memset_up_to: missing documentation: {text}'
    assert 'docs/MEMSET_UP_TO.md' in (api / 'headers/ycxx/cstring.hpp.html').read_text(), \
        '<ycxx/cstring.hpp>: missing link to the bounded-fill guide'
    wrapper = (api / entries['ycxx::inplace_function'][2]).read_text()
    for text in ('Description', 'Template parameters', 'Specializations', 'never allocates target storage',
                 'independent target', '#include'):
        assert text in wrapper, f'inplace_function: missing documentation: {text}'
    trait = (api / entries['ycxx::uses_inline_storage'][2]).read_text()
    assert 'storage properties only' in trait, 'trait: missing limits of the storage guarantee'
    for member in ('operator()', 'swap', 'capacity', 'alignment'):
        assert any(q.startswith('ycxx::inplace_function<') and q.endswith('::' + member) for q in entries), \
            f'inplace_function::{member}: missing from search'
    assert not any('__' in q for q in entries if q.startswith('ycxx::')), 'private names leaked into search'

    paths = list((api / 'ycxx').rglob('*.html')) + [api / 'ycxx.html', *headers]
    count = 0
    for path in paths:
        page = path.read_text()
        assert '[object Object]' not in page, f'{path}: unresolved documentation object'
        parser = Links()
        parser.feed(page)
        for href in parser.links:
            if href.startswith(('#', 'http:', 'https:', 'mailto:')):
                continue
            target = (path.parent / href.split('#')[0]).resolve()
            assert target.exists(), f'{path}: broken local link: {href}'
            count += 1
    count_apis = sum(len(names) for _, names in extensions.values())
    print(f'extension API docs: {count_apis} APIs, documented/searchable members, {len(paths)} pages, {count} local links checked')


if __name__ == '__main__':
    check(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'site/api')

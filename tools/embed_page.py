#!/usr/bin/env python3
from pathlib import Path
root = Path(__file__).resolve().parents[1]
html = (root / 'web/index.html').read_text()
assert ')GARDEN"' not in html
(root / 'src/page.h').write_text('#pragma once\nstatic const char PAGE[] PROGMEM = R"GARDEN(' + html + ')GARDEN";\n')
print('Embedded web/index.html in src/page.h')

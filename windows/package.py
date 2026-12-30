"""Prepare unpacked Windows extensions alongside the two firmware files."""
import json
import shutil
import sys
from pathlib import Path

src = Path(__file__).resolve().parent
dest = Path(sys.argv[1])
dest.mkdir(exist_ok=True, parents=True)
shutil.copy(src / 'README.md', dest)
for browser in ('Chrome', 'Firefox'):
    target = dest / browser
    target.mkdir(exist_ok=True)
    for filename in ('background.js', 'reader.js'):
        shutil.copy(src / 'browse' / filename, target)
    manifest = json.loads((src / 'browse/manifest.json').read_text(encoding='utf8'))
    if browser == 'Firefox':
        manifest['background'] = {'scripts': ['background.js']}
        manifest['browser_specific_settings'] = {'gecko': {
            'id': 'sadie-browse@sadie.local', 'strict_min_version': '121.0'}}
    (target / 'manifest.json').write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf8')

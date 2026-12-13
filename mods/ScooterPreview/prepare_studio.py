"""Build a private model lookup from the user's own SixNG data."""
import argparse
import json
import re
from pathlib import Path
from models import hash32


def main(index, vehicles, output):
    entries=json.loads((index/'levels.json').read_text(encoding='utf8'))['entries']
    wheels={}
    for entry in entries:
        name=re.sub('(_mid|_hi)$','',entry.get('name') or '')
        if re.fullmatch('(rim|tyre|caliper|brakedisc)_[a-z0-9_]+',name):
            wheels[hash32(name)]=name
    del entries
    output.mkdir(parents=True,exist_ok=True)
    (output/'wheels.json').write_text(json.dumps(wheels),encoding='utf8')
    models=json.loads(vehicles.read_text(encoding='utf8'))['vehicles']
    for v in models:
        name=v.get('model') or ''
        if not re.fullmatch('[a-z0-9_]+',name) or not v.get('configurations'):
            continue
        v.pop('palettes',None)
        v.pop('part_groups',None)
        (output/f'{name}.json').write_text(json.dumps({'vehicles':[v]},separators=(',',':')),encoding='utf8')
    print(len(wheels),'wheel and brake models,',len(list(output.glob('*.json')))-1,'configurable vehicles')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for flag in ('index','vehicles','output'):
        parser.add_argument('--'+flag,type=Path,required=True)
    main(**vars(parser.parse_args()))

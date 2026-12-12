import re, json,sys,os,subprocess,shutil
from pathlib import Path
here=Path(__file__).resolve().parent
base=here.parent
def hash32(text):
    h=0
    for ch in text.lower().encode('utf8'):
        h=(h+ch)*1025&0xffffffff
        h^=h>>6
    h=h*9&0xffffffff
    h^=h>>11
    return '%08x'%(h*32769&0xffffffff)
def catalogue():
    if (base/'names.json').exists():
        names=json.loads((base/'names.json').read_text())
    else:
        db=json.loads((base/'data/vehicles/vehicles.json').read_text(encoding='utf8'))['vehicles']
        names=[{k:x.get(k) for k in ('model_hash','display_name','make','model')} for x in db]
    db={x['model_hash']:x for x in names}
    vise=base.parent/'third_party/vise/plugins/vise-menu/src/vehicle_catalog.hpp'
    if not vise.is_file():vise=base/'vise/plugins/vise-menu/src/vehicle_catalog.hpp'
    records=re.findall(r'\{"([^"]+)", "([^"]+)", "veh_cat_([^"]+)",',vise.read_text(encoding='utf8'))
    skip='trains variants'.split()
    out={}
    for key,label,cat in records:
        if cat in skip:continue
        entry=db.pop(hash32(key),{})
        out[key]=[label,entry.get('display_name') or '',entry.get('make') or '',cat]
    for entry in db.values():
        name=entry['display_name']
        key=entry['model']
        if not name or not key:continue
        out[key]=[name,name,entry['make'] or '','extra']
    return out
if __name__=='__main__':
    out=catalogue()
    print(len(out),sum(bool(x[1]) for x in out.values()))
    print(out.get('phoenix'))
    print(sorted(set(x[-1] for x in out.values())))
    if len(sys.argv)>1:
        from studio import render
        img=here/'assets/ScooterPreview'
        img.mkdir(exist_ok=True)
        files=list(Path(sys.argv[1]).rglob('*.mesh'))
        print('Files',len(files), [str(p) for p in files[:1]])
        for p in files:
            key=re.sub('(_mid|_hi)$','',p.stem.lower())
            if key not in out: continue
            try:render(p,img/(key+'.png'))
            except Exception as e: print(key,e)
        with (img/'models.tsv').open('w',encoding='utf8') as f:
            for key,fields in sorted(out.items()):
                if (img/(key+'.png')).exists(): print(key,*fields,sep='\t',file=f)

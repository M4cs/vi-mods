from models import *
if not (base/'names.json').exists():
    db0=json.loads((base/'data/vehicles/vehicles.json').read_text(encoding='utf8'))['vehicles']
    summary=[{k:x.get(k) for k in ('model_hash','display_name','make','model')} for x in db0]
    (base/'names.json').write_text(json.dumps(summary),encoding='utf8')
    del db0
entries=json.load(open(base/'sixdata/index/levels.json',encoding='utf8'))['entries']
models={e.get('name'):e for e in entries if e.get('rtype')=='ft' and e.get('name')}
names={x['model_hash']:x for x in json.load(open(base/'names.json'))}
for key in models:
    n=key.removesuffix('_mid').removesuffix('_hi')
    if hash32(n) in names:names[hash32(n)]['model']=n
json.dump(list(names.values()),open(base/'names.json','w'))
db=catalogue()
want=[]
for n in ['growler','alvinov1','comet7','phoenix','elegy','dominatorbuggy','stanier55','penumbraff']+list(sorted(db)):
    if n not in db:continue
    if db[n][-1]=='extra':continue
    entry=models.get(n+'_mid') or models.get(n+'_hi') or models.get(n)
    if entry and entry not in want:want.append(entry)
    if not entry:print('MISSING',n)
json.dump(want,open(base/'selected.json','w'))
print(len(want))

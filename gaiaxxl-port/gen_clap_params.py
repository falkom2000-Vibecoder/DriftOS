import json
from pathlib import Path
p=json.loads(Path('params.json').read_text())['params']
omit={'patch_prev','patch_next','patch_name','oct_dn','oct_up'}
first=['patch','level','t1_cutoff','t1_reso','arp_on','fx_on']
order=[next(i for i,v in enumerate(p) if v['key']==k) for k in first]
order += [i for i,v in enumerate(p) if v['key'] not in omit and i not in order]
def cstr(s):return json.dumps(s,ensure_ascii=True)
with open('clap_params.h','w') as f:
 f.write('/* Generated from upstream params.json. */\nstatic const char *names[P_COUNT]={\n'+',\n'.join(cstr(v['name']) for v in p)+'};\n')
 f.write('static const char *const *options[P_COUNT]={\n')
 for v in p:
  f.write(('(const char*const[]){'+','.join(cstr(x) for x in v['options'])+'}' if v.get('options') else 'NULL')+',\n')
 f.write('};\nstatic const clap_id order[]={'+','.join(map(str,order))+'};\n')

"""Read-only static persistence inventory; does not compile or contact a device.
Run from the repository root: python docs/persistence-audit/inventory.py
Optional snapshot ledger (no values printed): add --snapshot path/to/supla-dev.cfg
"""
import argparse, bisect, csv, json, re, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent

def clean(s):
    return re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/',
                  lambda m: re.sub(r'[^\n]', ' ', m[0]) if m[0].startswith(('/',)) else m[0], s)

def args_at(s, start):
    depth = 1; quoted = False; escaped = False; args = []; begin = start
    for i in range(start, len(s)):
        c = s[i]
        if quoted:
            if escaped: escaped = False
            elif c == '\\': escaped = True
            elif c == '"': quoted = False
            continue
        if c == '"': quoted = True
        elif c in '([{': depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                args.append(s[begin:i].strip()); return args
        elif c == ',' and depth == 1:
            args.append(s[begin:i].strip()); begin = i + 1
    return []

def write_csv(name, rows, fields):
    with (OUT/name).open('w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=fields); w.writeheader(); w.writerows(rows)

paths = subprocess.check_output(['rg', '--files', '--hidden', '-g', '!.git/**', '-g', '!.pio/**', '-g', '!managed_components/**'], cwd=ROOT, text=True).splitlines()
source = {}
for name in paths:
    p = ROOT/name
    if p.suffix.lower() in {'.c', '.cpp', '.h', '.hpp', '.ino', '.cc', '.cxx'}:
        source[p.relative_to(ROOT).as_posix()] = clean(p.read_text(encoding='utf-8', errors='replace'))
constant_re = re.compile(r'\b(?:const|constexpr)\s+char\s+(\w+)\s*\[\s*\]\s*(?:PROGMEM\s*)?=\s*"([^"]+)"')
constants = {}
for path,s in source.items():
    for m in constant_re.finditer(s):
        if 'Tag' in m[1] or 'Key' in m[1]: constants.setdefault(m[1],set()).add(m[2])
methods = r'(?:set|get)(?:String|StringSize|Int8|UInt8|Int32|UInt32|Blob|BlobSize)|eraseKey|ReadState|WriteState|ReadSection|WriteSection|cfgGetInt32|cfgGetUInt32|cfgGetString|cfgGetStringAsUInt32|cfgSetInt32|cfgSetUInt32'
pattern = re.compile(r'\b('+methods+r')\s*\(')
functions = re.compile(r'^[ \t]*(?:[\w:*&<>]+[ \t]+)*([\w:~]+)\s*\([^;{}]{0,1500}\)\s*(?:const\s*)?(?:override\s*)?\{', re.M)
rows=[]; wrappers={}
for path,s in source.items():
    if not pattern.search(s): continue
    fs=[(m.start(),m[1]) for m in functions.finditer(s) if m[1] not in {'if','switch','for','while','catch'}]
    positions=[a for a,b in fs]
    for m in pattern.finditer(s):
        args=args_at(s,m.end())
        if not args: continue
        # Exclude function declarations/definitions and known non-persistence string-width APIs.
        first=' '.join(args[0].split())
        if re.match(r'(?:const |char\*|char \*|uint|int|unsigned |size_t|void\*)',first): continue
        method=m[1]; line=s.count('\n',0,m.start())+1
        fi=bisect.bisect_right(positions,m.start())-1
        fn=fs[fi][1] if fi>=0 else '(initializer/global)'
        context=s[max(0,m.start()-1500):m.start()]
        generated=''
        for gm in re.finditer(r'\b(?:generateKey|snprintf|snprintf_P|storageKey)\s*\(',context):
            ga=args_at(context,gm.end())
            if ga and ga[0].strip()==first:
                generated=' '.join(context[gm.start():gm.end()]+'; '.join(ga))[-350:]
        key=first
        literal=re.fullmatch(r'"([^"]+)"',first)
        if literal: key=literal[1]
        elif first.split('::')[-1] in constants:
            key=' / '.join(sorted(constants[first.split('::')[-1]]))
        elif generated: key='DYNAMIC: '+generated
        else: key='UNRESOLVED: '+first+' @ '+path+' :: '+fn
        write=method.startswith(('set','Write','cfgSet')); read=method.startswith(('get','Read','cfgGet'))
        tier='application' if path.startswith('src/') else ('framework' if path.startswith('lib/supla-device/src/') else 'other-library/example/test')
        state='State' in method or 'Section' in method
        store='EEPROM/state backend; 0 main-config bytes' if state else 'Config API; inspect blob threshold/overrides and receiver'
        size='0 main-config bytes' if state else ('19 bytes/key' if 'Int8' in method or 'UInt8' in method else ('22 bytes/key' if 'Int32' in method or 'UInt32' in method else ('19 + UTF-8 byte length' if 'String' in method else '18+B if blob B<32; 0 main-config if B>=32')))
        row=dict(tier=tier,file=path,line=line,function=fn,operation=method,key=key,key_expression=first,resolution='literal' if literal else ('generated-candidate' if generated else 'symbolic-or-unresolved'),store=store,size=size,direction='write' if write else 'read' if read else 'erase',purpose='Persistence used by '+fn,removable='Only if feature/consumer is absent; schema migration otherwise',generated_context=generated)
        rows.append(row)
        if path.endswith('/storage/config.cpp') and 'Config::' in fn and (literal or not key.startswith('UNRESOLVED')): wrappers.setdefault(fn.split('::')[-1],set()).add(key)
# Link high-level Config wrapper consumers to underlying keys.
for path,s in source.items():
    if path.endswith('/storage/config.cpp'): continue
    for method,keys in wrappers.items():
        for m in re.finditer(r'(?:->|\.)\s*'+re.escape(method)+r'\s*\(',s):
            for key in keys:
                rows.append(dict(tier='application' if path.startswith('src/') else 'framework-or-example',file=path,line=s.count('\n',0,m.start())+1,function='wrapper consumer',operation=method,key=key,key_expression='via Config::'+method,resolution='wrapper-reference',store='See direct Config implementation; receiver type requires review',size='See key direct access',direction='write' if method.startswith(('set','clear','generate')) else 'read',purpose='High-level Config consumer',removable='Not independently; preserve underlying setting',generated_context=''))
rows.sort(key=lambda r:(r['file'],int(r['line']),r['operation']))
write_csv('calls.csv',rows,list(rows[0]))
keys={}
for r in rows:
    g=keys.setdefault(r['key'],dict(item=r['key'],storage=set(),why=set(),readers=set(),writers=set(),erasers=set(),estimated_bytes=set(),removal='Not safe to delete solely from this index; use AUDIT.md and verify runtime presence'))
    g['storage'].add(r['store']);g['why'].add(r['purpose']);g['estimated_bytes'].add(r['size'])
    g[{'read':'readers','write':'writers','erase':'erasers'}[r['direction']]].add(f"{r['file']}:{r['line']} ({r['operation']})")
ledger=[]
for key,g in sorted(keys.items()): ledger.append({k:'; '.join(sorted(v)) if isinstance(v,set) else v for k,v in g.items()})
write_csv('items.csv',ledger,list(ledger[0]))
tags=[]
for symbol,values in sorted(constants.items()):
    refs=[f'{p}:{s.count(chr(10),0,m.start())+1}' for p,s in source.items() for m in re.finditer(r'\b'+re.escape(symbol)+r'\b',s)]
    tags.append(dict(symbol=symbol,values=' / '.join(sorted(values)),references='; '.join(refs)))
write_csv('tags.csv',tags,['symbol','values','references'])
# Preserve source definitions of primary persistent structures, including each field.
types=['TChannelConfig_HVAC','THVACTemperatureCfg','TChannelConfig_WeeklySchedule','TWeeklyScheduleProgram','THVACValue']
proto=source.get('lib/supla-device/src/supla-common/proto.h','')
blocks=[]
for t in types:
    end=re.search(r'}\s*'+t+r'\s*;',proto)
    if end:
        begin=proto.rfind('typedef struct',0,end.start()); blocks.append('## '+t+'\n```cpp\n'+proto[begin:end.end()].strip()+'\n```\n')
for path,ts in [('src/src/device/device_types.h',['ChannelConfig','I2CSensorConfig']),('src/src/device/device_config.h',['ConfigData']),('src/src/display/oled.h',['OledConfig']),('src/src/sensor/direct_links.cpp',['Settings']),('lib/supla-device/src/supla/network/netif_config.h',['NetifConfigBlob'])]:
    s=source.get(path,'')
    for t in ts:
        m=re.search(r'\bstruct\s+(?:__attribute__\(\(packed\)\)\s+)?'+t+r'\s*{[\s\S]*?\n};',s)
        if m: blocks.append('## '+t+' — '+path+'\n```cpp\n'+m[0]+'\n```\n')
(OUT/'structures.md').write_text('# Persistent structure field inventory\n\nSource definitions with comments removed; nested structure fields retain their protocol meaning. See AUDIT.md for ownership, storage, and removal decisions.\n\n'+'\n'.join(blocks),encoding='utf-8')
summary=dict(source_files_scanned=len(source),call_and_wrapper_references=len(rows),item_expressions=len(keys),tag_symbols=len(tags),exact_ConfigParameter_files=[p for p,s in source.items() if re.search(r'\bConfigParameter\b',s)],scope='All rg-visible source files including hidden paths, excluding .git, .pio, managed_components; declarations and comments filtered heuristically; no preprocessor or linker analysis')
(OUT/'scan-summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
parser=argparse.ArgumentParser(); parser.add_argument('--snapshot',type=Path); args=parser.parse_args()
if args.snapshot:
    data=args.snapshot.read_bytes(); offset=0; record=[]
    while offset<len(data):
        if len(data)-offset<18: raise ValueError(f'Truncated header at {offset}')
        key=data[offset:offset+15].split(b'\0')[0].decode('utf-8',errors='replace'); typ=data[offset+15]; n=int.from_bytes(data[offset+16:offset+18],'little')
        if typ not in range(1,7): raise ValueError(f'Unknown data type {typ} at {offset}')
        size=1 if typ in (1,2) else 4 if typ in (3,4) else n
        if offset+18+size>len(data): raise ValueError(f'Truncated payload at {offset}')
        record.append(dict(key=key,type=typ,payload_bytes=size,serialized_bytes=18+size));offset+=18+size
    write_csv('snapshot-sizes.csv',record,['key','type','payload_bytes','serialized_bytes'])
    summary['snapshot_bytes']=offset
print(json.dumps(summary,indent=2))

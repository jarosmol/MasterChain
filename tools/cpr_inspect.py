#!/usr/bin/env python3
"""
cpr_inspect.py - vycita nastavenia mixera z Cubase projektu (.cpr)

Pouzitie:  python3 tools/cpr_inspect.py projekt.cpr

Vypise pre kazdy kanal: nazov stopy, fader (dB), vstupnu zbernicu (napr. "xair 14"),
vystup, insert pluginy a nacitane presety, nastavenie channel EQ (4 bandy).

Format .cpr (zistene reverse-engineeringom, Cubase 15):
  RIFF kontajner "NUND", vnutri strom typovanych atributov, big-endian:
    atribut = u32 dlzka + nazov\0 , u16 typ, hodnota
    typ 1 = int64, 4 = double, 8 = string (u32 dlzka + text\0, niekedy + UTF-8 BOM)
    typ 2 = kontajner: u16 podtyp + u32 pocet
        podtyp 6 = zoznam atributov, 5 = pole objektov (kazdy u32 pocet + atributy),
        4 = pole stringov, 7 = binarny blob (stav pluginu - necitame),
        2/3 = pole int64/double, 0x14 = objekt (meno triedy, 5 B, u32 id, u32 pocet, atributy),
        0xc9 = pole typovanych prvkov
  Kanal: Volume{Value, AnchorValue=dB}, InsertFolder, StripFolder, EQ{Bypass, Band[4]{Enable,Type,Gain,Freq,Q}},
         SendFolder, OwnInputBus{Name, Bus UID}, InputBusValue{Value}, OutputBusValue{Value}
  Zbernice: Name{String} ... Bus UID ; vstupne zbernice su v sekcii "Input Channels".
  EQ typy (odhad podla Cubase): band 1: 0/1 Parametric I/II, 2-5 Low Shelf I-IV, 6-7 High Pass I/II;
         band 4 analogicky s High Shelf / Low Pass; bandy 2-3: 0/1 Parametric I/II.
  Parametre vnutri pluginov su v binarnych blobech (VST3 state) - tie skript necita.
"""
import struct, sys, re
class PE(Exception): pass
def u32(p): return struct.unpack('>I',d[p:p+4])[0]
def rstr(p):
    L=u32(p)
    if L>100000 or p+4+L>len(d): raise PE()
    s=d[p+4:p+4+L].split(b'\x00')[0]
    return s.decode('utf-8','replace'), p+4+L
def attr(p, depth=0):
    if depth>40: raise PE()
    name,p=rstr(p)
    if not name or not all(32<=ord(c)<0x2000 for c in name): raise PE()
    t=struct.unpack('>H',d[p:p+2])[0]; p+=2
    if t==1: return name, struct.unpack('>q',d[p:p+8])[0], p+8
    if t==4: return name, struct.unpack('>d',d[p:p+8])[0], p+8
    if t==8:
        s,p=rstr(p); return name,s,p
    if t==2:
        st=struct.unpack('>H',d[p:p+2])[0]; n=u32(p+2); p+=6
        if n>100000: raise PE()
        if st==6:
            v={} ; lst=[]
            for _ in range(n):
                k,val,p=attr(p,depth+1); lst.append((k,val))
            return name,lst,p
        if st==5:
            arr=[]
            for _ in range(n):
                m=u32(p); p+=4; obj=[]
                for _ in range(m):
                    k,val,p=attr(p,depth+1); obj.append((k,val))
                arr.append(obj)
            return name,arr,p
        if st==4:
            arr=[]
            for _ in range(n):
                s,p=rstr(p); arr.append(s)
            return name,arr,p
        if st==7:
            return name,('blob',n),p+n
        if st==0x14:
            obj,p=objbody(p-4,depth); return name,obj,p
        if st==0xc9:
            arr=[]
            for _ in range(n):
                et=struct.unpack('>H',d[p:p+2])[0]; p+=2
                if et==0x14:
                    o,p=objbody(p,depth); arr.append(o)
                else: raise PE('c9:%d'%et)
            return name,arr,p
        if st==2:
            arr=[struct.unpack('>q',d[p+8*i:p+8*i+8])[0] for i in range(n)]
            return name,arr,p+8*n
        if st==3:
            arr=[struct.unpack('>d',d[p+8*i:p+8*i+8])[0] for i in range(n)]
            return name,arr,p+8*n
        raise PE('sub%d'%st)
    raise PE('type%d'%t)
def objbody(p,depth):
    # p points at class name (u32 len + str)
    cls,p=rstr(p)
    p+=5
    oid=u32(p); n=u32(p+4); p+=8
    if n>10000: raise PE('objn')
    lst=[('__class__',cls)]
    for _ in range(n):
        k,v,p=attr(p,depth+1); lst.append((k,v))
    return lst,p
def attrs_from(p):
    out=[]
    while True:
        try:
            k,v,np_=attr(p)
        except Exception: break
        out.append((k,v)); p=np_
    return out,p
def find_all(name):
    b=name.encode()+b'\x00'; L=struct.pack('>I',len(b)); res=[]; i=0
    while True:
        i=d.find(L+b,i)
        if i<0: return res
        res.append(i); i+=1
def get(lst,key,default=None):
    for k,v in lst:
        if k==key: return v
    return default

def try_attr(p):
    try: return attr(p)
    except Exception: return None

def bom_strings():
    """vsetky retazce ukoncene \0 + UTF-8 BOM (Cubase tak uklada nazvy) -> [(pozicia, text)]"""
    out = []
    for m in re.finditer(rb'\x00\xef\xbb\xbf', d):
        end = m.start()
        for L in range(5, 200):
            st = end + 4 - L
            if st < 4: break
            if u32(st - 4) == L:
                try:
                    t = d[st:end].decode('utf-8')
                    if t and all(c.isprintable() for c in t): out.append((st, t))
                except UnicodeDecodeError: pass
                break
    return out

def vstpresets(a, b):
    # nazov suboru presetu: bajt pred nim = dlzka(nazov + ".vstpreset") + 4
    out = []
    for m in re.finditer(rb'(.)([^\x00-\x1f\\/]{1,80})\.vstpreset\x00', d[a:b], re.S):
        name = m.group(2)
        for cut in range(len(name)):
            if m.group(1)[0] == len(name) - cut + 14 or (cut and name[cut - 1] == len(name) - cut + 14):
                name = name[cut:]; break
        out.append(name.decode('utf-8', 'replace').strip())
    return out

def main():
    buses = {}
    for p in find_all('Bus UID'):
        r = try_attr(p)
        if not r: continue
        seg = d[max(0, p - 30000):p]
        m = list(re.finditer(rb'\x00\x00\x00\x05Name\x00\x00\x02\x00\x06\x00\x00\x00\x01\x00\x00\x00\x07String\x00\x00\x08\x00\x00\x00.([^\x00]+)\x00', seg, re.S))
        buses.setdefault(r[1], m[-1].group(1).decode('utf-8', 'replace') if m else '?')

    skip = re.compile(r'^(\$|Quick Controls|[0-9A-F]{32}|Audio \d+)')
    plugin_names = {v for v in (try_attr(p) for p in find_all('Plugin Name')) if v for v in [v[1]] if isinstance(v, str)}
    noise = plugin_names | {'Input Filter', 'Panner', 'Stereo In', 'Automation', 'Markers'}
    names = [(p, t) for p, t in bom_strings() if not skip.match(t) and t not in noise and not t.startswith(('xair', 'VST '))]
    ins = find_all('InsertFolder')
    # vlastne zbernice kanalov (napr. skupina "Bici") -> nazov stopy
    for idx, ip in enumerate(ins):
        nxt = ins[idx + 1] if idx + 1 < len(ins) else len(d)
        for p in find_all('OwnInputBus'):
            if ip <= p < nxt:
                for q in find_all('Bus UID'):
                    if p < q < nxt:
                        r = try_attr(q)
                        if r: buses[r[1]] = None  # doplni sa nizsie
                        break
                break

    def track_name(p):
        nm = '?'
        for q, t in names:
            if q < p: nm = t
            else: break
        return nm

    for idx, ip in enumerate(ins):
        nxt = ins[idx + 1] if idx + 1 < len(ins) else len(d)
        for p in find_all('OwnInputBus'):
            if ip <= p < nxt:
                for q in find_all('Bus UID'):
                    if p < q < nxt:
                        r = try_attr(q)
                        if r and not buses.get(r[1]): buses[r[1]] = track_name(ip)
                        break
                break

    def strval(p):
        r = try_attr(p); return r[1] if r else None

    def within(key, a, b): return [p for p in find_all(key) if a <= p < b]

    for idx, ip in enumerate(ins):
        nxt = ins[idx + 1] if idx + 1 < len(ins) else len(d)
        vol = [p for p in find_all('Volume') if ip - 400 < p < ip]
        r = try_attr(vol[-1]) if vol else None
        vdb = get(r[1], 'AnchorValue') if r else None
        strip = within('StripFolder', ip, nxt)
        sp = strip[0] if strip else nxt
        plugs = [x for x in (strval(p) for p in within('Plugin Name', ip, sp)) if x and x not in ('Input Filter', 'Panner')]
        presets, eqpre = vstpresets(ip, sp), vstpresets(sp, nxt)
        eq = None
        for p in within('EQ', sp, nxt):
            rr = try_attr(p)
            if rr and isinstance(rr[1], list) and get(rr[1], 'Band'): eq = rr[1]; break
        def busval(key):
            ps = within(key, ip, nxt)
            rr = try_attr(ps[0]) if ps else None
            return get(rr[1], 'Value') if rr else None
        iv, ov = busval('InputBusValue'), busval('OutputBusValue')
        if not plugs and vdb in (None, 0.0) and not iv and not ov:
            continue  # prazdne/systemove kanaly
        print(f"== {track_name(ip)}   fader {vdb:+.2f} dB   in: {buses.get(iv, iv)}   out: {buses.get(ov, ov)}" if vdb is not None
              else f"== {track_name(ip)}   in: {buses.get(iv, iv)}   out: {buses.get(ov, ov)}")
        if plugs: print('   inserts:', ', '.join(plugs), ('  presets: ' + ', '.join(presets)) if presets else '')
        if eq:
            bands = []
            for i, b in enumerate(get(eq, 'Band') or [], 1):
                if get(b, 'Enable'):
                    bands.append(f"B{i} typ{get(b, 'Type')} {get(b, 'Freq'):.0f} Hz {get(b, 'Gain'):+.1f} dB")
            if bands or eqpre:
                print('   EQ:', ' | '.join(bands) if bands else '(vsetky bandy vypnute)', ('  preset: ' + ', '.join(eqpre)) if eqpre else '')

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(1)
    d = open(sys.argv[1], 'rb').read()
    main()

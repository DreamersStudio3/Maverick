"""Editor-free Blueprint reader: .uasset -> compact DSL-like text. Python stdlib only, no Stringify.
  python bpread.py <file.uasset>                 table of contents (graphs, entries, node counts)
  python bpread.py <file.uasset> <Graph>[/Entry] logic of that scope ('*' = everything)
  python bpread.py <file.uasset> --edges         raw pin links (for verification)
Formats: package summary/export/import tables; pins per UEdGraphPin::Serialize (EdGraphPin.cpp:1859-1950, PinType :163-346).
"""
import struct, sys, re
sys.stdout.reconfigure(encoding='utf-8')
from collections import defaultdict, Counter
import os, glob, importlib.util

# ---------------- extensions: ext_*.py next to this file; each may define any of
#   node_head(G, nd) -> str|None     meaning of one graph node (after the built-in rules)
#   graph_text(G, gi, ns) -> [str]|None   whole output for one graph (tree/state graphs)
#   asset(G, argv) -> bool            handle the whole asset (object graphs with no EdGraph nodes)
#   toc_entries(G, gi, ns) -> [str]|None   entry labels for the table of contents
# G is this module's globals (exports, tags_of, nodes, peer, args, ...).
EXTS = []
for _f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(globals().get('__file__', 'bpread.py'))), 'ext_*.py'))):
    _s = importlib.util.spec_from_file_location(os.path.basename(_f)[:-3], _f)
    _m = importlib.util.module_from_spec(_s); sys.modules[_s.name] = _m; _s.loader.exec_module(_m); EXTS.append(_m)
def hook(name, *a):
    for m in EXTS:
        f = getattr(m, name, None)
        r = f(globals(), *a) if f else None
        if r is not None: return r
FLOW_SUB = {'NiagaraParameterMap', 'RigVMExecuteContext', 'ControlRigExecuteContext'}   # pins that order statements like exec
is_flow = lambda p: p['cat'] == 'exec' or p.get('subobj') in FLOW_SUB

if not os.environ.get('BPREAD_DEBUG'):   # broken/foreign input: one line on stderr, exit 2 (BPREAD_DEBUG=1 keeps the traceback)
    def _fail(t, v, tb):
        print(f"bpread: cannot read {sys.argv[1] if len(sys.argv) > 1 else '?'}: {t.__name__}: {str(v)[:160]}", file=sys.stderr); sys.exit(2)
    sys.excepthook = _fail
b = open(sys.argv[1], 'rb').read()
if len(b) < 64 or struct.unpack_from('<I', b, 0)[0] != 0x9E2A83C1:   # PACKAGE_FILE_TAG
    raise SystemExit(f'bpread: not an uncooked package (no package tag): {sys.argv[1]}')
u8 = lambda o: b[o]
i32 = lambda o: struct.unpack_from('<i', b, o)[0]
i64 = lambda o: struct.unpack_from('<q', b, o)[0]

# ---------------- versions (package + the few custom versions that change pin/tag layout) ----------------
LEG = i32(4); UE4V = i32(12); UE5V = i32(16) if LEG <= -8 else 0
# Newest formats this reader was tested against (test corpora: UE 5.8, 5.9 and a newer development build). UE5 package version is frozen
# at 1018 for all of UE5 (Main ObjectVersion.h:42: only //UE6/Main bumps it), so a larger value means a UE6 save.
TESTED = dict(LEG=-9, UE4V=522, UE5V=1018)
UNTESTED = [f'{k} {v}' for k, v in (('LEG', LEG), ('UE4V', UE4V), ('UE5V', UE5V)) if (v < TESTED[k] if k == 'LEG' else v > TESTED[k])]
if UNTESTED: print(f"; warning: saved with untested package version ({', '.join(UNTESTED)}; tested up to UE5 {TESTED['UE5V']}): output may be wrong", file=sys.stderr)
def _cv(*g):
    j = b.find(struct.pack('<4I', *g), 0, min(len(b), 1 << 16)); return i32(j + 16) if j >= 0 else 0
CV_FW = _cv(0xCFFC743F, 0x43B04480, 0x939114DF, 0x171D2073)    # FFrameworkObjectVersion: 26 EdGraphPinContainerType, 31 PinsStoreFName
CV_REL = _cv(0x9C54D522, 0xA8264FBE, 0x94210746, 0x61B482D0)   # FReleaseObjectVersion: 32 PinTypeIncludesUObjectWrapperFlag
CV_U5M = _cv(0x697DD581, 0xE64F41AB, 0xAA4A51EC, 0xBEB7B628)   # FUE5MainStreamObjectVersion: 50 EdGraphPinSourceIndex
CV_U5R = _cv(0xD89B5E42, 0x24BD4D46, 0x8412ACA8, 0xDF641779)   # FUE5ReleaseStreamObjectVersion: 36 SerializeFloatPinDefaultValuesAsSinglePrecision
CV_BP = _cv(0xB0D832E4, 0x1F894F0D, 0xACCF7EB7, 0x36FD4AA2)    # FBlueprintsObjectVersion: 6 AdvancedContainerSupport
CV_ED = _cv(0xE4B068ED, 0xF49442E9, 0xA231DA0B, 0x2E46BB41)    # FEditorObjectVersion
ED_CULTURE = 32                                                 # CultureInvariantTextSerializationKeyStability

# ---------------- package tables ----------------
def fstr_at(o):
    n = i32(o)
    if n >= 0: return b[o + 4:o + 3 + n].decode('latin-1') if n else '', o + 4 + n
    n = -n; return b[o + 4:o + 2 + 2 * n].decode('utf-16-le', 'replace'), o + 4 + 2 * n

def find_names():
    def ok(o):
        n = i32(o)
        return 1 <= n <= 1024 and o + 4 + n <= len(b) and b[o + 3 + n] == 0 and all(32 <= c < 127 for c in b[o + 4:o + 3 + n])
    best = (0, 0)
    for o in range(0, min(20000, len(b) - 8)):
        c, p = 0, o
        while ok(p): c += 1; p += 4 + i32(p) + 4
        if c > best[0]: best = (c, o)
    return best
NH = 4 if UE4V >= 504 else 0           # VER_UE4_NAME_HASHES_SERIALIZED: 4-byte hash after each name
def name_ok(o):
    n = i32(o)
    if -1024 <= n <= -1:                              # UTF-16 name: -n code units incl. terminator
        e = o + 4 - 2 * n
        return e <= len(b) and b[e - 2:e] == bytes(2)
    return 1 <= n <= 1024 and o + 4 + n <= len(b) and b[o + 3 + n] == 0 and all(32 <= c < 127 for c in b[o + 4:o + 3 + n])
def _tables(S, NO):
    # (ExportCount, ExportOffset, ImportCount, ImportOffset) somewhere after the name fields; layout varies by version
    p = S + 16; n_ = i32(p)
    p = p + 4 + n_ if 0 < n_ < 256 else S + 8       # LocalizationId FString when present (newer versions)
    for q in list(range(p, p + 64, 4)) + list(range(S + 8, S + 400)):
        ec, eo, ic, io = i32(q), i32(q + 4), i32(q + 8), i32(q + 12)
        if 0 < ec < 10 ** 6 and 0 < ic < 10 ** 6 and NO < io < eo < len(b) and (eo - io) % ic == 0 and 24 <= (eo - io) // ic <= 48:
            yield ec, eo, ic, io   # every plausible candidate: the caller keeps the first whose export entries check out
XT = 4 if UE4V >= 508 else 0          # VER_UE4_TemplateIndex_IN_COOKED_EXPORTS: TemplateIndex field
W64 = UE4V >= 511                      # VER_UE4_64BIT_EXPORTMAP_SERIALSIZES
def _es():   # export entry size: the one where every entry has a valid name and class index
    for es in range(48, 160, 4):
        if EO + es * EC > len(b): break
        def ok(k):
            o = EO + es * k; so = o + 24 + XT
            sz, of = (i64(so), i64(so + 8)) if W64 else (i32(so), i32(so + 4))
            return 0 <= i32(o + 12 + XT) < NC and -IC <= i32(o) <= EC and 0 <= sz and 0 < of and of + sz <= len(b)
        if all(ok(k) for k in range(EC)): return es
    return None
# summary field pair (NameCount, NameOffset) that points at a valid name map, followed by tables whose export entries
# all check out. The export check matters: the version fields (UE4 522, UE5 1018) can also look like a pair when
# byte 1018 happens to start a name inside the real map (ControlRigModules AddControl.uasset).
for S in range(8, 4000):
    NC, NO = i32(S), i32(S + 4)
    if 10 < NC < 10 ** 6 and S + 16 < NO < len(b) - 8 and name_ok(NO):
        q, okc = NO, 0
        while okc < NC and name_ok(q): q = fstr_at(q)[1] + NH; okc += 1
        if okc == NC:
            for T in _tables(S, NO):
                EC, EO, IC, IO = T
                if (ES := _es()): break
            else: continue
            break
else:
    raise SystemExit('package tables not found')
names, q = [], NO
for _ in range(NC):
    s_, q = fstr_at(q); names.append(s_); q += NH

def fname(o):
    i, n = i32(o), i32(o + 4)
    return (names[i] + (f'_{n - 1}' if n else '')) if 0 <= i < NC else f'?{i}'
IS = (EO - IO) // IC
imports = [dict(cls=fname(IO + IS * k + 8), outer=i32(IO + IS * k + 16), name=fname(IO + IS * k + 20)) for k in range(IC)]
def _exp(k):
    o = EO + ES * k; so = o + 24 + XT
    size, off = (i64(so), i64(so + 8)) if W64 else (i32(so), i32(so + 4))
    return dict(cls=i32(o), outer=i32(o + 8 + XT), name=fname(o + 12 + XT), size=size, off=off)
exports = [_exp(k) for k in range(EC)]
class Ref(str):
    pass
def ref_name(r):
    if r > 0: x = Ref(exports[r - 1]['name']); x.i = r; return x
    if r < 0: x = Ref(imports[-r - 1]['name']); x.i = r; return x
    return None
for e in exports: e['clsname'] = ref_name(e['cls'])

# ---------------- tagged properties (UE5 complete-type-name tags: Name, TypeName tree, Size, Flags, value) ----------------
def read_type(o, depth=0):
    n = fname(o); c = i32(o + 8); o += 12; ps = []
    if depth > 6 or not 0 <= c < 16: raise ValueError('bad type name')
    for _ in range(c):
        t, o = read_type(o, depth + 1); ps.append(t)
    return (n, ps), o
SIMPLE = {'IntProperty': 4, 'UInt32Property': 4, 'FloatProperty': 4, 'DoubleProperty': 8, 'Int64Property': 8, 'NameProperty': 8,
          'ObjectProperty': 4, 'ClassProperty': 4, 'WeakObjectProperty': 4, 'InterfaceProperty': 4, 'BoolProperty': 1, 'Int8Property': 1}
GUIDS = False
MATIN = {'ExpressionInput', 'ColorMaterialInput', 'ScalarMaterialInput', 'VectorMaterialInput', 'Vector2MaterialInput',
         'ShadingModelMaterialInput', 'SubstrateMaterialInput', 'MaterialAttributesInput'}
def val(t, o, size, flags=0):
    k = t[0]
    if k in ('IntProperty', 'UInt32Property'): return i32(o)
    if k == 'FloatProperty': return round(struct.unpack_from('<f', b, o)[0], 4)
    if k == 'DoubleProperty': return round(struct.unpack_from('<d', b, o)[0], 4)
    if k == 'BoolProperty': return bool(flags & 0x10) if size == 0 else bool(b[o])
    if k in ('NameProperty', 'EnumProperty'): return fname(o)
    if k == 'ByteProperty': return fname(o) if size == 8 else b[o]
    if k in ('ObjectProperty', 'ClassProperty', 'WeakObjectProperty', 'InterfaceProperty'): return ref_name(i32(o))
    if k in ('SoftObjectProperty', 'SoftClassProperty'):   # UE5 >= 1007: FTopLevelAssetPath (Package, Asset); before: one FName path
        return (fname(o + 8) or fname(o)) if UE5V >= 1007 else fname(o)
    if k == 'StrProperty': return fstr_at(o)[0]
    if k == 'TextProperty':
        try: return ftext(o)[0]
        except Exception: return None
    if k == 'StructProperty':
        sn = t[1][0][0] if t[1] else ''
        if sn in ('Vector', 'Rotator') and size == 24: return tuple(round(x, 3) for x in struct.unpack_from('<3d', b, o))
        if sn in ('Vector', 'Rotator') and size == 12: return tuple(round(x, 3) for x in struct.unpack_from('<3f', b, o))
        if sn == 'Vector2D' and size == 16: return tuple(round(x, 3) for x in struct.unpack_from('<2d', b, o))
        if sn == 'Vector2D' and size == 8: return tuple(round(x, 3) for x in struct.unpack_from('<2f', b, o))
        if sn in MATIN and size >= 36:   # native FExpressionInput (MaterialShared.cpp SerializeExpressionInput): obj, out idx, FName, 5 x i32 mask
            r = i32(o)
            if -IC <= r <= EC:
                d = dict(_expr=ref_name(r), OutputIndex=i32(o + 4), InputName=fname(o + 8), Mask=[i32(o + 16 + 4 * j) for j in range(5)])
                if sn != 'ExpressionInput' and sn != 'MaterialAttributesInput' and size >= 40: d['UseConstant'] = bool(i32(o + 36))
                return d
        if sn == 'Guid' and size == 16 and GUIDS: return b[o:o + 16].hex()   # opt-in (MetaSound IDs); off keeps BP output stable
        if sn in ('Guid', 'Color', 'IntPoint', 'Quat', 'Transform', 'Box', 'SoftObjectPath', 'SoftClassPath', 'DateTime', 'Timespan'): return None
        if sn == 'LinearColor' and size == 16: return tuple(round(x, 3) for x in struct.unpack_from('<4f', b, o))
        if sn == 'EdGraphPinType':
            try: return pin_type_str(o)
            except Exception:
                r = read_tags(o, o + size, ret_end=True)       # older assets: PinType saved as tagged struct
                if r[0]: return r[0]
                return None
        if sn == 'InstancedStruct':   # InstancedStruct.cpp FInstancedStruct::Serialize: [old: 0xABABABAB hdr + u8 ver] ScriptStruct ref, i32 size, tagged
            for p in (o, o + 1, o + 5):
                if p == o + 5 and struct.unpack_from('<I', b, o)[0] != 0xABABABAB: continue
                r, sz = i32(p), i32(p + 4)
                if -IC <= r <= EC and 0 <= sz and p + 8 + sz == o + size:
                    d = dict(_struct=str(ref_name(r) or '')) if r else {}
                    if sz: d.update(read_tags(p + 8, p + 8 + sz))
                    return d or None
            return None
        if flags & 0x08:   # native-serializer flag; some (FStateTreeStateLink) still fall back to tagged data: accept only an exact fit
            try: r = read_tags(o, o + size, ret_end=True)
            except Exception: return None
            return r[0] if r[0] and r[1] == o + size else None
        r = read_tags(o, o + size, ret_end=True)
        return r[0] if r[1] <= o + size else None
    if k == 'ArrayProperty' and t[1]:
        inner = t[1][0]; n = i32(o); p = o + 4; out = []
        for _ in range(min(n, 10000)):
            if inner[0] == 'StructProperty':
                if OLDTAGS and UE4V >= 500 and not out: p = old_tag_header(p)[2]   # VER_UE4_INNER_ARRAY_TAG_INFO: one inner tag before elements
                v, p = read_tags(p, o + size, ret_end=True)
            elif inner[0] == 'StrProperty':
                v, p = fstr_at(p)
            elif inner[0] in SIMPLE:
                v = val(inner, p, SIMPLE[inner[0]]); p += SIMPLE[inner[0]]
            else: return f'<array {n}>'
            out.append(v)
        return out
    return None
OLDTAGS = UE5V < 1012                  # before PROPERTY_TAG_COMPLETE_TYPE_NAME: FName type + per-type extras
def old_tag_header(o):
    """LoadPropertyTagNoFullType (PropertyTag.cpp:193-370). Returns (type tuple, size, value offset, bool value)."""
    ty = fname(o + 8); size = i32(o + 16); o += 24; params = []; bval = 0
    if ty == 'StructProperty':
        params = [(fname(o), [])]; o += 8
        if UE4V >= 441: o += 16                        # VER_UE4_STRUCT_GUID_IN_PROPERTY_TAG
    elif ty == 'BoolProperty': bval = b[o]; o += 1
    elif ty in ('ByteProperty', 'EnumProperty'): params = [(fname(o), [])]; o += 8
    elif ty == 'ArrayProperty':
        if UE4V >= 282: params = [(fname(o), [])]; o += 8   # VAR_UE4_ARRAY_PROPERTY_INNER_TAGS
    elif ty == 'OptionalProperty': params = [(fname(o), [])]; o += 8
    elif ty == 'SetProperty' and UE4V >= 509: params = [(fname(o), [])]; o += 8
    elif ty == 'MapProperty' and UE4V >= 509: params = [(fname(o), []), (fname(o + 8), [])]; o += 16
    if UE4V >= 503:                                    # VER_UE4_PROPERTY_GUID_IN_PROPERTY_TAG
        hg = b[o]; o += 1
        if hg: o += 16
    if UE5V >= 1011: o += 1                            # PROPERTY_TAG_EXTENSION_AND_OVERRIDABLE_SERIALIZATION (assume no extension)
    return (ty, params), size, o, bval
def read_tags(o, end, ret_end=False):
    props = {}
    while o + 8 <= end:
        name = fname(o)
        if name == 'None': o += 8; break
        if name.startswith('?'): break
        if OLDTAGS:
            if not fname(o + 8).endswith('Property'): break
            t, size, o, bval = old_tag_header(o); flags = 0x10 if bval else 0
            if t[0] == 'StructProperty' and t[1] and t[1][0][0] in ('EdGraphPinType',): flags |= 0x08 * 0
        else:
            try: t, o = read_type(o + 8)
            except ValueError: break
            size = i32(o); flags = b[o + 4]; o += 5
            if flags & 1: o += 4                              # array index
            if flags & 2: o += 16                             # property guid
            if flags & 4: o += 1                              # property extensions (assume none set)
        try: v = val(t, o, size, flags)
        except Exception: v = None
        props[name] = v; o += size
    return (props, o) if ret_end else props
def tags_of(e):
    if 'tags' not in e:
        e['tags'] = {}
        if e['size'] < 8 or e['off'] + e['size'] > len(b): return e['tags']   # empty / out-of-file export data (seen on a UE4 CDO)
        for start in ((e['off'] + 1, e['off']) if UE5V >= 1011 else (e['off'],)):            # first byte: serialization control extension (5.x)
            if start + 16 > e['off'] + e['size']: continue
            n = fname(start)
            if not n.startswith('?') and fname(start + 8).endswith('Property') or n == 'None':
                e['tags'] = read_tags(start, e['off'] + e['size']); break
    return e['tags']
def deep(d, key):
    if isinstance(d, dict):
        if key in d and d[key] not in (None, '', 'None'): return d[key]
        for v in d.values():
            r = deep(v, key)
            if r not in (None, '', 'None'): return r
    elif isinstance(d, list):
        for v in d:
            r = deep(v, key)
            if r not in (None, '', 'None'): return r
    return None
prop_name = prop_obj = prop_str = lambda e, p: deep(tags_of(e), p)
def short(v, n=60):
    s = ' '.join(str(v).split())   # multi-line values (HLSL, comments) on one line
    if s.startswith('/') and ' ' not in s: s = s.rsplit('/', 1)[-1].rsplit('.', 1)[-1]   # object path -> asset name
    s = s if len(s) <= n else s[:n - 3] + '...'
    return '"' + s.replace('"', "'") + '"' if s.count('(') != s.count(')') else s   # keep the S-expression balanced
OBJ_SKIP = {'NodePosX', 'NodePosY', 'NodeGuid', 'GraphNode', 'ChangeId', 'CachedChangeId', 'EditorData', 'ParentNode',
            'ChildNodes', 'ClassData', 'NodeInstance', 'bIsSubNode', 'ErrorType', 'ErrorMsg'}
def obj_desc(r, strip=(), skip=(), n=6):
    """'Class {k=v ...}' for an export referenced by r (Ref with .i>0): class name minus prefixes, up to n short props."""
    i = getattr(r, 'i', 0)
    if i <= 0: return str(r) if r else '?'
    e = exports[i - 1]; c = str(e['clsname'] or '?')
    for p in strip: c = c.removeprefix(p)
    kv = []
    for k, v in tags_of(e).items():
        if k in OBJ_SKIP or k in skip or v in (None, '', [], {}) or isinstance(v, list): continue
        if isinstance(v, dict):   # one struct level: LineA.Rotation=..., skipping empty / nested fields
            kv += [f'{k}.{kk}={short(vv)}' for kk, vv in v.items() if vv not in (None, '', [], {}) and not isinstance(vv, (list, dict))]
        else: kv.append(f'{k}={short(v)}')
    kv = kv[:n]
    return c.removesuffix('_C') + (' {' + ' '.join(kv) + '}' if kv else '')

# ---------------- pins (sequential parse) ----------------
def ftext(o):
    flags = i32(o); h = struct.unpack_from('<b', b, o + 4)[0]; o += 5
    if h == -1:
        if CV_ED < ED_CULTURE: return '', o             # bHasCultureInvariantString not written yet (Text.cpp:1073)
        has = i32(o); o += 4
        if has: s, o = fstr_at(o); return s, o
        return '', o
    if h == 0:   # Base: Namespace, Key, SourceString, then one i32 (observed 0 in 5.9 assets)
        _, o = fstr_at(o); _, o = fstr_at(o); s, o = fstr_at(o); return s, o + BASE_EXTRA
    if h in (1, 2):  # NamedFormat / OrderedFormat: format text + argument map
        s, o = ftext(o); n = i32(o); o += 4
        for _ in range(n):
            if h == 1: _, o = fstr_at(o)
            t = struct.unpack_from('<b', b, o)[0]; o += 1
            if t in (0, 1, 3): o += 8
            elif t == 2: o += 4
            elif t == 4: _, o = ftext(o)
            elif t == 5: o += 1
            else: raise ValueError(f'format arg type {t}')
        return s, o
    raise ValueError(f'FText history {h}')
def pinref(o):
    if i32(o): return None, o + 4
    return (i32(o + 4), b[o + 8:o + 24]), o + 24
def pinarray(o):
    n = i32(o); o += 4; out = []
    for _ in range(n):
        r, o = pinref(o)
        if r: out.append(r)
    return out, o
def nm_or_str(o):
    """FName after FFrameworkObjectVersion::PinsStoreFName (31), FString before."""
    if CV_FW >= 31: return fname(o), o + 8
    return fstr_at(o)
def terminal(o):
    _, o = nm_or_str(o); _, o = nm_or_str(o); o += 4 + 4 + 4
    if CV_REL >= 32: o += 4
    return o
def pin_type(o):
    """FEdGraphPinType::Serialize (EdGraphPin.cpp:163-346) with its version gates."""
    cat, o = nm_or_str(o); sub, o = nm_or_str(o)
    subobj = ref_name(i32(o)); o += 4
    if CV_FW >= 26:                                   # EdGraphPinContainerType
        cont = u8(o); o += 1
        if cont == 3: o = terminal(o)
    else:
        ismap = isset = False
        if CV_BP >= 6:                                # AdvancedContainerSupport
            ismap = bool(i32(o)); o += 4
            if ismap: o = terminal(o)
            isset = bool(i32(o)); o += 4
        isarr = bool(i32(o)); o += 4
        cont = 3 if ismap else 2 if isset else 1 if isarr else 0
    o += 4 + 4                                        # bIsReference, bIsWeakPointer
    if UE4V >= 355: o += 4 + 8 + 16                   # VER_UE4_MEMBERREFERENCE_IN_PINTYPE
    if UE4V >= 456: o += 4                            # VER_UE4_SERIALIZE_PINTYPE_CONST
    if CV_REL >= 32: o += 4                           # PinTypeIncludesUObjectWrapperFlag
    if CV_U5R >= 36: o += 4                           # SerializeFloatPinDefaultValuesAsSinglePrecision
    return (cat, sub, subobj, cont), o
def pin_type_str(o):
    (cat, sub, subobj, cont), _ = pin_type(o)
    base = subobj or (sub if sub not in ('None', '') else cat)
    return ['', 'array of ', 'set of ', 'map of '][cont] + base
def parse_pin(o):
    o += 24                                   # SerializePin header (bNull, node, guid)
    node, guid = i32(o), b[o + 4:o + 20]; o += 20
    name, o = nm_or_str(o)
    friendly, o = ftext(o)
    if CV_U5M >= 50: o += 4                   # SourceIndex (EdGraphPinSourceIndex)
    _, o = fstr_at(o)                         # PinToolTip
    d = u8(o); o += 1
    (cat, sub, subobj, cont), o = pin_type(o)
    dv, o = fstr_at(o); adv, o = fstr_at(o)
    dobj = ref_name(i32(o)); o += 4
    dtext, o = ftext(o)
    links, o = pinarray(o)
    subs, o = pinarray(o)
    _, o = pinref(o); _, o = pinref(o)
    o += 16; bits = i32(o); o += 4
    return dict(node=node, guid=guid, name=name, dir=d, cat=cat, sub=sub, subobj=subobj, cont=cont,
                dv=dv, adv=adv, dobj=dobj, dtext=dtext, links=links, hidden=bits & 1, split=bool(subs)), o

def parse_nodes():
  nodes = {}   # export index (1-based) -> dict
  for k, e in enumerate(exports, 1):
      e.pop('err', None); e.pop('pins_at', None)
      c = e['clsname'] or ''
      if not (c.startswith(('K2Node', 'AnimGraphNode', 'EdGraphNode', 'AnimState', 'NiagaraNode')) or c.endswith(('GraphNode', 'EdNode')) or 'GraphNode_' in c or 'K2Node_' in c): continue   # 'K2Node_' inside: plugin nodes like VCamK2Node_*
      a, z = e['off'], e['off'] + e['size']
      sig = struct.pack('<ii', 0, k)
      j = b.find(sig, a, z); pins = []
      while j != -1:
          if b[j + 24:j + 28] == struct.pack('<i', k) and b[j + 8:j + 24] == b[j + 28:j + 44] and i32(j - 4) > 0:
              n, o = i32(j - 4), j
              try:
                  for _ in range(n):
                      pn, o = parse_pin(o); pins.append(pn)
                  e['pins_at'] = j - 4
              except Exception as ex:
                  pins = []; e['err'] = str(ex)
              break
          j = b.find(sig, j + 4, z)
      nodes[k] = dict(k=k, cls=c, name=e['name'], graph=e['outer'], pins=pins, e=e)
  return nodes
# FText Base has a trailing i32 in some versions (seen in 5.9-saved, absent in UE5 ver 1012): pick what parses
nerr = lambda ns: sum(1 for n in ns.values() if n['e'].get('err'))
BASE_EXTRA = 4; nodes = parse_nodes(); e4 = nerr(nodes)
if e4:
    BASE_EXTRA = 0; nodes = parse_nodes()
    if nerr(nodes) >= e4: BASE_EXTRA = 4; nodes = parse_nodes()

def deprecated_pins():
    """Pre-4.17-ish assets: pins are separate UEdGraphPin(_Deprecated) objects listed in the node's Pins property."""
    owner = {}
    for k, nd in nodes.items():
        if nd['pins']: continue
        for r in tags_of(nd['e']).get('Pins') or []:
            if getattr(r, 'i', 0) > 0: owner[r.i] = k
    for pi, k in owner.items():
        t = tags_of(exports[pi - 1]); pt = t.get('PinType')
        cat = pt if isinstance(pt, str) else (pt or {}).get('PinCategory', '') if isinstance(pt, dict) else ''
        cat = cat.split(' ')[-1] if isinstance(cat, str) else ''
        links = [(owner.get(r.i), struct.pack('<i', r.i)) for r in t.get('LinkedTo') or [] if getattr(r, 'i', 0) > 0 and r.i in owner]
        nodes[k]['pins'].append(dict(node=k, guid=struct.pack('<i', pi), name=t.get('PinName') or '?', dir=1 if t.get('Direction') == 'EGPD_Output' else 0,
            cat=cat, sub='', subobj=None, cont=0, dv=t.get('DefaultValue') or '', adv=t.get('AutogeneratedDefaultValue') or '',
            dobj=t.get('DefaultObject'), dtext=t.get('DefaultTextValue') or '', links=links, hidden=1 if t.get('bHidden') else 0, split=False))
deprecated_pins()
pin_by_key = {(p['node'], p['guid']): p for nd in nodes.values() for p in nd['pins']}

# ---------------- node meaning ----------------
for nd in nodes.values():
    e, c = nd['e'], nd['cls']
    owner = prop_obj(e, 'MemberParent')
    mem = prop_name(e, 'MemberName')
    if c == 'K2Node_EnhancedInputAction':
        nd['head'] = 'EnhancedInput|' + (prop_obj(e, 'InputAction') or '?')
    elif c == 'K2Node_CustomEvent':
        nd['head'] = prop_name(e, 'CustomFunctionName') or nd['name']
    elif c in ('K2Node_VariableGet', 'K2Node_VariableSet'):
        impure_get = c.endswith('Get') and any(p['cat'] == 'exec' for p in nd['pins'])
        nd['head'] = ('set ' if c.endswith('Set') else 'if-valid ' if impure_get else '') + (mem or '?')
    elif c == 'K2Node_Knot': nd['head'] = 'knot'
    elif c == 'K2Node_IfThenElse': nd['head'] = 'if'
    elif c == 'K2Node_Select': nd['head'] = 'select'
    elif c == 'K2Node_ComponentBoundEvent': nd['head'] = f"self.{prop_name(e, 'ComponentPropertyName')}.{prop_name(e, 'DelegatePropertyName')}"
    elif c.startswith('K2Node_GetSubsystem'): nd['head'] = 'subsystem ' + (prop_obj(e, 'CustomClass') or '?')
    elif c == 'K2Node_Tunnel': nd['head'] = 'tunnel'
    elif c == 'K2Node_FunctionEntry': nd['head'] = 'entry'
    elif c == 'K2Node_FunctionResult': nd['head'] = 'return'
    elif c == 'EdGraphNode_Comment': nd['head'] = 'comment'; nd['comment'] = prop_str(e, 'NodeComment')
    elif c == 'K2Node_MacroInstance': nd['head'] = 'macro.' + (prop_obj(e, 'MacroGraph') or '?')
    elif c == 'K2Node_DynamicCast': nd['head'] = 'cast ' + (prop_obj(e, 'TargetType') or '?').removesuffix('_C')
    elif c == 'AnimGraphNode_Root': nd['head'] = 'output-pose'
    elif c == 'AnimGraphNode_StateMachine': nd['head'] = f"state-machine {prop_obj(e, 'EditorStateMachineGraph')}"
    elif c == 'AnimGraphNode_UseCachedPose': nd['head'] = f"cached-pose {prop_name(e, 'NameOfCache')}"
    elif c == 'AnimGraphNode_SaveCachedPose': nd['head'] = f"save-cached-pose {prop_str(e, 'CacheName')}"
    elif c.startswith('AnimGraphNode_'):
        asset = next((v for v in (prop_obj(e, k) for k in ('BlendSpace', 'Sequence', 'PoseAsset')) if v), None)
        nd['head'] = c.replace('AnimGraphNode_', 'anim.') + (f' "{asset}"' if asset else '')
    elif mem:
        own = (owner or '').replace('_C', '')
        nd['head'] = ('self.' if not owner or owner.startswith('BP_') or owner in ('Character', 'Pawn', 'Actor', 'Controller', 'PlayerController')
                      else own + '.') + mem
    else:
        # generic: class name + the property that says what this instance is (struct/enum/graph/class/asset)
        t = tags_of(e)
        key = next((deep(t, k) for k in ('StructType', 'Enum', 'BoundGraph', 'TargetType', 'CustomClass', 'Class',
                                           'DelegateReference', 'SelectedEnum', 'ItemType', 'Struct') if deep(t, k)), None)
        if key is None:
            key = next((v for kk, v in t.items() if isinstance(v, str) and v and not kk.startswith(('Node', 'Error', 'bComment'))), None)
        nd['head'] = c.replace('K2Node_', '').replace('AnimGraphNode_', 'anim.').lower()[:1] + c.replace('K2Node_', '').replace('AnimGraphNode_', 'anim.')[1:] + (f' {key}' if key else '')
    nd['note'] = ' '.join(str(prop_str(e, 'NodeComment')).split()) or None if c != 'EdGraphNode_Comment' and prop_str(e, 'NodeComment') else None   # one line
    ex = [p for p in nd['pins'] if is_flow(p)]
    nd['pure'] = not ex
    nd['exec_in'] = [p for p in ex if p['dir'] == 0]
    nd['exec_out'] = [p for p in ex if p['dir'] == 1]
    nd['knot'] = c in ('K2Node_Knot', 'NiagaraNodeReroute')
    h = hook('node_head', nd)   # may also set pure / knot / value_pins / skip
    if h: nd['head'] = h

def peer(p):
    """Linked pins (resolved), skipping reroute knots."""
    out = []
    for key in p['links']:
        q = pin_by_key.get(key)
        if not q: continue
        n = nodes.get(q['node'])
        if n and n['knot']:
            other = [x for x in n['pins'] if x['dir'] != q['dir']]
            for x in other: out += peer(x)
        else: out.append(q)
    return out

# ---------------- text emit ----------------
def lit(p):
    esc = lambda s: s.replace(chr(13), '').replace(chr(10), chr(92) + 'n')   # keep one statement per line
    if p['dobj']: return '"' + p['dobj'] + '"'
    if p['dtext']: return '"' + esc(p['dtext']) + '"'
    v = p['dv']
    if v in ('', p['adv']): return None
    if p['cat'] in ('string', 'name', 'text'): return '"' + esc(v) + '"'
    return v
def expr(p, depth=0):
    """Expression for a data output pin p."""
    n = nodes[p['node']]
    if n.get('value_pins'): return p['name'].replace(' ', '_')   # e.g. Niagara map-get: the pin is the parameter
    if n['pure'] and n['head'] not in ('entry',) and depth < 8:
        outs = [x for x in n['pins'] if x['dir'] == 1 and not x['hidden'] and not is_flow(x)]
        if LET is not None and n['k'] in LET['shared']:   # dataflow graphs: a node feeding several inputs is bound once
            nm = '$' + n['name'].replace(' ', '_')
            if n['k'] not in LET['done']:
                LET['done'].add(n['k']); a = args(n, 0)
                LET['lines'].append(f"(let {nm} ({n['head']}{(' ' + a) if a else ''}))")
            return nm if len(outs) <= 1 else f"(.{p['name'].replace(' ', '_')} {nm})"
        a = args(n, depth + 1)
        call = f"({n['head']}{(' ' + a) if a else ''})"
        return call if len(outs) <= 1 else f"(.{p['name']} {call})"
    if n['head'] in ('entry',) or n['exec_out'] and not n['exec_in']: return p['name'].replace(' ', '_')
    return '_' + p['name'].lower().replace(' ', '_')   # output of an earlier statement (DSL implicit local)
def args(n, depth=0):
    out = []
    for p in n['pins']:
        if p['dir'] != 0 or is_flow(p) or p['hidden'] or p['sub'] == 'DynamicAddPin': continue
        src = peer(p)
        if src: v = expr(src[0], depth)
        else:
            v = lit(p)
            if v is None: continue
        out.append(v if p['name'] in ('self', 'None', '') else f"{p['name'].replace(' ', '_')}={v}" if not src or p['name'] != 'self' else v)
    return ' '.join(out)

LET = None
seen = set()
def flow_next(o):
    """Statements after flow-out pin o (pure readers of a Niagara map are not statements)."""
    return [nodes[q['node']] for q in peer(o) if not nodes[q['node']]['pure']]
def stmt(n, ind, lines):
    if n['k'] in seen:
        lines.append(' ' * ind + f"(goto {n['head']})"); return
    seen.add(n['k'])
    a = args(n)
    head = n['head']
    note = f"  ; {n['note']}" if n['note'] else ''
    outs = n['exec_out']
    if len(outs) <= 1:
        lines.append(' ' * ind + f"({head}{(' ' + a) if a else ''}){note}")
        if outs:
            for q in flow_next(outs[0]): stmt(q, ind, lines)
    else:
        lines.append(' ' * ind + f"({head}{(' ' + a) if a else ''}{note}")
        for o in outs:
            ps = flow_next(o)
            if not ps: continue
            lines.append(' ' * (ind + 2) + f"(:{o['name']}")
            for q in ps: stmt(q, ind + 4, lines)
            lines[-1] += ')'
        lines[-1] += ')'


# ---------------- declarations: class, variables, components, defaults, widgets ----------------
def declarations():
    out = []
    bp = next((e for e in exports if (e['clsname'] or '').endswith('Blueprint') and e['outer'] == 0), None)
    if not bp: return out
    t = tags_of(bp)
    ifs = [x.get('Interface', '').removesuffix('_C') for x in t.get('ImplementedInterfaces') or [] if isinstance(x, dict)]
    out.append(f"class {bp['name']} : {t.get('ParentClass')}" + (f"  implements {', '.join(ifs)}" if ifs else '')
               + (f"  skeleton {t['TargetSkeleton']}" if t.get('TargetSkeleton') else ''))
    vs = [f"{v.get('VarName')}:{v.get('VarType') or '?'}" + (f"={v['DefaultValue']}" if v.get('DefaultValue') else '')
          for v in t.get('NewVariables') or [] if isinstance(v, dict)]
    if vs: out.append(f'vars ({len(vs)}): ' + ', '.join(vs[:15]) + (f', ... +{len(vs) - 15} (--vars)' if len(vs) > 15 else ''))
    byname = {}
    for e in exports: byname.setdefault(e['name'], e)
    skip = ('UberGraphFrame', 'ActorLabel', 'bExpandedInDesigner', 'RelativeLocation', 'RelativeRotation', 'CreationMethod', 'UCSSerializationIndex', 'bNetAddressable')
    def kv(d): return ' '.join(f'{k}={v}' for k, v in d.items() if v not in (None, {}, []) and k not in skip and not isinstance(v, dict))
    scs = byname.get(t.get('SimpleConstructionScript') or '')
    if scs:
        def comp(nm, ind):
            n = byname.get(nm);
            if not n: return
            nt = tags_of(n); tmpl = byname.get(nt.get('ComponentTemplate') or '')
            extra = kv(tags_of(tmpl)) if tmpl else ''
            out.append('  ' * ind + f"{nt.get('InternalVariableName')}:{nt.get('ComponentClass')}" + (f' {{{extra}}}' if extra else '')
                       + (f" (under {nt['ParentComponentOrVariableName']})" if nt.get('ParentComponentOrVariableName') else ''))
            for c in nt.get('ChildNodes') or []: comp(c, ind + 1)
        st = tags_of(scs); out.append('components:')
        for r in st.get('RootNodes') or []: comp(r, 1)
    cdo = next((e for e in exports if e['name'].startswith('Default__')), None)
    if cdo:
        comps = {v for v in (tags_of(cdo) or {}).values() if isinstance(v, str)}
        d = {k: v for k, v in tags_of(cdo).items() if not (isinstance(v, str) and v in byname)}
        if kv(d): out.append('defaults: ' + kv(d))
    wt = next((e for e in exports if e['clsname'] == 'WidgetTree' and e['outer'] > 0 and exports[e['outer'] - 1] is bp), None)
    if wt:
        inside = byname
        seen_w = set()
        def widget(r, ind):
            i = getattr(r, 'i', 0)
            if i <= 0 or i in seen_w: return
            seen_w.add(i); w = exports[i - 1]
            wtg = tags_of(w); extra = kv({k: v for k, v in wtg.items() if k not in ('Slot', 'Slots', 'DisplayLabel')})
            out.append('  ' * ind + f"{w['name']}:{w['clsname']}" + (f' {{{extra}}}' if extra else ''))
            for sl in wtg.get('Slots') or []:
                si = getattr(sl, 'i', 0)
                if si > 0: widget(tags_of(exports[si - 1]).get('Content'), ind + 1)
        out.append('widgets:'); widget(tags_of(wt).get('RootWidget'), 1)
    return out

graphs = defaultdict(list)
for n in nodes.values():
    og = exports[n['graph'] - 1] if n['graph'] > 0 else None
    if og and ((og['clsname'] or '').endswith('Graph') or og['clsname'] in ('Dataflow',)): graphs[n['graph']].append(n)
INLINE = ('AnimationStateGraph', 'AnimationTransitionGraph', 'AnimationStateMachineGraph', 'AnimationConduitGraph')
def _gnames():
    """Graph names; where several share a name (Niagara 'NiagaraGraph_0'), prefix the nearest outer that tells them apart."""
    gn = {gi: exports[gi - 1]['name'] for gi in graphs if exports[gi - 1]['clsname'] not in INLINE}
    dup = Counter(gn.values())
    for gi in gn:
        if dup[gn[gi]] < 2: continue
        o = exports[gi - 1]['outer']
        while o > 0 and (exports[o - 1]['clsname'] or '').endswith('Source'): o = exports[o - 1]['outer']   # skip NiagaraScriptSource
        if o > 0: gn[gi] = exports[o - 1]['name'] + '.' + gn[gi]
    dup = Counter(gn.values())
    for gi in gn:
        if dup[gn[gi]] > 1: gn[gi] += f'#{gi}'
    return gn
GN = _gnames()
gname = lambda gi: GN.get(gi) or exports[gi - 1]['name']
top =[gi for gi in graphs if exports[gi - 1]['clsname'] not in INLINE]
def entries(ns):
    return [n for n in ns if n['exec_out'] and not n['exec_in'] and any(peer(p) for p in n['exec_out'])]
def dataflow(ns):
    """Graphs without flow pins (sound cue, dataflow, material-like): each sink (outputs feed nothing) as a nested
    expression, read backward from the output; a node feeding several inputs is bound once with (let $name ...)."""
    global LET
    real = [n for n in ns if n['cls'] != 'EdGraphNode_Comment' and not n['knot'] and not n.get('skip')]
    uses = Counter()
    for n in real:
        for p in n['pins']:
            if p['dir'] == 0:
                for q in {x['node'] for x in peer(p)}: uses[q] += 1
    LET = dict(shared={k for k, c in uses.items() if c > 1}, done=set(), lines=[])
    body = []
    for n in real:
        if any(peer(p) for p in n['pins'] if p['dir'] == 1): continue
        a = args(n); body.append(f"({n['head']}{(' ' + a) if a else ''})")
    out = LET['lines'] + body; LET = None
    return out
def ename(n):
    return n['head'] if n['head'] != 'entry' else 'entry'
def graph_ref(n, key):
    r = deep(tags_of(n['e']), key); return getattr(r, 'i', None)
def pose_of(gi):
    for r in graphs.get(gi, []):
        if r['cls'] in ('AnimGraphNode_Root', 'AnimGraphNode_StateResult', 'AnimGraphNode_TransitionResult'): return args(r)
    return ''
def state_machine(gi, ind):
    ns = graphs.get(gi, []); pad = ' ' * ind; out = [f"{pad}(state-machine {gname(gi)}"]
    def sname(n):
        if n['cls'] == 'AnimStateAliasNode': return 'alias:' + (deep(tags_of(n['e']), 'StateAliasName') or n['name'])
        return gname(graph_ref(n, 'BoundGraph')) if graph_ref(n, 'BoundGraph') else n['name']
    for n in ns:
        if n['cls'] == 'AnimStateEntryNode':
            to = [nodes[q['node']] for p in n['pins'] for q in peer(p)]
            if to: out.append(f"{pad}  (entry {sname(to[0])})")
    for n in ns:
        if n['cls'] in ('AnimStateNode', 'AnimStateConduitNode'):
            kind = 'conduit' if 'Conduit' in n['cls'] else 'state'
            out.append(f"{pad}  ({kind} {sname(n)} {pose_of(graph_ref(n, 'BoundGraph'))})")
    for n in ns:
        if n['cls'] == 'AnimStateTransitionNode':
            src = [sname(nodes[q['node']]) for p in n['pins'] if p['dir'] == 0 for q in peer(p)]
            dst = [sname(nodes[q['node']]) for p in n['pins'] if p['dir'] == 1 for q in peer(p)]
            t = tags_of(n['e']); extra = ' '.join(f"{k}={t[k]}" for k in ('CrossfadeDuration', 'bAutomaticRuleBasedOnSequencePlayerInState', 'PriorityOrder') if t.get(k) not in (None, False, 1, 0.2))
            rule = 'auto(source animation ends)' if t.get('bAutomaticRuleBasedOnSequencePlayerInState') else (pose_of(graph_ref(n, 'BoundGraph')) or '?')
            out.append(f"{pad}  (transition {'/'.join(src)} -> {'/'.join(dst)} when {rule}{(' ' + extra) if extra else ''})")
    out[-1] += ')'; return out

def warnings():
    sev = {1: 'error', 2: 'perf-warning', 3: 'warning', 4: 'info'}   # EMessageSeverity; saved at last compile, may be stale
    out = []
    for n in nodes.values():
        t = tags_of(n['e']); m = t.get('ErrorMsg')
        if not m: continue
        parts = [x.strip() for x in re.split(r'\s+(?=(?:Error|Warning|Info|Note)\s)', ' '.join(m.replace('<<<', '').replace('>>>', '').split())) if x.strip()]
        msg = ' | '.join(dict.fromkeys(parts))
        out.append(f"; compile-{sev.get(t.get('ErrorType'), 'msg')} (saved) {n['name']}: {msg[:200]}")
    return out

if len(sys.argv) > 2 and sys.argv[2] == '--classes':   # diagnostics / test oracle: package versions + export class histogram
    import json
    print(json.dumps(dict(ue4=UE4V, ue5=UE5V, classes=Counter(str(e['clsname']) for e in exports)))); sys.exit()

if hook('asset', sys.argv): sys.exit()

if len(sys.argv) > 2 and sys.argv[2] == '--vars':
    bp = next((e for e in exports if (e['clsname'] or '').endswith('Blueprint') and e['outer'] == 0), None)
    for v in (tags_of(bp).get('NewVariables') or []) if bp else []:
        if isinstance(v, dict): print(f"{v.get('VarName')}:{v.get('VarType') or '?'}" + (f"={v['DefaultValue']}" if v.get('DefaultValue') else ''))
    sys.exit()

if len(sys.argv) > 2 and sys.argv[2] == '--messages':
    print('\n'.join(warnings())); sys.exit()

if len(sys.argv) > 2 and sys.argv[2] == '--sig-edges':
    # version-independent cross-check: pin records found by signature only (0,k,guid,k,guid), links = refs to known (node,guid)
    pins, owner = {}, {}
    for k, e in enumerate(exports, 1):
        a, z = e['off'], e['off'] + e['size']; sig = struct.pack('<ii', 0, k); j = b.find(sig, a, z)
        while j != -1:
            if b[j + 24:j + 28] == struct.pack('<i', k) and b[j + 8:j + 24] == b[j + 28:j + 44] and b[j + 8:j + 24] != bytes(16):
                pins[(k, b[j + 8:j + 24])] = (j, nm_or_str(j + 44)[0])
            j = b.find(sig, j + 4, z)
    starts = sorted(v[0] for v in pins.values()) + [len(b)]
    E = set()
    for (k, g), (pos, nm) in pins.items():
        end = starts[starts.index(pos) + 1]
        for q in range(pos + 44, end - 24):
            if b[q:q + 4] == bytes(4):
                k2, g2 = i32(q + 4), b[q + 8:q + 24]
                if k2 != k and (k2, g2) in pins: E.add(((k, g), (k2, g2)))
    lab = lambda key: f"{exports[key[0] - 1]['name']}.{pins[key][1]}"
    for a, c in sorted({tuple(sorted((lab(x), lab(y)))) for x, y in E if (y, x) in E}): print(f'{a} -- {c}')
    sys.exit()

if len(sys.argv) > 2 and sys.argv[2] == '--edges':
    lab = lambda p: f"{nodes[p['node']]['name']}.{p['name']}"
    E = {tuple(sorted((lab(p), lab(q)))) for n in nodes.values() for p in n['pins'] for q in
         [pin_by_key[k] for k in p['links'] if k in pin_by_key]}
    for a, c in sorted(E): print(f'{a} -- {c}')
    sys.exit()

if len(sys.argv) == 2:
    bad = [n['name'] for n in nodes.values() if n['e'].get('err')]
    print('\n'.join(declarations()))
    print(f"{sys.argv[1].split('/')[-1]}: {len(nodes)} nodes, {len(pin_by_key)} pins" + (f", parse errors {bad}" if bad else ''))
    for gi in top:
        ns = graphs[gi]; g = gname(gi)
        es = hook('toc_entries', gi, ns) or [ename(n) for n in entries(ns) if n['head'] != 'entry']
        es += [f"state-machine {gname(graph_ref(n, 'EditorStateMachineGraph'))}" for n in ns if n['cls'] == 'AnimGraphNode_StateMachine' and graph_ref(n, 'EditorStateMachineGraph')]
        print(f"{g} ({len(ns)} nodes)" + (': ' + ', '.join(es) if es else ''))
    ws = warnings()
    for w in ws[:10]: print(w)
    if len(ws) > 10: print(f'; ... {len(ws) - 10} more saved compile messages (--messages)')
    sys.exit()

scope = sys.argv[2]
gsel, esel = (scope.split('/', 1) + [None])[:2]
for gi in top:
    ns = graphs[gi]; g = gname(gi)
    if gsel != '*' and g != gsel: continue
    out = [f'; graph {g}']
    for c in ([] if esel else dict.fromkeys(n['comment'] for n in ns if n['cls'] == 'EdGraphNode_Comment' and n.get('comment'))):
        out.append(f"; comment: {' '.join(str(c).split())}")
    gt = hook('graph_text', gi, ns)
    if gt is not None:
        print('\n'.join(out + gt) + '\n'); continue
    if not esel and not entries(ns) and not any(n['cls'].startswith(('K2Node', 'AnimGraphNode', 'AnimState')) for n in ns):
        print('\n'.join(out + dataflow(ns)) + '\n'); continue
    for r in [n for n in ns if n['cls'] == 'AnimGraphNode_SaveCachedPose']:
        out.append(f"(cache {deep(tags_of(r['e']), 'CacheName')} {args(r)})")
    for r in [n for n in ns if n['cls'] == 'AnimGraphNode_Root']:
        out.append(f"(output-pose {args(r)})")
    for m in [n for n in ns if n['cls'] == 'AnimGraphNode_StateMachine' and graph_ref(n, 'EditorStateMachineGraph')]:
        out += state_machine(graph_ref(m, 'EditorStateMachineGraph'), 0)
    for en in entries(ns):
        if esel and ename(en) != esel: continue
        params = [p['name'] for p in en['pins'] if p['dir'] == 1 and not is_flow(p) and not p['hidden'] and any(peer(x) for x in [p])]
        lines = []
        outs = en['exec_out']
        hdr = (f"(fn {g}" if en['head'] == 'entry' else f"(event {ename(en)}") + (f" (params {' '.join(x.replace(' ', '_') for x in params)})" if params else '')
        if len(outs) == 1:
            for q in flow_next(outs[0]): stmt(q, 2, lines)
        else:
            for o in outs:
                ps = flow_next(o)
                if not ps: continue
                lines.append(f"  (:{o['name']}")
                for q in ps: stmt(q, 4, lines)
                lines[-1] += ')'
        out.append(hdr); out += lines; out[-1] += ')'
    print('\n'.join(out) + '\n')

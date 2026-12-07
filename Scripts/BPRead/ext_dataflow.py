"""Dataflow (cloth asset, geometry collection ...): DataflowEdNode carries only its display name and pins. The node type
(FChaosClothAssetRemeshNode_v2, ...) is in the owning Dataflow object's native graph data as an FName right before the
node-name FName, so pair them by scanning that export for (type FName, name FName)."""
import re, struct
TYPE = re.compile(r'^F\w*Node(_v\d+)?$')

def _types(G):
    if '_dftypes' in G: return G['_dftypes']
    b, names, fname, X = G['b'], G['names'], G['fname'], G['exports']
    tix = [i for i, s in enumerate(names) if TYPE.match(s)]
    ed = {n['name'] for n in G['nodes'].values() if n['cls'] == 'DataflowEdNode'}
    out = {}
    for e in X:
        if str(e['clsname'] or '') != 'Dataflow': continue
        a, z = e['off'], e['off'] + e['size']
        for i in tix:
            pat = struct.pack('<i', i); j = b.find(pat, a, z)
            while j != -1:
                nm = fname(j + 8)
                if nm in ed and G['i32'](j + 4) == 0: out.setdefault(nm, names[i])
                j = b.find(pat, j + 4, z)
    G['_dftypes'] = out
    return out

def _short(t):
    t = t.removeprefix('F')
    for p in ('ChaosClothAsset', 'Dataflow', 'GeometryCollection'):
        if t.startswith(p) and len(t) > len(p) + 4: t = t[len(p):]; break
    return re.sub(r'Node(_v\d+)?$', '', t).removesuffix('Dataflow')

def node_head(G, nd):
    if nd['cls'] != 'DataflowEdNode': return None
    t = _types(G).get(nd['name'])
    if t == 'FDataflowReRouteNode': nd['knot'] = True; return 'knot'
    h = _short(t) if t else 'node'
    return h if nd['name'].replace(' ', '') == h else h + f' "{nd["name"]}"'
